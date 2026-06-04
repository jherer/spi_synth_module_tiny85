#pragma once
#include <stdint.h>

void shift_reg_init(uint8_t pin_ld, uint8_t pin_clk, uint8_t pin_data_in);
uint16_t shift_reg_read();