#!/bin/sh
# The motor program built here stays on the four motors. On the printer this is /etc/init.d/k2-motors with two links.
# S12k2-motors, before Creality's updater: lays the folder with that program over the updater's, in memory, and only when
# everything is as it was put. Else Creality's own is there and the updater writes that. Each such start leaves the mark
# `trying`; the start that still finds it goes back to Creality's for good. S99k2-motors: the mark goes once Klipper has
# heard all four motors. procd reads a script's first lines for the scripts it has to wait for: this one
# names none. K2_ROOT is the offline test's prefix.
trap '' HUP PIPE
r=${K2_ROOT:-}
link=$r/etc/rc.d/S12k2-motors
kit=$r/usr/share/k2-motors
log=$kit/log
trying=$kit/trying
fw=$r/usr/share/klipper/fw/F008/motor
began=$r/tmp/mcu_update.log  # the updater's first line in a start makes it
others='mot0_021_C30-mot2_002_081.bin mot0_023_C30-mot2_002_081.bin mot1_023_C30-mot2_002_081.bin'
theirs=mot2_023_C30-mot2_002_081.bin
ours=mot2_023_C30-mot2_900_081.bin
theirs_sum=92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826
ours_sum=0f12a6bdb89a8654723e73710f87b0fdfedaddd589c988315d7134c73b035f04
system_sum=c1edec18d004e6f6810c4f9caa1ca8e79b662050efaef731b913203be42410d5

say() { echo "$(cut -d ' ' -f 1 "$r/proc/uptime") s: $1" >> "$log"; }
names() { ls -A "$1" | tr '\n' ' '; }
sums() { for name in $others; do echo "$theirs_sum  $1/$name"; done; echo "$3  $1/$2"; }
# for good: the link goes first, whatever comes after it
out() {
  rm -f "$link"
  say "$1: Creality's program from this start on"
  sync
  exit 0
}
lay() {
  [ ! -e "$log" ] || mv -f "$log" "$log.1"
  say 'a start with the motor program from here begins'
  [ ! -e "$trying" ] || out 'in the start before, Klipper did not hear all motors, or it was switched off too early'
  echo > "$trying"
  sync
  [ -e "$trying" ] || out 'no mark could be written'
  [ "$(names "$kit/motor")" = "$others $ours " ] || out "the folder holds: $(names "$kit/motor")"
  sums "$kit/motor" "$ours" "$ours_sum" | sha256sum -c - >> "$log" 2>&1 || out 'a file of the folder is off its sum'
  [ "$(names "$fw")" = "$others $theirs " ] || out "Creality's motor folder holds: $(names "$fw")"
  sums "$fw" "$theirs" "$theirs_sum" | sha256sum -c - >> "$log" 2>&1 || out "one of Creality's motor files is another"
  echo "$system_sum  $r/etc/openwrt_release" | sha256sum -c - >> "$log" 2>&1 || out 'another system than 1.1.8.0'
  if [ ! -e "$began" ]; then
    mount -o bind "$kit/motor" "$fw" || out 'the mount failed'
    # without the updater's first line it cannot have looked into the folder before that one lay there
    if [ ! -e "$began" ]; then
      say 'the one from here is laid over until the power goes'
      sync
      exit 0
    fi
    if ! umount "$fw"; then
      say 'the updater was faster, and the one from here stays laid over until the power goes'
      sync
      exit 0
    fi
  fi
  rm -f "$trying"
  say "the updater was faster: Creality's program in this start, the one from here again in the next"
  sync
}
# 15 minutes at most; k2-motors says when there is nothing more to wait for
wait_for_klipper() {
  n=0
  until sleep 10 && "$r/usr/bin/k2-motors" settle; do
    n=$((n + 1))
    [ "$n" -lt 90 ] || break
  done
}
case ${0##*/}:${1:-} in
  S12k2-motors:boot) lay ;;
  S99k2-motors:boot) wait_for_klipper < /dev/null > /dev/null 2>&1 & ;;
esac
