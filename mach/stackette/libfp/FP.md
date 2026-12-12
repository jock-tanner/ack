# Floating point for the Stackette

IEEE 754 binary32 and binary64, in software, for every kind of process. The
engine is `ieee.h`, in parts (`fpi_<part>.c`) so that a program links only what it uses; `fpw_*.s` are the wrappers
of the EM instructions (`gen_fpwrap.py` writes them).

## Contract (the EM instructions)

- A float is a value on the parameter stack: 4 bytes are the bit pattern of a
  binary32 (the low word on top), 8 bytes that of a binary64 (the low word on
  top, then the next three). The instruction takes its operands from the stack
  and leaves its result in their place, wherever the program kept the data.
- `adf sbf mlf dvf`: the second operand op the top one. `ngf` flips the sign.
- `cmf` leaves -1, 0 or 1 (1 for an unordered pair); the compilers use the
  relations `.eqf8 .nef8 .ltf8 .lef8 .gtf8 .gef8` (`_sf_lt4` ... for 4 bytes)
  for `cmf` followed by a branch or a test: false for NaN, except `ne`.
- `cif cuf cfi cfu cff`: the integer conversions truncate; a result that does
  not fit saturates (NaN gives the maximum; a negative value gives 0 for the
  unsigned) and raises invalid.
- `fef`: the exponent on top of the fraction in [0.5, 1); `fif`: the integer
  part on top of the fraction, both with the sign of the product.

## What is implemented

Infinities, NaNs (a quiet result is always the canonical NaN, the payload is
not propagated), denormals, the four rounding modes (`fp_round`: 0 nearest even,
1 toward zero, 2 down, 3 up) and the sticky flags (`fp_flags`: invalid 1,
divide by zero 2, overflow 4, underflow 8, inexact 16). Nothing traps. The
engine is not reentrant (it works on statics in the data space).

`test/t.c` compares the engine with the host's arithmetic on random operands
(`gcc -O1 -DHOST -o t test/t.c -lm; ./t 2000000 seed`).

## A hardware unit

The same contract can be one instruction for each EM instruction, working on
the parameter stack (no registers): the wrapper `.adf8` is replaced by
`fadd.d`, or an illegal-instruction trap runs the wrapper. Only the
code generator table changes.
