#!/bin/sh
# In-container half of run.sh: swaps, silent ttyS5, stock start_service, stock klippy in batch or live mode.
K=/usr/share/klipper/klippy
for f in /swap/*; do
    [ -e "$f" ] || continue
    name=${f##*/}
    case $name in
        *.py) stock=$(find $K -name "${name%.py}.cpython-39.so") ;;
        master-server) stock=/usr/bin/master-server ;;
        lib*.so*) stock=/usr/lib/$name ;;
        *) stock=$(find $K -name "$name") ;;
    esac
    [ "$(echo "$stock" | wc -l)" = 1 ] && [ -e "$stock" ] || { echo "swap $name: no unique stock file" >&2; exit 2; }
    rm "$stock" && cp "$f" "${stock%/*}/$name" && echo "$name replaces $stock" >> /out/swaps.txt
done

# K2_BOOT_BUS_RECORD (options.md): the boards on both lines played from an earlier run
players=
for line in rs485 extruder; do
    [ -f /bus_record/$line.log ] || continue
    /usr/bin/python3 /harness/bus_player.py /dev/played_$line /bus_record/$line.log > /out/played_$line.txt 2>&1 &
    players="$players $!"
    while [ ! -e /dev/played_$line ]; do kill -0 $! || exit 3; sleep 1; done
done
/usr/bin/python3 /harness/rs485_bus.py ${K2_BOOT_SCALE:+--ratio $K2_BOOT_PACE} /dev/ttyS5 /out/rs485 ${K2_BOOT_RS485_PORTS:-} &
rec=$!
procs="rs485:$!"
# nozzle_mcu's transparent UART to the extruder motor: two parties, recorded like the bus
[ -z "$K2_BOOT_EXTRUDER_LINK" ] || { /usr/bin/python3 /harness/rs485_bus.py ${K2_BOOT_SCALE:+--ratio $K2_BOOT_PACE} - /out/extruder $K2_BOOT_EXTRUDER_LINK & rec="$rec $!"; procs="$procs extruder:$!"; }
while [ ! -e /dev/ttyS5 ]; do kill -0 $rec || exit 3; sleep 1; done
# the bus's end: every capture ends, each relay written out before it exits (capture.py), its end next to its origin
end_bus() {
    kill $rec ${host_mcu:-} ${relays:-} $players
    for p in $procs; do
        while wait ${p#*:}; s=$?; kill -0 ${p#*:} 2>/dev/null; do :; done
        echo "${p%:*} exit $s" >> /out/relays.txt
    done
}
# K2_BOOT_485C (options.md): stock's "go to your bootloader" broadcast as /etc/init.d/mcu_update:188 sends it
send_485c() {
    /usr/bin/mcu_util_485 -i /dev/ttyS5 -d /usr/share/klipper/fw/F008 -b 230400 -c > /out/mcu_util_485_c.txt 2>&1
    echo $? > /out/mcu_util_485_c.exit
}
[ "$K2_BOOT_485C" != cold ] || { send_485c; end_bus; exit 0; }
# K2_BOOT_485C=cold_ext: noz0's bootloader request (its dump's 7 B at 0x08001351, send_485c's frame byte for byte), kept
# as written in $1, then on the extruder board's own link $2 as one chunk behind the header its BlockPtyTerminal reads
# (an idle flag, a 16-bit little-endian length), as rs485_bus.py forwards every chunk to a board
send_ext() { printf '\367\377\004\000\013\000\317' > "$1" && { printf '\001\007\000'; cat "$1"; } > "$2"; }
[ "$K2_BOOT_485C" != cold_ext ] || { send_ext /out/mote_frame.bin /dev/mote; end_bus; exit 0; }

procd_open_instance() { :; }
procd_close_instance() { :; }
procd_set_param() { p=$1; shift; eval "procd_$p=\$*"; }
PATH=/harness/bin:$PATH
if [ -n "$K2_BOOT_LIVE" ]; then
    for m in mcu:ttyS2 nozzle_mcu:ttyS3; do
        /usr/bin/python3 /harness/pty_relay.py /dev/${m#*:}.renode /dev/${m#*:} /out/${m%:*} &
        relays="$relays $!"
        procs="$procs ${m%:*}:$!"
    done
    . /etc/init.d/klipper_mcu
    start_service
    mcu_cmd="env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin $procd_env LD_PRELOAD=/shim/libi2c_shim.so"
    mcu_cmd="$mcu_cmd K2_I2C_EEPROM=/harness/scenarios/bl24c16f_blank.bin $procd_command"
    echo "$mcu_cmd" > /out/command_klipper_mcu.txt
    $mcu_cmd > /out/klipper_mcu.txt 2>&1 &
    host_mcu=$!
    while [ ! -e /tmp/klipper_host_mcu ]; do kill -0 $host_mcu || exit 4; sleep 1; done
    # klipper_mcu creates its symlink once at start-up, so the relay can take the stock path
    mv /tmp/klipper_host_mcu /tmp/klipper_host_mcu.real
    /usr/bin/python3 /harness/pty_relay.py /tmp/klipper_host_mcu.real /tmp/klipper_host_mcu /out/rpi &
    relays="$relays $!"
    procs="$procs rpi:$!"
    while [ ! -e /dev/ttyS2 ] || [ ! -e /dev/ttyS3 ] || [ ! -e /tmp/klipper_host_mcu ]; do
        kill -0 $relays || exit 5
        sleep 1
    done
fi
# K2_BOOT_TTYS4=1 (options.md): the unit's /dev/ttyS4, a port stock's mcu_update needs to exist before its board loop
# (/etc/init.d/mcu_update:287); nothing answers on it, and it ends and is waited for with the relays
[ -z "$K2_BOOT_TTYS4" ] || { /usr/bin/python3 /harness/silent_tty.py /dev/ttyS4 /out/ttyS4 & tty4=$!; relays="$relays $tty4"; procs="$procs ttyS4:$tty4"; while [ ! -e /dev/ttyS4 ]; do kill -0 $tty4 || exit 10; sleep 1; done; }
. /etc/init.d/klipper
[ -d /seed-config ] && mkdir -p "$PRINTER_CONFIG_DIR" && cp -p /seed-config/*.cfg "$PRINTER_CONFIG_DIR"/
[ -z "$K2_BOOT_USERDATA" ] || mkdir -p /mnt/UDISK/creality/userdata/box /mnt/UDISK/creality/userdata/config
# K2_BOOT_USERDATA=<dir>: a used unit's userdata config files as it left them (run.sh mounts the dir's config/)
[ ! -d /seed-userdata ] || cp -rp /seed-userdata/. /mnt/UDISK/creality/userdata/config/ ||
    { echo "K2_BOOT_USERDATA: copy into creality/userdata/config failed" >&2; exit 2; }
# K2_BOOT_CFS=filament_acd: the slots' materials (run.sh mounts its scenario's tn_data.json; box_wrapper writes it back,
# so a copy) and the stock material database they are read against, from this rootfs, before box_wrapper loads them
[ ! -f /seed-box/tn_data.json ] || { cp /seed-box/tn_data.json /mnt/UDISK/creality/userdata/box/ &&
    cp /etc/sysConfig/defData/material/F008_material_database.json /mnt/UDISK/creality/userdata/box/material_database.json; }
start_service > /out/start_service.txt 2>&1
# start_service's one background job: stock's klipper_watcher.sh (/etc/init.d/klipper:272), 30 s polling for klippy
watcher=$!
# K2_BOOT_PROCD=1 (options.md): procd's service object for the init scripts run after this first start, which stays the
# harness's own; /var/lock and /var/run as stock's boot makes them (/etc/init.d/boot:157-160)
[ -z "$K2_BOOT_PROCD" ] || { mkdir -p /var/lock /var/run && cp /harness/procd_ubus /usr/sbin/ubus && chmod 755 /usr/sbin/ubus; } || exit 9
cp -rp "$PRINTER_CONFIG_DIR" /out/config

# K2_SLOT_KLIPPY_CPU (options.md, "Your PC"): a second slot's klippy on that host CPU in place of CPU 1, a placement
# only: the mask in stock's taskset is all that changes
if [ "${K2_SLOT_KLIPPY_CPU:-1}" != 1 ]; then
    case $procd_command in "taskset 0x2 "*) ;; *) echo "no stock taskset 0x2 to move: $procd_command" >&2; exit 8 ;; esac
    procd_command="taskset $(printf 0x%x $((1 << K2_SLOT_KLIPPY_CPU))) ${procd_command#taskset 0x2 }"
fi
# K2_BOOT_SCALE: klippy, and in API mode the userland hooks' processes, on a host clock at the pacer's ratio (time.md);
# no spaces in FAKETIME, since these lists are word-split
[ -z "$K2_BOOT_SCALE" ] || export K2_BOOT_SCALE_ENV="LD_PRELOAD=/faketime/libfaketime.so.1 FAKETIME=+0.0x$K2_BOOT_PACE \
FAKETIME_DONT_FAKE_MONOTONIC=0 NO_FAKE_STAT=1 FAKE_UTIME=0 FAKETIME_DISABLE_SHM=1"
envs="PATH=/usr/sbin:/usr/bin:/sbin:/bin TZ=UTC PYTHONHASHSEED=$PYTHONHASHSEED $procd_env ${K2_BOOT_STRACE:+QEMU_STRACE=1}${K2_BOOT_SCALE_ENV:+ $K2_BOOT_SCALE_ENV}"
# start klippy at nice 0 whatever the host gave this shell (ananicy-cpp renices podman to 10)
cmd="nice -n $((0 - $(cut -d' ' -f19 /proc/$$/stat))) ${procd_command/$PY_SCRIPT//harness/launch.py $PY_SCRIPT}"
if [ -n "$K2_BOOT_API" ]; then
    # no -i: klippy reads its own PTY, as stock launches it, so webhooks opens its socket (webhooks.py:113-116)
    envs="$envs K2_BOOT_API=$K2_BOOT_API"
elif [ -n "$K2_BOOT_IDLE" ]; then
    mkfifo /tmp/input.gcode
    (sleep "$K2_BOOT_IDLE"; cat /input.gcode) > /tmp/input.gcode &
    feeder=$!
    cmd="$cmd -i /tmp/input.gcode"
else
    cmd="$cmd -i /input.gcode"
fi
[ -n "$K2_BOOT_LIVE" ] || cmd="$cmd -o /out/mcu -d /dict/mcu.dict -d nozzle_mcu=/dict/nozzle_mcu.dict -d rpi=/dict/rpi.dict"
sh /harness/cpu1_wait.sh || exit 6
sh /harness/pin_helpers.sh $$ $rec $watcher ${feeder:-} ${relays:-} ${host_mcu:-} > /out/helpers.txt || exit 7
echo "env -i $envs $cmd" > /out/command.txt
env -i $envs $cmd > /out/console.txt 2>&1 &
klippy=$!
# K2_BOOT_PROCD=1: this klippy as procd would have it, for the stand-in's stop and list, and procd's pidfile
[ -z "$K2_BOOT_PROCD" ] || { /usr/bin/python3 /harness/procd_standin.py register klipper $klippy /var/run/klippy.pid && echo $klippy > /var/run/klippy.pid; } || exit 9
# a TERM (run.sh stopping the container) ends the run as a finished one: the userland script and the API window stop,
# klippy gets a requested exit, and the end below runs. The shell takes a trap only between commands, so everything that
# lasts runs in the background and is waited for.
trap 'stopping=1; kill ${client:-} ${window:-} 2>/dev/null; [ -n "$K2_BOOT_API" ] || kill -TERM $klippy' TERM
if [ -n "$K2_BOOT_API" ]; then
    until [ -S /tmp/klippy_uds ] || ! kill -0 $klippy 2>/dev/null; do sleep 1; done
    if kill -0 $klippy 2>/dev/null; then
        [ -n "${stopping:-}" ] || [ ! -f /userland/start.sh ] || { sh /userland/start.sh start & client=$!; wait $client; }
        [ -n "${stopping:-}" ] || { sleep "$K2_BOOT_API" & window=$!; wait $window; }
        [ ! -f /userland/start.sh ] || sh /userland/start.sh stop
        kill -TERM $klippy
    fi
fi
# a wait the trap cuts short returns early: wait again until klippy has exited, for its own status
while wait $klippy; status=$?; kill -0 $klippy 2>/dev/null; do :; done
echo $status > /out/exit_code
[ "$K2_BOOT_485C" != warm ] || send_485c
# the decode below reads whole captures
end_bus

# stock rotates the log at UTC midnight (queuelogger.py:26-27) into klippy.log.%Y-%m-%d: every part, in order
for log in "$PRINTER_LOGS_DIR"/klippy.log.* "$PRINTER_LOGS_DIR/klippy.log"; do [ ! -e "$log" ] || cat "$log"; done > /out/klippy.log
# creality/userdata's config and box as klippy left them (maintenance_item.json, a written-back tn_data.json)
for d in config box; do
    [ ! -d /mnt/UDISK/creality/userdata/$d ] || { mkdir -p /out/userdata && cp -rp /mnt/UDISK/creality/userdata/$d /out/userdata/; }
done
# the printer config as klippy left it (CXSAVE_CONFIG rewrites printer.cfg and keeps a dated backup), and
# SHAPER_CALIBRATE's /tmp/calibration_data_<axis>_<date>.csv
cp -rp "$PRINTER_CONFIG_DIR" /out/config_end
for f in /tmp/calibration_data_*.csv; do [ ! -f "$f" ] || { mkdir -p /out/tmp && cp -p "$f" /out/tmp/; }; done
for m in mcu nozzle_mcu rpi; do
    if [ -n "$K2_BOOT_LIVE" ]; then
        $PROG /harness/decode.py /dict/$m.dict /out/$m.tx tx > /out/$m.txt 2>&1
        $PROG /harness/decode.py /dict/$m.dict /out/$m.rx rx > /out/$m.rx.txt 2>&1
    else
        out=/out/mcu; [ $m = mcu ] || out=/out/mcu-$m
        $PROG $K/parsedump.py /dict/$m.dict $out > /out/$m.txt 2>&1
    fi
done
