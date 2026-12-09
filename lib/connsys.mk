CONNSYS_LIB_DIR ?= ../lib

CROSS_COMPILE ?= nds32le-elf-
CC      := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
OBJDUMP := $(CROSS_COMPILE)objdump
SIZE    := $(CROSS_COMPILE)size

CONNSYS_ARCH_FLAGS := -march=v2 -mcpu=n968a -mreduced-regs -m16-bit \
                      -mno-ext-perf -mno-ext-perf2 -mno-ext-string

CONNSYS_CFLAGS  := $(CONNSYS_ARCH_FLAGS) -O2 -ffreestanding -nostdlib \
                   -nostartfiles -fno-builtin -fno-pic \
                   -ffunction-sections -fdata-sections \
                   -I$(CONNSYS_LIB_DIR)/include

CONNSYS_LDFLAGS := -T $(CONNSYS_LIB_DIR)/connsys.ld -nostdlib -Wl,--gc-sections

CONNSYS_CRT0    := $(CONNSYS_LIB_DIR)/crt0.o
CONNSYS_LIB     := $(CONNSYS_LIB_DIR)/libconnsys.a

.DEFAULT_GOAL := all

.PHONY: connsys-lib
connsys-lib:
	$(MAKE) -C $(CONNSYS_LIB_DIR) all

$(CONNSYS_CRT0) $(CONNSYS_LIB): connsys-lib
