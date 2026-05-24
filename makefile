BUILD ?= HW
SIM_CONFIG ?= DISABLE_DEBUG_LAYER_HAL

# Define app source path relative to framework/s makefile
APP_DIR = ../../src
run:
	$(MAKE) -C framework/attiny85_hal_lib BUILD=$(BUILD) APP_DIR=$(APP_DIR) SIM_CONFIG=$(SIM_CONFIG)

clean:
	$(MAKE) -C framework/attiny85_hal_lib BUILD=$(BUILD) APP_DIR=$(APP_DIR) clean