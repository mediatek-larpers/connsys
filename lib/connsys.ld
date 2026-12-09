ENTRY(_start)

MEMORY
{
	EMI (rx)  : ORIGIN = 0xF0000000, LENGTH = 1M
	DLM (rwx) : ORIGIN = 0x02000000, LENGTH = 60K
}

SECTIONS
{
	.text : {
		KEEP(*(.text.entry))
		*(.text .text.*)
		*(.rodata .rodata.*)
		. = ALIGN(4);
	} > EMI

	_data_lma = LOADADDR(.data);

	.data : {
		_data_start = .;
		*(.data .data.*)
		*(.sdata .sdata.*)
		. = ALIGN(4);
		_data_end = .;
	} > DLM AT > EMI

	.bss (NOLOAD) : {
		_bss_start = .;
		*(.bss .bss.*)
		*(.sbss .sbss.*)
		*(COMMON)
		. = ALIGN(4);
		_bss_end = .;
	} > DLM

	_stack_top = ORIGIN(DLM) + LENGTH(DLM);

	/DISCARD/ : {
		*(.comment)
		*(.eh_frame*)
		*(.note*)
	}
}
