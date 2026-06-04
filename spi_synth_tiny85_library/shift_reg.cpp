#include "Arduino.h"
#include "shift_reg.hpp"

static bool initialized = false;
static uint8_t PIN_LD = 8;
static uint8_t PIN_CLK = 7;
static uint8_t PIN_DATA_IN = 6;


void shift_reg_init(uint8_t pin_ld, uint8_t pin_clk, uint8_t pin_data_in) {
  PIN_LD = pin_ld;
  PIN_CLK = pin_clk;
  PIN_DATA_IN = pin_data_in;
  pinMode(PIN_LD, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_DATA_IN, INPUT);
  digitalWrite(PIN_LD, 1);
  initialized = true;
}


uint16_t shift_reg_read() {
  if (initialized) {
    digitalWrite(PIN_LD, 0);
    delayMicroseconds(5);
    digitalWrite(PIN_LD, 1);
    delayMicroseconds(5);
    uint8_t bottom_bit = digitalRead(PIN_DATA_IN);  // Q_H is already valid here (before clocking)
    uint16_t bottom_byte = shiftIn(PIN_DATA_IN, PIN_CLK, LSBFIRST);
    uint16_t top_byte = shiftIn(PIN_DATA_IN, PIN_CLK, LSBFIRST);
    uint16_t data = (top_byte << 9) | (bottom_byte << 1) | bottom_bit;
    return data;
  }
  return 0xFFFF;
}
