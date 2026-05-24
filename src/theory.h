#pragma once
#include <stdint.h>

// Define indexes of the array as scale steps
#define TONIC 0
#define MIN_SECOND 1
#define MAJ_SECOND 2
#define MIN_THIRD 3
#define MAJ_THIRD 4
#define FOURTH 5
#define DIM_FIFTH 6
#define FIFTH 7
#define MIN_SIXTH 8
#define MAJ_SIXTH 9
#define MIN_SEVENTH 10
#define MAJ_SEVENTH 11

extern const uint16_t step_freqs[12];
extern const uint8_t major_steps[7][4];

uint16_t step_to_freq(int8_t scale_step, uint8_t key, int8_t octave_offset);
