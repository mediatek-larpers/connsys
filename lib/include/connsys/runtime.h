#ifndef _CONNSYS_RUNTIME_H_
#define _CONNSYS_RUNTIME_H_

#include <stddef.h>
#include <stdint.h>
#include <connsys/io.h>
#include <connsys/regs.h>

void early_init(void);

void cache_enable(void);
void dcache_wb_all(void);
void dcache_inval_all(void);
int pll_enable_wpll(uint32_t div_val);
int pll_enable_bpll(uint32_t div_val);
int pll_is_locked(void);
void timer_init(void);
void halt(int status) __attribute__((noreturn));

/* Timers & cycle counter */
static inline uint32_t ticks_us(void)
{
	return readl_relaxed(CONN_MCU_GPT4_CNT);
}

static inline uint32_t ticks_32k(void)
{
	return readl_relaxed(CONN_MCU_GPT2_CNT);
}

static inline uint32_t cycles(void)
{
	return read_sr("$pfmc0");
}

static inline void udelay(uint32_t us)
{
	uint32_t start = ticks_us();

	while ((ticks_us() - start) < us)
		;
}

/* AP UART0 console */
void putc(char c);
void puts(const char *s);
int printf(const char *fmt, ...);
int snprintf(char *buf, size_t size, const char *fmt, ...);

void *memset(void *s, int c, size_t len);
void *memcpy(void *dest, const void *src, size_t n);
void *memmove(void *dest, const void *src, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);
char *strcpy(char *dest, const char *src);
int strcmp(const char *s1, const char *s2);
size_t strlen(const char *s);
void *malloc(size_t size);
void exit(int status) __attribute__((noreturn));

#endif /* _CONNSYS_RUNTIME_H_ */
