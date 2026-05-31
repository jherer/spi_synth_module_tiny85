#pragma once
#include <stdbool.h>

typedef enum {
    WAVEFORM_TRI = 0,
    WAVEFORM_SINE = 1,
    WAVEFORM_SAW = 2,
    WAVEFORM_SQUARE = 3,
    WAVEFORM_NUM_WAVEFORMS,
    WAVEFORM_INVALID,
} waveform_t;

// bool waveform_is_valid(waveform_t new_waveform) {
//     return ((unsigned)new_waveform) < WAVEFORM_NUM_WAVEFORMS;
// }