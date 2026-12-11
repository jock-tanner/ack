/*
 * fef and fif for the Stackette, see fpops.c. The operands are in the stack
 * space and so are the results, which are written at the end; the arithmetic
 * is done on static objects in the data space.
 * (c) copyright 1988 by the Vrije Universiteit, Amsterdam, The Netherlands.
 */

/* FP_types.h declares these with data pointers */
#define fef4 decl_fef4
#define fef8 decl_fef8
#define fif4 decl_fif4
#define fif8 decl_fif8
#include	"FP_types.h"
#undef fef4
#undef fef8
#undef fif4
#undef fif8
#include	"FP_shift.h"

static EXTEND	buf, e1, e2;
static SINGLE	sx, sy;
static DOUBLE	dx, dy;
static struct fef4_returns	fr4;
static struct fef8_returns	fr8;
static struct fif4_returns	ir4;
static struct fif8_returns	ir8;

void
fef4(r, s1)
SINGLE	s1;
__stack struct fef4_returns	*r;
{
	sx = s1;
	extend(&sx, &buf, sizeof(SINGLE));
	if (buf.exp == 0 && buf.m1 == 0 && buf.m2 == 0) {
		fr4.e = 0;
	}
	else {
		fr4.e = buf.exp+1;
		buf.exp = -1;
	}
	compact(&buf, &fr4.f, sizeof(SINGLE));
	*r = fr4;
}

void
fef8(r, s1)
DOUBLE	s1;
__stack struct fef8_returns *r;
{
	dx = s1;
	extend(&dx.d[0], &buf, sizeof(DOUBLE));
	if (buf.exp == 0 && buf.m1 == 0 && buf.m2 == 0) {
		fr8.e = 0;
	}
	else {
		fr8.e = buf.exp + 1;
		buf.exp = -1;
	}
	compact(&buf, &fr8.f.d[0], sizeof(DOUBLE));
	*r = fr8;
}

void
fif4(p, x, y)
SINGLE	x, y;
__stack struct fif4_returns *p;
{
	sx = x;
	sy = y;
	extend(&sy, &e1, sizeof(SINGLE));
	extend(&sx, &e2, sizeof(SINGLE));
		/* do a multiply */
	mul_ext(&e1, &e2);
	e2 = e1;
	compact(&e2, &sy, sizeof(SINGLE));
	if (e1.exp < 0) {
		ir4.ipart = 0;
		ir4.fpart = sy;
		*p = ir4;
		return;
	}
	if (e1.exp > 30 - SGL_M1LEFT) {
		ir4.ipart = sy;
		ir4.fpart = 0;
		*p = ir4;
		return;
	}
	b64_sft(&e1.mantissa, 63 - e1.exp);
	b64_sft(&e1.mantissa, e1.exp - 63);	/* "loose" low order bits */
	compact(&e1, &ir4.ipart, sizeof(SINGLE));
	extend(&ir4.ipart, &e2, sizeof(SINGLE));
	extend(&sy, &e1, sizeof(SINGLE));
	sub_ext(&e1, &e2);
	compact(&e1, &ir4.fpart, sizeof(SINGLE));
	*p = ir4;
}

void
fif8(p, x, y)
DOUBLE	x, y;
__stack struct fif8_returns *p;
{
	dx = x;
	dy = y;
	extend(&dy.d[0], &e1, sizeof(DOUBLE));
	extend(&dx.d[0], &e2, sizeof(DOUBLE));
		/* do a multiply */
	mul_ext(&e1, &e2);
	e2 = e1;
	compact(&e2, &dy.d[0], sizeof(DOUBLE));
	if (e1.exp < 0) {
		ir8.ipart.d[0] = 0;
		ir8.ipart.d[1] = 0;
		ir8.fpart = dy;
		*p = ir8;
		return;
	}
	if (e1.exp > 62 - DBL_M1LEFT) {
		ir8.ipart = dy;
		ir8.fpart.d[0] = 0;
		ir8.fpart.d[1] = 0;
		*p = ir8;
		return;
	}
	b64_sft(&e1.mantissa, 63 - e1.exp);
	b64_sft(&e1.mantissa, e1.exp - 63);	/* "loose" low order bits */
	compact(&e1, &ir8.ipart.d[0], sizeof(DOUBLE));
	extend(&ir8.ipart.d[0], &e2, sizeof(DOUBLE));
	extend(&dy.d[0], &e1, sizeof(DOUBLE));
	sub_ext(&e1, &e2);
	compact(&e1, &ir8.fpart.d[0], sizeof(DOUBLE));
	*p = ir8;
}
