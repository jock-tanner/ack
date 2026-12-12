/* Compare ieee.h with the host's floating point: values, flags, the four
 * rounding modes. gcc -O1 -DHOST -I.. t.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fenv.h>
#include <math.h>
#include "../ieee.h"

static uint32_t rnd32(void)
{
	return ((uint32_t) (rand() & 0xFFFF) << 16) ^ (uint32_t) (rand() & 0xFFFF) ^ ((uint32_t) rand() << 8);
}

/* random float bit patterns with an emphasis on the special cases */
static uint32_t gen32(void)
{
	uint32_t r = rnd32(), k = rand() % 16;

	switch (k) {
	case 0: return r & 0x80000000;			/* zero */
	case 1: return (r & 0x80000000) | 0x7F800000;	/* inf */
	case 2: return r | 0x7F800000;			/* nan or inf */
	case 3: return r & 0x807FFFFF;			/* denormal */
	case 4: return (r & 0x80000000) | ((uint32_t) (rand() % 4) << 23) | (r & 0x7FFFFF);
	case 5: return (r & 0x80000000) | ((uint32_t) (250 + rand() % 6) << 23) | (r & 0x7FFFFF);
	case 6: return (r & 0x80000000) | ((uint32_t) (127 - 2 + rand() % 5) << 23) | (r & 0x7FFFFF);
	case 7: return (r & 0x80000000) | ((uint32_t) (rand() % 256) << 23) | (rand() % 2 ? 0 : 0x7FFFFF);
	}
	return r;
}

static uint64_t rnd64(void) { return ((uint64_t) rnd32() << 32) | rnd32(); }

static uint64_t gen64(void)
{
	uint64_t r = rnd64();
	uint32_t k = rand() % 16;
	uint64_t s = r & 0x8000000000000000ULL;

	switch (k) {
	case 0: return s;
	case 1: return s | 0x7FF0000000000000ULL;
	case 2: return r | 0x7FF0000000000000ULL;
	case 3: return r & 0x800FFFFFFFFFFFFFULL;
	case 4: return s | ((uint64_t) (rand() % 4) << 52) | (r & 0xFFFFFFFFFFFFFULL);
	case 5: return s | ((uint64_t) (2042 + rand() % 6) << 52) | (r & 0xFFFFFFFFFFFFFULL);
	case 6: return s | ((uint64_t) (1023 - 2 + rand() % 5) << 52) | (r & 0xFFFFFFFFFFFFFULL);
	case 7: return s | ((uint64_t) (rand() % 2048) << 52) | (rand() % 2 ? 0 : 0xFFFFFFFFFFFFFULL);
	}
	return r;
}

static int hostflags(void)
{
	int f = fetestexcept(FE_ALL_EXCEPT), r = 0;

	if (f & FE_INVALID) r |= FP_INVALID;
	if (f & FE_DIVBYZERO) r |= FP_DIVZERO;
	if (f & FE_OVERFLOW) r |= FP_OVERFLOW;
	if (f & FE_UNDERFLOW) r |= FP_UNDERFLOW;
	if (f & FE_INEXACT) r |= FP_INEXACT;
	return r;
}

static const int modes[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD};

static int isnan32(uint32_t x) { return (x & 0x7F800000) == 0x7F800000 && (x & 0x7FFFFF); }
static int isnan64(uint64_t x) { return (x & 0x7FF0000000000000ULL) == 0x7FF0000000000000ULL && (x & 0xFFFFFFFFFFFFFULL); }

static long fails;

#define REPORT(...) do { if (fails++ < 30) { printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(int argc, char **argv)
{
	long n = argc > 1 ? atol(argv[1]) : 1000000, i;
	int op, m;

	srand(argc > 2 ? atoi(argv[2]) : 1);
	for (i = 0; i < n; i++) {
		uint32_t a = gen32(), b = gen32(), r, hr;
		uint64_t A = gen64(), B = gen64(), R, HR;
		uint32_t ra[2];
		float fa, fb, fr;
		double da, db, dr;
		int hf;

		op = rand() % 4;
		m = rand() % 4;
		fp_round = m;
		fesetround(modes[m]);
		memcpy(&fa, &a, 4); memcpy(&fb, &b, 4);
		memcpy(&da, &A, 8); memcpy(&db, &B, 8);

		feclearexcept(FE_ALL_EXCEPT);
		fp_flags = 0;
		{
			volatile float va = fa, vb = fb, vr;
			switch (op) {
			case 0: vr = va + vb; break;
			case 1: vr = va - vb; break;
			case 2: vr = va * vb; break;
			default: vr = va / vb;
			}
			fr = vr;
		}
		hf = hostflags();
		switch (op) {
		case 0: r = fp_add32(a, b); break;
		case 1: r = fp_sub32(a, b); break;
		case 2: r = fp_mul32(a, b); break;
		default: r = fp_div32(a, b);
		}
		memcpy(&hr, &fr, 4);
		if (isnan32(hr) ? !isnan32(r) : hr != r)
			REPORT("f32 op%d m%d %08x %08x: got %08x want %08x", op, m, a, b, r, hr);
		else if (hf != fp_flags)
			REPORT("f32 op%d m%d %08x %08x: flags got %d want %d (res %08x)", op, m, a, b, fp_flags, hf, r);

		feclearexcept(FE_ALL_EXCEPT);
		fp_flags = 0;
		{
			volatile double va = da, vb = db, vr;
			switch (op) {
			case 0: vr = va + vb; break;
			case 1: vr = va - vb; break;
			case 2: vr = va * vb; break;
			default: vr = va / vb;
			}
			dr = vr;
		}
		hf = hostflags();
		{
			uint32_t x[2] = {(uint32_t) A, (uint32_t) (A >> 32)};
			uint32_t y[2] = {(uint32_t) B, (uint32_t) (B >> 32)};

			switch (op) {
			case 0: fp_add64(ra, x, y); break;
			case 1: fp_sub64(ra, x, y); break;
			case 2: fp_mul64(ra, x, y); break;
			default: fp_div64(ra, x, y);
			}
		}
		R = ra[0] | ((uint64_t) ra[1] << 32);
		memcpy(&HR, &dr, 8);
		if (isnan64(HR) ? !isnan64(R) : HR != R)
			REPORT("f64 op%d m%d %016llx %016llx: got %016llx want %016llx", op, m, (unsigned long long) A, (unsigned long long) B, (unsigned long long) R, (unsigned long long) HR);
		else if (hf != fp_flags)
			REPORT("f64 op%d m%d %016llx %016llx: flags got %d want %d (res %016llx)", op, m, (unsigned long long) A, (unsigned long long) B, fp_flags, hf, (unsigned long long) R);
	}
	/* conversions and comparisons */
	for (i = 0; i < n; i++) {
		uint32_t a = gen32(), b = gen32(), ra[2], x[2], y[2];
		uint64_t A = gen64(), B = gen64();
		float fa, fb, fr;
		double da, db, dr;
		int hf, k = rand() % 8;
		int32_t iv = (int32_t) rnd32() >> (rand() % 32);
		uint32_t uv = rnd32() >> (rand() % 32);

		m = rand() % 4;
		fp_round = m;
		fesetround(modes[m]);
		memcpy(&fa, &a, 4); memcpy(&fb, &b, 4);
		memcpy(&da, &A, 8); memcpy(&db, &B, 8);
		x[0] = (uint32_t) A; x[1] = (uint32_t) (A >> 32);
		y[0] = (uint32_t) B; y[1] = (uint32_t) (B >> 32);
		feclearexcept(FE_ALL_EXCEPT);
		fp_flags = 0;
		switch (k) {
		case 0: {	/* int -> float, double */
			volatile int32_t vi = iv;
			volatile float vf = (float) vi;
			uint32_t r = fp_i2f32(iv), hr;
			float f2 = vf;

			memcpy(&hr, &f2, 4);
			hf = hostflags();
			if (r != hr || hf != fp_flags) REPORT("i2f32 m%d %d: %08x/%08x flags %d/%d", m, iv, r, hr, fp_flags, hf);
			feclearexcept(FE_ALL_EXCEPT); fp_flags = 0;
			{
				volatile double vd = (double) vi;
				uint64_t HR;
				double d2 = vd;

				fp_i2f64(ra, iv);
				memcpy(&HR, &d2, 8);
				if ((ra[0] | ((uint64_t) ra[1] << 32)) != HR || fp_flags != hostflags()) REPORT("i2f64 %d", iv);
			}
			break; }
		case 1: {	/* unsigned */
			volatile uint32_t vu = uv;
			volatile float vf = (float) vu;
			uint32_t r = fp_u2f32(uv), hr;
			float f2 = vf;

			memcpy(&hr, &f2, 4);
			hf = hostflags();
			if (r != hr || hf != fp_flags) REPORT("u2f32 m%d %u: %08x/%08x flags %d/%d", m, uv, r, hr, fp_flags, hf);
			break; }
		case 2: {	/* float -> int, truncating (the host does it in the C way) */
			int32_t r = fp_f2i32(a);
			int sat = 0;

			if (isnan32(a) || fa >= 2147483648.0f || fa < -2147483648.0f) sat = 1;
			if (!sat) {
				volatile float vf = fa;
				int32_t h = (int32_t) vf;

				hf = hostflags();
				if (r != h || hf != fp_flags) REPORT("f2i32 %08x: %d/%d flags %d/%d", a, r, h, fp_flags, hf);
			} else if (!(fp_flags & FP_INVALID)) REPORT("f2i32 %08x: no invalid", a);
			break; }
		case 3: {
			int32_t r = fp_d2i32(x);
			int sat = 0;

			if (isnan64(A) || da >= 2147483648.0 || da <= -2147483649.0) sat = 1;
			if (!sat) {
				volatile double vd = da;
				int32_t h = (int32_t) vd;

				hf = hostflags();
				if (r != h || hf != fp_flags) REPORT("d2i32 %016llx: %d/%d flags %d/%d", (unsigned long long) A, r, h, fp_flags, hf);
			} else if (!(fp_flags & FP_INVALID)) REPORT("d2i32 %016llx: no invalid", (unsigned long long) A);
			break; }
		case 4: {	/* single <-> double */
			volatile float vf = fa;
			volatile double vd = (double) vf, vd2 = da;
			volatile float vr = (float) vd2;
			uint64_t HR;
			uint32_t hr, r;
			double d2 = vd;
			float f2;

			hf = hostflags();
			fp_f2d(ra, a);
			memcpy(&HR, &d2, 8);
			if (isnan32(a) ? !isnan64(ra[0] | ((uint64_t) ra[1] << 32)) : (ra[0] | ((uint64_t) ra[1] << 32)) != HR)
				REPORT("f2d %08x: %016llx/%016llx", a, (unsigned long long) (ra[0] | ((uint64_t) ra[1] << 32)), (unsigned long long) HR);
			fp_flags = 0;
			feclearexcept(FE_ALL_EXCEPT);
			vr = (float) vd2;
			f2 = vr;
			hf = hostflags();
			r = fp_d2f(x);
			memcpy(&hr, &f2, 4);
			if (isnan64(A) ? !isnan32(r) : r != hr || hf != fp_flags)
				REPORT("d2f m%d %016llx: %08x/%08x flags %d/%d", m, (unsigned long long) A, r, hr, fp_flags, hf);
			break; }
		default: {	/* compare */
			int e32 = fp_eq32(a, b), l32 = fp_lt32(a, b), le32 = fp_le32(a, b);
			int e64 = fp_eq64(x, y), l64 = fp_lt64(x, y), le64 = fp_le64(x, y);

			if (e32 != (fa == fb) || l32 != (fa < fb) || le32 != (fa <= fb))
				REPORT("cmp32 %08x %08x: %d%d%d", a, b, e32, l32, le32);
			if (e64 != (da == db) || l64 != (da < db) || le64 != (da <= db))
				REPORT("cmp64 %016llx %016llx: %d%d%d", (unsigned long long) A, (unsigned long long) B, e64, l64, le64);
		}
		}
	}
	/* frexp, fif */
	for (i = 0; i < n; i++) {
		uint64_t A = gen64(), B = gen64();
		uint32_t a = gen32(), b = gen32(), x[2], y[2], r[2], ip[2], fq[2];
		int e, he;
		double da, db, d, ipart, fpart;
		float fa, fb, fz, fi, ff;
		uint32_t hw;
		uint64_t hw64;

		fp_round = 0;
		fesetround(FE_TONEAREST);
		memcpy(&da, &A, 8); memcpy(&db, &B, 8);
		memcpy(&fa, &a, 4); memcpy(&fb, &b, 4);
		x[0] = (uint32_t) A; x[1] = (uint32_t) (A >> 32);
		y[0] = (uint32_t) B; y[1] = (uint32_t) (B >> 32);
		fp_flags = 0;
		fp_frexp64(x, r, &e);
		d = frexp(da, &he);
		memcpy(&hw64, &d, 8);
		if (isnan(da)) { if (!isnan64(r[0] | ((uint64_t) r[1] << 32))) REPORT("frexp nan"); }
		else if ((r[0] | ((uint64_t) r[1] << 32)) != hw64 || e != he) REPORT("frexp64 %016llx: %016llx e%d / %016llx e%d", (unsigned long long) A, (unsigned long long) (r[0] | ((uint64_t) r[1] << 32)), e, (unsigned long long) hw64, he);
		fp_frexp32(a, r, &e);
		fz = frexpf(fa, &he);
		memcpy(&hw, &fz, 4);
		if (isnan(fa)) { if (!isnan32(r[0])) REPORT("frexp32 nan"); }
		else if (r[0] != hw || e != he) REPORT("frexp32 %08x: %08x e%d / %08x e%d", a, r[0], e, hw, he);
		/* fif: the host's x * y, then modf */
		{
			volatile double v = da * db;
			double z2 = v;

			fpart = modf(z2, &ipart);
			fp_fif64(x, y, ip, fq);
			if (!isnan(z2)) {
				uint64_t hi, hf;

				memcpy(&hi, &ipart, 8); memcpy(&hf, &fpart, 8);
				if (isinf(z2)) { }
				else if ((ip[0] | ((uint64_t) ip[1] << 32)) != hi || (fq[0] | ((uint64_t) fq[1] << 32)) != hf)
					REPORT("fif64 %016llx %016llx: %016llx %016llx / %016llx %016llx", (unsigned long long) A, (unsigned long long) B, (unsigned long long) (ip[0] | ((uint64_t) ip[1] << 32)), (unsigned long long) (fq[0] | ((uint64_t) fq[1] << 32)), (unsigned long long) hi, (unsigned long long) hf);
			}
		}
	}
	printf("%ld failures in %ld\n", fails, n);
	return fails != 0;
}
