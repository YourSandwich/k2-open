# Move planner: known issues

`mymovie` is the part of Klipper that works out how fast the head may go. Nothing on this page costs a print.

**The one that can matter:**

<!-- first: mymovie-1 -->
1. [Memory use grows during a print](#mymovie-1). Switch the printer off and on between very long prints.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: mymovie -->

## Annoying, but the print goes on

- <a name="mymovie-1"></a>**Memory use grows during a print.** Switch the printer off and on between very long prints.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Memory use grows during a print (mymovie-1)</summary>

- **What you see:** The printer needs a little more for each long line that consists of short pieces. How much a real print
  needs was not measured.
- **When:** Always, in files with many short pieces.
- **Where:** [`move.pyx:392`](../../klipper/modules/mymodule/move.pyx#L392)
- **How to mend it:** Free each entry when the list is cleared (3 lines).
- **In a program of your own:** Memory that grows with the length of a print is a bug: a print of a week needs no more than
  one of an hour.

<!-- text: mymovie-1 -->

**The lookahead leaks its delayed entries (medium)**

**How likely:** always, in lines made of many short pieces. **You notice:** Klipper needs more and more memory during
a print. How much is not known.

`move_queue_flush_cal` allocates a 24-byte `calloc` entry for each move it has to delay. It
frees an entry only when it propagates the peak velocity back to it. Entries cleared without
propagation, or left when the loop ends, are never freed; upstream drops them (`del
delayed[:]`). (decode, Move queue.)
- On runs of collinear short segments (slicer-split lines, bed-mesh splits), lazy flushes
  leak on every pass. Example: 200 runs of 40 segments of 0.5 mm leave 131 of 531 entries
  allocated.
- Stock's heap grew 4320-4784 bytes per such run in steady state, against 131 x 32 bytes =
  4192 (`mallinfo`).
- The print path with corners delays nothing.
- How much this adds up to over a real print needs a test on a printer.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="mymovie-2"></a>**Wrong calls to the move planner end the program at once.**
- <a name="mymovie-3"></a>**Small mistakes in the move planner without a known effect.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Wrong calls to the move planner end the program at once (mymovie-2)</summary>

- **What you see:** Seven of them end it instead of giving an error, for example with no toolhead or an empty list.
- **When:** Never with Creality's own files; only for programmers.
- **Where:** [`move.pyx:204`](../../klipper/modules/mymodule/move.pyx#L204)
- **How to mend it:** Raise an error instead (10 lines).

<!-- text: mymovie-2 -->

**`PyMove()` ends the process without a registered buffer (medium)**

**How likely:** never in stock. **You notice:** Klipper ends without a message.

Constructing `PyMove()` before `Py_set_cur_move_addr` prints `Move::Move() failed to get data
from python` and calls `exit(-1)`: exit status 255, no Python exception, Python's buffered
output lost (`R pymove/no_buffer`, `R pymove/zero_buffer`). Stock registers the buffer in
`ToolHead.__init__` (`toolhead.py:105-107`), so the normal start order avoids it. Any other
code that builds a `PyMove` first kills klippy outright. A failed `calloc` in the lookahead
exits the same way (`Failed to allocate memory for DelayedMove`).

**NULL and `None` dereferences instead of errors (low)**

**How likely:** never in stock. **You notice:** Klipper crashes.

These end in SIGSEGV, all recorded (decode, Paths that end the process):
- `PyMove.calc_junction(None, v)` and `Py_move_queue_add(None)`: the typed arguments allow
  `None`, and the C++ reads a `Move*` from past `_Py_NoneStruct`;
- `Py_get_moveq_only_data_buffer()` on a queue that never held a move;
- `MoveSplitter.build_move` after `initialize(0, ...)`;
- an extruding move whose extruder buffer has `[0] = 0.0`.

Stock's own callers avoid all of them. On an emptied queue,
`Py_get_moveq_only_data_buffer()` returns the stale former head instead of failing
(`R queue/edges`). `move_queue_flush_cal` never checks `flush_count` against the queue size.

<!-- end of the text -->

</details>

<details><summary>Small mistakes in the move planner without a known effect (mymovie-3)</summary>

- **What you see:** A tolerance that is mixed up, an address cut to 31 bits, two lists kept in step by hand, and moves with a
  number that is none.
- **When:** Never seen.
- **Where:** [`move.pyx:509`](../../klipper/modules/mymodule/move.pyx#L509),
  [`move.pyx:445`](../../klipper/modules/mymodule/move.pyx#L445)
- **How to mend it:** Correct them (8 lines).
- **In a program of your own:** One planner in one language, with one list.

<!-- text: mymovie-3 -->

**`build_move` treats any non-zero difference as axis motion (low)**

**How likely:** always. **You notice:** nothing.

`MoveSplitter::build_move` calls `isclose(d, 0, 1e-10, 0)`: relative and absolute tolerance
are swapped against bed_mesh's `isclose(d, 0., abs_tol=1e-10)`. A 1e-11 mm X difference is
then interpolated at every split (`R mesh/isclose`). The effect on position is negligible;
the intent was a tolerance (decode, Bed mesh).

**The mesh matrix address is converted as signed 32-bit (low, latent)**

**How likely:** not known; not seen. **You notice:** a wrong correction by the bed mesh.

`calc_z` turns `mesh[12]` into a pointer with `vcvt.s32.f64`, which saturates at
`0x7fffffff`. A matrix at or above 2 GiB in the address space would be read at the wrong
address. *Inference*: numpy's small arrays sit low on the brk heap, so this has not triggered;
the address layout on the printer needs a test on a printer.

**`move_error()` without an argument (low, unreachable)**

**How likely:** never in stock. **You notice:** nothing.

`PyMove.move_error` takes exactly one `bytes` argument, while the kinematics call
`move.move_error()` and `move.move_error("Must home axis first")` (`kinematics/corexy.py:165-166`
and the other kinematics). Both would raise `TypeError`. No caller was found of any
kinematics `check_move`, so the code is dead (decode, Reachability).

**The Move struct relies on zero padding for trapq (low, latent)**

**How likely:** never in stock. **You notice:** nothing.

The C++ stores `is_kinematic_move` as a 1-byte `bool` at `0x80`. Klipper's `klippy/chelper/trapq.c` reads it as
an `int` (`typedef int bool`, `trapq.c:16`). That reads correctly only because `Move::Move`
zeroes the struct first (`R queue/layout`).

**Two queues, kept in step by convention (low)**

**How likely:** never in stock. **You notice:** nothing.

`MoveQueue.queue` (Python) and the C++ `std::vector<Move*>` hold the same moves. Nothing ties
them together:
- `Py_move_queue_del(n)` silently does nothing when `n` exceeds the C++ size;
- a `PyMove` freed while queued leaves a dangling pointer in the vector.

Stock keeps them in step by always appending and deleting both.

**NaN moves are queued (low, *inference* on reachability)**

**How likely:** not known. **You notice:** not known.

A NaN target coordinate passes every check and is queued with status 0; the lookahead then
carries NaN velocities into trapq (`R pymove/statuses` m24, m25, m27). Whether G-code can
deliver a NaN (Python's `float('nan')` parses) needs checking in `gcode_move`.

**Allocation and release do not pair (low)**

**How likely:** always. **You notice:** nothing.

Lookahead entries are allocated with `calloc` and released with `operator delete`. That is
harmless with libstdc++ (*inference*) and undefined by the standard.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

The planner is compiled into the module. Creality ships it without source. The module in this repository does the same as
Creality's, on purpose. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version. Paths begin in
`notes/`. `R` and a name is a scenario in `mymovie.drive.txt`, `decode` is `mymovie.decode.md`.

<details><summary>Small improvements</summary>

- Free every delayed entry: delete on `clear()` and when the vector goes out of scope. This
  removes the leak and changes no velocity.
- Raise Python exceptions instead of `exit` and NULL reads: `not None` on the typed `PyMove`
  arguments, an empty-queue check in `Py_get_moveq_only_data_buffer`, a bounds check on
  `flush_count`, a NULL-mesh check in `build_move`.
- Return what the error messages need (the area, the limit, the distance) with the status, so
  `toolhead.py` can fill its templates.
- Remove the debug output: `MoveSplitter::MoveSplitter`, `MoveSplitter::initialize`, the
  `!!!!!!!!!!!!!!!!!!!!set max_z_velocity ...` line on every `Py_set_corexykin_info` and the
  `set_extruder_info addr ...` line, all on C stdout.
- Pass `isclose`'s tolerance as intended, and convert the matrix address as unsigned.
- Remove the unused entry points or give them callers: `Py_move_queue_add`, `Py_estimated_print_time`,
  `PyMove.limit_speed`, `calc_junction`, `set_junction`, `move_error`,
  `MoveSplitter.build_move_and_split` and `split` have no stock caller.
- Remove the dead Python that still looks live: the kinematics and extruder `check_move` and
  `calc_junction`, `extruder.move`, the commented-out calls in `toolhead.py` and the
  unreachable body of `ZMesh.calc_z`.

</details>

<details><summary>Ideas for a part of your own</summary>

- **Free the lookahead's bookkeeping on every flush.** The delayed entries need to live only
  for one `move_queue_flush_cal` call: free them when the vector is cleared and when the call
  returns, or keep them in a reused array instead of one allocation each. Upstream's Python
  `MoveQueue.flush` has no such state to leak (`del delayed[:]`). Target: native Klipper's own
  `Move`/`MoveQueue`; in a native core, Rust ownership makes the leak impossible.
- **Bring the planner back to one place.** `Move`, its checks, the junctions and the lookahead
  are a port of upstream's `toolhead.py`, plus Creality's Z changes. Moving them back to
  upstream's `Move` and `MoveQueue` removes the second queue, the address buffers and the dead
  Python copies. The C struct trapq reads would be replaced by upstream's per-move
  `trapq_append` calls. Target: native Klipper (upstreamable). Cost: the per-move CPU measured
  in decode (step 5), so it needs live timing on the T113 first.
- **Keep a native planner, with a typed interface.** If the per-move cost matters on the
  T113, keep the core native, but pass moves and limits as typed arguments and structs
  instead of float slots holding addresses (`extruder.py:253` stores an address in a
  `float64`). Return statuses as values or exceptions instead of `double_array[13]`. Target:
  Rust (performance), or native Klipper's own C helpers.
- **Make Creality's Z behaviour configurable.** The 200 mm/s² cap on Z moves under 0.5 mm and
  the `0.25 + move_d²/8` factor on short XYZ moves are fixed constants (decode, Kinematic
  check). As kinematics options with upstream's behaviour as the default, they could be
  tuned or turned off. Target: native Klipper (upstreamable).
- **Report errors in the module that knows them.** The C++ prints bare lines to stdout and
  returns a number; `toolhead.py` turns numbers into JSON error strings. One error path with
  the values attached replaces both. Target: native Klipper.

</details>
