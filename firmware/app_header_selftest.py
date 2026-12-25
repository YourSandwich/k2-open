"""Self-test for app_header.py: the CRC's check value, headers written and checked, one refusal per fault, and each mutant
(a copy of the tool with one change) failing the case named for it. Given images of Creality's
(NAME-VERSION.bin), each has to pass as it is, and to fail with one bit changed in any part of the header or in the code.
usage: python3 -I firmware/app_header_selftest.py [IMAGE...]
Prints a line per failure and a last line; exit 0 pass, 1 fail. GPLv3."""
import contextlib
import importlib.util
import io
import os
import pathlib
import shutil
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("app_header.py")
VERSION, OTHER, LIMIT = "mot2_002_081", "mot2_002_082", 0x2000
FAULTS = {"version": 0x205, "crc": 0x20C, "size": 0x20F, "zeros": 0x21F, "code": 0x7FF}
MUTANTS = {
    "check value": ("^ 0x8005", "^ 0x8004"),
    "written": ("struct.pack(\"<HI\", crc16(image), len(image))", "struct.pack(\"<HI\", crc16(image), LIMIT)"),
    "tagged": ("(version or linked)", "linked"),
    "other version": ("if image[AT:CRC_AT] != version:", "if False:"),
    "fault crc": ("if crc != crc16(", "if False and crc != crc16("),
    "fault code": ("if crc != crc16(", "if False and crc != crc16("),
    "wrong size": ("if size != len(image):", "if False:"),
    "filled zeros": ("if any(image[ZEROS_AT:END]):", "if False:"),
    "no version": ("not all(0x21 <= byte < 0x7F for byte in linked)", "False"),
    "filled twice": ("any(image[CRC_AT:ZEROS_AT])", "False"),
    "short": ("not END <= len(image)", "not 0 <= len(image)"),
    "over limit": ("<= limit or len", "<= limit + 1 or len"),
    "odd length": (" or len(image) % 4", ""),
    "bad version": ("len(text) != CRC_AT - AT or", ""),
    "bad limit": ("limit = 0", "limit = 0x2000"),
    "missing": ("(OSError, BadInput)", "BadInput"),
    "fifo": ("if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):", "if False:"),
}


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def linked(size=0x1000, header=VERSION):
    """What a linker leaves: the version, then an empty header."""
    data = bytearray(i * 7 & 0xFF for i in range(size))
    data[0x200:0x220] = header.encode().ljust(0x20, b"\0")
    return bytes(data)


def flipped(image, at):
    return image[:at] + bytes([image[at] ^ 1]) + image[at + 1:]


class Bench:
    """Runs one tool over files in one folder."""

    def __init__(self, tool, folder):
        self.tool, self.image, self.out = tool, folder / "image.bin", folder / "out.bin"

    def run(self, *argv):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return self.tool.main(["app_header.py", *map(str, argv)])

    def write(self, data, *version, limit=LIMIT):
        """The file written for data, else the exit status."""
        self.image.write_bytes(data)
        return self.run("write", self.image, self.out, limit, *version) or self.out.read_bytes()

    def check(self, data, version=VERSION, limit=LIMIT):
        self.image.write_bytes(data)
        return self.run("check", self.image, limit, version)

    def fifo(self):
        """A good image, but in a pipe that never ends."""
        image, pipe = self.write(linked()), self.image.with_name("fifo")
        os.mkfifo(pipe)
        with open(pipe, "r+b", buffering=0) as f:
            pipe_status = f.write(image) and self.run("check", pipe, LIMIT, VERSION)
        pipe.unlink()
        return pipe_status

    def resized(self):
        """A header in order but for its size, under the CRC, which does not cover it."""
        image = self.write(linked())
        return image[:0x20E] + (0x1004).to_bytes(4, "little") + image[0x212:]


def cases(bench, images):
    """The names of the cases that fail; a case that raises fails."""
    good = linked()
    checks = {
        "check value": lambda: bench.tool.crc16(b"123456789") == 0xFEE8,
        "written": lambda: bench.check(bench.write(good)) == 0,
        "only the header": lambda: bench.write(good)[:0x20C] + bench.write(good)[0x212:] == good[:0x20C] + good[0x212:],
        "tagged": lambda: bench.check(bench.write(good, OTHER), OTHER) == 0,
        "other version": lambda: bench.check(bench.write(good), OTHER) == 1,
        "wrong size": lambda: bench.check(bench.resized()) == 1,
        "filled zeros": lambda: bench.check(bench.write(linked(header=VERSION + "\0" * 19 + "\1"))) == 1,
        "no version": lambda: bench.write(linked(header="")) == 2,
        "filled twice": lambda: bench.write(bench.write(good)) == 2,
        "short": lambda: bench.check(bench.write(good)[:0x21C]) == 2,
        "at limit": lambda: bench.check(bench.write(linked(LIMIT))) == 0,
        "over limit": lambda: bench.check(linked(LIMIT), limit=LIMIT - 1) == 2,
        "odd length": lambda: bench.write(good + b"\0") == 2,
        "bad version": lambda: bench.check(bench.write(good), VERSION[:-1]) == 2,
        "bad limit": lambda: bench.check(bench.write(good), limit="much") == 2,
        "missing": lambda: bench.run("check", bench.image.with_name("none"), LIMIT, VERSION) == 2,
        "fifo": lambda: bench.fifo() == 2,
    }
    for name, at in FAULTS.items():
        checks[f"fault {name}"] = lambda at=at: bench.check(flipped(bench.write(good), at)) == 1
    for path in images:
        data, version = path.read_bytes(), path.stem.rpartition("-")[2]
        checks[f"real {path}"] = lambda d=data, v=version: bench.check(d, v, len(d)) == 0 and all(
            bench.check(flipped(d, at), v, len(d)) == 1 for at in (*FAULTS.values(), len(d) - 1))
    failed = []
    for name, check in checks.items():
        try:
            ok = check()
        except Exception:  # a mutant may crash the tool; that fails the case, it does not stop the test
            ok = False
        if not ok:
            failed.append(name)
    return failed


def main(argv):
    images = [pathlib.Path(name) for name in argv[1:]]
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="app-header-", dir=base))
    try:
        found = [f"the tool fails {name}" for name in cases(Bench(load(TOOL), scratch), images)]
        source = TOOL.read_text(encoding="utf-8")
        for number, (name, (old, new)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                found.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            copy = scratch / f"mutant_{number}.py"
            copy.write_text(source.replace(old, new), encoding="utf-8")
            if name not in cases(Bench(load(copy), scratch), []):
                found.append(f"mutant {name} passes its case")
    finally:
        shutil.rmtree(scratch)
    for line in found:
        print(line)
    print("selftest", "FAIL" if found else "pass", f"({len(MUTANTS)} mutants, {len(images)} real images)")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
