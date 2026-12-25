# What Creality's source looked like, read from its code

You need this page when your source for `master-server` does the same as Creality's, but its machine code is not equal. How
to compare is on [Testing](../../../docs/testing.md#compare-a-program).

`gcc 8` at `-O0` keeps the shape of the source: two ways to write the same thing give different instructions. These are the
signs that decided between them while `master-server`'s files were written word for word. Work on the frame first: one
variable in the wrong place shifts all that follow. Then the flow. `static_parity.py` has the last word.

## The order of Creality's variables on the stack

Seen in all 114 functions of the print's start and stop; the reasons are a reading, not taken from the compiler's source.

- Next to the frame pointer: numbers and pointers whose address is never taken. First those set on more than one path,
  roughly in the order of their declaration, then the others in the order in which they are first set.
- Then the copies the compiler makes for a struct returned inside an expression (`f().field`), the last one first.
- Then arrays, structs and everything whose address is taken, in the order of their declaration in the function's outer
  block. Small ones of inner blocks follow.
- Last the large ones of inner blocks. Blocks that never live at the same time share one place.
- At the start of a function the parameters are stored in their order: `r0` before `d0` means the int comes first.

## Shapes

- `T x = f();` writes straight into `x`, `x = f();` goes through a copy. Waiting loops: `while (true) { CmdSyncRecv_t recv =
  CmdSyncRecv(); if (recv.mtype != 0) { ...; break; } usleep(10000); }`; an `if` right after such a loop is moved to where
  the `break` stands.
- First clear of a buffer `char x[N] = {0};`, a later one `__builtin_memset(x, 0, sizeof(x))`, a frame `memset(&frame, 0,
  sizeof(frame))`.
- `bl f; str r0` without a `mov`: result and variable have the same signedness. `mov r3, r0; mov r2, r3` before a store: they
  differ.
- `eor r3, r3, #1; uxtb`: `!x` on a `bool`. A function declared `char` here whose result is tested that way returns `bool` in
  stock. `strlen(s) == 0` loads through a computed address, `s[0] == 0` with an offset.
- `bzero(x, sizeof(x))` hands its size through `r3` and stores 12 bytes inline; `memset(x, 0, sizeof(x))` is a plain call.
- `x = (T){0};` clears a struct inline (36 bytes: `vst1.8`, then `vstr`).
- No `uxtb` in front of a call whose parameter is a `char` or `bool`: the caller saw no parameter list. Declare the function
  with `()` for it.
- A function that does not store its `r0` although it is handed over has an empty parameter list, `()`.
- `socket.h`'s calls take a transparent union with `_GNU_SOURCE`, which gives other instructions: a file that matches without
  it had none.
- A buffer of variable length cleared by `length + 1` computes the length again, one cleared by `sizeof(x)` takes the value
  the declaration kept.
- `ldrb` followed by `uxtb` on the same byte: the variable is `volatile`. `lsl #3` with offsets 0 and 4: an array of pairs,
  not a flat one.
- `while (cond)` tests at the bottom. A test at the top is `while (true) { if (!(a || b)) break; ... }`.
- A chain of `cmn #1`, `cmn #2` is `else if`, a jump table is `switch`. `(size_t)i < n` gives `n` first.
- One comparison, a jump to the case and a jump over the default: a `switch` with a single `case`. `default: break;` leaves a
  `nop`, no `default` none.

- `cmp r3, #0` right behind a call: the function returns an `int`; `eor r3, r3, #1; uxtb` before it: a `bool`. A library with
  `typedef int BOOL` shows no `eor` at all.
- A function that jumps to its end without loading `r3` ends without a `return`: an error returns `mov r3, #0`, success what
  the last call left.

## What leaves a `nop`

- Each `goto end;` or `break;` that is the whole body of an `if` leaves one just before the place it goes to.
- No `nop` there, the conditional jump leaves the loop directly: the condition has a second half that is a constant, `if (a
  <= b++ || false) break;` or `!(a > b++ && true)`. `gcc` drops the constant, but the jump it builds has no place in the
  source.
- `if (size > 0) { switch ... }` at the end of a void function leaves two, an early `return` one.
- A `then` part whose last statement is an `if` leaves one after it when an `else` follows.
- A send (`MSG_SEND`) leaves one, because it is a `switch` over a constant.
- A `goto` out of a block that holds an array leaves one before its jump: a missing or extra `nop` there means the array sits
  in another block.
- `else { continue; }` leaves `b X; nop; X:`; a last `goto end;` in front of `end:` leaves a lone one before the label.
- `continue;` as the last statement of a `for` body leaves one before the count goes up.
- At the end of a `while (true)` body, `sent++; b top; nop; b top` is `if (!found) { continue; } sent++;`, with the test
  turned round.
- `return;` inside the last `if` of a void function takes away the `nop` that stands before the function's end without it.
- `gcc` keeps one per place in the source that jumps: all jumps of one macro share it, two `goto`s on two lines do not.
- `switch (x) { case 0: ...; break; }` compares like an `if` and leaves one; a `default: break;` on its own line makes it a
  jump.
- `nop; b X` in a row behind a `case`, nothing falls into them: one place for each `break;` in the order of the source, those
  of a jump table's `case 1002: break;` among them. An `else if` chain has one `break;` behind it; one in each arm gives each
  arm a place.
- An arm whose call is followed by `b` without a `nop`, while its table sends other labels to a place in front: these labels
  stand behind the arm, `case 1013: ...; f(); break; case 1002: break;`.
- The default of a table and a label that leads there share one place: `case 1002: break; default: break;` at the end.
- `sub r3, r3, #1012; sub r3, r3, #1; cmp r3, #5; bhi`: a `switch` over six labels in a row, not a comparison.
- `do { if (a) { f(); break; } ... } while (0);`: `nop; b` behind `f()` and a `nop` at the end of the function.
- Buffers under 32 bytes stand in the frame in the order of their blocks, larger ones behind them by size.
- The `break`s of a `switch` at the end of an `if` arm are `nop; b` in front of the `else`, not at the end of the function:
  the arm ends with `return;`.

## Loops and gotos

- A command between two waiting loops: `gcc` joins what follows a `while (true)` to its only `break` and puts it there. `cmp;
  beq L; bl next command; b ...; L: usleep` is `if (reply.mtype != 0) { break; }` with the command behind the loop, not in
  front of the `break`. A `nop` between the two says that what stands before it is the loop's.
- A lone `nop` in front of a loop's head with two or more jumps back: no loop but `retry: ...; if (tries++ > 3) { goto end; }
  goto retry;`. A direct `ble retry` is `if (tries > 2) { ... } else { goto retry; }`.
- Two `goto end`s of one loop body that meet at one `nop; b end`: the rest of the body is the `else` of the first of them (of
  several in a row, of the last).
- A single `break` whose loop body holds no struct or array keeps its `nop`, so the code behind such a loop is never joined.

## Types that move variables

- `cmp hi; cmpeq lo; bcc` compares unsigned 64-bit values, `cmp; sbcs; blt` signed ones. In a product the first factor is
  `umull`'s first register.
- `size_t size = len + 16` in front of `MSG_SEND`: an `int` there also swaps the places of variables set only once elsewhere
  in the function (the dead cases of the `switch` give their numbers back to the compiler, and a cast is one number more).
- A length handed to a `size_t` parameter is a `size_t` itself where its load stands behind the address of the buffer; an
  `int` is loaded first.
- `T x = {0};` for a far slot splits its address as `sub fp, #12288; sub #2560`, `memset(&x, 0, sizeof(x))` as `sub fp,
  #14848`.
- `f().field[i]` with a running `i` is written as such: its struct lies among the compiler's copies, not among the variables.
- Two loops that each have `value`, `id` and `name` declare them inside: one shared set makes the frame smaller than
  Creality's.
- `ldr r3, model; mov r2, r3` before a call: the parameter has another type than the variable (an enum or `unsigned int` for
  an `int`).
- `sub r2, r3, #1; cmp r2, r3; movlt; movge` is `len < size - 1 ? len : size - 1`; with the sides turned `gcc` compares
  `size` itself.
- For an array `x`, `x + 2` as an argument is computed on its own (`sub r3, fp, #164; add r3, r3, #2` in front of the other
  arguments), `&x[2]` is not. With an `int` index `p + a + i` adds without a copy, `&p[a + i]` has a `mov` in front of the
  last addition.
- `bzero(x, sizeof(x))` of 64 bytes clears inline, as `x[N] = {0}` does where `x` is declared.
- An array or struct of 32 bytes and more in an inner block lies behind everything small; at the top of the function it takes
  its turn. An `fd_set` above a `struct timeval` is declared at the top, the `timeval` in the loop.
- `ldr r3, [r3, #4]` from the address of a text variable: the texts are one array.
- `str r2, [r3]; strb r2, [r3, #4]` clears five bytes: `x = (T){0}` of a struct. `memset` is a call.
- `strb` of a difference without `uxtb` in front: the variable is a `signed char`.

## Where a file's variables stand

- Global variables with a written value, also `= 0` and `= NULL`, stand first in the file's part of `.data` or `.bss`, in the
  order of the source.
- `static` ones with 0 stand behind all of them, also in the order of the source: a variable in front of a global one is
  global itself.
- `static` variables of a function and the texts of `__func__` stand at the end of the file's part.
- Global variables without a value stand behind the `.bss` of all files, file by file. Within a file a hash of the name
  decides, so their order says nothing about the source; `programs/display_server/globals.txt` gives them names that lead to
  Creality's order.
- Four bytes in `.rodata` in front of a file's first text that no code reads: a `const int` in a header it includes.
- A text stands in `.rodata` where the compiler meets it first, so its place tells whether `else { ...; return; }` or the
  code after the `if` came first.
- A small function in front of a file's own that many files have: an inline function of a header, here mostly LVGL's.

## Files built `-Os`

The lifter does not read these; write them by hand and look for these signs.

- `if (f() == 0) { continue; } return 1;` gives `bne` to the shared `return 1`, `if (f() != 0) { return 1; }` a `beq`.
- A constant 0 that is loaded again behind `if (file == NULL)`, though the register of `file` holds it: the test stands in a
  static helper that returns -1.
- The register a parameter gets tells which value was computed first: of two in a row, try the other order.
- A variable whose address went to a function is loaded once and kept: the source copied it into another variable.
