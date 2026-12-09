CONNSYS_LIB_DIR := ../lib
include $(CONNSYS_LIB_DIR)/connsys.mk

DHRY_RUNS ?= 1200000

CFLAGS := $(CONNSYS_CFLAGS) -Iinclude -DREG=register -DHZ=1000000 \
          -DNO_PROTOTYPES -DNOFLOAT -DDHRY_RUNS=$(DHRY_RUNS) \
          -std=gnu89 -Wno-implicit-function-declaration -Wno-implicit-int \
          -Wno-return-type -Wno-pointer-to-int-cast -Wno-old-style-definition

.PHONY: all clean

all: dhrystone.bin

dhry_1.o: dhry_1.c dhry.h
	$(CC) $(CFLAGS) -c -o $@ $<

dhry_2.o: dhry_2.c dhry.h
	$(CC) $(CFLAGS) -c -o $@ $<

shim.o: shim.c
	$(CC) $(CONNSYS_CFLAGS) -Iinclude -DDHRY_RUNS=$(DHRY_RUNS) -Wall -Wextra -c -o $@ $<

dhrystone.elf: $(CONNSYS_CRT0) dhry_1.o dhry_2.o shim.o $(CONNSYS_LIB)
	$(CC) $(CONNSYS_ARCH_FLAGS) $(CONNSYS_LDFLAGS) -o $@ $^
	$(SIZE) $@

dhrystone.bin: dhrystone.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

clean:
	rm -f dhry_1.o dhry_2.o shim.o dhrystone.elf dhrystone.bin
