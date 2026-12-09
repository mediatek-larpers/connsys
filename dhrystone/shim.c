#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/times.h>

#ifndef DHRY_RUNS
#define DHRY_RUNS 1200000
#endif

FILE *stdout = NULL;

int fflush(FILE *stream)
{
	(void)stream;
	return 0;
}

int atoi(const char *s)
{
	int neg = 0;
	int val = 0;

	while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')
		s++;
	if (*s == '-') {
		neg = 1;
		s++;
	} else if (*s == '+') {
		s++;
	}
	while (*s >= '0' && *s <= '9') {
		val = val * 10 + (*s - '0');
		s++;
	}
	return neg ? -val : val;
}

int scanf(const char *fmt, ...)
{
	va_list ap;
	int *out;

	(void)fmt;
	va_start(ap, fmt);
	out = va_arg(ap, int *);
	va_end(ap);

	if (out)
		*out = DHRY_RUNS;
	printf("%d\n", DHRY_RUNS);
	return 1;
}

clock_t times(struct tms *buf)
{
	clock_t now = (clock_t)ticks_us();

	if (buf) {
		buf->tms_utime = now;
		buf->tms_stime = 0;
		buf->tms_cutime = 0;
		buf->tms_cstime = 0;
	}
	return now;
}
