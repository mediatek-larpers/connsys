#include <stdarg.h>
#include <connsys/runtime.h>

#define NANOPRINTF_VISIBILITY_STATIC
#define NANOPRINTF_USE_FIELD_WIDTH_FORMAT_SPECIFIERS	1
#define NANOPRINTF_USE_PRECISION_FORMAT_SPECIFIERS	1
#define NANOPRINTF_USE_FLOAT_FORMAT_SPECIFIERS		0
#define NANOPRINTF_USE_LARGE_FORMAT_SPECIFIERS		0
#define NANOPRINTF_USE_SMALL_FORMAT_SPECIFIERS		1
#define NANOPRINTF_USE_BINARY_FORMAT_SPECIFIERS		0
#define NANOPRINTF_USE_WRITEBACK_FORMAT_SPECIFIERS	0
#define NANOPRINTF_USE_ALT_FORM_FLAG			1
#define NANOPRINTF_IMPLEMENTATION
#include "nanoprintf.h"

void putc(char c)
{
	if (c == '\n') {
		while (!(readl_relaxed(UART0_BASE + MTK_UART_LSR) & MTK_UART_LSR_THRE))
			;
		writel_relaxed((uint32_t)'\r', UART0_BASE + MTK_UART_THR);
	}
	while (!(readl_relaxed(UART0_BASE + MTK_UART_LSR) & MTK_UART_LSR_THRE))
		;
	writel_relaxed((uint32_t)(uint8_t)c, UART0_BASE + MTK_UART_THR);
}

void puts(const char *s)
{
	while (*s)
		putc(*s++);
}

static void uart_npf_putc(int c, void *ctx)
{
	(void)ctx;
	putc((char)c);
}

int printf(const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = npf_vpprintf(uart_npf_putc, NULL, fmt, ap);
	va_end(ap);
	return ret;
}

int snprintf(char *buf, size_t size, const char *fmt, ...)
{
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = npf_vsnprintf(buf, size, fmt, ap);
	va_end(ap);
	return ret;
}
