#pragma once
#include <stdint.h>
// POWER
#define CMD_IDLE 0x11
#define CMD_SLEEP 0x12

// NOTE GEN SETTINGS
#define CMD_SYNTH_ENABLE 0x20
#define CMD_PWM_SPEED 0x21
#define CMD_KEY 0x22
#define CMD_OCTAVE_OFFSET 0x23

// WAVE SELECTION
#define CMD_WAVE_ALL 0x30
#define CMD_WAVE0 0x31
#define CMD_WAVE1 0x32
#define CMD_WAVE2 0x33
#define CMD_WAVE3 0x34

// NOTE SELECTION
#define CMD_STEP0 0x40
#define CMD_STEP1 0x41
#define CMD_STEP2 0x42
#define CMD_STEP3 0x43

// MIDI NOTE NUMBER SELECTION (REGARDLESS OF KEY)
#define CMD_MIDI_NUM0 0x50
#define CMD_MIDI_NUM1 0x51
#define CMD_MIDI_NUM2 0x52
#define CMD_MIDI_NUM3 0x53

// SPI PERIPHERAL RESPONSES
#define RESPONSE_ACK 0xAC       // Command OK
#define RESPONSE_NACK 0xDE      // invalid command, ignore rest of transaction
#define RESPONSE_PARAM_OK 0x1A  // parameter OK
#define RESPONSE_PARAM_BAD 0xE3 // invalid parameter
#define RESPONSE_CMD_NOT_IMPLEMENTED 0xC9

// PARAMETER VALUES
// booleans
#define SPI_TRUE 0xA5  // alternating bits, not a float value
#define SPI_FALSE 0x5A // complement of above

// waveforms
#define SPI_WAVE_OFF 0xB6
#define SPI_WAVE_SINE 0xB7
#define SPI_WAVE_TRI 0xB8
#define SPI_WAVE_SAW 0xB9
#define SPI_WAVE_SQUARE 0xBA

typedef enum {
    WAIT_CMD = 0,
    WAIT_PARAM = 1,
    WAIT_RESPONSE = 2,
    WAIT_NACK = 3
} spi_statemachine_t;
