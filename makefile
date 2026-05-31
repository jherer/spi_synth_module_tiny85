
FRAMEWORK_DIR = framework/attiny85_hal_lib
TESTBENCH_DIR = ../../testbench

BUILD ?= HW
SIM_CONFIG ?= DISABLE_DEBUG_LAYER_HAL
TESTBENCH ?= DEFAULT


# Define app source path relative to framework/s makefile
APP_DIR = ../../src

ifeq ($(TESTBENCH), DEFAULT)
run:
	$(MAKE) -C $(FRAMEWORK_DIR) BUILD=$(BUILD) APP_DIR=$(APP_DIR) SIM_CONFIG=$(SIM_CONFIG)
else
run:
	$(MAKE) -C $(FRAMEWORK_DIR) BUILD=$(BUILD) APP_DIR=$(APP_DIR) SIM_CONFIG=$(SIM_CONFIG) TESTBENCH=$(TESTBENCH_DIR)/$(TESTBENCH)
endif

clean:
	$(MAKE) -C $(FRAMEWORK_DIR) BUILD=$(BUILD) APP_DIR=$(APP_DIR) clean