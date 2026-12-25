#!/bin/sh
# Runs start_service of one of stock's start scripts and prints what procd would start for it: ENVIRONMENT|COMMAND, words split by tabs.
# usage: instances.sh SCRIPT
words() { first=$1; shift; printf '%s' "$first"; for word in "$@"; do printf '\t%s' "$word"; done; }
procd_open_instance() { instance_env='' instance_command=''; }
procd_set_param() {
  kind=$1
  shift
  case $kind in env) instance_env=$(words "$@") ;; command) instance_command=$(words "$@") ;; esac
}
procd_append_param() {
  kind=$1
  shift
  [ "$kind" != command ] || instance_command=$(words "$instance_command" "$@")
}
procd_close_instance() { printf 'instance|%s|%s\n' "$instance_env" "$instance_command"; }
. /lib/functions.sh
. "/etc/init.d/$1"
start_service
