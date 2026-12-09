CONNSYS_LIB_DIR := ../lib
include $(CONNSYS_LIB_DIR)/connsys.mk

MINI_RV32_DIR := ../mini-rv32ima/mini-rv32ima
LINUX_IMAGE   ?= ../linux/arch/riscv/boot/Image

CFLAGS := $(CONNSYS_CFLAGS) -O3 -I$(MINI_RV32_DIR) -Wall -Wextra \
          -Wno-unused-parameter

.PHONY: all linux-blob clean

all: rv32emu.bin

main.o: main.c $(MINI_RV32_DIR)/mini-rv32ima.h
	$(CC) $(CFLAGS) -c -o $@ $<

rv32emu.elf: $(CONNSYS_CRT0) main.o $(CONNSYS_LIB)
	$(CC) $(CONNSYS_ARCH_FLAGS) $(CONNSYS_LDFLAGS) -o $@ $^
	$(SIZE) $@

rv32emu.bin: rv32emu.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

connsys_linux.bin: rv32emu.bin $(LINUX_IMAGE)
	@rm -f $@
	dd if=rv32emu.bin of=$@ bs=64K conv=sync status=none
	cat $(LINUX_IMAGE) >> $@
	@ls -lh $@

linux-blob: connsys_linux.bin

clean:
	rm -f main.o rv32emu.elf rv32emu.bin connsys_linux.bin
