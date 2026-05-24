
#include "theory.h"

// Frequencies for one octave of notes
const uint16_t step_freqs[12] = {440, 466, 494, 523, 554, 587, 622, 660, 698, 740, 784, 831};

// Create chords with scale steps
// Provide the default (diatonic) steps for a major scale
const uint8_t major_steps[7][4] = {
    {TONIC, MAJ_THIRD, FIFTH, MAJ_SEVENTH},
    {MAJ_SECOND, FOURTH, MAJ_SIXTH, TONIC},
    {MAJ_THIRD, FIFTH, MAJ_SEVENTH, MAJ_SECOND},
    {FOURTH, MAJ_SIXTH, TONIC, MAJ_THIRD},
    {FIFTH, MAJ_SEVENTH, MAJ_SECOND, FOURTH},
    {MAJ_SIXTH, TONIC, MAJ_THIRD, FIFTH},
    {MAJ_SEVENTH, MAJ_SECOND, FOURTH, MAJ_SIXTH},
};

uint16_t step_to_freq(int8_t scale_step, uint8_t key, int8_t octave_offset) {
    int8_t note = key + scale_step;
    int8_t octave = ((int8_t)octave_offset);

    while (scale_step > 12) {
        note -= 12;
        octave++;
    }
    while (scale_step < 0) {
        note += 12;
        octave--;
    }

    uint16_t freq = step_freqs[note];

    // Multiply or divide by 2 based on number of octaves
    if (octave > 0) {
        freq = freq << octave;
    }
    if (octave < 0) {
        freq = freq >> (-octave);
    }
    return freq;
}