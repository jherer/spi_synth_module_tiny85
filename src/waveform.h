#pragma once
#include <stdbool.h>

typedef enum {
    WAVEFORM_OFF = 0,
    WAVEFORM_TRI = 1,
    WAVEFORM_SINE = 2,
    WAVEFORM_SAW = 3,
    WAVEFORM_SQUARE = 4,
    WAVEFORM_NUM_WAVEFORMS,
    WAVEFORM_INVALID,
} waveform_t;