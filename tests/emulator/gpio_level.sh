#!/bin/bash
# Set an emulated MCU's input pin to a level during a live run (options.md, "Files of a run"): the Renode monitor
# command goes into the monitor FIFO run.sh holds open for that machine (<run>/<machine>.renode.in; under
# K2_BOOT_PROBE both GD32s share mcu's). It is one write() below PIPE_BUF, so it cannot interleave with run.sh's own
# write to the same FIFO at the end of the run. The level takes effect at the wall-clock moment the monitor reads it.
#   tests/emulator/gpio_level.sh <run_dir> <machine> <port A-G> <pin> <0|1>
set -euo pipefail
RUN=$1 MACHINE=$2 PORT=$3 PIN=$4 LEVEL=$5
FIFO=$RUN/$MACHINE.renode.in
[ -p "$FIFO" ] || FIFO=$RUN/mcu.renode.in
[ -p "$FIFO" ] || { echo "no monitor FIFO for $MACHINE in $RUN" >&2; exit 2; }
case $LEVEL in 0) STATE=false ;; 1) STATE=true ;; *) echo "level must be 0 or 1" >&2; exit 2 ;; esac
python3 - "$FIFO" "mach set \"$MACHINE\"
sysbus.gpioPort$PORT OnGPIO $PIN $STATE
" <<'EOF'
import os, select, sys
data = sys.argv[2].encode()
assert len(data) < select.PIPE_BUF
fd = os.open(sys.argv[1], os.O_WRONLY)
assert os.write(fd, data) == len(data)
os.close(fd)
EOF
