#!/bin/sh
# One beep of the buzzer at 4 kHz (docs/hardware.md). audio-server and klippy's spool holder call it by this name.
# usage: beep.sh SECONDS
chip=$(echo /sys/devices/platform/buzzer/pwm/pwmchip*) number=0  # the kernel of kernel/k2plus.dts
[ -d "$chip" ] || chip=/sys/class/pwm/pwmchip0 number=6  # the vendor's
buzzer=$chip/pwm$number
[ -d "$buzzer" ] || echo $number > "$chip/export" || exit 1
echo 250000 > "$buzzer/period" && echo 125000 > "$buzzer/duty_cycle" || exit 1
# a service that is stopped in the middle of a beep must not leave it on
trap 'echo 0 > "$buzzer/enable"' EXIT
trap 'exit 1' INT TERM
echo 1 > "$buzzer/enable"
sleep "$1"
