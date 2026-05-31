#pragma once
#include "waveform.h"
#include <core/error_code.h>
#include <stdint.h>
#define NUM_FREQ_CHANNELS 4

#define ERROR_SYNTH_BAD_INDEX (ERROR_MODULE_USER | 0xc)
#define ERROR_SYNTH_BAD_WAVEFORM (ERROR_MODULE_USER | 0xfe)

error_code_t synth_init(void);
error_code_t synth_enable(void);
error_code_t synth_disable(void);
error_code_t synth_channel_enable(uint8_t index);
error_code_t synth_channel_disable(uint8_t index);
error_code_t synth_set_channel_jump(uint8_t index, uint32_t new_jump);
error_code_t synth_set_channel_waveform(uint8_t index, waveform_t new_waveform);
void synth_isr_callback(void);