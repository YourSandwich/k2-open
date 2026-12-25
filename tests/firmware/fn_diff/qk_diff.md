# qk_diff: the motor boards' per-function differential

You need this page when you change a function of the motor boards and want to compare it with Creality's. The boards and
their commands are on [Motor boards](../../../firmware/motor/README.md).

`qk_diff.py` runs Creality's code and ours, function by function, inside Renode's QingKe model (`tests/emulator/renode/QingKeCore.cs`, the eight
`qk.c.*` handlers checked by `tests/emulator/qingke_selftest.py`), on the same arguments, RAM and peripheral windows, and compares what each leaves
behind. It is call_diff's method (`call_diff.c`, qemu-arm-static, Cortex-M) for the RISC-V motor images, which qemu-user cannot run (Xwchc).

## Ours

`qk_build.sh` compiles each unit's C file (`fn_<addr>.c`) with WCH's GCC 8 in podman, with the motor app's flags and
includes (`firmware/motor/build.sh`: WCH's SDK headers, `ch32v30x.h` with the board's 12 MHz `HSE_VALUE`) and the unit's
line of the tree's `cflags.txt`, and links it at `0x40000` by `qk_ours.ld`. Every name the unit's own objects do not
define comes from a defsyms list (`NAME=0xADDR`, Creality's addresses), and `__global_pointer$` is Creality's gp, so ours
calls Creality's code and reaches Creality's statics as an in-place build would; a name stock lacks (newlib's `fmaxf`,
where stock has `fmax.s` inline) comes from ours' own `libm` and `libgcc`, as in a full build of ours. The linker
script never assigns gp: GNU ld's default script does, and its value would beat the defsym. A unit's own writable
statics (`.sbss.NAME`, `.bss.NAME`, `.sdata.NAME`, `.data.NAME`, from `-fdata-sections`) sit at Creality's address for
NAME, as in the S3 tree's in-place build, by a rule placed before `qk_ours.ld`'s (NOLOAD: RAM is drawn per case);
one with no stock address is named in the build log, ours keeping its own copy.

`qk_defsyms.sh <in-place elf> <named_diffs.tsv>` writes that list: the in-place build's global symbols (stand-ins are
`f_<addr>` there), plus each pending unit's C name from the named_diffs table where the ELF lacks it; a row naming
several units is skipped, a name at two addresses stops it (exit 2).

## Rows

Rows are call_diff's tables (`firmware/cfs/functions_app_*.tsv`): a header `function address stock_size name_source
known args ret fills stubs` and one TAB-separated row per case set. `function` names ours' function (its entry comes
from ours' ELF), `address` is Creality's entry. Motor rows live per unit as `firmware/motor/rows/fn_<addr>.tsv`; a function
may have several rows (one per path), printed as `name#1`, `name#2`.

The letters keep call_diff's types, placed by the RV32 ilp32f calling convention:

| letter | argument | result |
|---|---|---|
| `i` | a word in the next of a0-a7; `i(V,A-B,...)`: one item per case, a range drawn evenly, at most 8 items | a0 |
| `l` | 64 bits in the next two of a0-a7 | a0:a1 |
| `f` | a float in the next of fa0-fa7 (then a0-a7), bit-exact; `f(V,...)` as `i`'s, 32-bit patterns | fa0, bit-exact |
| `d` | a double as an integer pair (the core has no D) | a0:a1 |
| `p` | a 0x100-byte scratch block | |
| `k` | a pointer into the caller's frame (the frame check, below) | |
| `-` | none | none |

Fills: `rand@A+N`, `zero@A+N`, `float@A+N` (whole words), `word@A=V`, `ptr@A` (a scratch block's address), each inside
a window below; word, ptr and float fills are word-aligned. `seq@A=(V1,...,Vn)`, 2-8 words, A word-aligned in the
peripheral or PFIC/SysTick window and no other fill on that word, is a register read in turn: A holds V1 when the case
starts and its k-th 32-bit load reads Vk, the last value from then on (a status bit that moves between two reads). It
is a read watchpoint that Renode calls before the load, at its pc, so the hook writes the value that load reads, an
order the selftest's seq rows measure; a byte or halfword load of A is untested. At most 64 fills, qk_diff's own cap
(call_diff keeps 24): a code@ fill takes one of the 32 recorders, so at most 32 of those, and up to 32 more.

Draws: words as call_diff's `word_value`; floats as call_diff's three classes, its edges with sNaN, a negative NaN and
subnormals added, plus a random subnormal and a random exponent of 250-254, a fifth each; doubles as call_diff's.

Recorders, in call_diff's grammar: a stub `ADDR[@OURS]:ARGS:RET[=V,...|=(V,A-B,...)][>N:LEN=(V,...)|>N:LEN=hHEX]...`
(and qk_diff's own `>N:LEN=[V,...]`, below)
traps Creality's entry (ours links that callee at the same address, `@OURS` adds ours' own copy), a `code@A:ARGS:RET...`
fill stores a recorder's address at A, and a `c` argument passes one that logs `pppp` and returns `i`. A recorder is a
Renode hook at the entry: it logs its arguments, does its out-writes, puts its return in a0 (a0:a1 for `l` and `d`,
fa0 for `f`, bit-exact) and returns to ra; the callee's own code never runs. Returns go in turn (`calls % count`) or are
drawn per call from the list, else drawn as call_diff's `word_value`, from one stream seeded per case, so both arms
draw alike. An out-write's `(V,...)` values are drawn per call from that stream too; its `[V,...]` values, 1-8 plain
ones, go in turn by the stub's own count in the case, its k-th call writing `V[k % n]` (a register read answered in a
set order: one read spoiled, the others right). Logged per letter: `i` the word, `l`/`d` the pair, `f` fa0's bits,
`p` a pointer by its class and N bytes
(`p(N)`, 1-256, plain `p` 16 B; a window pointer also by value, a stack or image one by class: ours' frames and image
sit apart), `s` the string up to its NUL (at most 256 B, an unterminated one logged as such), `v` its format as `s`
and then each argument the format takes (64-bit ones from an even register pair, as RV32 passes varargs; a format with
a conversion it does not know, `%n` among them, logs `fmt-refused`). An argument that carries an out-write is logged
by its class only, never by its bytes before the call. `k`, the frame check, logs its pointer's class and, after the
recorder's out-writes, the run stack's bytes from the pointer to its top (a pointer outside the stack by its class
only; one more than FRAMECAP, 1 KiB, below the top is a harness fault): a callee's write past its buffer then shows
what it lands on in Creality's frame and in ours, which the call log compares. At most 32 recorders a row
(NSTUB), and the first 64 calls of a run (NCALL, across all recorders, as call_diff) are logged and compared with the
count of all calls; a run's call log is the `log` field. Every later call's same `stub:arguments` text enters a
per-case SHA-256, compared whole: Creality's R line then carries `tail=GIVEN/DIGESTED:` and the digest's first 16 hex
digits (for the reader only), a run whose first 64 calls match but whose digest does not reads
`log=callsN/M,tail_past64:STOCK|OURS`, and a row with such a case prints `CALLS f#n: past 64 given G, compared C
over K cases`, G = the calls past 64 by Creality's count, C = those the digest took; G != C is a harness fault (exit 2).
A row whose cases stay within 64 calls prints none of these, its output byte for byte as before.
`--dump-calls` (off unless given) also writes, for Creality's run of each case, its count of all calls (`N case
count`) and each logged call's text (`C case index text`, the first 64, as the log compares them) to `calls.txt` in
the out dir; results.txt, the exit and every stdout line but the RENODE peaks stay as without it. A hook patches no
code, so recorders need only distinct
addresses (call_diff's 8-byte spacing is for its trampolines).

A function that never returns takes the result `n` and a stub whose RET is `!N` (N 1-64, plain `!` for 1), call_diff's
`!`: that recorder's Nth call is logged and ends the case there, at the done sentinel, so a `for(;;)` is cut after the
pass that makes the Nth call. The stub takes no return values; only a row with the result `n` takes one, and such a
row without one prints `NOTRUN`. It is judged as a done case but by fflags, MIE and MPIE only among the registers: at
the cut its s0-s11 and sp are the function's live values, not restored ones.

Code addresses: a window word where ours holds a mapped function's ours entry and stock that function's stock entry
counts as equal (call_diff's `--map`): every row's own function is mapped, and `--map DEFSYMS` adds each function ours
defines that the defsyms list places at a stock address, so a constructor that stores its own methods compares equal.

## Layout of a case

| window | range | each case | compared |
|---|---|---|---|
| RAM: Creality's 20 KiB, objects from `0x20006000` | `0x20000000-0x2000ffff` | random, then the fills | yes |
| scratch blocks, 16 x 0x100 | `0x20010000-0x20010fff` | random bytes | yes |
| run stack, sp starts at `0x2001f000` | `0x2001c000-0x2001efff` | zero, or `--stack-fill rand` | no |
| peripherals (APB1, APB2, AHB to CRC) | `0x40000000-0x4002ffff` | zero, then the fills | yes |
| PFIC and SysTick | `0xe000e000-0xe000ffff` | zero | yes |

Ours sits at `0x40000` in the flash window, stock at its link base (`qk_boards.tsv`, which also pins the image's
sha256 and gp; the tool re-derives gp from the image's `auipc gp` / `addi gp` pair and refuses a mismatch).

The run stack is zeroed as call_diff's; `--stack-fill rand` writes one image per case instead, random bytes from the
case's own stream with none zero, the same for stock, ours and every mutant, so a read of a slot nobody wrote shows.

Each run starts from a CPU and QingKe reset (no trap level outlives its run) and enters through the fetch guard: a
preamble at `0xf0020800` locks eight PMP entries so code runs from flash, its alias, SRAM and the sentinel page only,
loads and stores reach everything, then a hook clears t0 and jumps to the function; its 30 instructions are not
counted. The function starts with x registers zero but ra (a `wfi` sentinel at `0xf0020000`), sp, gp; F registers
+0.0, NaN-boxed (Renode keeps F registers 64 bits wide and an unboxed single reads as NaN); mtvec a second sentinel
(`0xf0020010`); fflags and frm zero. A run gets 0.01 s of virtual time (`emulation RunFor "0.01"`), 1,000,000
instructions, the guard's 30 among them (measured: the selftest's hang row counts 63,998,080 over 64 cases).

## Verdicts

Per case, ours against stock: the outcome (done at the first sentinel, trap at the second with mcause, hang: neither
within the budget), then for done or trap the result registers by the row's letter, fflags, mstatus' MIE and MPIE
(QingKe's `gintenr`, CSR 0x800, writes them: an interrupt left disabled differs), s0-s11 and sp (a row with the
result `n`: fflags, MIE and MPIE only), then each window
byte for byte, then the call log; the first difference is the line's field. Two hangs compare equal,
and so do two wild fetches at one address: a trap with mcause 1, the fetch guard's, is the outcome wild named by
its address (mepc). A window word where Creality's value points into Creality's image and ours' into a string-literal
section of ours.elf (flags A and S: `qk_ours.ld` keeps `.rodata.str1.*` apart as `.rodata.str`), at bytes that agree
up to and including the first NUL (else over 256 bytes), compares equal, as in call_diff; the run's R line logs each
such word as `ptrs=address:stock:ours:bytes`. Any other pointer, a table's among them, compares by value.

A string the 256-byte read cuts is compared over those bytes only: an `s` argument or a `v` format logged
`unterminated`, and a pointer pair taken as equal with no NUL on either side. A `v` format logged `fmt-refused`
leaves its variadic arguments uncompared. Each run's R line counts both, `unterm=N` and `fmtref=N`, only when N > 0;
a row with such a case in Creality's or ours' run prints `UNTERMINATED f#n: K cases` or `FMT-REFUSED f#n: K cases`
(K cases of the row) and ends `REFUSED`, never PROVEN; a MISMATCH or SURVIVOR still wins. A row whose strings all end
within the cap prints none of these.

Creality's run names the sites it reached through stubs: its R line carries `sites=si@ra,...`, each distinct pair of a
stub (its index in the row) and the return address the call left in ra, the call instruction's address plus its
length (`-` when no stub was called). A stub entered by a tail jump shows the return address it inherits (at the
unit's top level the done sentinel's `f0020000`); a stub called from inside an unstubbed callee shows that callee's
site. Verdicts do not read the field.

What a run compares, and what it cannot see:

- Compared: the outcome; the result registers by the row's letter, fflags, MIE and MPIE, s0-s11 and sp; the RAM,
  scratch, peripheral and PFIC/SysTick windows byte for byte; for each stubbed callee, every call's stub (its index in
  the row, so a call to another stubbed function differs even with equal arguments and returns), its arguments by
  letter, in order, the first 64 calls one by one, every later one through the tail digest, and the count of all.
- Not seen: an unstubbed callee's identity, its arguments, and the order and count of such calls. It runs Creality's code
  and shows only through what it leaves in the compared state; two callees that leave the same state on the drawn
  cases are one to the tool. Net: a unit counts as PROVEN only when qk_units finds each call site of its stock listing
  reached in a row that stubs that site's callee; parity's PTR rows compare the call targets site by site.
- Not seen: argument registers a call does not take; a1 and fa1 onward past the row's result letter; the use of a
  return value except through the compared state. Net: none in qk_diff for a result the row's letter leaves out (the
  row's letter must name it); unused registers carry no behaviour.
- Not seen: writes outside the windows (the run stack, SRAM 0x20011000-0x2001bfff and 0x2001f000-0x2001ffff, flash).
  Net: the windows' choice, which holds Creality's statics and objects and the peripheral registers, the flash
  controller's among them; a write elsewhere has no net.
- Not seen: reads as such (of globals, of unwritten stack, which is zero unless `--stack-fill rand`); peripheral
  registers are plain memory, without read side effects or status bits that move, a `seq@` word's values in turn
  aside. Net: a read counts through its
  effect on the compared state; peripheral behaviour only in the emulation of the whole firmware (`tests/emulator/`).
- Not seen: paths the drawn cases do not reach; time, as ours' instruction count compares with nothing; interrupt state
  past MIE and MPIE. Net: the mutants (a branch no case reaches survives, and qk_units names it); time and interrupts
  only in that emulation.

Per row: `IDENTITY` (stock twice, equal in everything and in its instruction count, or the harness is at fault: exit
2), `EQUAL` or `MISMATCH`, then `MUTANT` lines (ours with a return at its entry, then each branch inverted, every one
expected KILLED; a mutant stops running at its first killing case), and `ROW name PROVEN | MISMATCH | SURVIVOR |
REFUSED | NOTRUN`. Exit 0 every row PROVEN, 1 a MISMATCH or SURVIVOR, else 2 a setup fault, a NOTRUN or REFUSED row.
A unit's verdict over its rows is `tests/firmware/fn_diff/qk_units.py` over its qk_diff outputs; a REFUSED row makes the
unit REFUSED (exit 2) unless a MISMATCH, a NOTRUN row or a label surviving every row decides first.

`--skip-killed-across-rows` (off unless given) skips a mutant in a function's later rows once one row of it killed
the mutant, and prints it there as `MUTANT f#n label: SKIPPED killed in f#r`, neither SURVIVED nor KILLED; the row's
mutant count includes it, its survived count does not, so that row's verdict reads its strength on the labels it ran
only. qk_units counts a skipped label as not run in that row and refuses one whose named row did not kill it, so the
unit's verdict and UNIT line equal those without the option; qk_diff names the option right after its MAP line. It is
for plans that would hold a slot an hour or more; a run without it gives each row's own strength.

`qk_units.py` keeps a unit PROVEN only when every call site of its stock listing also ran into its stubbed callee in
some row; otherwise the unit is `NOT_ALL_SITES_STUBBED` (exit 1), with the missing sites named.
- The sites come from the unit's cut listing (`--listing FUNC=FILE`, llvm-objdump over `[address, address +
  stock_size)`, the cut `qk_rowcheck.sh` reads): each link call (`jal`/`jalr` writing ra) and each direct jump out of
  the range (a tail call). The millicode saves and restores are left out with `--millicode A-B` (motor
  `0x3220-0x3280`).
- The reach comes from each run dir (`--reach DIR`). Every stock R line in its `results.txt` carries `sites=si@ra,...`:
  the stubs called in that case, each with the return address it saw. si indexes the row's stubs in its `plan.txt`
  ROW line: the stubs column, then `code@` fills, then `c` arguments.
- A link call counts when a stub returned to its end and that stub is its callee (for an indirect call, any stub). A
  tail call counts when its callee's stub saw the top level's ra (`0xf0020000`).
- A would-be PROVEN unit without its listing, or with a row whose runs carry no `sites=`, exits 2.
- Limits: unstubbed calls are not recorded, so a site never reached and one reached with its real callee read alike.
  Two tail calls to one callee count together. A stub that returns to an indirect call counts for it, even when it
  was entered by a tail jump from the real callee.

Every qk_diff output opens with `MAP <sha256>`, the sum of the `--map` defsyms file it ran by (`MAP none` without
one). `qk_units.py --landed ELF TABLE` runs `qk_defsyms.sh ELF TABLE` itself, ELF being the variant's landed in-place
build and TABLE its named_diffs table (header only when every unit is landed), and keeps a unit PROVEN only when every
output's MAP is the sum of that list; the UNIT line then names `defsyms D = elf E + table T` (sha256 prefixes). A
would-be PROVEN unit without `--landed`, or with an output that has no MAP line, ran by none or by another list, exits
2 (REFUSED): a list from an older in-place build places names where the landed build no longer does.

A unit the landed build relocates leaves Creality's image, where qk_diff runs, without its code at the landed address,
so a caller's run maps that callee at Creality's address instead. `--moved MAP RELOCATE VARIANT FUNCTIONS` beside
`--landed` accepts outputs whose MAP is the sum of the file MAP when MAP differs from the landed list only in such
callees: each name is in both lists and is the entry of a unit that RELOCATE (`relocate_v2.tsv`) moves for VARIANT (23
or 22), by a row whose target is not `grow` (a grown unit stays at its stock address), and MAP puts it at that unit's
stock address from the variant's function table FUNCTIONS (`firmware/motor/functions.tsv` for 23, `functions_022.tsv` for
22): the address of the unit's one row there, never the hex in its name (022 units carry their 023 names); a unit with
no row or more than one has none. The entry is the only global text symbol (llvm-nm type T or W) of the object
`<unit>.o` beside the landed ELF when it is T at value 0; an object with more than one or none has no entry, and its
data globals are none. The UNIT line then adds `moved callees at stock: NAME=0x<address> (<unit>)` per callee, the
table's address; any other difference stays REFUSED, naming the first such name and why.

After the MAP line (and an OPTION line) qk_diff prints one `TABLE <sha256> <key>...` line per row table in argument
order, naming the keys of that table's rows (numbered per run as before), writes the same lines to `tables.txt` in its
out dir, and refuses one table given twice. qk_units keys every row by (table sum, key): the same key from two distinct
tables joins into one unit, the same sum and key in two files is refused as a duplicate, and after each UNIT line a
`ROWS <unit>: <sum8>:<key> ...` line names every row it judged, `-` as the sum of a run that wrote no TABLE line.

## Running it

Every run starts Renode, which wants a whole CPU core per process, so the tools refuse to start without
`K2_SLOT_HELD=1`: set it when nothing else that is timed runs. Renode runs at `logLevel 3` (errors only): its warnings, such as unmapped accesses of a run that wanders for
its whole budget, flooded the log queue to an out-of-memory stop.

Renode's console thread reads its stdin without end and queues every read. On a stdin at EOF each read returns at
once, so that queue grew with wall time, not with runs: about 36 MB a second over the 15 processes of one fn_0c61e run,
to an `OutOfMemoryException` near 3 GB in the slower ones. `renode_console()` therefore gives Renode a pipe holding
`quit`, read at the prompt a failed script leaves, and then held open; `qk_stdin_selftest.py` proves the peak flat over
a 30 s idle against a DEVNULL mutant and that a failed script still ends Renode.

One Renode process runs at most `--runs-per-renode` runs (4000): the plan is cut at a row or a case, a row
cut inside opens its next part with its `ROW` line again, each process starts with the mutants the last one killed,
and the parts' results are merged into `results.txt` (per process `plan.N.txt`, `results.N.txt`, `state.N.txt`, one
`console.txt`). Each process prints `RENODE N: R results, peak working set B bytes`, the last `RENODE restarts K`.

`qk_diff_selftest.py` checks the tool on a synthetic board (its own image and boards table): rows that must be
PROVEN (among them a stub, `p(4)` over a stack buffer whose neighbours differ, an out-write argument whose earlier
bytes differ, a `k` frame laid out and filled as Creality's, a `k` pointer off the stack by its class, one string at two
addresses, a `code@` recorder, two wild fetches at one address, a stored pointer to ours' copy of Creality's literal; a `k`
pointer past FRAMECAP below the stack top is the harness fault) and rows that must be MISMATCH on a named
field (a0, fa0, fflags, RAM, a peripheral, a hang, a trap, a wild fetch, a pointer to another literal or to a table,
mstatus, and the call log: an argument, plain `p` over those neighbours, `k` over a frame laid out elsewhere and over
one neighbour `p(4)` misses, a string differing past byte 16, a `code@` argument), the exits 0, 1 and 2, a
console with no Renode abort and no nested trap, the literal pointer's bytes in its run's line, and a row run alone
(`trap_mret`) whose mret would restore the last run's mepc if a trap's QingKe level outlived its run. A recorder row
cut over at least three Renode processes, each logging its peak, must give one process's results and verdicts. A read
of an unwritten stack byte must be PROVEN on the zero stack and MISMATCH naming A0 under `--stack-fill rand`, where an
equal read stays PROVEN.
