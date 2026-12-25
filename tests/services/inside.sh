#!/bin/sh
# Inside stock's root filesystem, in a container that start_diff.sh throws away: one service with its stand-ins and its peer.
# usage: inside.sh PROGRAM      leaves in /out: raw.log, messages, raw.commands, stdout, and in trace/ the system calls of each process
# A program with a scene of its own in play/ has no such log and no stdout: the scene writes all it sees into messages, and
# that of app-server the log into raw.lines.
program=$1
# A host with AppArmor may hold some to its own profile, wpa_supplicant's for one: that stand-in then writes nothing, on both sides.
# shellcheck disable=SC2016 # the stand-in expands them
stand_in() { # it writes its command line down, and stays when it plays a service that Monitor looks for
  mkdir -p "${1%/*}"
  rm -f "$1"
  printf '#!/bin/sh\necho "$0 $*" >> /out/raw.commands\n%s\n' "$2" > "$1"
  chmod 755 "$1"
}
mkdir -p /tmp /var/run /mnt/UDISK /out/trace
: > /out/raw.commands
place=/usr/bin/$program
[ -f "$place" ] || place=/sbin/$program
rm -f "$place"
cp /program "$place"
chmod 755 "$place"
if [ -f "/harness/play/$program.py" ]; then exec /usr/bin/python3 "/harness/play/$program.py"; fi
for name in beep.sh aplay report.sh mcu_reset.sh ping wpa_cli wpa_supplicant wpa_passphrase udhcpc; do
  for folder in bin sbin usr/bin usr/sbin; do
    [ ! -e "/$folder/$name" ] || stand_in "/$folder/$name" 'exit 0'
  done
done
for name in webrtc dropbear mcu_update klipper; do stand_in "/etc/init.d/$name" 'exit 0'; done
stand_in /etc/ota_bin/local_ota_update.sh 'exit 0'
for name in master-server wifi-server audio-server app-server display-server upgrade-server web-server webrtc webrtc_local log_main; do
  [ "$name" = "$program" ] || stand_in "/usr/bin/$name" 'sleep 600'
done
QEMU_STRACE=1 QEMU_LOG_FILENAME=/out/trace/%d "$place" > /out/stdout 2>&1 &
/usr/bin/python3 /harness/peer.py "$program" $! /out/messages
rc=$?
cat "/mnt/UDISK/creality/userdata/log/$program"* > /out/raw.log
exit $rc
