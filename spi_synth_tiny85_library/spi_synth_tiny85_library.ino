#include <stdbool.h>
#include "tiny_synth.hpp"
#include "commands.hpp"
#include "shift_reg.hpp"

static const uint8_t PIN_FREQ_GEN_CS = 10;
static const uint8_t PIN_FREQ_GEN_RST = 4;


static const uint8_t SHIFT_REG_LD = 8;
static const uint8_t SHIFT_REG_CLK = 7;
static const uint8_t SHIFT_REG_DATA_IN = 6;

void setup(void) {
    Serial.begin(9600);
    long int start = millis();
    while (!Serial && (millis() - start < 5000)) { /* wait for serial */ }
    Serial.println("Init");


    delay(1);
    pinMode(PIN_FREQ_GEN_RST, OUTPUT);
    digitalWrite(PIN_FREQ_GEN_RST, LOW);   // pull reset low
    delay(100);                        // hold briefly
    digitalWrite(PIN_FREQ_GEN_RST, HIGH);  // release
    delay(10);                        // hold briefly
    pinMode(PIN_FREQ_GEN_RST, INPUT);      // let pull-up take over
    delay(10);                        // hold briefly


    shift_reg_init(SHIFT_REG_LD, SHIFT_REG_CLK, SHIFT_REG_DATA_IN);

    tiny_synth_init(PIN_FREQ_GEN_CS);

    delay(100);                        // hold briefly
    Serial.println(tiny_synth_transact(CMD_KEY, 0), HEX);
    Serial.println(tiny_synth_transact(CMD_OCTAVE, 0), HEX);
    Serial.println(tiny_synth_transact(CMD_SYNTH_ENABLE, SPI_TRUE), HEX);
    //Serial.println(tiny_synth_transact(CMD_STEP2, 7), HEX);
    //Serial.println(tiny_synth_transact(CMD_STEP3, 11), HEX);

    for (int i = 0 ; i < 4; i++) {
        
        if (i % 4 == 0) Serial.println(tiny_synth_transact(CMD_WAVE_ALL, SPI_WAVE_TRI), HEX);
        if (i % 4 == 1) Serial.println(tiny_synth_transact(CMD_WAVE_ALL, SPI_WAVE_SAW), HEX);
        if (i % 4 == 2) Serial.println(tiny_synth_transact(CMD_WAVE_ALL, SPI_WAVE_SQUARE), HEX);
        if (i % 4 == 3) Serial.println(tiny_synth_transact(CMD_WAVE_ALL, SPI_WAVE_SINE), HEX);
        Serial.println(tiny_synth_transact(CMD_STEP0, 0), HEX);
        Serial.println(tiny_synth_transact(CMD_STEP1, 4), HEX);
        Serial.println(tiny_synth_transact(CMD_STEP2, 7), HEX); 
        delay(200);                        // hold briefly
        Serial.println(tiny_synth_transact(CMD_STEP0, SPI_NOTE_OFF), HEX);
        Serial.println(tiny_synth_transact(CMD_STEP1, SPI_NOTE_OFF), HEX);
        Serial.println(tiny_synth_transact(CMD_STEP2, SPI_NOTE_OFF), HEX);
        delay(200);                        // hold briefly
    }
    Serial.println(tiny_synth_transact(CMD_WAVE_ALL, SPI_WAVE_TRI), HEX);
    delay(100);                        // hold briefly


    /*Serial.println(tiny_synth_transact(CMD_SYNTH_ENABLE, SPI_TRUE), HEX);
    //Serial.println(tiny_synth_transact(CMD_WAVE0, SPI_WAVE_TRI), HEX);
    Serial.println(tiny_synth_transact(CMD_KEY, 0), HEX);
    Serial.println(tiny_synth_transact(CMD_STEP0, 0), HEX);*/

    Serial.println("Init DONE");
}


uint16_t last_data = 0;

uint8_t get_cmd_for_channel(uint8_t channel) {
    switch(channel) {
        case 0: return CMD_STEP0;
        case 1: return CMD_STEP1;
        case 2: return CMD_STEP2;
        case 3: return CMD_STEP3;
        default: return CMD_IDLE;
    }
}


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
#define OCTAVE 12

// Create chords with scale steps
// Provide the default (diatonic) steps for a major scale
const uint8_t major_steps[7][4] = {
    {TONIC, MAJ_THIRD, FIFTH, MAJ_SEVENTH},
    {MAJ_SECOND, FOURTH, MAJ_SIXTH, TONIC+OCTAVE},
    {MAJ_THIRD, FIFTH, MAJ_SEVENTH, MAJ_SECOND+OCTAVE},
    {FOURTH, MAJ_SIXTH, TONIC+OCTAVE, MAJ_THIRD+OCTAVE},
    {FIFTH, MAJ_SEVENTH, MAJ_SECOND+OCTAVE, FOURTH+OCTAVE},
    {MAJ_SIXTH, TONIC+OCTAVE, MAJ_THIRD+OCTAVE, FIFTH+OCTAVE},
    {MAJ_SEVENTH, MAJ_SECOND+OCTAVE, FOURTH+OCTAVE, MAJ_SIXTH+OCTAVE},
};


    uint8_t chord_number = 0;
void loop(void) {
    uint16_t data = shift_reg_read();
    Serial.println(data, BIN);


    uint8_t vacant_channel = 0;
    if (data != last_data) {

        for (int i = 0; i < 7; i++) {
            if (data & (1 << (i+9))) {
                chord_number = i;
                break;
            }
        }

        for (int i = 0; i < 9; i++) {
            bool on_now = data & (1 << i);
            //bool on_prev = last_data & (1 << i);

            if (on_now) {
                if (vacant_channel < 4) {
                    uint8_t interval = i % 4;
                    uint8_t octave = i / 4;
                    uint8_t note = major_steps[chord_number][interval] + (12 * octave);
                    
                    Serial.println(tiny_synth_transact(get_cmd_for_channel(vacant_channel), note), HEX);
                    vacant_channel++;
                }
            }
            
            //Serial.println(tiny_synth_transact(CMD_KEY, data >> 1), HEX);
        }

        for (int i = vacant_channel; i < 4; i ++) {
            Serial.println(tiny_synth_transact(get_cmd_for_channel(i), SPI_NOTE_OFF), HEX);
        }
        delay(10);
    }
    delay(10);

    last_data = data;

    

    // for (int i = -12; i < 24; i++) {
    //     Serial.println(i, BIN);
    //     Serial.println(tiny_synth_transact(CMD_STEP0, i), HEX);
    //     delay(350);
    // }
    
    
    // Serial.println("Loop start");
    // /*Serial.println(tiny_synth_transact(CMD_NOTE_0_FREQ, 0x0), HEX);
    // Serial.println(tiny_synth_transact(CMD_NOTE_1_FREQ, 0x0), HEX);
    // Serial.println(tiny_synth_transact(CMD_NOTE_2_FREQ, 0x0), HEX);
    // Serial.println(tiny_synth_transact(CMD_NOTE_3_FREQ, 0x0), HEX);*/
    // delay(1000);
    // Serial.println(tiny_synth_transact(CMD_WAVEFORM, 0xee33), HEX);
    // //Serial.println(tiny_synth_transact(CMD_NOTE_0_FREQ, 0x01b8 * 2), HEX);
    // delay(1000);
    // Serial.println(tiny_synth_transact(CMD_WAVEFORM, 0xee55), HEX);
    // //Serial.println(tiny_synth_transact(CMD_NOTE_1_FREQ, 0x01b8 * 3), HEX);
    // delay(1000);
    // Serial.println(tiny_synth_transact(CMD_WAVEFORM, 0xee99), HEX);
    // delay(1000);
    // Serial.println(tiny_synth_transact(CMD_WAVEFORM, 0xeecc), HEX);
    // //Serial.println(tiny_synth_transact(CMD_NOTE_2_FREQ, 0x01b8 * 2.5), HEX);
    // // 005903
    // // [00][mCMD_WAVEFORM][sRECV_CMD]
}






