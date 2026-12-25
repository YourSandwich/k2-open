#!/bin/sh
# Give klippy its core to itself: every thread of the processes named (entry.sh and the bus, relays, host MCU, stock
# watcher and input feeder it started) onto the CPUs they may use, within the slot's K2_SLOT_CPUS where run.sh passes
# it, less klippy's core (its CPU's thread_siblings): CPU 1 as stock's `taskset 0x2` (/etc/init.d/klipper:268), or
# K2_SLOT_KLIPPY_CPU (options.md, "Your PC"). Run after cpu1_wait.sh, before klippy; later children inherit the mask.
# busybox's taskset has no -a: a thread at a time, passes until one changes nothing, a thread gone skipped. Exit 1 when
# no CPU is left, a thread refuses or a third pass still changes one; prints the mask. usage: pin_helpers.sh PID...

# cat, not read: under qemu-user busybox's read gets nothing from this sysfs file
core=$(cat "/sys/devices/system/cpu/cpu${K2_SLOT_KLIPPY_CPU:-1}/topology/thread_siblings") || exit 1
own=$(taskset -p $$) || exit 1
slot=-1
for part in $(echo "${K2_SLOT_CPUS:-}" | tr , ' '); do
    [ "$slot" != -1 ] || slot=0
    cpu=${part%-*}
    while [ "$cpu" -le "${part#*-}" ]; do slot=$((slot | 1 << cpu)); cpu=$((cpu + 1)); done
done
mask=$(printf %x $((0x${own##*: } & slot & ~0x$(echo "$core" | tr -d ,))))
[ "$mask" != 0 ] || {
    echo "no CPU but CPU ${K2_SLOT_KLIPPY_CPU:-1}'s core: ${own##*: }${K2_SLOT_CPUS:+ in $K2_SLOT_CPUS}" >&2
    exit 1
}

pass() {
    changed=
    for p; do
        for t in "/proc/$p/task/"*; do
            t=${t##*/}
            now=$(taskset -p "$t" 2>/dev/null) || continue
            [ $((0x${now##*: })) = $((0x$mask)) ] && continue
            taskset -p "$mask" "$t" > /dev/null 2>&1 && changed=1 && continue
            [ -d "/proc/$p/task/$t" ] || continue
            echo "thread $t of $p refuses mask $mask" >&2
            exit 1
        done
    done
    [ -n "$changed" ]
}

n=0
while pass "$@"; do
    n=$((n + 1))
    [ $n -lt 3 ] || { echo "threads still moving after $n passes" >&2; exit 1; }
done
echo "helpers 0x$mask passes $n"
