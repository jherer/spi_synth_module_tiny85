/**
 * @file app.c
 * @brief Template for app source files
 *
 * This module provides the boilerplate code to implement the functions specified in the app.h header
 *
 * @author Joshua Herer
 * @date January 19, 2026
 * @version 1.0
 */

#include "commands.h"
#include "synth.h"
#include "theory.h"
#include <app/app.h>
#include <drivers/gpio_driver.h>
#include <drivers/pcint_driver.h>
#include <drivers/spi_peripheral_driver.h>
#include <platform/debug.h>

// Add state variables in this struct
typedef struct {
    gpio_t miso;
    gpio_t mosi;
    gpio_t clk;
    gpio_t cs;
    gpio_t pwm_out;
    volatile uint8_t last_cmd;
    volatile uint8_t last_param;
    volatile spi_statemachine_t spi_state;

    volatile int8_t note_steps[4];
    volatile int8_t octave_offset;
    volatile uint8_t key;

    volatile bool spi_isr_enabled;
    volatile bool last_cs;
    volatile bool last_cmd_processed;
} app_state_t;

static app_state_t state = {0}; // Zero-initialize the state struct

bool is_command_valid(uint8_t cmd) {
    switch (cmd) {
    case CMD_IDLE:
    case CMD_SLEEP:
    case CMD_SYNTH_ENABLE:
    case CMD_PWM_SPEED:
    case CMD_KEY:
    case CMD_OCTAVE_OFFSET:
    case CMD_WAVE_ALL:
    case CMD_WAVE0:
    case CMD_WAVE1:
    case CMD_WAVE2:
    case CMD_WAVE3:
    case CMD_STEP0:
    case CMD_STEP1:
    case CMD_STEP2:
    case CMD_STEP3:
    case CMD_MIDI_NUM0:
    case CMD_MIDI_NUM1:
    case CMD_MIDI_NUM2:
    case CMD_MIDI_NUM3:
        return true;
    default:
        return false;
    }
}

uint8_t process_wave(uint8_t index, uint8_t param) {
    if (param == SPI_WAVE_OFF) {
        return synth_set_waveform(index, WAVEFORM_OFF);
    } else if (param == SPI_WAVE_SINE) {
        return synth_set_waveform(index, WAVEFORM_SINE);
    } else if (param == SPI_WAVE_SAW) {
        return synth_set_waveform(index, WAVEFORM_SAW);
    } else if (param == SPI_WAVE_TRI) {
        return synth_set_waveform(index, WAVEFORM_TRI);
    } else if (param == SPI_WAVE_SQUARE) {
        return synth_set_waveform(index, WAVEFORM_SQUARE);
    }
    return RESPONSE_PARAM_BAD;
}

uint8_t process_param(uint8_t cmd, uint8_t param) {
    uint8_t err = 0;

    switch (cmd) {
    case CMD_IDLE:
        return RESPONSE_PARAM_OK;

    case CMD_SLEEP:
        if (param == SPI_TRUE || param == SPI_FALSE) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_SYNTH_ENABLE:
        if (param == SPI_TRUE || param == SPI_FALSE) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_KEY:
        if (param >= 0 && param < 12) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_OCTAVE_OFFSET:
        if (((int8_t)param) >= -4 && ((int8_t)param) <= 4) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_WAVE_ALL:
    case CMD_WAVE0:
    case CMD_WAVE1:
    case CMD_WAVE2:
    case CMD_WAVE3:
        switch (param) {
        case SPI_WAVE_OFF:
        case SPI_WAVE_SAW:
        case SPI_WAVE_SINE:
        case SPI_WAVE_SQUARE:
        case SPI_WAVE_TRI:
            return RESPONSE_PARAM_OK;
        default:
            return RESPONSE_PARAM_BAD;
        }

    case CMD_STEP0:
    case CMD_STEP1:
    case CMD_STEP2:
    case CMD_STEP3:
        if ((int8_t)param > -50 && (int8_t)param < 50) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_MIDI_NUM0:
    case CMD_MIDI_NUM1:
    case CMD_MIDI_NUM2:
    case CMD_MIDI_NUM3:
        if (param >= 0 && param <= 127) {
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    }
    return RESPONSE_CMD_NOT_IMPLEMENTED;
}

uint8_t error_to_tx(error_code_t err) {
    if (err != ERROR_OK) {
        // If error, return it as a response at the end of command
        return err;
    } else {
        // Return valid response if no error
        // Since ERROR_OK is 0x00, this can lead to assuming no error when wire is disconnected
        // It is better to return nonzero value
        return RESPONSE_PARAM_OK;
    }
}

/*
Peripheral is always one step behind master, so the transmission looks like this:
    MASTER      PERIPHERAL
    [cmd]       [dummy]
    [param]     [ACK/NACK]
    [dummy]     [param ok/invalid]

*/

uint8_t process_spi(uint8_t rx) {
    uint8_t response = 0;
    switch (state.spi_state) {
    case WAIT_CMD:
        // preload ACK for next transaction
        state.last_cmd = rx;

        if (is_command_valid(rx)) {
            // Preload acknowledgement (ACK) and await next transaction if command valid
            state.spi_state = WAIT_PARAM;
            return RESPONSE_ACK;

        } else {
            // Preload negative acknowledgement (NACK) and await next transactioin
            state.spi_state = WAIT_NACK;
            return RESPONSE_NACK;
        }

    case WAIT_NACK:
        state.spi_state = WAIT_RESPONSE; // after NACK sent, run dummy response (keeps)
        return 0x00;

    case WAIT_PARAM:
        // preload response for next transaction
        response = process_param(state.last_cmd, rx);
        state.spi_state = WAIT_RESPONSE;
        state.last_param = rx;

        if (response == RESPONSE_PARAM_OK) {
            state.last_cmd_processed = false; // If valid, start processsing command in main
        }
        return error_to_tx(response);

    case WAIT_RESPONSE:
        // master does dummy write to read this peripheral's response
        state.spi_state = WAIT_CMD;
        return 0x00; // preload dummy for next command

    default:
        return 0x00;
    }
}

#define CS_PIN GPIO_B3

void cs_callback() {
    // Clear counter on falling edge of CS
    bool cs = gpio_read(&state.cs);
    if (!cs && state.last_cs) {
        // Falling edge
        if (!state.spi_isr_enabled) {
            // gpio_toggle(&state.pwm_out);
            state.spi_isr_enabled = true;
            spi_peripheral_enable_interrupt();
        }
        spi_peripheral_clear();
    }
    if (cs && !state.last_cs) {
        // Rising edge
        spi_peripheral_clear();
    }
    state.last_cs = cs;
}

error_code_t app_init(void) {
    // Configure drivers and services here
    DEBUG_PRINTLN("SYNTH", DEBUG_LAYER_APP);
    state.last_cs = true;
    ASSERT_OK(gpio_create(&state.mosi, GPIO_B0, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&state.miso, GPIO_B1, GPIO_MODE_OUTPUT));
    ASSERT_OK(gpio_create(&state.clk, GPIO_B2, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&state.cs, CS_PIN, GPIO_MODE_INPUT_PULLUP));
    ASSERT_OK(synth_init());
    ASSERT_OK(spi_peripheral_init(SPI_SAMPLE_EDGE_FALLING));
    ASSERT_OK(spi_peripheral_set_process_callback(process_spi));
    ASSERT_OK(spi_peripheral_enable_interrupt());

    ASSERT_OK(pcint_init());
    ASSERT_OK(pcint_set_callback(cs_callback));
    ASSERT_OK(pcint_enable_pin(CS_PIN));
    ASSERT_OK(pcint_enable_interrupts());

    // ASSERT_OK(synth_enable());
    ASSERT_OK(synth_set_waveform(0, WAVEFORM_TRI));
    ASSERT_OK(synth_set_jump(0, 440));
    ASSERT_OK(synth_set_jump(1, 880));
    ASSERT_OK(synth_set_jump(2, 1320));
    ASSERT_OK(synth_set_jump(3, 1100));
    interrupt_enable();
    return ERROR_OK;
}

uint8_t update_freq(uint8_t index) {
    uint16_t freq = step_to_freq(state.note_steps[index], state.key, state.octave_offset);
    DEBUG_PRINTLN_DEC("Freq", freq, DEBUG_LAYER_APP);
    return synth_set_jump(index, freq);
}

error_code_t app_run(void) {
    // Run the main loop of the program here
    if (!state.last_cmd_processed) {
        switch (state.last_cmd) {
        case CMD_IDLE:
            break;
        case CMD_SLEEP:
            break;

        case CMD_SYNTH_ENABLE:
            if (state.last_param == SPI_TRUE) {
                synth_enable();
            } else if (state.last_param == SPI_FALSE) {
                synth_disable();
            }
            break;

        case CMD_KEY:
            state.key = state.last_param;
            update_freq(0);
            update_freq(1);
            update_freq(2);
            update_freq(3);
            break;

        case CMD_OCTAVE_OFFSET:
            state.octave_offset = state.last_param;
            update_freq(0);
            update_freq(1);
            update_freq(2);
            update_freq(3);
            break;

        case CMD_WAVE_ALL:
            process_wave(0, state.last_param);
            process_wave(1, state.last_param);
            process_wave(2, state.last_param);
            process_wave(3, state.last_param);
            break;

        case CMD_WAVE0:
            process_wave(0, state.last_param);
            break;
        case CMD_WAVE1:
            process_wave(1, state.last_param);
            break;
        case CMD_WAVE2:
            process_wave(2, state.last_param);
            break;
        case CMD_WAVE3:
            process_wave(3, state.last_param);
            break;

        case CMD_STEP0:
            state.note_steps[0] = state.last_param;
            update_freq(0);
            break;
        case CMD_STEP1:
            state.note_steps[1] = state.last_param;
            update_freq(1);
            break;
        case CMD_STEP2:
            state.note_steps[2] = state.last_param;
            update_freq(2);
            break;
        case CMD_STEP3:
            state.note_steps[3] = state.last_param;
            update_freq(3);
            break;

        case CMD_MIDI_NUM0:
            state.note_steps[0] = ((int8_t)state.last_param) - 69;
            state.key = 0;
            state.octave_offset = 4;
            update_freq(0);
            break;
        case CMD_MIDI_NUM1:
            state.note_steps[1] = ((int8_t)state.last_param) - 69;
            state.key = 0;
            state.octave_offset = 4;
            update_freq(1);
            break;
        case CMD_MIDI_NUM2:
            state.note_steps[2] = ((int8_t)state.last_param) - 69;
            state.key = 0;
            state.octave_offset = 4;
            update_freq(2);
            break;
        case CMD_MIDI_NUM3:
            state.note_steps[3] = ((int8_t)state.last_param) - 69;
            state.key = 0;
            state.octave_offset = 4;
            update_freq(3);
            break;
        }
        state.last_cmd_processed = true;
    }
    return ERROR_OK;
}