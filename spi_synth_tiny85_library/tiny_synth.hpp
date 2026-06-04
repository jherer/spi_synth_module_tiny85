#pragma once
#include <stdint.h>

void tiny_synth_init(uint8_t cs_pin);
uint32_t tiny_synth_transact(uint8_t cmd, uint8_t param);