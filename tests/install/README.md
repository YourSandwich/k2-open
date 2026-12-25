# Try the installer on your PC

This folder runs `install/install.sh` against a copy of the printer's system on your PC: Creality's own `1.1.8.0` from the
image you downloaded, with a writable layer on top as on the printer, and a script in the place of ssh. Nothing leaves your
PC, and nothing needs root.

```bash
tools/stock_image.sh                                        # once
tests/install/install_test.py ~/.cache/k2-open/standin      # a few minutes; the last line counts what passed
```

It puts files in and takes them out again, gives the script every reason to refuse (a print that runs, a hot nozzle, a full
disk, a foreign file), cuts the power after each single write and puts in the USB stick. `whole` behind the folder plays one
case alone, the names of all are in the last lines of [`install_test.py`](install_test.py). With `BUILD=build` in front,
`whole` takes what `./build.sh` has made. The case `newer` wants Creality's `1.1.8.2` image as well and says `NOT RUN`
without it.

**To see what the script says,** use the copy of one case by hand:

```bash
tests/install/install_test.py ~/.cache/k2-open/standin stick
export K2_PRINTER=~/.cache/k2-open/standin/stick K2_BUILD=~/.cache/k2-open/standin/build_stick PATH=$PWD/tests/install:$PATH
install/install.sh 192.0.2.1 look                           # then put, look again, back
```

`192.0.2.1` is an address that belongs to nobody. Open a new terminal before you go to your printer: in this one `ssh` is
the script.

**`install/motors.sh`** has a test of its own on the same copy:

```bash
tests/install/motors_test.py ~/.cache/k2-open/standin_motors          # each step, each reason to refuse, a power cut before each write
tests/install/motors_test.py ~/.cache/k2-open/standin_motors faults   # breaks the scripts line by line, and a case has to notice
```

It takes Creality's firmware with one byte more. With `IMAGE=FILE` in front it takes the one you built.

It looks at the files alone: nothing is started, no board answers and no motor moves.

| File | What it is |
|---|---|
| `install_test.py` | the cases and what each of them has to end in |
| `motors_test.py` | the same for `install/motors.sh` |
| `printer.sh` | one command on the copy |
| `ssh` | stands in the place of ssh, and can lose the connection |
| `world.py` | Moonraker's and Klipper's answers |
