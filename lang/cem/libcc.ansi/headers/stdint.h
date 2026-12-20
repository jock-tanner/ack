/*
 * stdint.h - integer types of specified width (C99 7.18)
 *
 * There is no 64-bit type unless long or long long has 8 bytes, so
 * int64_t and friends are only declared then; test INT64_MAX.
 * The "least" and "fast" types are the exact-width types.
 */
/* $Id$ */

#ifndef _STDINT_H
#define _STDINT_H

/* 7.18.1.1 exact-width */
typedef signed char     int8_t;
typedef unsigned char   uint8_t;
typedef signed short    int16_t;
typedef unsigned short  uint16_t;
#if _EM_WSIZE == 4
typedef signed int      int32_t;
typedef unsigned int    uint32_t;
#else
typedef signed long     int32_t;
typedef unsigned long   uint32_t;
#endif
#if _EM_LSIZE == 8
typedef signed long     int64_t;
typedef unsigned long   uint64_t;
#elif _EM_LLSIZE == 8
typedef signed long long    int64_t;
typedef unsigned long long  uint64_t;
#endif

/* 7.18.1.2 minimum-width, 7.18.1.3 fastest minimum-width */
typedef int8_t          int_least8_t;
typedef uint8_t         uint_least8_t;
typedef int16_t         int_least16_t;
typedef uint16_t        uint_least16_t;
typedef int32_t         int_least32_t;
typedef uint32_t        uint_least32_t;
typedef int8_t          int_fast8_t;
typedef uint8_t         uint_fast8_t;
typedef int16_t         int_fast16_t;
typedef uint16_t        uint_fast16_t;
typedef int32_t         int_fast32_t;
typedef uint32_t        uint_fast32_t;
#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
typedef int64_t         int_least64_t;
typedef uint64_t        uint_least64_t;
typedef int64_t         int_fast64_t;
typedef uint64_t        uint_fast64_t;
typedef int64_t         intmax_t;
typedef uint64_t        uintmax_t;
#else
typedef int32_t         intmax_t;
typedef uint32_t        uintmax_t;
#endif

/* 7.18.1.4 integer types capable of holding object pointers */
#if _EM_PSIZE == 2
typedef int16_t         intptr_t;
typedef uint16_t        uintptr_t;
#else
typedef int32_t         intptr_t;
typedef uint32_t        uintptr_t;
#endif

/* Not standard: the other headers take size_t and friends from here. */
#if _EM_PSIZE == 2
typedef int16_t         ptrdiff_t;
typedef uint16_t        size_t;
typedef int16_t         ssize_t;
#else
typedef int32_t         ptrdiff_t;
typedef uint32_t        size_t;
typedef int32_t         ssize_t;
#endif

/* 7.18.2.1 limits of exact-width types */
#define INT8_MIN        (-128)
#define INT8_MAX        127
#define UINT8_MAX       255
#define INT16_MIN       (-32767-1)
#define INT16_MAX       32767
#define UINT16_MAX      65535
#if _EM_WSIZE == 4
#define INT32_MIN       (-2147483647-1)
#define INT32_MAX       2147483647
#define UINT32_MAX      4294967295U
#else
#define INT32_MIN       (-2147483647L-1)
#define INT32_MAX       2147483647L
#define UINT32_MAX      4294967295UL
#endif
#if _EM_LSIZE == 8
#define INT64_MIN       (-9223372036854775807L-1)
#define INT64_MAX       9223372036854775807L
#define UINT64_MAX      18446744073709551615UL
#elif _EM_LLSIZE == 8
#define INT64_MIN       (-9223372036854775807LL-1)
#define INT64_MAX       9223372036854775807LL
#define UINT64_MAX      18446744073709551615ULL
#endif

/* 7.18.2.2 and 7.18.2.3 */
#define INT_LEAST8_MIN  INT8_MIN
#define INT_LEAST8_MAX  INT8_MAX
#define UINT_LEAST8_MAX UINT8_MAX
#define INT_LEAST16_MIN INT16_MIN
#define INT_LEAST16_MAX INT16_MAX
#define UINT_LEAST16_MAX UINT16_MAX
#define INT_LEAST32_MIN INT32_MIN
#define INT_LEAST32_MAX INT32_MAX
#define UINT_LEAST32_MAX UINT32_MAX
#define INT_FAST8_MIN   INT8_MIN
#define INT_FAST8_MAX   INT8_MAX
#define UINT_FAST8_MAX  UINT8_MAX
#define INT_FAST16_MIN  INT16_MIN
#define INT_FAST16_MAX  INT16_MAX
#define UINT_FAST16_MAX UINT16_MAX
#define INT_FAST32_MIN  INT32_MIN
#define INT_FAST32_MAX  INT32_MAX
#define UINT_FAST32_MAX UINT32_MAX
#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
#define INT_LEAST64_MIN INT64_MIN
#define INT_LEAST64_MAX INT64_MAX
#define UINT_LEAST64_MAX UINT64_MAX
#define INT_FAST64_MIN  INT64_MIN
#define INT_FAST64_MAX  INT64_MAX
#define UINT_FAST64_MAX UINT64_MAX
#define INTMAX_MIN      INT64_MIN
#define INTMAX_MAX      INT64_MAX
#define UINTMAX_MAX     UINT64_MAX
#else
#define INTMAX_MIN      INT32_MIN
#define INTMAX_MAX      INT32_MAX
#define UINTMAX_MAX     UINT32_MAX
#endif

/* 7.18.2.4 pointer-sized integers; 7.18.3 ptrdiff_t, size_t */
#if _EM_PSIZE == 2
#define INTPTR_MIN      (-32767-1)
#define INTPTR_MAX      32767
#define UINTPTR_MAX     65535U
#else
#define INTPTR_MIN      (-2147483647L-1)
#define INTPTR_MAX      2147483647L
#define UINTPTR_MAX     4294967295UL
#endif
#define PTRDIFF_MIN     INTPTR_MIN
#define PTRDIFF_MAX     INTPTR_MAX
#define SIZE_MAX        UINTPTR_MAX

/* 7.18.3 sig_atomic_t (int), wchar_t (char) */
#if _EM_WSIZE == 4
#define SIG_ATOMIC_MIN  (-2147483647-1)
#define SIG_ATOMIC_MAX  2147483647
#else
#define SIG_ATOMIC_MIN  (-32767-1)
#define SIG_ATOMIC_MAX  32767
#endif
#define WCHAR_MIN       (-128)
#define WCHAR_MAX       127

/* 7.18.4 constant macros */
#define INT8_C(c)       c
#define UINT8_C(c)      c
#define INT16_C(c)      c
#if _EM_WSIZE == 4
#define UINT16_C(c)     c
#define INT32_C(c)      c
#define UINT32_C(c)     c ## U
#else
#define UINT16_C(c)     c ## U
#define INT32_C(c)      c ## L
#define UINT32_C(c)     c ## UL
#endif
#if _EM_LSIZE == 8
#define INT64_C(c)      c ## L
#define UINT64_C(c)     c ## UL
#define INTMAX_C(c)     c ## L
#define UINTMAX_C(c)    c ## UL
#elif _EM_LLSIZE == 8
#define INT64_C(c)      c ## LL
#define UINT64_C(c)     c ## ULL
#define INTMAX_C(c)     c ## LL
#define UINTMAX_C(c)    c ## ULL
#else
#define INTMAX_C(c)     INT32_C(c)
#define UINTMAX_C(c)    UINT32_C(c)
#endif

#endif
