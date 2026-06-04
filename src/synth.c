#include "synth.h"
#include <app/assert.h>
#include <drivers/gpio_driver.h>
#include <drivers/interrupt_driver.h>
#include <drivers/timer0_driver.h>
#include <drivers/timer1_driver.h>
#include <stdbool.h>

#define SYNTH_PWM_CHANNEL TIMER1_PWM_CHANNEL_B

// Phase accumulator: keeps track of the phase of a wave
// Array keeps track of multiple independent waves (up to NUM_FREQ_CHANNELS)
volatile uint16_t phase_accumulator[NUM_FREQ_CHANNELS] = {0};

// Jump: How far to increment the corresponding phase accumulator
// Because of the ISR settings, jump should approximately equal frequency
volatile uint32_t jump[NUM_FREQ_CHANNELS] = {0};
volatile waveform_t waveforms[NUM_FREQ_CHANNELS] = {0};
static volatile uint8_t enable_mask = 0x0F;
static volatile uint8_t enable_buffer = 0x0F;

gpio_t pin_pwm;

error_code_t synth_init(void) {
    ASSERT_OK(timer0_init(TIMER0_MODE_CTC));
    ASSERT_OK(timer1_init(TIMER1_MODE_PWM_VARIABLE_TOP));
    // ASSERT_OK(timer0_set_top(243));
    ASSERT_OK(timer0_set_top(121));
    ASSERT_OK(timer1_set_top(255));
    ASSERT_OK(timer1_pwm_attach(SYNTH_PWM_CHANNEL));
    ASSERT_OK(timer0_set_callback(TIMER0_EVENT_COMPA, synth_isr_callback));
    ASSERT_OK(gpio_create(&pin_pwm, GPIO_B4, GPIO_MODE_INPUT));
    return ERROR_OK;
}

error_code_t synth_enable(void) {
    ASSERT_OK(timer1_start_clock(TIMER1_CLOCK_PLL_64));
    ASSERT_OK(timer1_pwm_set_duty(TIMER1_PWM_CHANNEL_B, 0));
    ASSERT_OK(timer0_start_clock(TIMER0_CLOCK_8));
    ASSERT_OK(timer0_enable_callback(TIMER0_EVENT_COMPA, true));
    ASSERT_OK(gpio_set_mode(&pin_pwm, GPIO_MODE_OUTPUT));
    return ERROR_OK;
}

error_code_t synth_disable(void) {
    ASSERT_OK(timer0_enable_callback(TIMER0_EVENT_COMPA, false));
    ASSERT_OK(timer0_start_clock(TIMER0_CLOCK_OFF));
    ASSERT_OK(timer1_start_clock(TIMER1_CLOCK_OFF));
    ASSERT_OK(gpio_set_mode(&pin_pwm, GPIO_MODE_INPUT));
    return ERROR_OK;
}

error_code_t synth_channel_enable(uint8_t index) {
    if ((unsigned)index >= NUM_FREQ_CHANNELS) {
        return ERROR_SYNTH_BAD_INDEX;
    }
    enable_buffer |= (1 << index);
    return ERROR_OK;
}

error_code_t synth_channel_disable(uint8_t index) {
    if ((unsigned)index >= NUM_FREQ_CHANNELS) {
        return ERROR_SYNTH_BAD_INDEX;
    }
    enable_buffer &= ~(1 << index);
    return ERROR_OK;
}

// Change the jump for a given phase accumulator
error_code_t synth_set_channel_jump(uint8_t index, uint32_t new_jump) {
    if ((unsigned)index >= NUM_FREQ_CHANNELS) {
        return ERROR_SYNTH_BAD_INDEX;
    }
    jump[index] = new_jump;
    return ERROR_OK;
}

error_code_t synth_set_channel_waveform(uint8_t index, waveform_t new_waveform) {
    if ((unsigned)index >= NUM_FREQ_CHANNELS) {
        return ERROR_SYNTH_BAD_INDEX;
    }
    if ((unsigned)new_waveform >= WAVEFORM_NUM_WAVEFORMS) {
        return ERROR_SYNTH_BAD_WAVEFORM;
    }
    waveforms[index] = new_waveform;
    return ERROR_OK;
}

// Internal helpers for turning phase into wave value

static inline uint8_t _square(uint16_t accum) {
    // Top bit alternates between 0 and 1
    if (accum > 0x7fff) {
        return 255;
    } else {
        return 0;
    }
}

static inline uint8_t _sawtooth(uint16_t accum) {
    return (accum >> 8); // Top byte counts from 0-255
}

static inline uint8_t _triangle(uint16_t accum) {
    bool top_bit = accum >> 15;
    if (top_bit == 0) {
        return (accum >> 7);         // First half: count up from 0-255
    } else {                         // sdfd
        return (511 - (accum >> 7)); // Second half: count down from 255-0
    }
}

#include "sine_lut.h"
static inline uint8_t _sine(uint16_t accum) {
    return (SINE_LUT[accum >> 9]); // read from sine lookup table
}

void synth_isr_callback(void) {
    // interrupt_enable();
    // Add the PWM values of the four channels together
    uint16_t pwm_value = 0;
    for (int i = 0; i < NUM_FREQ_CHANNELS; i++) {
        uint8_t channel_mask = (1 << i);

        // If channel is enabled, use the specified waveform as a lookup table for the PWM output
        if (enable_mask & channel_mask) {
            switch (waveforms[i]) {
            case WAVEFORM_TRI:
                pwm_value += _triangle(phase_accumulator[i]); // Add waveform value at proper phase
                phase_accumulator[i] += jump[i];              // Increase the phase by frequency jump
                break;
            case WAVEFORM_SINE:
                pwm_value += _sine(phase_accumulator[i]);
                phase_accumulator[i] += jump[i];
                break;
            case WAVEFORM_SAW:
                pwm_value += _sawtooth(phase_accumulator[i]);
                phase_accumulator[i] += jump[i];
                break;
            case WAVEFORM_SQUARE:
                pwm_value += _square(phase_accumulator[i]);
                phase_accumulator[i] += jump[i];
                break;
            default:
                break;
            }

            // Only turn off channel right after overflow (where PWM value is 0) to prevent clicking noise
            if (!(enable_buffer & channel_mask)) {
                if (phase_accumulator[i] < jump[i]) {
                    enable_mask &= ~channel_mask;
                }
            }

        } else {
            // If channel is off but buffer is enabled, then turn on channel and start phase at 0 to prevent clicking noise
            if (enable_buffer & channel_mask) {
                phase_accumulator[i] = 0;
                enable_mask |= channel_mask;
            }
        }
    }

    pwm_value = pwm_value >> 2; // Divide by 4 to find the average 8-bit value
    timer1_pwm_set_duty(SYNTH_PWM_CHANNEL, (uint8_t)pwm_value);
}