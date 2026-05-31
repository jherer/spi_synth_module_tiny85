#include "../src/commands.h"
#include <platform/debug.h>
#include <sim/sim_event.h>
#include <sim/sim_testbench.h>
#include <stdbool.h>

static bool spi_free = true;
static int spi_start_loop = 0;
static uint8_t cmd = 0;
static uint8_t param = 0;
static int num_transmissions = 0;

void sim_testbench_init(void) {
    DEBUG_PRINTLN("testbench spi 0 start", DEBUG_LAYER_SIM);
}

void sim_testbench_run(uint32_t loop_num) {
    DEBUG_PRINTLN("testbench spi 0 run", DEBUG_LAYER_SIM);

    if (spi_free) {
        spi_start_loop = loop_num;
        spi_free = false;
    }

    switch (num_transmissions) {
    case 0:
        cmd = CMD_SYNTH_ENABLE;
        param = SPI_TRUE;
        break;
    case 1:
        cmd = CMD_STEP0;
        param = 3;
        break;
    case 2:
        cmd = CMD_OCTAVE;
        param = -1;
        break;
    case 3:
        cmd = 0x01;
        param = 0x00;
        break;
    case 4:
        cmd = CMD_IDLE;
        param = 0xCD; // garbage
        break;

    default:
        break;
    }

    switch (loop_num - spi_start_loop) {
    case 0:
        sim_event_set_gpio_input(GPIO_B3, 1);
        break;
    case 1:
        sim_event_set_gpio_input(GPIO_B3, 0);
        sim_event_pcint_isr();
        break;
    case 2:
        sim_event_spi_peripheral_isr(cmd);
        break;
    case 3:
        sim_event_spi_peripheral_isr(param);
        break;
    case 4:
        sim_event_spi_peripheral_isr(0x00);
        break;
    case 5:
        sim_event_set_gpio_input(GPIO_B3, 0);
        sim_event_pcint_isr();
        num_transmissions++;
        spi_free = true;
        break;
    default:
        break;
    }
}