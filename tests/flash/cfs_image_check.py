"""Let Creality's updater, /etc/init.d/mcu_update in its own system, write the CFS image built here to a modelled box,
leave it there at the next start, and write Creality's image back. The box reports the version of an image whose header is
right, as the bootloaders do that were read; the box's own never was (firmware/cfs/image/README.md). No hardware.

usage: cfs_image_check.py IMAGE NEW_FOLDER   (IMAGE: cfs0.bin of firmware/cfs/image/build.sh)
NEW_FOLDER keeps the runs, with both images in them. Prints a line per case; exit 0 all as wanted, 1 one is not. GPLv3."""
import concurrent.futures
import importlib
import os
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "firmware")]
import devices

app_header = importlib.import_module("app_header")
FIRMWARE = pathlib.Path(os.environ.get("K2_ROOTFS", pathlib.Path.home() / "k2-firmware/1.1.8.0/rootfs"),
                        "usr/share/klipper/fw")
BOARD, THEIRS, OURS, RAISED = "cfs0_050_G32", "cfs0_000_153", "cfs0_900_000", "cfs0_999_999"
ADDRESS = 1


class Box(devices.Node):
    """The updater's side of a box's bootloader, with the image it holds."""

    def __init__(self, image):
        self.image, self.writes = image, 0
        super().__init__(1, f"{8:024x}", self.report(), addr=ADDRESS, script={"loader": [None]})

    def report(self):
        """The board, and the version of an image with a right header."""
        version = self.image[app_header.AT:app_header.CRC_AT]
        whole = len(self.image) >= app_header.END and not app_header.problems(self.image, version)
        return f"{BOARD}-{version.decode('ascii') if whole else ''}"

    def act(self, step, data):
        if step == "len":
            self.image, self.writes = b"", self.writes + 1
        elif step == "data":
            self.image += data
        return super().act(step, data)

    def settings(self):
        return {"type": self.type, "uniid": self.uniid.hex(), "version": self.version.decode(), "addr": ADDRESS,
                "script": {"loader": [None]}}


def firmware_tree(folder, version, image, asked):
    """Creality's firmware folder with one image for the board, and version.json asking for a version."""
    shutil.copytree(FIRMWARE / "F008", folder / "F008")
    shutil.copytree(FIRMWARE / "cfs", folder / "cfs")
    (folder / f"cfs/{BOARD}-{THEIRS}.bin").unlink()
    (folder / f"cfs/{BOARD}-{version}.bin").write_bytes(image)
    versions = folder / "cfs/version.json"
    versions.write_text(versions.read_text(encoding="ascii").replace(THEIRS, asked), encoding="ascii")


def start(out, held, version, image, asked):
    """One start of the printer with that firmware folder: the box afterwards, and the updater's log."""
    out.mkdir()
    firmware_tree(out / "fw", version, image, asked)
    box = Box(held)
    peers = {"mcu0": {"version": "mcu0_140_G32-mcu0_022_000"}, "noz0": {"version": "noz0_130_G30-noz0_021_000"},
             "extruder": {"version": "mot2_022_C30-mot2_002_081"}, "bus": {"nodes": [box.settings()]}}
    settings = {"K2_FLASH_TMP": str(out / "fw"), "K2_FLASH_FWROOT": "1", "K2_FLASH_PEER": repr(peers)}
    subprocess.run([HERE / "run.sh", out / "run", HERE / "specs/printer.py", "/etc/init.d/mcu_update", "start"],
                   check=True, env={**os.environ, **settings})
    bus = devices.Rs485Bus([])
    bus.nodes.append(box)
    bus((out / "run/peer/ttyS5.rx").read_bytes())
    return box, (out / "run/tmp/mcu_update.log").read_text(encoding="utf-8", errors="replace")


def problems(box, log, writes, image, done):
    """What is not as wanted after a start, one text each."""
    found = []
    if box.writes != writes:
        found.append(f"{box.writes} writes, not {writes}")
    if box.image != image:
        found.append(f"the box holds {len(box.image)} bytes that are not the image")
    if f"addr [{ADDRESS:02d}] dev [cfs], update: {done}" not in log:
        found.append(f"the log does not say 'update: {done}'")
    return found


def main(argv):
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    ours, out = pathlib.Path(argv[1]).read_bytes(), pathlib.Path(argv[2]).resolve()
    theirs = (FIRMWARE / f"cfs/{BOARD}-{THEIRS}.bin").read_bytes()
    out.mkdir(parents=True)
    # name: what the box holds; version and image in the folder, version asked for; writes, image then, the log's word
    cases = {
        "ours over Creality's": (theirs, (OURS, ours, OURS), (1, ours, "ok")),
        "ours stays at the next start": (ours, (OURS, ours, OURS), (0, ours, "done")),
        "ours into a box without an app": (b"", (OURS, ours, OURS), (1, ours, "ok")),
        "Creality's back over ours": (ours, (THEIRS, theirs, RAISED), (1, theirs, "ok")),
        "Creality's stays": (theirs, (THEIRS, theirs, THEIRS), (0, theirs, "done")),
    }
    with concurrent.futures.ThreadPoolExecutor(len(cases)) as pool:
        runs = {name: pool.submit(start, out / str(number), held, *folder)
                for number, (name, (held, folder, _)) in enumerate(cases.items())}
    failed = 0
    for name, (_, _, wanted) in cases.items():
        box, log = runs[name].result()
        found = problems(box, log, *wanted)
        failed += bool(found)
        print(f"{'FAIL' if found else 'ok  '} {name}: {box.writes} writes, the box reports {box.report()}"
              f"{'; ' + '; '.join(found) if found else ''}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
