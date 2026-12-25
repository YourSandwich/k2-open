"""Print the part of the CFS image's linker script that puts the application's data at the addresses it has in Creality's
image: the RAM rows of functions*.tsv. An object our C defines gets its place there; one it only declares (a thread, a
stack) gets the address alone. The kernel's own data goes behind all of it. GPLv3.

usage: ram_layout.py FIRMWARE_CFS DEFINED > ram.ld   (DEFINED: a file with the names our objects define)
exit 0 printed, 2 bad input"""
import pathlib
import sys

RAM, ZEROED, END = 0x20000000, 0x20000BC4, 0x20006EE8  # Creality's data with start values, without, the end of both


def ram_rows(board):
    """[(address, name)] of every table; NAME#SET is no row of its own."""
    rows = set()
    for table in sorted(board.glob("functions*.tsv")):
        for line in table.read_text(encoding="utf-8").splitlines()[1:]:
            name, address = line.split("\t")[:2]
            if "#" not in name and RAM <= int(address, 16) < END:
                rows.add((int(address, 16), name))
    return sorted(rows)


def section(head, start, end, name, objects):
    lines = [f"{head} {{", f"    {name}_start = .;"]
    lines += [f"    . = {at:#x}; KEEP(*(.data.{o} .bss.{o}))" for at, o in objects if start <= at < end]
    return [*lines, f"    . = {end:#x}; {name}_end = .;", "} > RAM"]


def script(rows, defined):
    placed = [row for row in rows if row[1] in defined]
    lines = [f"{name} = {at:#x};" for at, name in rows if name not in defined]
    lines += section(f".appdata {RAM:#x} :", RAM, ZEROED, "app_data", placed)
    lines[-1] += " AT > FLASH"
    lines += section(f".appbss {ZEROED:#x} (NOLOAD) :", ZEROED, END, "app_bss", placed)
    lines += [f'ASSERT({name} == {at:#x}, "{name} is not at its address")' for at, name in placed]
    return "\n".join(lines)


def main(argv):
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        print(script(ram_rows(pathlib.Path(argv[1])), set(pathlib.Path(argv[2]).read_text(encoding="ascii").split())))
    except (OSError, ValueError) as error:
        print(f"ram_layout.py: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
