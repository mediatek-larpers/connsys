#ifndef _CONNSYS_IO_H_
#define _CONNSYS_IO_H_

#include <stdint.h>

static inline void dsb(void)
{
	__asm__ volatile("dsb" ::: "memory");
}

static inline void isb(void)
{
	__asm__ volatile("isb" ::: "memory");
}

#define read_sr(regname) ({					\
	uint32_t __val;						\
	__asm__ volatile("mfsr %0, " regname : "=r"(__val));	\
	__val;							\
})

#define write_sr(regname, val) do {				\
	uint32_t __val = (uint32_t)(val);			\
	__asm__ volatile("mtsr %0, " regname :: "r"(__val) : "memory"); \
} while (0)

static inline uint32_t readl_relaxed(uint32_t addr)
{
	return *(volatile uint32_t *)addr;
}

static inline void writel_relaxed(uint32_t val, uint32_t addr)
{
	*(volatile uint32_t *)addr = val;
}

static inline uint32_t readl(uint32_t addr)
{
	uint32_t val = readl_relaxed(addr);

	dsb();
	return val;
}

static inline void writel(uint32_t val, uint32_t addr)
{
	dsb();
	writel_relaxed(val, addr);
	dsb();
}

static inline void clrsetbits_le32_relaxed(uint32_t addr, uint32_t clear,
					   uint32_t set)
{
	uint32_t val = readl_relaxed(addr);

	val = (val & ~clear) | set;
	writel_relaxed(val, addr);
}

static inline void clrsetbits_le32(uint32_t addr, uint32_t clear, uint32_t set)
{
	uint32_t val = readl_relaxed(addr);

	val = (val & ~clear) | set;
	writel(val, addr);
}

static inline void setbits_le32(uint32_t addr, uint32_t set)
{
	clrsetbits_le32(addr, 0U, set);
}

static inline void clrbits_le32(uint32_t addr, uint32_t clear)
{
	clrsetbits_le32(addr, clear, 0U);
}

#endif /* _CONNSYS_IO_H_ */
