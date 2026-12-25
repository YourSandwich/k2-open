# Reverse engineering notes

You do not need these to use or build anything: start in [docs/](../docs/README.md). They hold the details behind it,
address by address. Each page says first when you need it and where the easy page is.

| Here | What |
|---|---|
| [`protocol/`](protocol) | what each part does, with a source for each statement: bus, boards, modules, `master-server`, `display-server` |
| [`issues/`](issues/README.md) | every bug found, with when it happens and what to do |
| [`boards/`](boards) | one page for each firmware image: chip, memory map, functions |
| `<module>.surface.md` | what a module offers: classes, methods, options, commands |
| `<module>.decode.md` | how it works inside, line by line |
| `userland.md`, `system_update.md`, `mcu_*.md` | Creality's scripts and services, the update, the flashing tools |

## Words in the notes

| Word | Means |
|---|---|
| stock, ours | Creality's original file, and the one in this repository |
| the unit | the printer |
| surface, behaviour | what a module shows from outside, and what it does inside |
| *inference* | a conclusion that nothing shows directly |
| **WALL** | a place where a motor can run into a wall |
| part a to h | the pieces of a long page |
| not decoded | in that note. What is not written stands in [docs/programs.md](../docs/programs.md#what-is-not-written-and-why) |

The recordings that these pages quote are in [`tests/recorded/`](../tests/recorded). Some notes and recordings name files by
the paths they had when they were written.

**Ghidra** takes no project below a folder whose name begins with a dot, so the commands with `analyzeHeadless` write to
`~/k2-notes` and not to `~/.cache`.

**Two versions.** Where a command names `~/k2-firmware/1.1.7.0/rootfs`, the page was read in Creality's `1.1.7.0`.
`tools/stock_image.sh` does not fetch that one, only `1.1.8.0`. With `1.1.8.0` in the path, `cython_tables.py` on
`box_wrapper` and `pbc_schema.py` on the services run as well, but the addresses they print are not those on the
page.
