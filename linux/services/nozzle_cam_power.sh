#!/bin/sh
# Switches the power of the nozzle camera, by the name of Creality's script: Klipper and master-server call it around their checks.
# usage: nozzle_cam_power.sh on | off
power=/sys/devices/platform/nozzle-camera-power/state
case ${1:-} in
  on) echo enabled > $power ;;
  off) echo disabled > $power ;;
  *) echo "usage: nozzle_cam_power.sh on | off" >&2; exit 1 ;;
esac
