CROSS_COMPILE ?= nds32le-elf-
CC      := $(CROSS_COMPILE)gcc
AR      := $(CROSS_COMPILE)ar

ARCH_FLAGS := -march=v2 -mcpu=n968a -mreduced-regs -m16-bit \
              -mno-ext-perf -mno-ext-perf2 -mno-ext-string

CFLAGS := $(ARCH_FLAGS) -O2 -ffreestanding -nostdlib -nostartfiles \
          -fno-builtin -fno-pic -ffunction-sections -fdata-sections \
          -Iinclude -Wall -Wextra

ASFLAGS := $(ARCH_FLAGS) -Iinclude

LIB_OBJS := src/init.o src/uart.o src/libc.o

.PHONY: all clean

all: crt0.o libconnsys.a

crt0.o: src/crt0.S include/connsys/bits.h include/connsys/regs.h
	$(CC) $(ASFLAGS) -c -o $@ $<

src/%.o: src/%.c include/connsys/bits.h include/connsys/io.h \
         include/connsys/regs.h include/connsys/runtime.h include/limits.h
	$(CC) $(CFLAGS) -c -o $@ $<

libconnsys.a: $(LIB_OBJS)
	$(AR) rcs $@ $^

clean:
	rm -f crt0.o libconnsys.a $(LIB_OBJS)
