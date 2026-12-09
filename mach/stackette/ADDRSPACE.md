# Two address spaces in C (stackette)

The stackette has a data space and a stack space, 64 KiB each. The C compiler
(`cemcom`) knows both, in the style of the named address spaces of ISO/IEC TR
18037.

## The rules

* The qualifier `__stack` marks an object, or the object a pointer points to,
  as being in the stack space. A type without it is in the data space.
* Every automatic object is in the stack space: the parameters, the locals,
  the temporaries of the compiler. They need no annotation, their type has
  `__stack` implicitly. There is no shadow stack: nothing of a frame is in the
  data space.
* `&x` of an object in the stack space is a `__stack T *`, for arrays the
  decay gives `__stack T *` as well. A `__stack T *` and a `T *` are different
  types; there is no implicit conversion in either direction, only a cast,
  which the programmer owns (it is a bug unless the object is known to be in
  the other space, so there is none in practice).
* The heap, the static objects, the string literals and `const` tables are in
  the data space. A static object can opt in with `__stack` (`__stack char
  tab[4096];`); it is then in the stack space of the process, in a section
  `.stk` that is initialised from the executable like the data pages are.
* `malloc`, `free`, `realloc`, `calloc` work with the data space.
* A pointer to a function has no space. A function that takes a `T *` and one
  that takes a `__stack T *` are different types.
* `sizeof (__stack T *)` is 2, like `T *`. `va_arg` reads the values of the
  arguments, which are in the stack space; a pointer in a variadic call is not
  tagged, so `printf` learns the space from the format: `%s` and `%p` take
  data pointers, `%S` and `%P` take `__stack` pointers. The other pointer
  consumers do the same by their names.
* `argv`, `argv[i]` and `environ` are built by `exec` at the top of the stack
  space: `main (int argc, __stack char *__stack *argv)`.

## The library

Where a function takes a pointer, the library has twins by suffix: `strcpy`
(data, data), `strcpy_s` (stack destination, stack source), and the mixed ones
by the two letters of the destination and the source for the ones that move
data (`memcpy_ds`: data destination, stack source), `read` / `read_s` for the
system calls (the kernel copies from or to the space that the message says).
The ones that make no sense get no twin. The compiler's errors for a
mismatch are the list of what has to be ported.

## EM

EM does not know of spaces, so it gets new instructions. `loi`, `sti`, `los`,
`sts` keep their meaning: a read or write through a pointer into the data
space (everything that exists, the optimizer's patterns and the hand-written
EM stay right). Their twins for the stack space are new opcodes:

| data | stack | what |
|------|-------|------|
| `loi n` | `lsi n` | load n bytes through the pointer on top |
| `sti n` | `ssi n` | store n bytes through the pointer on top |
| `los` | `lss` | the same, n is on the stack |
| `sts` | `sss` | |

`lol`/`stl`/`ldl`/`sdl` and `lal` already are stack-space things; `lal`
yields a `__stack` pointer, `lae` a data pointer. The optimizer gets the
patterns that fold `lal n lsi 2` into `lol n` and the like. A copy between
two spaces (a struct assignment) is a `lsi`/`ssi` or `loi`/`sti` pair, the
compiler picks by the types. The opcode byte of the compact EM encoding is
full (mnemonics 1..149, pseudos, 60 inline labels, 16 specs); the new
mnemonics are paid for by shrinking the inline labels (`nilb0` 60 to 48) in
`h/em_table`, from which the EM tools are generated.

## The kernel

A program whose header has the flag `A_SEPSTK` (`a_syms` then is the size of
its stack space in bytes) gets a separate stack space: MM allocates a block
for it like it does for the pool (`mp_pool`), the kernel (`p_sbase`,
`p_slen`, set by `sys_stkset`) maps it at the top of the parameter stack
space of the process (the pages 16-n..15, the rest of the space refuses every
access, so an overflow faults), `fork` copies it, `exec` builds the argument
block in it, `exit` frees it. The programs without the flag keep the stack in
the data space, as before.

What else knows the space of a pointer:

* `umap(rp, S, ...)` goes to the stack block; `uread`/`uwrite` of the words of
  the parameter stack (the result of a system call, the arguments of the
  trap) and the signal frames too.
* The messages: a message that is a local of the sender is in the stack space,
  a static one is in the data space. `send`, `receive` and `sendrec` carry the
  space of the message pointer (the trap number says which), the kernel
  copies from the right one.
* The system calls that take buffers (`read`, `write`, `stat`, ...) carry a
  space bit per buffer pointer, `sys_copy` and `numap` take the segment (`D` or
  `S`) the way they always did.
* `exec` of a program with a flag lays the argument block out at the top of
  its stack space; the old programs' `argv` is a data-space block as before.

## The order of work

1. The kernel and the model: two separate spaces, the C-less tests.
2. `cemcom`: `__stack`, the implicit one of the automatics, the checks.
3. `ncg`, the assembler and the linker: the flag, `.stk`.
4. `libc`: the twins, `printf`; the system-call layer.
5. A small program set, then Minix's utilities and `mc`.
