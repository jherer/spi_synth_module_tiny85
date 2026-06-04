
#include <SPI.h>

static bool initialized = false;
static uint8_t PIN_CS = 10;

void tiny_synth_init(uint8_t pin_cs) {
  PIN_CS = pin_cs;
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  SPI.begin();
  initialized = true;
}

uint32_t tiny_synth_transact(uint8_t cmd, uint8_t param) {
  if (initialized) {
    delayMicroseconds(100);
    SPI.beginTransaction(SPISettings(250000UL, MSBFIRST, SPI_MODE1));
    delayMicroseconds(100);
    digitalWrite(PIN_CS, LOW);
    delayMicroseconds(100);
    uint32_t rx = 0;
    rx |= ((uint32_t)(SPI.transfer(cmd))) << 16UL;
    delayMicroseconds(100);
    rx |= (uint32_t)(SPI.transfer(param)) << 8UL;
    delayMicroseconds(500);
    rx |= (uint32_t)(SPI.transfer(0x00)); // dummy write to read response
    delayMicroseconds(100);
    digitalWrite(PIN_CS, HIGH);
    SPI.endTransaction();
    return rx;
  }
  return 0xFFFFFFFF;
}
