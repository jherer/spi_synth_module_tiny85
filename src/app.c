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

    volatile bool spi_isr_enabled;
    volatile bool last_cs;
    volatile bool process_now;
} app_state_t;

static app_state_t app_state = {0}; // Zero-initialize the state struct

typedef struct {
    volatile bool sleeping;
    volatile bool enabled;
    volatile int8_t notes[4];
    volatile waveform_t waveforms[4];
    volatile int8_t octave;
    volatile uint8_t key;
} cmd_state_t;

static cmd_state_t cmd_state = {0};
static cmd_state_t last_cmd_state = {0};

bool is_command_valid(uint8_t cmd) {
    switch (cmd) {
    case CMD_IDLE:
    case CMD_SLEEP:
    case CMD_SYNTH_ENABLE:
    case CMD_PWM_SPEED:
    case CMD_KEY:
    case CMD_OCTAVE:
    case CMD_WAVE_ALL:
    case CMD_WAVE0:
    case CMD_WAVE1:
    case CMD_WAVE2:
    case CMD_WAVE3:
    case CMD_STEP0:
    case CMD_STEP1:
    case CMD_STEP2:
    case CMD_STEP3:
        // case CMD_MIDI_NUM0:
        // case CMD_MIDI_NUM1:
        // case CMD_MIDI_NUM2:
        // case CMD_MIDI_NUM3:
        return true;
    default:
        return false;
    }
}

uint8_t process_wave(uint8_t index, uint8_t param) {
    if (param == SPI_WAVE_SINE) {
        return synth_set_channel_waveform(index, WAVEFORM_SINE);
    } else if (param == SPI_WAVE_SAW) {
        return synth_set_channel_waveform(index, WAVEFORM_SAW);
    } else if (param == SPI_WAVE_TRI) {
        return synth_set_channel_waveform(index, WAVEFORM_TRI);
    } else if (param == SPI_WAVE_SQUARE) {
        return synth_set_channel_waveform(index, WAVEFORM_SQUARE);
    }
    return RESPONSE_PARAM_BAD;
}

waveform_t get_waveform_from_param(uint8_t param) {
    switch (param) {
    case SPI_WAVE_SAW:
        return WAVEFORM_SAW;
    case SPI_WAVE_SINE:
        return WAVEFORM_SINE;
    case SPI_WAVE_SQUARE:
        return WAVEFORM_SQUARE;
    case SPI_WAVE_TRI:
        return WAVEFORM_TRI;
    default:
        return WAVEFORM_INVALID;
    }
}

bool is_note_param_valid(uint8_t param) {
    return ((int8_t)param) > -50 && ((int8_t)param) < 50;
}

uint8_t process_param(uint8_t cmd, uint8_t param) {
    uint8_t err = 0;
    waveform_t waveform;

    switch (cmd) {
    case CMD_IDLE:
        return RESPONSE_PARAM_OK;

    case CMD_SLEEP:
        if (param == SPI_TRUE) {
            cmd_state.sleeping = true;
            return RESPONSE_PARAM_OK;
        } else if (param == SPI_FALSE) {

            // awake here in ISR

            cmd_state.sleeping = false;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_SYNTH_ENABLE:
        if (param == SPI_TRUE) {
            cmd_state.enabled = true;
            return RESPONSE_PARAM_OK;
        } else if (param == SPI_FALSE) {
            cmd_state.enabled = false;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_KEY:
        if (param >= 0 && param < 12) {
            cmd_state.key = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_OCTAVE:
        if (((int8_t)param) >= -4 && ((int8_t)param) <= 4) {
            cmd_state.octave = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_WAVE_ALL:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            cmd_state.waveforms[0] = waveform;
            cmd_state.waveforms[1] = waveform;
            cmd_state.waveforms[2] = waveform;
            cmd_state.waveforms[3] = waveform;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE0:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            cmd_state.waveforms[0] = waveform;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE1:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            cmd_state.waveforms[1] = waveform;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE2:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            cmd_state.waveforms[2] = waveform;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE3:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            cmd_state.waveforms[3] = waveform;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_STEP0:
        if (is_note_param_valid(param)) {
            cmd_state.notes[0] = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_STEP1:
        if (is_note_param_valid(param)) {
            cmd_state.notes[1] = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_STEP2:
        if (is_note_param_valid(param)) {
            cmd_state.notes[2] = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_STEP3:
        if (is_note_param_valid(param)) {
            cmd_state.notes[3] = param;
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

        // case CMD_MIDI_NUM0:
        // case CMD_MIDI_NUM1:
        // case CMD_MIDI_NUM2:
        // case CMD_MIDI_NUM3:
        //     if (param >= 0 && param <= 127) {
        //         return RESPONSE_PARAM_OK;
        //     }
        //     return RESPONSE_PARAM_BAD;
        // }
    default:
        return RESPONSE_CMD_NOT_IMPLEMENTED;
    }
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
    switch (app_state.spi_state) {
    case WAIT_CMD:
        // preload ACK for next transaction
        app_state.last_cmd = rx;

        if (is_command_valid(rx)) {
            // Preload acknowledgement (ACK) and await next transaction if command valid
            app_state.spi_state = WAIT_PARAM;
            return RESPONSE_ACK;

        } else {
            // Preload negative acknowledgement (NACK) and await next transactioin
            app_state.spi_state = WAIT_NACK;
            return RESPONSE_NACK;
        }

    case WAIT_NACK:
        app_state.spi_state = WAIT_RESPONSE; // after NACK sent, run dummy response (keeps)
        return 0x00;

    case WAIT_PARAM:
        // preload response for next transaction
        response = process_param(app_state.last_cmd, rx);
        app_state.spi_state = WAIT_RESPONSE;
        app_state.last_param = rx;

        if (response == RESPONSE_PARAM_OK) {
            app_state.process_now = true; // If valid, start processing command in main
        }
        return error_to_tx(response);

    case WAIT_RESPONSE:
        // master does dummy write to read this peripheral's response
        app_state.spi_state = WAIT_CMD;
        return 0x00; // preload dummy for next command

    default:
        return 0x00;
    }
}

#define CS_PIN GPIO_B3

void cs_callback() {
    // Clear counter on falling edge of CS
    bool cs = gpio_read(&app_state.cs);
    if (!cs && app_state.last_cs) {
        // Falling edge
        if (!app_state.spi_isr_enabled) {
            // gpio_toggle(&state.pwm_out);
            app_state.spi_isr_enabled = true;
            spi_peripheral_enable_interrupt();
        }
        spi_peripheral_clear();
    }
    if (cs && !app_state.last_cs) {
        // Rising edge
        spi_peripheral_clear();
    }
    app_state.last_cs = cs;
}

error_code_t app_init(void) {
    // Configure drivers and services here
    DEBUG_PRINTLN("SYNTH", DEBUG_LAYER_APP);

    app_state.last_cs = true;
    app_state.spi_state = WAIT_CMD;

    ASSERT_OK(gpio_create(&app_state.mosi, GPIO_B0, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&app_state.miso, GPIO_B1, GPIO_MODE_OUTPUT));
    ASSERT_OK(gpio_create(&app_state.clk, GPIO_B2, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&app_state.cs, CS_PIN, GPIO_MODE_INPUT_PULLUP));
    ASSERT_OK(synth_init());
    ASSERT_OK(spi_peripheral_init(SPI_SAMPLE_EDGE_FALLING));
    ASSERT_OK(spi_peripheral_set_process_callback(process_spi));
    ASSERT_OK(spi_peripheral_enable_interrupt());

    ASSERT_OK(pcint_init());
    ASSERT_OK(pcint_set_callback(cs_callback));
    ASSERT_OK(pcint_enable_pin(CS_PIN));
    ASSERT_OK(pcint_enable_interrupts());

    // ASSERT_OK(synth_enable());
    ASSERT_OK(synth_enable());
    ASSERT_OK(synth_set_channel_waveform(0, WAVEFORM_TRI));
    ASSERT_OK(synth_set_channel_jump(0, 440));
    ASSERT_OK(synth_set_channel_jump(1, 880));
    ASSERT_OK(synth_set_channel_jump(2, 1320));
    ASSERT_OK(synth_set_channel_jump(3, 1100));
    interrupt_enable();
    return ERROR_OK;
}

// uint8_t update_freq(uint8_t index) {
//     uint16_t freq = step_to_freq(app_state.notes[index], state.key, state.octave);
//     DEBUG_PRINTLN_DEC("Freq", freq, DEBUG_LAYER_APP);
//     return synth_set_jump(index, freq);
// }

error_code_t app_run(void) {
    // Run the main loop of the program here
    if (app_state.process_now) {
        // if (true) {

        if (cmd_state.sleeping != last_cmd_state.sleeping) {
            if (cmd_state.sleeping) {
                // sleep
            } else {
                // unsleep
                // you can't actually unsleep in main, it has to be in the interrupt
                // because it returns to sleep when interrupt ends
                // so you may not need this condition
            }
        }

        if (cmd_state.enabled != last_cmd_state.enabled) {
            if (cmd_state.enabled) {
                synth_enable();
            } else {
                synth_disable();
            }
        }

        for (int i = 0; i < NUM_FREQ_CHANNELS; i++) {

            if (cmd_state.notes[i] != last_cmd_state.notes[i] || cmd_state.octave != last_cmd_state.octave || cmd_state.key != last_cmd_state.key) {

                if (cmd_state.notes[i] == NOTE_OFF && last_cmd_state.notes[i] != NOTE_OFF) {
                    synth_channel_disable(i);
                }
                synth_set_channel_jump(i, step_to_freq(cmd_state.notes[i], cmd_state.key, cmd_state.octave));

                if (cmd_state.notes[i] != NOTE_OFF && last_cmd_state.notes[i] == NOTE_OFF) {
                    synth_channel_enable(i);
                }
            }

            if (cmd_state.waveforms[i] != last_cmd_state.waveforms[i]) {
                synth_set_channel_waveform(i, cmd_state.waveforms[i]);
            }
        }

        app_state.process_now = false;
        last_cmd_state = cmd_state;
    }
    return ERROR_OK;
}