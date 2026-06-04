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
            synth_enable();
            return RESPONSE_PARAM_OK;
        } else if (param == SPI_FALSE) {
            synth_disable();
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
            synth_set_channel_waveform(0, waveform);
            synth_set_channel_waveform(1, waveform);
            synth_set_channel_waveform(2, waveform);
            synth_set_channel_waveform(3, waveform);
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE0:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            synth_set_channel_waveform(0, waveform);
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE1:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            synth_set_channel_waveform(1, waveform);
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE2:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            synth_set_channel_waveform(2, waveform);
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;
    case CMD_WAVE3:
        waveform = get_waveform_from_param(param);
        if (waveform != WAVEFORM_INVALID) {
            synth_set_channel_waveform(3, waveform);
            return RESPONSE_PARAM_OK;
        }
        return RESPONSE_PARAM_BAD;

    case CMD_STEP0:
        if (param == NOTE_OFF) {
            synth_channel_disable(0);
            return RESPONSE_PARAM_OK;
        } else if (is_note_param_valid(param)) {
            synth_set_channel_jump(0, step_to_freq(param, cmd_state.key, cmd_state.octave));
            synth_channel_enable(0);
            return RESPONSE_PARAM_OK;
        } else {
            return RESPONSE_PARAM_BAD;
        }

    case CMD_STEP1:
        if (param == NOTE_OFF) {
            synth_channel_disable(1);
            return RESPONSE_PARAM_OK;
        } else if (is_note_param_valid(param)) {
            synth_set_channel_jump(1, step_to_freq(param, cmd_state.key, cmd_state.octave));
            synth_channel_enable(1);
            return RESPONSE_PARAM_OK;
        } else {
            return RESPONSE_PARAM_BAD;
        }
    case CMD_STEP2:
        if (param == NOTE_OFF) {
            synth_channel_disable(2);
            return RESPONSE_PARAM_OK;
        } else if (is_note_param_valid(param)) {
            synth_set_channel_jump(2, step_to_freq(param, cmd_state.key, cmd_state.octave));
            synth_channel_enable(2);
            return RESPONSE_PARAM_OK;
        } else {
            return RESPONSE_PARAM_BAD;
        }
    case CMD_STEP3:
        if (param == NOTE_OFF) {
            synth_channel_disable(3);
            return RESPONSE_PARAM_OK;
        } else if (is_note_param_valid(param)) {
            synth_set_channel_jump(3, step_to_freq(param, cmd_state.key, cmd_state.octave));
            synth_channel_enable(3);
            return RESPONSE_PARAM_OK;
        } else {
            return RESPONSE_PARAM_BAD;
        }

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
            // return rx;
        }
        // Preload negative acknowledgement (NACK) and await next transactioin
        app_state.spi_state = WAIT_NACK;
        return RESPONSE_NACK;
        // return rx;

    case WAIT_NACK:
        app_state.spi_state = WAIT_RESPONSE; // after NACK sent, run dummy response (keeps)
        return 0xdc;
        // return rx;

    case WAIT_PARAM:
        // preload response for next transaction
        response = process_param(app_state.last_cmd, rx);
        app_state.spi_state = WAIT_RESPONSE;
        app_state.last_param = rx;
        return response;
        // return rx;

    case WAIT_RESPONSE:
        // master does dummy write to read this peripheral's response
        app_state.spi_state = WAIT_CMD;
        return 0xdd; // preload dummy for next command
        // return rx;

    default:
        return 0xdb;
        // return rx;
    }
}

#define CS_PIN GPIO_B3

void cs_callback() {
    // Clear counter on falling edge of CS
    bool cs = gpio_read(&app_state.cs);
    if (!cs && app_state.last_cs) {
        // Falling edge
        app_state.spi_state = WAIT_CMD;
        if (!app_state.spi_isr_enabled) {
            // gpio_toggle(&state.pwm_out);
            app_state.spi_isr_enabled = true;
            spi_peripheral_enable_interrupt();
        }
        spi_peripheral_clear();
    }
    if (cs && !app_state.last_cs) {
        // Rising edge
        // app_state.spi_state = WAIT_CMD;
        spi_peripheral_clear();
    }
    app_state.last_cs = cs;
}

error_code_t app_init(void) {
    // Configure drivers and services here
    DEBUG_PRINTLN("SYNTH", DEBUG_LAYER_APP);
    app_state.spi_state = WAIT_CMD;
    app_state.last_cs = true;
    ASSERT_OK(gpio_create(&app_state.mosi, GPIO_B0, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&app_state.miso, GPIO_B1, GPIO_MODE_OUTPUT));
    ASSERT_OK(gpio_create(&app_state.clk, GPIO_B2, GPIO_MODE_INPUT));
    ASSERT_OK(gpio_create(&app_state.cs, CS_PIN, GPIO_MODE_INPUT_PULLUP));
    ASSERT_OK(spi_peripheral_init(SPI_SAMPLE_EDGE_FALLING));
    ASSERT_OK(spi_peripheral_set_process_callback(process_spi));
    ASSERT_OK(spi_peripheral_enable_interrupt());

    ASSERT_OK(pcint_init());
    ASSERT_OK(pcint_set_callback(cs_callback));
    ASSERT_OK(pcint_enable_pin(CS_PIN));
    ASSERT_OK(pcint_enable_interrupts());

    ASSERT_OK(synth_init());
    ASSERT_OK(synth_enable());

    ASSERT_OK(synth_channel_disable(0));
    ASSERT_OK(synth_channel_disable(1));
    ASSERT_OK(synth_channel_disable(2));
    ASSERT_OK(synth_channel_disable(3));
    ASSERT_OK(synth_set_channel_waveform(0, WAVEFORM_TRI));
    ASSERT_OK(synth_set_channel_waveform(1, WAVEFORM_TRI));
    ASSERT_OK(synth_set_channel_waveform(2, WAVEFORM_TRI));
    ASSERT_OK(synth_set_channel_waveform(3, WAVEFORM_TRI));
    ASSERT_OK(synth_set_channel_jump(0, 440));
    ASSERT_OK(synth_set_channel_jump(1, 880));
    ASSERT_OK(synth_set_channel_jump(2, 1320));
    ASSERT_OK(synth_set_channel_jump(3, 1100));

    interrupt_enable();
    return ERROR_OK;
}

error_code_t app_run(void) {
    // Run the main loop of the program here
    return ERROR_OK;
}