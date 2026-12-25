#!/bin/sh
# On the printer /etc/hotplug.d/block/91-k2-motors: the USB stick with an empty file named k2-stock, which brings
# Creality's programs back (90-k2-own), does the same for the motors. One long beep: done, switch off and on.
here=/overlay/upper/usr/share/klipper/fw/F008/motor/mot2_023_C30-mot2
if [ "$ACTION" = add ] && [ -e /mnt/exUDISK/k2-stock ] &&
	{ [ -L /etc/rc.d/S12k2-motors ] || [ -e ${here}_900_081.bin ] || [ -c ${here}_002_081.bin ]; }; then
	/usr/bin/k2-motors stock > /tmp/k2-motors.log 2>&1 && beep.sh 3
fi
