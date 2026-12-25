#!/bin/sh
# Runs in stock's root filesystem, for pictures_diff.sh: each case of /pictures/cases whose name starts with $1. What a program prints
# and what it leaves in the user's folder go to /out/CASE.
mkdir -p /mnt/UDISK
: > /out/cases
while IFS='	' read -r name command shows; do
  case $name in "$1"*) ;; *) continue ;; esac
  printf '%s\t%s\t%s\n' "$name" "$command" "$shows" >> /out/cases
  rm -rf /mnt/UDISK/* /usr/lib/yolov5/config/* "/out/$name"
  mkdir -p "/out/$name"
  cp -R /pictures/common/. "/pictures/$name/." /
  LD_PRELOAD=/capture.so $command > "/out/$name/console" 2>&1 < /dev/null
  echo "exit $?" >> "/out/$name/console"
  cp -R /mnt/UDISK "/out/$name/files"
done < /pictures/cases
