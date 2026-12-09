#include <connsys/regs.h>

	.section .text.entry, "ax"
	.global _start
	.type _start, @function
_start:
	setgie.d
	dsb

	sethi	$r0, hi20(BOOTROM_WARM_MAGIC_ADDR)
	ori	$r0, $r0, lo12(BOOTROM_WARM_MAGIC_ADDR)
	movi	$r1, #0
	swi	$r1, [$r0 + #0]

	la	$sp, _stack_top
	la	$gp, _SDA_BASE_

	la	$r0, _data_lma
	la	$r1, _data_start
	la	$r2, _data_end
1:
	beq	$r1, $r2, 2f
	lwi.bi	$r3, [$r0], #4
	swi.bi	$r3, [$r1], #4
	j	1b
2:

	la	$r0, _bss_start
	la	$r1, _bss_end
	movi	$r2, #0
3:
	beq	$r0, $r1, 4f
	swi.bi	$r2, [$r0], #4
	j	3b
4:

	bal	early_init

	movi	$r0, #0
	movi	$r1, #0
	bal	main

	bal	halt
5:
	j	5b
	.size _start, . - _start
