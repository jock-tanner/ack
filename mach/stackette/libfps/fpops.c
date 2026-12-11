/*
 * Floating point for the Stackette, in software, on top of the extend() and
 * compact() core of mach/proto/fp.
 *
 * The EM floating point instructions work on the stack, and the callee of the
 * Stackette removes its own parameters and leaves its result in their place.
 * So a 4-byte operation is a plain function that takes the operands by value
 * (the top operand first) and returns the 4-byte result. The operations on 8
 * bytes are reached through fpwrap.s, which calls the functions with the
 * addresses of the operands on the stack.
 *
 * The library is compiled with -Vk: the operands are in the stack space, and
 * the core (extend, compact, add_ext, ...) works on the data space, so every
 * operation works on static temporaries (the library is not reentrant).
 */

#include "FP_types.h"
#include "FP_shift.h"
#include "FP_trap.h"
#include "get_put.h"

static EXTEND e1, e2, buf;
static SINGLE ta, tb, tr;
static DOUBLE da, db;

/* the fp package calls this for the traps of EM; there is nowhere to go */
void _fptrp(int n)
{
	*(volatile char*)0xf000 = 'F';
	*(volatile char*)0xf000 = 'P';
	*(volatile char*)0xf000 = '0' + n;
	for (;;)
		;
}

SINGLE sf_adf4(SINGLE b, SINGLE a)
{
	if (a == 0)
		return b;
	if (b == 0)
		return a;
	ta = a;
	tb = b;
	extend(&ta, &e1, sizeof(SINGLE));
	extend(&tb, &e2, sizeof(SINGLE));
	add_ext(&e1, &e2);
	compact(&e1, &tr, sizeof(SINGLE));
	return tr;
}

SINGLE sf_sbf4(SINGLE b, SINGLE a)
{
	if (b == 0)
		return a;
	ta = a;
	tb = b;
	extend(&ta, &e1, sizeof(SINGLE));
	extend(&tb, &e2, sizeof(SINGLE));
	sub_ext(&e1, &e2);
	compact(&e1, &tr, sizeof(SINGLE));
	return tr;
}

SINGLE sf_mlf4(SINGLE b, SINGLE a)
{
	ta = a;
	tb = b;
	extend(&ta, &e1, sizeof(SINGLE));
	extend(&tb, &e2, sizeof(SINGLE));
	mul_ext(&e1, &e2);
	compact(&e1, &tr, sizeof(SINGLE));
	return tr;
}

SINGLE sf_dvf4(SINGLE b, SINGLE a)
{
	ta = a;
	tb = b;
	extend(&ta, &e1, sizeof(SINGLE));
	extend(&tb, &e2, sizeof(SINGLE));
	div_ext(&e1, &e2);
	compact(&e1, &tr, sizeof(SINGLE));
	return tr;
}

SINGLE sf_ngf4(SINGLE f)
{
	if (f != 0)
		f ^= 0x80000000UL;
	return f;
}

/* integer to float: the source is a long (the table widens a short) */
SINGLE sf_cif4(long src)
{
	if (src == 0)
		return 0;
	zrf_ext(&buf);
	buf.exp = 31;
	buf.sign = src < 0 ? 0x8000 : 0;
	buf.m1 = src < 0 ? -src : src;
	nrm_ext(&buf);
	compact(&buf, &tr, sizeof(SINGLE));
	return tr;
}

SINGLE sf_cuf4(unsigned long src)
{
	if (src == 0)
		return 0;
	zrf_ext(&buf);
	buf.exp = 31;
	buf.m1 = src;
	nrm_ext(&buf);
	compact(&buf, &tr, sizeof(SINGLE));
	return tr;
}

void sf_cif8x(long src, __stack DOUBLE* res)
{
	if (src == 0) {
		res->d[0] = res->d[1] = 0;
		return;
	}
	zrf_ext(&buf);
	buf.exp = 31;
	buf.sign = src < 0 ? 0x8000 : 0;
	buf.m1 = src < 0 ? -src : src;
	nrm_ext(&buf);
	compact(&buf, &da.d[0], sizeof(DOUBLE));
	*res = da;
}

void sf_cuf8x(unsigned long src, __stack DOUBLE* res)
{
	if (src == 0) {
		res->d[0] = res->d[1] = 0;
		return;
	}
	zrf_ext(&buf);
	buf.exp = 31;
	buf.m1 = src;
	nrm_ext(&buf);
	compact(&buf, &da.d[0], sizeof(DOUBLE));
	*res = da;
}

/* float to integer, truncating; the result is the same bits for both */
static long ftol(EXTEND* b, int size, int is_signed)
{
	long new;
	short max_exp;

	if (b->exp < 0)
		return 0;
	max_exp = is_signed ? 30 : 31;
	if (b->exp > max_exp) {
		if (is_signed && b->exp == max_exp + 1 && b->sign &&
		    b->m1 == NORMBIT && b->m2 == 0L)
			return 0x80000000L;
		trap(EIOVFL);
		b->exp %= max_exp;
	}
	new = b->m1 >> (31 - b->exp);
	if (is_signed && b->sign)
		new = -new;
	return new;
}

long sf_cfi4(SINGLE f)
{
	ta = f;
	extend(&ta, &buf, sizeof(SINGLE));
	return ftol(&buf, 4, 1);
}

unsigned long sf_cfu4(SINGLE f)
{
	ta = f;
	extend(&ta, &buf, sizeof(SINGLE));
	return ftol(&buf, 4, 0);
}

long sf_cfi8x(__stack DOUBLE* d)
{
	da = *d;
	extend(&da.d[0], &buf, sizeof(DOUBLE));
	return ftol(&buf, 8, 1);
}

unsigned long sf_cfu8x(__stack DOUBLE* d)
{
	da = *d;
	extend(&da.d[0], &buf, sizeof(DOUBLE));
	return ftol(&buf, 8, 0);
}

/* float to double and back */
void sf_cff48x(SINGLE src, __stack DOUBLE* res)
{
	ta = src;
	extend(&ta, &buf, sizeof(SINGLE));
	compact(&buf, &da.d[0], sizeof(DOUBLE));
	*res = da;
}

SINGLE sf_cff84x(__stack DOUBLE* src)
{
	da = *src;
	extend(&da.d[0], &buf, sizeof(DOUBLE));
	compact(&buf, &tr, sizeof(SINGLE));
	return tr;
}

/* doubles, in place: *a = *a op *b */
void sf_adf8(__stack DOUBLE* a, __stack DOUBLE* b)
{
	if (a->d[0] == 0 && a->d[1] == 0) {
		*a = *b;
		return;
	}
	if (b->d[0] == 0 && b->d[1] == 0)
		return;
	da = *a;
	db = *b;
	extend(&da.d[0], &e1, sizeof(DOUBLE));
	extend(&db.d[0], &e2, sizeof(DOUBLE));
	add_ext(&e1, &e2);
	compact(&e1, &da.d[0], sizeof(DOUBLE));
	*a = da;
}

void sf_sbf8(__stack DOUBLE* a, __stack DOUBLE* b)
{
	if (b->d[0] == 0 && b->d[1] == 0)
		return;
	da = *a;
	db = *b;
	extend(&da.d[0], &e1, sizeof(DOUBLE));
	extend(&db.d[0], &e2, sizeof(DOUBLE));
	sub_ext(&e1, &e2);
	compact(&e1, &da.d[0], sizeof(DOUBLE));
	*a = da;
}

void sf_mlf8(__stack DOUBLE* a, __stack DOUBLE* b)
{
	da = *a;
	db = *b;
	extend(&da.d[0], &e1, sizeof(DOUBLE));
	extend(&db.d[0], &e2, sizeof(DOUBLE));
	mul_ext(&e1, &e2);
	compact(&e1, &da.d[0], sizeof(DOUBLE));
	*a = da;
}

void sf_dvf8(__stack DOUBLE* a, __stack DOUBLE* b)
{
	da = *a;
	db = *b;
	extend(&da.d[0], &e1, sizeof(DOUBLE));
	extend(&db.d[0], &e2, sizeof(DOUBLE));
	div_ext(&e1, &e2);
	compact(&e1, &da.d[0], sizeof(DOUBLE));
	*a = da;
}

void sf_ngf8(__stack DOUBLE* a)
{
	if (a->d[0] != 0 || a->d[1] != 0)
		a->d[1] ^= 0x80000000UL;
}

/* the comparison of doubles by address, for the wrappers */
int sf_cmf8x(__stack DOUBLE* a, __stack DOUBLE* b)
{
	da = *a;
	db = *b;
	return cmf8(db, da);
}
