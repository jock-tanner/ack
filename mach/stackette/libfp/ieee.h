/*
 * IEEE 754 binary32 and binary64 arithmetic in software, for the Stackette.
 *
 * Only 16 bit int and 32 bit long are assumed (no 64 bit integers). Values
 * are passed as the bit patterns: a single is one u32, a double is an array
 * of two u32, the low half first. Everything is in the data space.
 *
 * Complete: infinities, NaNs (quiet results are always the canonical NaN,
 * the sign and payload of an input NaN are not propagated), denormals, the
 * four rounding modes (fp_round) and the five exception flags (fp_flags,
 * sticky until the program clears them; nothing traps). Tininess is
 * detected after rounding.
 *
 * The same file is compiled by gcc for the tests in test/ (with -DHOST).
 */

#ifdef HOST
#include <stdint.h>
typedef uint32_t u32;
typedef int32_t i32;
#else
typedef unsigned long u32;
typedef long i32;
#endif

#define FP_NEAREST	0
#define FP_TOZERO	1
#define FP_DOWN		2
#define FP_UP		3

#define FP_INVALID	1
#define FP_DIVZERO	2
#define FP_OVERFLOW	4
#define FP_UNDERFLOW	8
#define FP_INEXACT	16

int fp_round;		/* rounding mode */
int fp_flags;		/* exception flags */

/* the operands and results of the wrappers of fpwrap */
#ifdef FP_CORE
u32 fpi_a[2], fpi_b[2], fpi_r[2], fpi_s[2];
int fpi_e;
#endif

/* a 64 bit integer, as a pair of u32 */
typedef struct { u32 hi, lo; } u64;

/* the kinds of number */
#define K_ZERO	0
#define K_NORM	1
#define K_INF	2
#define K_NAN	3

/*
 * An unpacked number: (-1)^sign * (m / 2^63) * 2^e, with m normalized (bit 63
 * set), when kind is K_NORM.
 */
typedef struct {
	int kind;
	int sign;
	int e;
	u64 m;
} num;

/* the format */
typedef struct {
	int p;		/* bits of the significand, with the hidden one */
	int emax;	/* maximum exponent, also the bias */
	int ebits;	/* bits of the exponent field */
} fmt;

static const fmt F32 = {24, 127, 8};
static const fmt F64 = {53, 1023, 11};


/*
 * The file is built in parts, one object each (fpi_<part>.c defines FP_<PART>
 * and includes it), so that a program links only what it uses: the helpers
 * (CORE), the shared bodies of the operations (ADDC, MULC, DIVC, CVTC, CMP,
 * FIFC), and the entry points on 8 bytes (ADD, MUL, DIV, CVT, REL, FIF) and
 * on 4 bytes (ADD32, ...). The tests compile it whole, with -DHOST.
 */
#ifdef HOST
#define LOCAL static
#define FP_CORE
#define FP_ADDC
#define FP_ADD
#define FP_ADD32
#define FP_MULC
#define FP_MUL
#define FP_MUL32
#define FP_DIVC
#define FP_DIV
#define FP_DIV32
#define FP_CVTC
#define FP_CVT
#define FP_CVT32
#define FP_CMP
#define FP_REL
#define FP_REL32
#define FP_FIFC
#define FP_FIF
#define FP_FIF32
#else
#define LOCAL
#define shl64 fpi_shl64
#define shr64j fpi_shr64j
#define add64 fpi_add64
#define sub64 fpi_sub64
#define cmp64 fpi_cmp64
#define clz64 fpi_clz64
#define mul32 fpi_mul32
#define mul64 fpi_mul64
#define bit64 fpi_bit64
#define split64 fpi_split64
#define roundup fpi_roundup
#define pack fpi_pack
#define unpack fpi_unpack
#define put_nan fpi_put_nan
#define put_inf fpi_put_inf
#define put_zero fpi_put_zero
#define nan_result fpi_nan_result
#define addsub fpi_addsub
#define mul fpi_mul
#define divide fpi_divide
#define from_int fpi_from_int
#define to_int fpi_to_int
#define compare fpi_compare
#define frexp_ fpi_frexp_
#define fif_ fpi_fif_
#endif

#define ZERO64(x)	((x).hi == 0 && (x).lo == 0)
#define SNAN(n)	((n).kind == K_NAN && !(n).e)

LOCAL void shl64(u64 *x, int n);
LOCAL void shr64j(u64 *x, int n);
LOCAL int add64(u64 *a, u64 *b, u64 *r);
LOCAL void sub64(u64 *a, u64 *b, u64 *r);
LOCAL int cmp64(u64 *a, u64 *b);
LOCAL int clz64(u64 *x);
LOCAL void mul32(u32 a, u32 b, u64 *r);
LOCAL void mul64(u64 *a, u64 *b, u64 *hi, u64 *lo);
LOCAL void bit64(u64 *x, int n);
LOCAL void split64(u64 *m, int n, u64 *low);
LOCAL int roundup(int sign, u64 *low, int sh, int lsb);
LOCAL void pack(const fmt *f, int sign, int e, u64 m0, u32 *w);
LOCAL void unpack(const fmt *f, u32 *w, num *n);
LOCAL void put_nan(const fmt *f, u32 *w);
LOCAL void put_inf(const fmt *f, int sign, u32 *w);
LOCAL void put_zero(const fmt *f, int sign, u32 *w);
LOCAL int nan_result(const fmt *f, num *a, num *b, u32 *w);
LOCAL void addsub(const fmt *f, u32 *wa, u32 *wb, int sub, u32 *w);
LOCAL void mul(const fmt *f, u32 *wa, u32 *wb, u32 *w);
LOCAL void divide(const fmt *f, u32 *wa, u32 *wb, u32 *w);
LOCAL void from_int(const fmt *f, int sign, u32 v, u32 *w);
LOCAL u32 to_int(const fmt *f, u32 *w, int is_signed);
LOCAL int compare(const fmt *f, u32 *wa, u32 *wb, int sig);
LOCAL void frexp_(const fmt *f, u32 *w, u32 *r, int *e);
LOCAL void fif_(const fmt *f, u32 *x, u32 *y, u32 *ip, u32 *fp);

static u32 ta, tb, tr;

#ifdef FP_CORE
/* ---- 64 bit helpers ---- */


LOCAL void
shl64(u64 *x, int n)
{
	if (n == 0) return;
	if (n >= 64) { x->hi = x->lo = 0; return; }
	if (n >= 32) {
		x->hi = x->lo << (n - 32);
		x->lo = 0;
	} else {
		x->hi = (x->hi << n) | (x->lo >> (32 - n));
		x->lo <<= n;
	}
}

/* shift right, the bits shifted out are or'ed into the lowest bit */
LOCAL void
shr64j(u64 *x, int n)
{
	int lost;

	if (n == 0) return;
	if (n >= 64) {
		lost = !ZERO64(*x);
		x->hi = 0;
		x->lo = lost;
		return;
	}
	if (n >= 32) {
		lost = (x->lo != 0) || (n > 32 && (x->hi << (64 - n)) != 0);
		x->lo = x->hi >> (n - 32);
		x->hi = 0;
		if (n == 32) x->lo = x->lo;
	} else {
		lost = (x->lo << (32 - n)) != 0;
		x->lo = (x->lo >> n) | (x->hi << (32 - n));
		x->hi >>= n;
	}
	if (lost) x->lo |= 1;
}

/* a + b, returns the carry */
LOCAL int
add64(u64 *a, u64 *b, u64 *r)
{
	u32 lo = a->lo + b->lo;
	u32 c = lo < a->lo;
	u32 hi = a->hi + b->hi;
	int carry = hi < a->hi;

	hi += c;
	if (hi < c) carry = 1;
	r->lo = lo;
	r->hi = hi;
	return carry;
}

/* a - b, a >= b */
LOCAL void
sub64(u64 *a, u64 *b, u64 *r)
{
	u32 lo = a->lo - b->lo;
	u32 borrow = a->lo < b->lo;

	r->hi = a->hi - b->hi - borrow;
	r->lo = lo;
}

LOCAL int
cmp64(u64 *a, u64 *b)
{
	if (a->hi != b->hi) return a->hi < b->hi ? -1 : 1;
	if (a->lo != b->lo) return a->lo < b->lo ? -1 : 1;
	return 0;
}

/* count the leading zeroes, x != 0 */
LOCAL int
clz64(u64 *x)
{
	int n = 0;
	u32 w = x->hi;

	if (w == 0) { n = 32; w = x->lo; }
	if ((w & 0xFFFF0000UL) == 0) { n += 16; w <<= 16; }
	if ((w & 0xFF000000UL) == 0) { n += 8; w <<= 8; }
	if ((w & 0xF0000000UL) == 0) { n += 4; w <<= 4; }
	if ((w & 0xC0000000UL) == 0) { n += 2; w <<= 2; }
	if ((w & 0x80000000UL) == 0) n += 1;
	return n;
}

/* 32 x 32 -> 64 */
LOCAL void
mul32(u32 a, u32 b, u64 *r)
{
	u32 a0 = a & 0xFFFF, a1 = a >> 16;
	u32 b0 = b & 0xFFFF, b1 = b >> 16;
	u32 p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
	u32 mid = (p00 >> 16) + (p01 & 0xFFFF) + (p10 & 0xFFFF);

	r->lo = (p00 & 0xFFFF) | (mid << 16);
	r->hi = p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16);
}

/* 64 x 64 -> 128, hi and lo halves */
LOCAL void
mul64(u64 *a, u64 *b, u64 *hi, u64 *lo)
{
	u64 t;
	static u64 ll, lh, hl, hh;
	u32 c;

	mul32(a->lo, b->lo, &ll);
	mul32(a->lo, b->hi, &lh);
	mul32(a->hi, b->lo, &hl);
	mul32(a->hi, b->hi, &hh);
	/* middle: ll.hi + lh.lo + hl.lo, with carries into the high words */
	t.lo = ll.hi;
	t.hi = 0;
	c = 0;
	t.lo += lh.lo;
	if (t.lo < lh.lo) t.hi++;
	t.lo += hl.lo;
	if (t.lo < hl.lo) t.hi++;
	lo->lo = ll.lo;
	lo->hi = t.lo;
	/* hi = hh + lh.hi + hl.hi + t.hi */
	hi->lo = hh.lo;
	hi->hi = hh.hi;
	{
		static u64 add;

		add.hi = 0;
		add.lo = lh.hi;
		add64(hi, &add, hi);
		add.lo = hl.hi;
		add64(hi, &add, hi);
		add.lo = t.hi;
		add64(hi, &add, hi);
	}
	(void) c;
}

/* ---- rounding and packing ---- */

/* x = the bit n */
LOCAL void
bit64(u64 *x, int n)
{
	x->hi = x->lo = 0;
	if (n >= 32) x->hi = 1UL << (n - 32);
	else x->lo = 1UL << n;
}

/* clear the n lowest bits of m and return them in low */
LOCAL void
split64(u64 *m, int n, u64 *low)
{
	if (n >= 32) {
		u32 mask = (n == 32) ? 0 : (1UL << (n - 32)) - 1;

		low->hi = m->hi & mask;
		low->lo = m->lo;
		m->hi &= ~mask;
		m->lo = 0;
	} else {
		u32 mask = (1UL << n) - 1;

		low->hi = 0;
		low->lo = m->lo & mask;
		m->lo &= ~mask;
	}
}

/* is the value rounded up? low: the bits below the rounding position, sh the
 * position, lsb the lowest bit of the part that is kept */
LOCAL int
roundup(int sign, u64 *low, int sh, int lsb)
{
	static u64 half;
	int c;

	if (ZERO64(*low)) return 0;
	switch (fp_round) {
	case FP_NEAREST:
		bit64(&half, sh - 1);
		c = cmp64(low, &half);
		return c > 0 || (c == 0 && lsb);
	case FP_TOZERO:
		return 0;
	case FP_DOWN:
		return sign;
	}
	return !sign;
}

/*
 * Round (sign, e, m) to the format and pack it in w[0..1]. m is normalized
 * (bit 63 set) and has the sticky bit in bit 0 (below the precision, so it
 * can't be mistaken for a significant bit).
 */
LOCAL void
pack(const fmt *f, int sign, int e, u64 m0, u32 *w)
{
	int p = f->p;
	int emin = 1 - f->emax;	/* the exponent of the smallest normal */
	int sh = 64 - p;	/* the bits below the significand */
	static u64 m, low, one, t;
	int tiny = 0;
	u32 ef, frac_hi, frac_lo;

	m = m0;

	if (e < emin) {
		/* a denormal: fewer bits of significand. Tininess is detected
		 * after rounding: with an unbounded exponent range the result
		 * could still round up to the smallest normal. */
		tiny = 1;
		if (e == emin - 1) {
			t = m;
			split64(&t, sh, &low);
			if (roundup(sign, &low, sh, 1 /* all ones: lsb odd */)) {
				bit64(&one, sh);
				/* t + one carries out iff t is all ones */
				if (add64(&t, &one, &t)) tiny = 0;
			}
		}
		shr64j(&m, emin - e);
		e = emin;
	}

	split64(&m, sh, &low);
	if (roundup(sign, &low, sh, sh >= 32 ? (int) ((m.hi >> (sh - 32)) & 1)
					     : (int) ((m.lo >> sh) & 1))) {
		bit64(&one, sh);
		if (add64(&m, &one, &m)) {
			/* carried out: 1.11..1 -> 10.00..0 */
			m.hi = 0x80000000UL;
			m.lo = 0;
			e++;
		}
	}
	if (!ZERO64(low)) {
		fp_flags |= FP_INEXACT;
		if (tiny) fp_flags |= FP_UNDERFLOW;
	}

	if (e > f->emax) {
		int to_inf;

		fp_flags |= FP_OVERFLOW | FP_INEXACT;
		switch (fp_round) {
		case FP_NEAREST: to_inf = 1; break;
		case FP_TOZERO: to_inf = 0; break;
		case FP_DOWN: to_inf = sign; break;
		default: to_inf = !sign; break;
		}
		ef = (1UL << f->ebits) - 1;
		if (to_inf) {
			frac_hi = frac_lo = 0;
		} else {
			ef--;
			frac_hi = p > 32 ? (1UL << (p - 32 - 1)) - 1 : 0;
			frac_lo = p > 32 ? 0xFFFFFFFFUL : (1UL << (p - 1)) - 1;
		}
	} else {
		/* the hidden bit is clear in a denormal that did not round up
		 * to the smallest normal */
		ef = (m.hi & 0x80000000UL) ? (u32) (e + f->emax) : 0;
		m.hi &= 0x7FFFFFFFUL;
		if (sh >= 32) {
			frac_lo = m.hi >> (sh - 32);
			frac_hi = 0;
		} else {
			frac_lo = (m.lo >> sh) | (m.hi << (32 - sh));
			frac_hi = m.hi >> sh;
		}
	}
	if (p == 24) {
		w[0] = ((u32) sign << 31) | (ef << 23) | frac_lo;
	} else {
		w[0] = frac_lo;
		w[1] = ((u32) sign << 31) | (ef << 20) | frac_hi;
	}
}

/* ---- unpacking ---- */

LOCAL void
unpack(const fmt *f, u32 *w, num *n)
{
	u32 ef, fh, fl;

	if (f->p == 24) {
		n->sign = (int) (w[0] >> 31);
		ef = (w[0] >> 23) & 0xFF;
		fh = 0;
		fl = w[0] & 0x7FFFFFUL;
	} else {
		n->sign = (int) (w[1] >> 31);
		ef = (w[1] >> 20) & 0x7FF;
		fh = w[1] & 0xFFFFFUL;
		fl = w[0];
	}
	if (ef == (1UL << f->ebits) - 1) {
		n->kind = (fh == 0 && fl == 0) ? K_INF : K_NAN;
		/* a signaling NaN has the top fraction bit clear */
		n->e = 0;
		if (n->kind == K_NAN) {
			int quiet = f->p == 24 ? (int) ((fl >> 22) & 1)
					       : (int) ((fh >> 19) & 1);

			n->e = quiet;	/* e: 1 quiet, 0 signaling */
		}
		n->m.hi = n->m.lo = 0;
		return;
	}
	if (ef == 0) {
		if (fh == 0 && fl == 0) {
			n->kind = K_ZERO;
			n->m.hi = n->m.lo = 0;
			n->e = 0;
			return;
		}
		n->kind = K_NORM;
		n->e = 1 - f->emax;	/* denormal: no hidden bit */
	} else {
		n->kind = K_NORM;
		n->e = (int) ef - f->emax;
		if (f->p == 24) fl |= 0x800000UL; else fh |= 0x100000UL;
	}
	/* the significand has p bits at the bottom: put its top at bit 63 */
	if (f->p == 24) {
		n->m.hi = fl;
		n->m.lo = 0;
		shl64(&n->m, 64 - 24 - 32);	/* fl is a 24 bit value in the
						 * high word: shift to bit 63 */
	} else {
		n->m.hi = fh;
		n->m.lo = fl;
		shl64(&n->m, 64 - 53);
	}
	{
		int z = clz64(&n->m);

		shl64(&n->m, z);
		n->e -= z;
	}
}

/* the canonical quiet NaN */
LOCAL void
put_nan(const fmt *f, u32 *w)
{
	if (f->p == 24) {
		w[0] = 0x7FC00000UL;
	} else {
		w[0] = 0;
		w[1] = 0x7FF80000UL;
	}
}

LOCAL void
put_inf(const fmt *f, int sign, u32 *w)
{
	if (f->p == 24) {
		w[0] = ((u32) sign << 31) | 0x7F800000UL;
	} else {
		w[0] = 0;
		w[1] = ((u32) sign << 31) | 0x7FF00000UL;
	}
}

LOCAL void
put_zero(const fmt *f, int sign, u32 *w)
{
	if (f->p == 24) {
		w[0] = (u32) sign << 31;
	} else {
		w[0] = 0;
		w[1] = (u32) sign << 31;
	}
}

/* the result of an operation with a NaN operand */
LOCAL int
nan_result(const fmt *f, num *a, num *b, u32 *w)
{
	if (a->kind != K_NAN && b->kind != K_NAN) return 0;
	if (SNAN(*a) || SNAN(*b)) fp_flags |= FP_INVALID;
	put_nan(f, w);
	return 1;
}
#endif

#ifdef FP_ADDC
LOCAL void
addsub(const fmt *f, u32 *wa, u32 *wb, int sub, u32 *w)
{
	num t;
	static num a, b;
	static u64 ma, mb, r;
	int d, e, sign, carry;

	unpack(f, wa, &a);
	unpack(f, wb, &b);
	if (sub) b.sign = !b.sign;
	if (nan_result(f, &a, &b, w)) return;
	if (a.kind == K_INF || b.kind == K_INF) {
		if (a.kind == K_INF && b.kind == K_INF && a.sign != b.sign) {
			fp_flags |= FP_INVALID;
			put_nan(f, w);
			return;
		}
		if (a.kind == K_INF) put_inf(f, a.sign, w);
		else put_inf(f, b.sign, w);
		return;
	}
	if (a.kind == K_ZERO && b.kind == K_ZERO) {
		/* x + x keeps the sign, otherwise the sign of a zero sum is
		 * + except when rounding down */
		put_zero(f, a.sign == b.sign ? a.sign : fp_round == FP_DOWN, w);
		return;
	}
	if (a.kind == K_ZERO) { a = b; b.kind = K_ZERO; }
	else if (b.kind == K_ZERO) { b.kind = K_ZERO; }
	if (b.kind == K_ZERO) {
		pack(f, a.sign, a.e, a.m, w);
		return;
	}
	/* a is the one with the larger magnitude */
	if (a.e < b.e || (a.e == b.e && cmp64(&a.m, &b.m) < 0)) {
		t = a; a = b; b = t;
	}
	d = a.e - b.e;
	ma = a.m;
	mb = b.m;
	shr64j(&mb, d);
	e = a.e;
	sign = a.sign;
	if (a.sign == b.sign) {
		carry = add64(&ma, &mb, &r);
		if (carry) {
			shr64j(&r, 1);
			r.hi |= 0x80000000UL;
			e++;
		}
	} else {
		sub64(&ma, &mb, &r);
		if (ZERO64(r)) {
			put_zero(f, fp_round == FP_DOWN, w);
			return;
		}
		{
			int z = clz64(&r);

			shl64(&r, z);
			e -= z;
		}
	}
	pack(f, sign, e, r, w);
}
#endif

#ifdef FP_ADD
void
fp_add64(u32 *r, u32 *a, u32 *b)
{
	static u32 t[2];

	addsub(&F64, a, b, 0, t);
	r[0] = t[0]; r[1] = t[1];
}

void
fp_sub64(u32 *r, u32 *a, u32 *b)
{
	static u32 t[2];

	addsub(&F64, a, b, 1, t);
	r[0] = t[0]; r[1] = t[1];
}
#endif

#ifdef FP_ADD32
u32
fp_add32(u32 a, u32 b)
{
	ta = a;
	tb = b;
	addsub(&F32, &ta, &tb, 0, &tr);
	return tr;
}

u32
fp_sub32(u32 a, u32 b)
{
	ta = a;
	tb = b;
	addsub(&F32, &ta, &tb, 1, &tr);
	return tr;
}

u32 sf_adf4(u32 b, u32 a) { return fp_add32(a, b); }
u32 sf_sbf4(u32 b, u32 a) { return fp_sub32(a, b); }
#endif

#ifdef FP_MULC
LOCAL void
mul(const fmt *f, u32 *wa, u32 *wb, u32 *w)
{
	static num a, b;
	static u64 hi, lo;
	int e, sign;

	unpack(f, wa, &a);
	unpack(f, wb, &b);
	if (nan_result(f, &a, &b, w)) return;
	sign = a.sign ^ b.sign;
	if (a.kind == K_INF || b.kind == K_INF) {
		if (a.kind == K_ZERO || b.kind == K_ZERO) {
			fp_flags |= FP_INVALID;
			put_nan(f, w);
			return;
		}
		put_inf(f, sign, w);
		return;
	}
	if (a.kind == K_ZERO || b.kind == K_ZERO) {
		put_zero(f, sign, w);
		return;
	}
	mul64(&a.m, &b.m, &hi, &lo);
	/* the product is in [2^126, 2^128): hi has bit 63 or 62 set */
	e = a.e + b.e;
	if (hi.hi & 0x80000000UL) {
		e++;
	} else {
		shl64(&hi, 1);
		if (lo.hi & 0x80000000UL) hi.lo |= 1;
		shl64(&lo, 1);
	}
	if (!ZERO64(lo)) hi.lo |= 1;
	pack(f, sign, e, hi, w);
}
#endif

#ifdef FP_MUL
void
fp_mul64(u32 *r, u32 *a, u32 *b)
{
	static u32 t[2];

	mul(&F64, a, b, t);
	r[0] = t[0]; r[1] = t[1];
}
#endif

#ifdef FP_MUL32
u32
fp_mul32(u32 a, u32 b)
{
	ta = a;
	tb = b;
	mul(&F32, &ta, &tb, &tr);
	return tr;
}

u32 sf_mlf4(u32 b, u32 a) { return fp_mul32(a, b); }
#endif

#ifdef FP_DIVC
LOCAL void
divide(const fmt *f, u32 *wa, u32 *wb, u32 *w)
{
	static num a, b;
	u64 q;
	static u64 rem, d;
	int e, sign, i;

	unpack(f, wa, &a);
	unpack(f, wb, &b);
	if (nan_result(f, &a, &b, w)) return;
	sign = a.sign ^ b.sign;
	if (a.kind == K_INF) {
		if (b.kind == K_INF) {
			fp_flags |= FP_INVALID;
			put_nan(f, w);
			return;
		}
		put_inf(f, sign, w);
		return;
	}
	if (b.kind == K_INF) {
		put_zero(f, sign, w);
		return;
	}
	if (b.kind == K_ZERO) {
		if (a.kind == K_ZERO) {
			fp_flags |= FP_INVALID;
			put_nan(f, w);
		} else {
			fp_flags |= FP_DIVZERO;
			put_inf(f, sign, w);
		}
		return;
	}
	if (a.kind == K_ZERO) {
		put_zero(f, sign, w);
		return;
	}
	/* quotient of the significands, both in [1, 2) as 1.63 fixed point:
	 * q = a / b in (0.5, 2); compute 64 bits of quotient with the
	 * remainder as the sticky */
	rem = a.m;
	d = b.m;
	e = a.e - b.e;
	q.hi = q.lo = 0;
	if (cmp64(&rem, &d) < 0) {
		/* the quotient is below 1: the first bit is the 1/2 */
		e--;
		/* rem = 2 * rem, may carry out */
		{
			int c = (rem.hi >> 31) & 1;

			shl64(&rem, 1);
			if (c) {
				/* rem >= 2^64 > d */
				sub64(&rem, &d, &rem);
				q.hi = 0x80000000UL;
				goto go;
			}
		}
	}
	sub64(&rem, &d, &rem);
	q.hi = 0x80000000UL;
go:
	/* q has its leading one; produce the other 63 bits */
	for (i = 62; i >= 0; i--) {
		int c = (rem.hi >> 31) & 1;

		shl64(&rem, 1);
		if (c || cmp64(&rem, &d) >= 0) {
			sub64(&rem, &d, &rem);
			if (i >= 32) q.hi |= 1UL << (i - 32);
			else q.lo |= 1UL << i;
		}
	}
	if (!ZERO64(rem)) q.lo |= 1;
	pack(f, sign, e, q, w);
}
#endif

#ifdef FP_DIV
void
fp_div64(u32 *r, u32 *a, u32 *b)
{
	static u32 t[2];

	divide(&F64, a, b, t);
	r[0] = t[0]; r[1] = t[1];
}
#endif

#ifdef FP_DIV32
u32
fp_div32(u32 a, u32 b)
{
	ta = a;
	tb = b;
	divide(&F32, &ta, &tb, &tr);
	return tr;
}

u32 sf_dvf4(u32 b, u32 a) { return fp_div32(a, b); }
#endif

#ifdef FP_CVTC
LOCAL void
from_int(const fmt *f, int sign, u32 v, u32 *w)
{
	static u64 m;
	int z;

	if (v == 0) {
		put_zero(f, 0, w);
		return;
	}
	m.hi = v;
	m.lo = 0;
	z = clz64(&m);
	shl64(&m, z);
	pack(f, sign, 63 - z - 32, m, w);
}

LOCAL u32
to_int(const fmt *f, u32 *w, int is_signed)
{
	static num n;
	u64 m;
	u32 v;
	int sh;

	unpack(f, w, &n);
	if (n.kind == K_ZERO) return 0;
	if (n.kind == K_NAN || n.kind == K_INF) {
		fp_flags |= FP_INVALID;
		if (n.kind == K_NAN || !n.sign)
			return is_signed ? 0x7FFFFFFFUL : 0xFFFFFFFFUL;
		return is_signed ? 0x80000000UL : 0;
	}
	if (n.e < 0) {
		/* |x| < 1 */
		fp_flags |= FP_INEXACT;
		if (!is_signed && n.sign) {
			/* -0.x truncates to 0, which is representable */
		}
		return 0;
	}
	if (n.e > (is_signed ? 30 : 31)) {
		if (is_signed && n.sign && n.e == 31 && n.m.hi == 0x80000000UL &&
		    n.m.lo == 0)
			return 0x80000000UL;
		fp_flags |= FP_INVALID;
		if (n.sign) return is_signed ? 0x80000000UL : 0;
		return is_signed ? 0x7FFFFFFFUL : 0xFFFFFFFFUL;
	}
	if (!is_signed && n.sign) {
		fp_flags |= FP_INVALID;
		return 0;
	}
	m = n.m;
	sh = 63 - n.e;		/* m >> sh is the integer part, from bit 63 */
	{
		u64 t = m;

		/* the integer: the top n.e + 1 bits of m */
		v = t.hi >> (31 - n.e);
		/* the fraction: the rest */
		if (n.e < 31) {
			if ((t.hi << (n.e + 1)) != 0 || t.lo != 0)
				fp_flags |= FP_INEXACT;
		} else if (t.lo != 0) {
			fp_flags |= FP_INEXACT;
		}
	}
	(void) sh;
	return n.sign ? -v : v;
}
#endif

#ifdef FP_CVT
void
fp_i2f64(u32 *r, i32 v)
{
	from_int(&F64, v < 0, v < 0 ? -(u32) v : (u32) v, r);
}

void
fp_u2f64(u32 *r, u32 v)
{
	from_int(&F64, 0, v, r);
}

i32
fp_d2i32(u32 *a)
{
	return (i32) to_int(&F64, a, 1);
}

u32
fp_d2u32(u32 *a)
{
	return to_int(&F64, a, 0);
}

void
fp_f2d(u32 *r, u32 a)
{
	static num n;

	ta = a;
	unpack(&F32, &ta, &n);
	switch (n.kind) {
	case K_NAN:
		if (!n.e) fp_flags |= FP_INVALID;
		put_nan(&F64, r);
		break;
	case K_INF: put_inf(&F64, n.sign, r); break;
	case K_ZERO: put_zero(&F64, n.sign, r); break;
	default: pack(&F64, n.sign, n.e, n.m, r);
	}
}

u32
fp_d2f(u32 *a)
{
	static num n;
	static u32 r;

	unpack(&F64, a, &n);
	switch (n.kind) {
	case K_NAN:
		if (!n.e) fp_flags |= FP_INVALID;
		put_nan(&F32, &r);
		break;
	case K_INF: put_inf(&F32, n.sign, &r); break;
	case K_ZERO: put_zero(&F32, n.sign, &r); break;
	default: pack(&F32, n.sign, n.e, n.m, &r);
	}
	return r;
}
#endif

#ifdef FP_CVT32
u32
fp_i2f32(i32 v)
{
	static u32 r;

	from_int(&F32, v < 0, v < 0 ? -(u32) v : (u32) v, &r);
	return r;
}

u32
fp_u2f32(u32 v)
{
	static u32 r;

	from_int(&F32, 0, v, &r);
	return r;
}

i32
fp_f2i32(u32 a)
{
	ta = a;
	return (i32) to_int(&F32, &ta, 1);
}

u32
fp_f2u32(u32 a)
{
	ta = a;
	return to_int(&F32, &ta, 0);
}

u32 sf_cif4(i32 v) { return fp_i2f32(v); }
u32 sf_cuf4(u32 v) { return fp_u2f32(v); }
i32 sf_cfi4(u32 f) { return fp_f2i32(f); }
u32 sf_cfu4(u32 f) { return fp_f2u32(f); }
#endif

#ifdef FP_CMP
LOCAL int
compare(const fmt *f, u32 *wa, u32 *wb, int sig)
{
	static num a, b;
	int c;

	unpack(f, wa, &a);
	unpack(f, wb, &b);
	if (a.kind == K_NAN || b.kind == K_NAN) {
		if (sig || SNAN(a) || SNAN(b)) fp_flags |= FP_INVALID;
		return 2;
	}
	if (a.kind == K_ZERO && b.kind == K_ZERO) return 0;
	if (a.sign != b.sign) {
		if (a.kind == K_ZERO) return b.sign ? 1 : -1;
		if (b.kind == K_ZERO) return a.sign ? -1 : 1;
		return a.sign ? -1 : 1;
	}
	/* the same sign: compare the magnitudes */
	if (a.kind == K_ZERO) c = -1;
	else if (b.kind == K_ZERO) c = 1;
	else if (a.kind == K_INF) c = b.kind == K_INF ? 0 : 1;
	else if (b.kind == K_INF) c = -1;
	else if (a.e != b.e) c = a.e < b.e ? -1 : 1;
	else c = cmp64(&a.m, &b.m);
	return a.sign ? -c : c;
}
#endif

#ifdef FP_REL
int fp_eq64(u32 *a, u32 *b) { return compare(&F64, a, b, 0) == 0; }

int fp_lt64(u32 *a, u32 *b) { return compare(&F64, a, b, 1) == -1; }

int fp_le64(u32 *a, u32 *b) { int c = compare(&F64, a, b, 1); return c == -1 || c == 0; }

int sf_ne8(u32 *a, u32 *b) { return !fp_eq64(a, b); }

int
sf_cmf8(u32 *a, u32 *b)
{
	if (fp_lt64(a, b))
		return -1;
	return fp_eq64(a, b) ? 0 : 1;
}
#endif

#ifdef FP_REL32
int fp_eq32(u32 a, u32 b) { ta = a; tb = b; return compare(&F32, &ta, &tb, 0) == 0; }

int fp_lt32(u32 a, u32 b) { ta = a; tb = b; return compare(&F32, &ta, &tb, 1) == -1; }

int fp_le32(u32 a, u32 b) { int c; ta = a; tb = b; c = compare(&F32, &ta, &tb, 1); return c == -1 || c == 0; }

int sf_eq4(u32 b, u32 a) { return fp_eq32(a, b); }
int sf_ne4(u32 b, u32 a) { return !fp_eq32(a, b); }
int sf_lt4(u32 b, u32 a) { return fp_lt32(a, b); }
int sf_le4(u32 b, u32 a) { return fp_le32(a, b); }
int sf_gt4(u32 b, u32 a) { return fp_lt32(b, a); }
int sf_ge4(u32 b, u32 a) { return fp_le32(b, a); }

int
sf_cmf4(u32 b, u32 a)
{
	if (fp_lt32(a, b))
		return -1;
	return fp_eq32(a, b) ? 0 : 1;
}
#endif

#ifdef FP_FIFC
LOCAL void
frexp_(const fmt *f, u32 *w, u32 *r, int *e)
{
	static num n;

	unpack(f, w, &n);
	*e = 0;
	if (n.kind == K_NORM) {
		*e = n.e + 1;
		pack(f, n.sign, -1, n.m, r);
	} else {
		r[0] = w[0];
		if (f->p != 24) r[1] = w[1];
	}
}

LOCAL void
fif_(const fmt *f, u32 *x, u32 *y, u32 *ip, u32 *fp)
{
	static num n;
	static u64 m, low;
	static u32 z[2];
	int k = f->p == 24 ? 1 : 2;

	mul(f, x, y, z);
	unpack(f, z, &n);
	if (n.kind != K_NORM || n.e >= f->p - 1) {
		/* zero, infinity, NaN or an integer already */
		ip[0] = z[0];
		if (k == 2) ip[1] = z[1];
		put_zero(f, n.kind == K_NORM ? n.sign : z[k - 1] >> 31, fp);
		if (n.kind == K_NAN) {
			fp[0] = z[0];
			if (k == 2) fp[1] = z[1];
		}
		return;
	}
	if (n.e < 0) {
		put_zero(f, n.sign, ip);
		fp[0] = z[0];
		if (k == 2) fp[1] = z[1];
		return;
	}
	m = n.m;
	split64(&m, 63 - n.e, &low);
	pack(f, n.sign, n.e, m, ip);
	addsub(f, z, ip, 1, fp);
	if (!(fp[k - 1] << 1) && (k == 1 || !fp[0]))
		fp[k - 1] = n.sign ? 0x80000000 : 0;
}
#endif

#ifdef FP_FIF
void
fp_frexp64(u32 *a, u32 *r, int *e)
{
	frexp_(&F64, a, r, e);
}

void
fp_fif64(u32 *x, u32 *y, u32 *ip, u32 *fp)
{
	fif_(&F64, x, y, ip, fp);
}
#endif

#ifdef FP_FIF32
void
fp_frexp32(u32 a, u32 *r, int *e)
{
	ta = a;
	frexp_(&F32, &ta, r, e);
}

void
fp_fif32(u32 x, u32 y, u32 *ip, u32 *fp)
{
	ta = x;
	tb = y;
	fif_(&F32, &ta, &tb, ip, fp);
}
#endif
