#!/bin/bash
# linux/run.sh must fail, and name the module, when one of this repository's modules is missing from the system.
# usage: linux/test_run.sh WORK [MODULE ...]      WORK: a finished linux/build.sh folder; all modules by default
set -euo pipefail
repo=$(realpath -- "$(dirname -- "$0")/..")
work=$(realpath -- "$1")
shift
[ $# -gt 0 ] || set -- box_wrapper filament_rack_wrapper motor_control_wrapper prtouch_v3_wrapper serial_485_wrapper mymovie
# klippy fails before it asks the boards on the bus, so they stay away
export K2_BOOT_RS485='' K2_BOOT_CFS=''
failed=0
for module in "$@"; do
  broken=$(mktemp -d "$work/without-$module.XXXXXX")
  ln -s -- "$work/boards" "$work/emulation" "$work/sources" "$broken/"
  printf 'FROM %s\nRUN rm -- "$(find /usr/share/klipper/klippy -name "%s.*")"\n' "$(< "$work/image")" "$module" |
    podman build --quiet --platform linux/arm/v7 --iidfile "$broken/image" -f - "$broken" > /dev/null
  if verdict=$("$repo/linux/run.sh" "$broken"); then
    echo "FAIL $module: ready without it: $verdict"
    failed=1
  elif [[ $verdict == *"No module named "*"$module"* || $verdict == *"cannot import name '$module'"* ]]; then
    echo "ok   $module: $verdict"
  else
    echo "FAIL $module is not named: $verdict"
    failed=1
  fi
  # --no-prune: the tested system has no name once a second one was built, and would go too
  podman image rm --no-prune "$(< "$broken/image")" > /dev/null
done
exit $failed
