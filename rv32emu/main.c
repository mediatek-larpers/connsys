/*
 * Memory map:
 *   Host emulator : 0xF0000000..0xF00FFFFF
 *   Guest RAM     : 0xF0100000..0xF1FFFFFF
 *   Guest timer   : 0x02000000..0x0200FFFF
 *   Guest MMIO    : 0x11000000..0x11FFFFFF
 */

#include <connsys/runtime.h>

#define GUEST_RAM_HOST_BASE	(EMI_CACHED_BASE + 0x00010000U)
#define GUEST_RAM_BASE		0x13370000U
#define GUEST_RAM_SIZE		0x01FF0000U	/* stoopid emulator */

#define GUEST_CLINT_BASE	0x02000000U
#define GUEST_CLINT_END		0x02010000U
#define GUEST_PERI_BASE		0x11000000U
#define GUEST_PERI_END		0x12000000U

#define CLINT_MSIP_ADDR		(GUEST_CLINT_BASE + 0x0000U)
#define CLINT_MTIMECMP_LO	(GUEST_CLINT_BASE + 0x4000U)
#define CLINT_MTIMECMP_HI	(GUEST_CLINT_BASE + 0x4004U)
#define CLINT_MTIME_LO		(GUEST_CLINT_BASE + 0xBFF8U)
#define CLINT_MTIME_HI		(GUEST_CLINT_BASE + 0xBFFCU)

#define STEP_INSTR_COUNT	1024

/* no 64 bit ops :( */
static inline uint32_t mulhu32(uint32_t a, uint32_t b)
{
	uint32_t a0 = a & 0xFFFFU;
	uint32_t a1 = a >> 16;
	uint32_t b0 = b & 0xFFFFU;
	uint32_t b1 = b >> 16;
	uint32_t p00 = a0 * b0;
	uint32_t p01 = a0 * b1;
	uint32_t p10 = a1 * b0;
	uint32_t p11 = a1 * b1;
	uint32_t mid = (p00 >> 16) + (p01 & 0xFFFFU) + (p10 & 0xFFFFU);

	return p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16);
}

static inline uint32_t mulh32(int32_t a, int32_t b)
{
	uint32_t hi = mulhu32((uint32_t)a, (uint32_t)b);

	if (a < 0)
		hi -= (uint32_t)b;
	if (b < 0)
		hi -= (uint32_t)a;
	return hi;
}

static inline uint32_t mulhsu32(int32_t a, uint32_t b)
{
	uint32_t hi = mulhu32((uint32_t)a, b);

	if (a < 0)
		hi -= b;
	return hi;
}

static inline uint32_t rv_load4(const uint8_t *base, uint32_t ofs)
{
	const uint8_t *p = base + ofs;

	if (__builtin_expect(((uintptr_t)p & 3U) == 0, 1))
		return *(const uint32_t *)p;
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint16_t rv_load2(const uint8_t *base, uint32_t ofs)
{
	const uint8_t *p = base + ofs;

	if (__builtin_expect(((uintptr_t)p & 1U) == 0, 1))
		return *(const uint16_t *)p;
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline void rv_store4(uint8_t *base, uint32_t ofs, uint32_t val)
{
	uint8_t *p = base + ofs;

	if (__builtin_expect(((uintptr_t)p & 3U) == 0, 1)) {
		*(uint32_t *)p = val;
		return;
	}
	p[0] = (uint8_t)(val);
	p[1] = (uint8_t)(val >> 8);
	p[2] = (uint8_t)(val >> 16);
	p[3] = (uint8_t)(val >> 24);
}

static inline void rv_store2(uint8_t *base, uint32_t ofs, uint16_t val)
{
	uint8_t *p = base + ofs;

	if (__builtin_expect(((uintptr_t)p & 1U) == 0, 1)) {
		*(uint16_t *)p = val;
		return;
	}
	p[0] = (uint8_t)(val);
	p[1] = (uint8_t)(val >> 8);
}

#define MINI_RV32_RAM_SIZE		GUEST_RAM_SIZE
#define MINIRV32_RAM_IMAGE_OFFSET	GUEST_RAM_BASE
#define MINIRV32_CUSTOM_MEMORY_BUS

#define MINIRV32_LOAD4(ofs)		rv_load4(image, (ofs))
#define MINIRV32_LOAD2(ofs)		rv_load2(image, (ofs))
#define MINIRV32_LOAD1(ofs)		(*(const uint8_t *)(image + (ofs)))
#define MINIRV32_LOAD2_SIGNED(ofs)	((int16_t)rv_load2(image, (ofs)))
#define MINIRV32_LOAD1_SIGNED(ofs)	(*(const int8_t *)(image + (ofs)))
#define MINIRV32_STORE4(ofs, val)	rv_store4(image, (ofs), (val))
#define MINIRV32_STORE2(ofs, val)	rv_store2(image, (ofs), (uint16_t)(val))
#define MINIRV32_STORE1(ofs, val)	(*(uint8_t *)(image + (ofs)) = (uint8_t)(val))

#define CUSTOM_MULH							\
	case 1: rval = mulh32((int32_t)rs1, (int32_t)rs2); break;	\
	case 2: rval = mulhsu32((int32_t)rs1, rs2); break;		\
	case 3: rval = mulhu32(rs1, rs2); break;

#define MINIRV32_MMIO_RANGE(n)						\
	(((n) >= GUEST_PERI_BASE && (n) < GUEST_PERI_END) ||		\
	 ((n) >= GUEST_CLINT_BASE && (n) < GUEST_CLINT_END))

#define MINIRV32_HANDLE_MEM_LOAD_CONTROL(addy, rval)			\
	do {								\
		uint32_t _a = (addy);					\
		if (_a >= GUEST_PERI_BASE && _a < GUEST_PERI_END) {	\
			uint32_t _ha = PERI_UNCACHED_BASE +		\
				       (_a - GUEST_PERI_BASE);		\
			(rval) = readl_relaxed(_ha);			\
		} else if (_a == CLINT_MTIME_LO) {			\
			(rval) = CSR(timerl);				\
		} else if (_a == CLINT_MTIME_HI) {			\
			(rval) = CSR(timerh);				\
		} else if (_a == CLINT_MTIMECMP_LO) {			\
			(rval) = CSR(timermatchl);			\
		} else if (_a == CLINT_MTIMECMP_HI) {			\
			(rval) = CSR(timermatchh);			\
		} else if (_a == CLINT_MSIP_ADDR) {			\
			(rval) = (CSR(mip) >> 3) & 1U;			\
		} else {						\
			(rval) = 0;					\
		}							\
	} while (0)

#define MINIRV32_HANDLE_MEM_STORE_CONTROL(addy, val)			\
	do {								\
		uint32_t _a = (addy);					\
		uint32_t _v = (val);					\
		if (_a >= GUEST_PERI_BASE && _a < GUEST_PERI_END) {	\
			uint32_t _ha = PERI_UNCACHED_BASE +		\
				       (_a - GUEST_PERI_BASE);		\
			writel_relaxed(_v, _ha);			\
		} else if (_a == CLINT_MTIMECMP_LO) {			\
			SETCSR(timermatchl, _v);			\
		} else if (_a == CLINT_MTIMECMP_HI) {			\
			SETCSR(timermatchh, _v);			\
		} else if (_a == CLINT_MSIP_ADDR) {			\
			if (_v & 1U)					\
				CSR(mip) |= BIT(3);			\
			else						\
				CSR(mip) &= ~BIT(3);			\
		}							\
	} while (0)

#define MINIRV32_OTHERCSR_READ(csrno, value)				\
	do {								\
		switch (csrno) {					\
		case 0xC01: (value) = CSR(timerl); break;		\
		case 0xC81: (value) = CSR(timerh); break;		\
		case 0xC80: (value) = CSR(cycleh); break;		\
		case 0xC02: (value) = cycle; break;			\
		case 0xC82: (value) = CSR(cycleh); break;		\
		default:    (value) = 0; break;				\
		}							\
	} while (0)

#define MINIRV32_IMPLEMENTATION
#include "mini-rv32ima.h"

static struct MiniRV32IMAState rv_core;

int main(void)
{
	uint8_t *ram = (uint8_t *)GUEST_RAM_HOST_BASE;
	uint32_t last_us;

	memset(&rv_core, 0, sizeof(rv_core));
	rv_core.pc = GUEST_RAM_BASE;
	rv_core.regs[10] = 0;
	rv_core.regs[11] = 0; // dtb
	rv_core.extraflags = 3;

	last_us = ticks_us();

	for (;;) {
		uint32_t now_us = ticks_us();
		uint32_t elapsed = now_us - last_us;

		last_us = now_us;
		MiniRV32IMAStep(&rv_core, ram, 0, elapsed, STEP_INSTR_COUNT);
	}

	return 0;
}
