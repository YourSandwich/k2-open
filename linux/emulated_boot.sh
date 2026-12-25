#!/bin/bash
# Inside the container of tests/emulator/run.sh (K2_BOOT_SYSTEM): the serial lines, then the system's own start scripts in the
# order a printer runs them. /out/state gets klippy's state; exit 0 only for a whole printer that is ready.
# K2_BOOT_API=<s> keeps it running that long afterwards.
set -uo pipefail
# the first process of a container ignores a TERM it has no trap for
trap 'exit 143' TERM
recorders=()  # by process number: each records one line in /out
# klippy goes first, it would write of dead lines. Then every recorder writes out what it still holds, and its end stands in
# relays.txt as tests/emulator/entry.sh has it. After 20 s one that hangs is left, and tests/emulator/run.sh names it
# shellcheck disable=SC2329  # the trap below calls it
finish() {
  [ -z "${klippy:-}" ] || { disown "$klippy"; kill -KILL "$klippy"; } 2> /dev/null  # disown: bash would report its end
  [ ${#recorders[@]} = 0 ] || kill "${!recorders[@]}" 2> /dev/null
  sleep 20 &
  local limit=$! ended status
  while [ ${#recorders[@]} -gt 0 ]; do
    wait -n -p ended "${!recorders[@]}" "$limit"
    status=$?
    [ "${ended:-$limit}" != "$limit" ] || break
    echo "${recorders[$ended]} exit $status" >> /out/relays.txt
    unset "recorders[$ended]"
  done
}
trap finish EXIT
data=/mnt/UDISK/printer_data
rmdir $data/logs && ln -s /out $data/logs
cp /system/first.gcode $data/gcodes/
[ ! -d /seed-config ] || cp /seed-config/*.cfg $data/config/
# before every print the vendor's klippy measures the bed, which takes more than two hours on the emulated boards
sed -i 's/^forced_leveling: true/forced_leveling: false/' $data/config/printer.cfg
ratio=() slow=()
if [ -n "${K2_BOOT_SCALE:-}" ]; then
  # klippy's clock at the boards' speed, as in tests/emulator/entry.sh
  ratio=(--ratio "$K2_BOOT_PACE")
  slow=(env LD_PRELOAD=/faketime/libfaketime.so.1 FAKETIME="+0.0x$K2_BOOT_PACE" FAKETIME_DONT_FAKE_MONOTONIC=0
    NO_FAKE_STAT=1 FAKE_UTIME=0 FAKETIME_DISABLE_SHM=1)
fi
# both lists of ports are tests/emulator/run.sh's
read -ra bus <<< "${K2_BOOT_RS485_PORTS:-}"
read -ra extruder <<< "${K2_BOOT_EXTRUDER_LINK:-}"
lines=()
# K2_BOOT_BUS_RECORD (tests/emulator/options.md): the motor boards and the CFS box played from an earlier run
for line in rs485 extruder; do
  [ ! -f /bus_record/$line.log ] || { python3 /harness/bus_player.py /dev/played_$line /bus_record/$line.log > /out/played_$line.txt 2>&1 & lines+=($!); }
done
until [ ! -d /bus_record ] || { [ -e /dev/played_rs485 ] && [ -e /dev/played_extruder ]; }; do
  kill -0 "${lines[@]}" || { echo "the played boards did not start" > /out/state; exit 1; }
  sleep 0.2
done
python3 /harness/rs485_bus.py "${ratio[@]}" /dev/ttyS5 /out/rs485 "${bus[@]}" & recorders[$!]=rs485
[ ${#extruder[@]} = 0 ] || { python3 /harness/rs485_bus.py "${ratio[@]}" - /out/extruder "${extruder[@]}" & recorders[$!]=extruder; }
python3 /harness/pty_relay.py /dev/ttyS2.renode /dev/ttyS2 /out/mcu & recorders[$!]=mcu
python3 /harness/pty_relay.py /dev/ttyS3.renode /dev/ttyS3 /out/nozzle_mcu & recorders[$!]=nozzle_mcu
LD_PRELOAD=/shim/libi2c_shim.so K2_I2C_EEPROM=/harness/scenarios/bl24c16f_blank.bin \
  /usr/lib/k2/host-mcu > /out/host-mcu.console 2>&1 & lines+=($!)
for path in /dev/ttyS2 /dev/ttyS3 /dev/ttyS5 /tmp/klipper_host_mcu; do
  until [ -e "$path" ]; do
    kill -0 "${lines[@]}" "${!recorders[@]}" || { echo "a serial line or the host MCU did not start" > /out/state; exit 1; }
    sleep 0.2
  done
done
# tests/emulator/pacer_lag.py takes klippy's start from this file
echo "${slow[*]} /usr/lib/k2/klippy" > /out/command.txt
${K2_SLOT_KLIPPY_CPU:+taskset -c "$K2_SLOT_KLIPPY_CPU"} "${slow[@]}" /usr/lib/k2/klippy > /out/klippy.console 2>&1 &
klippy=$!
/usr/lib/k2/moonraker > /out/moonraker.console 2>&1 &
/usr/lib/k2/web > /out/web.console 2>&1 &
python3 /system/port_relay.py /out/web.sock 4408 &
if [ -x /usr/bin/master-server ]; then  # an image of linux/build.sh --services
  mkdir /out/servers && ln -s /out/servers /mnt/UDISK/creality/userdata/log
  # as on a printer that is in use; a new one begins with the choice of its language
  python3 /system/screen_check.py > /mnt/UDISK/creality/userdata/config/system_config.json
  for name in master-server audio-server; do "${slow[@]}" /usr/lib/k2/$name > "/out/servers/$name.console" 2>&1 & done
  mkfifo /out/touch
  "${slow[@]}" env LD_PRELOAD="/screen/panel.so${K2_BOOT_SCALE:+:/faketime/libfaketime.so.1}" /usr/lib/k2/display-server > /out/servers/display-server.console 2>&1 &
  screen=$!
fi
"${slow[@]}" python3 /system/wait_ready.py /tmp/klippy_uds /out/rs485.log 600 20 > /out/verdict &
wait -n -p first $klippy $!
status=$?
if [ -n "${screen:-}" ] && [ "$first" != $klippy ]; then
  seen=$("${slow[@]}" python3 /system/screen_check.py "$screen" 2>&1) || status=1
  echo "$(< /out/verdict); $seen" > /out/verdict
fi
if [ "$first" = $klippy ]; then
  echo "klippy ended with status $status: $(tail -n 1 /out/klippy.console)" > /out/verdict
  status=1
fi
if [ -n "${K2_BOOT_API:-}" ]; then
  mv /out/verdict /out/state
  sleep "$K2_BOOT_API" &
  wait $!
elif [ $status = 0 ] && [ ! -d /bus_record ]; then
  # the reading first contact of ON_THE_PRINTER.md, which needs the ports for itself. Played boards do not know its questions
  kill $klippy
  wait $klippy
  "${slow[@]}" python3 /usr/lib/k2/first_contact.py > /out/first_contact.txt || status=1
  echo "$(< /out/verdict); klippy stopped, $(grep -c '^ok' /out/first_contact.txt) boards answered first_contact.py" > /out/state
else
  mv /out/verdict /out/state
fi
exit $status
