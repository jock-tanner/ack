/* negation of a single: the sign flips, also for zero and NaN */
typedef unsigned long u32;

u32
sf_ngf4(u32 f)
{
	return f ^ 0x80000000UL;
}
