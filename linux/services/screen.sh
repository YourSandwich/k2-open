#!/bin/sh
# Switches the light of the touch screen, by the name of Creality's script: display-server calls it when nobody has touched the
# screen for a while, and at the next touch. usage: screen.sh on | off
light=$(echo /sys/class/backlight/*)
[ -e "$light/bl_power" ] || { echo "screen.sh: no light to switch" >&2; exit 1; }
case ${1:-} in
  on) echo 0 > "$light/bl_power" ;;
  off) echo 4 > "$light/bl_power" ;;
  *) echo "usage: screen.sh on | off" >&2; exit 1 ;;
esac
