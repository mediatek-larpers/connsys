#include <connsys/runtime.h>

void *memset(void *s, int c, size_t len)
{
	unsigned char *p = (unsigned char *)s;

	while (len--)
		*p++ = (unsigned char)c;
	return s;
}

void *memcpy(void *dest, const void *src, size_t n)
{
	unsigned char *d = (unsigned char *)dest;
	const unsigned char *s = (const unsigned char *)src;

	while (n--)
		*d++ = *s++;
	return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
	unsigned char *d = (unsigned char *)dest;
	const unsigned char *s = (const unsigned char *)src;

	if (d < s) {
		while (n--)
			*d++ = *s++;
	} else if (d > s) {
		d += n;
		s += n;
		while (n--)
			*--d = *--s;
	}
	return dest;
}

int memcmp(const void *s1, const void *s2, size_t n)
{
	const unsigned char *a = (const unsigned char *)s1;
	const unsigned char *b = (const unsigned char *)s2;

	while (n--) {
		if (*a != *b)
			return (int)*a - (int)*b;
		a++;
		b++;
	}
	return 0;
}

char *strcpy(char *dest, const char *src)
{
	char *d = dest;

	while ((*d++ = *src++))
		;
	return dest;
}

int strcmp(const char *s1, const char *s2)
{
	while (*s1 && (*s1 == *s2)) {
		s1++;
		s2++;
	}
	return (int)(unsigned char)*s1 - (int)(unsigned char)*s2;
}

size_t strlen(const char *s)
{
	size_t n = 0;

	while (*s++)
		n++;
	return n;
}

void *malloc(size_t size)
{
	static uint8_t heap[4096];
	static size_t heap_idx;
	void *ptr;

	heap_idx = (heap_idx + 3U) & ~3U;
	if (heap_idx + size > sizeof(heap))
		return NULL;
	ptr = &heap[heap_idx];
	heap_idx += size;
	return ptr;
}

void exit(int status)
{
	printf("\n[exit %d]\n", status);
	halt(status);
}

static uint64_t udivmod64(uint64_t num, uint64_t den, uint64_t *rem)
{
	uint64_t q = 0, r = 0;
	int i;

	if (den == 0) {
		if (rem)
			*rem = 0;
		return 0;
	}
	for (i = 63; i >= 0; i--) {
		r = (r << 1) | ((num >> i) & 1ULL);
		if (r >= den) {
			r -= den;
			q |= (1ULL << i);
		}
	}
	if (rem)
		*rem = r;
	return q;
}

uint64_t __udivdi3(uint64_t a, uint64_t b)
{
	return udivmod64(a, b, NULL);
}

uint64_t __umoddi3(uint64_t a, uint64_t b)
{
	uint64_t r;

	udivmod64(a, b, &r);
	return r;
}

int64_t __divdi3(int64_t a, int64_t b)
{
	int neg = (a < 0) ^ (b < 0);
	uint64_t ua = (a < 0) ? (uint64_t)(-(a + 1)) + 1ULL : (uint64_t)a;
	uint64_t ub = (b < 0) ? (uint64_t)(-(b + 1)) + 1ULL : (uint64_t)b;
	uint64_t q = udivmod64(ua, ub, NULL);

	return neg ? -(int64_t)q : (int64_t)q;
}

int64_t __moddi3(int64_t a, int64_t b)
{
	int neg = (a < 0);
	uint64_t ua = (a < 0) ? (uint64_t)(-(a + 1)) + 1ULL : (uint64_t)a;
	uint64_t ub = (b < 0) ? (uint64_t)(-(b + 1)) + 1ULL : (uint64_t)b;
	uint64_t r;

	udivmod64(ua, ub, &r);
	return neg ? -(int64_t)r : (int64_t)r;
}
