# zx_ponreg - FPGA Register Access Driver Makefile
# 
# Compatible with kernel build systems from 2.6.32 to 6.x
#
# Usage:
#   make                    - Build for current running kernel
#   make KERNEL_SRC=/path   - Build for specific kernel source
#   make CROSS_COMPILE=arm-linux-gnueabi- ARCH=arm
#                           - Cross-compile for ARM
#   make clean              - Clean build artifacts
#   make install            - Install module
#   make uninstall          - Remove installed module

MODULE_NAME := zx_ponreg
obj-m := $(MODULE_NAME).o

# Kernel source configuration
ifeq ($(KERNEL_SRC),)
    KERNEL_SRC := /lib/modules/$(shell uname -r)/build
endif

# Cross-compilation support
ifndef ARCH
    ARCH ?= $(shell uname -m)
endif

# Default compiler warnings
ccflags-y += -Wall -Wextra

# Build targets
.PHONY: all clean install uninstall

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(PWD) modules

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(PWD) clean
	rm -f Module.symvers modules.order

install: all
	install -m 644 -D $(MODULE_NAME).ko /lib/modules/$(shell uname -r)/kernel/drivers/misc/$(MODULE_NAME).ko
	depmod -a
	@echo "Module installed. Load with: modprobe $(MODULE_NAME)"

uninstall:
	rm -f /lib/modules/$(shell uname -r)/kernel/drivers/misc/$(MODULE_NAME).ko
	depmod -a
	@echo "Module uninstalled."
