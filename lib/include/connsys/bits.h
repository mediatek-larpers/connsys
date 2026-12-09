#ifndef _CONNSYS_BITS_H_
#define _CONNSYS_BITS_H_

#ifdef __ASSEMBLER__
#define _AC(X, Y)	X
#else
#define _AC(X, Y)	X##Y
#endif

#define _U(x)		_AC(x, U)
#define _UL(x)		_AC(x, UL)

#define BIT(nr)		(_UL(1) << (nr))

#ifndef __ASSEMBLER__
#define GENMASK(h, l) \
	(((~_UL(0)) - (_UL(1) << (l)) + 1UL) & \
	 (~_UL(0) >> (31U - (unsigned int)(h))))

#define __bf_shf(x)	((unsigned int)__builtin_ctzl(x))

#define FIELD_PREP(mask, val) \
	(((unsigned long)(val) << __bf_shf(mask)) & (mask))

#define FIELD_GET(mask, reg) \
	(((unsigned long)(reg) & (mask)) >> __bf_shf(mask))
#endif /* !__ASSEMBLER__ */

#endif /* _CONNSYS_BITS_H_ */
