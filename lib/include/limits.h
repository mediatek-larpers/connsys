/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CONNSYS_LIMITS_H_
#define _CONNSYS_LIMITS_H_

#define CHAR_BIT	__CHAR_BIT__
#define SCHAR_MAX	__SCHAR_MAX__
#define SCHAR_MIN	(-SCHAR_MAX - 1)
#define UCHAR_MAX	((SCHAR_MAX * 2U) + 1U)
#define SHRT_MAX	__SHRT_MAX__
#define SHRT_MIN	(-SHRT_MAX - 1)
#define USHRT_MAX	((SHRT_MAX * 2U) + 1U)
#define INT_MAX		__INT_MAX__
#define INT_MIN		(-INT_MAX - 1)
#define UINT_MAX	((INT_MAX * 2U) + 1U)
#define LONG_MAX	__LONG_MAX__
#define LONG_MIN	(-LONG_MAX - 1L)
#define ULONG_MAX	((LONG_MAX * 2UL) + 1UL)

#endif /* _CONNSYS_LIMITS_H_ */
