# Contributing

The code here copies firmware `1.1.8.0`, bugs included. People use it to learn how the printer works and to replace one file
at a time, and both need the real behaviour. A repaired or improved version is a project of its own, and you are welcome to
start one from this source.

## What helps most

- **What is not here.** [docs/programs.md](docs/programs.md) lists it with the reason.
  [docs/decompiling.md](docs/decompiling.md) shows how a module was done.
- **A bug in Creality's firmware**, with how to see it. Add it to the list of its part in
  [`notes/issues/`](notes/issues/README.md).
- **A log or a measurement** from a real printer for something that the list has as `read`, so only from the code. Take out
  serial numbers and addresses first.
- **A look at the CFS's bootloader** through the debug port of a spare box (PA13, PA14). It decides whether a box can be saved
  after a broken write.

## Rules for code

- **Do what Creality's file does**, in what it computes, sends, prints and logs. Do not fix a bug, and keep dead code.
  Describe it in `notes/issues/` instead.
- **Keep the names** of classes, methods, attributes, options and commands. The modules use each other's attributes.
- **Do not add error handling** that Creality's file does not have.
- Use the language of the original: Python for the modules, Cython for the move planner, C and C++ for boards and programs.
  The three objects of the C library are in Rust with the same C interface.
- No new dependency. The printer has Python 3.9, NumPy 1.20.1, `cffi`, `pyserial` and `greenlet`.
- If something cannot be the same, add an entry to [klipper/deviations.md](klipper/deviations.md): what Creality does, what
  this does, why, and what stays the same.
- In `klipper/modules/`, do not add or remove lines without need, because the notes point to line numbers.
- A comment says why, in one to three lines. It does not say what the next line does.

## Rules for tests

- Run the comparison of the part you changed, see [docs/testing.md](docs/testing.md), and say in the pull request which ones
  ran.
- Never edit a recording of Creality's file to make a test pass.
- A new test has to fail when you break the line it checks. Try it.
- A test does not depend on the clock, the network or the order of a hash.
- Say what a statement rests on: a run, a line of code, or a guess. Write a guess as a guess.

## What stays out

- **Creality's files:** images, binaries, anything unpacked from them. Everybody gets the image from Creality.
- **Anything that identifies a printer:** serial numbers, MAC and network addresses, keys, Wi-Fi data. Logs and configuration
  files have more of it than you expect.
- **Steps for attacking a printer.** Say what is affected and how to protect it.

## On a printer

- Put your files in with [`install/install.sh`](install/README.md), which can take them out again, and stay next to the
  printer for the first run.
- No `strace`, debugger, packet capture or profiler while something moves, heats or prints. They slow Klipper down on this
  processor, and that has disturbed calibrations and prints.
- Do not flash a board to test something. [Flash the boards](docs/flashing.md) says which boards can take other firmware.

## Commits

One change per commit, in one line: `feat(box): add load, cut and flush`. The types are `feat`, `fix`, `docs`, `refactor`,
`perf`, `test`, `chore` and `style`. Lowercase, below 72 characters.

The licence is GPL-3.0, as Klipper's.
