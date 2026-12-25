#!/bin/sh
# Wait until this container may run on klippy's CPU: CPU 1, where stock's `taskset 0x2` pins it
# (/etc/init.d/klipper:268), or a second slot's K2_SLOT_KLIPPY_CPU, the mask entry.sh puts in that taskset (options.md,
# "Your PC"). On a host that keeps that CPU for its own set of cores, the container reaches it only once it has been
# moved there, up to a second after it starts, and taskset fails outright before that. The probe is the same call in a
# child, so this shell's own affinity stays as it was. Exit 1 after 100 tries 0.1 s apart.
cpu=${K2_SLOT_KLIPPY_CPU:-1}
mask=$(printf 0x%x $((1 << cpu)))
tries=0
until taskset "$mask" true 2>/dev/null; do
    tries=$((tries + 1))
    [ $tries -lt 100 ] || {
        echo "CPU $cpu not allowed after $tries tries: nothing has moved the container onto it" >&2
        exit 1
    }
    sleep 0.1
done
