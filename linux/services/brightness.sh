#!/bin/sh
# The brightness of the touch screen in percent, by the name and with the steps of Creality's script: master-server and the page
# "Settings" call it. usage: brightness.sh [0-100]     without a number it prints the brightness that is set
light=$(echo /sys/class/backlight/*)
[ -e "$light/brightness" ] || { echo "brightness.sh: no light to set" >&2; exit 1; }
most=$(cat "$light/max_brightness")
if [ $# = 0 ]; then
  now=$(cat "$light/brightness")
  if [ "$now" -gt 0 ] && [ "$now" -le $((most / 10)) ]; then echo 10; else echo $(((now * 100 + most / 2) / most)); fi
  exit
fi
case $1 in *[!0-9]* | '') false ;; *) [ "$1" -le 100 ] ;; esac || { echo "usage: brightness.sh [0-100]" >&2; exit 1; }
percent=$1
[ "$percent" = 0 ] || [ "$percent" -ge 10 ] || percent=10  # below that the picture can hardly be seen
echo $((most * percent / 100)) > "$light/brightness"
