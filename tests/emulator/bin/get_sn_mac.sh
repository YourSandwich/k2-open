#!/bin/sh
# Harness stand-in for the keybox reader (stock usr/bin/get_sn_mac.sh): a fresh F008 unit, every value a harness
# input. sn and mac have the formats stock checks (14 and 12 hex digits; d03110 is stock's own MAC fallback prefix);
# machine_sn and stress_test answer 0 as stock does without a keybox entry. Stock has no customer_id branch, so that
# parameter fails as it does on a unit.
case $1 in
    model) echo F008 ;;
    board) echo CR0CN240110C10 ;;
    sn) echo F0080000000001 ;;
    mac) echo d03110000001 ;;
    pcba_test|structure_version|machine_sn|stress_test) echo 0 ;;
    *) exit 1 ;;
esac
