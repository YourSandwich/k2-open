#!/bin/sh
# Userland hook of tests/emulator's API mode (K2_BOOT_API, tests/emulator/options.md): stock ubusd, device_manager and
# master-server against the klippy already running, its API socket recorded by uds_proxy.py.
# usage: start.sh start | stop  (start returns once the services run and ask.py has its answers; stop snapshots and ends them)
O=/out/userland
ENV="env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin TZ=UTC${K2_BOOT_SCALE_ENV:+ $K2_BOOT_SCALE_ENV}"  # entry.sh, K2_BOOT_SCALE
SERVICES="device_manager master-server"  # the other /etc/init.d/app instances are recorded, not started

procd_open_instance() { procd_env=; procd_command=; }
procd_set_param() { p=$1; shift; eval "procd_$p=\$*"; }
procd_close_instance() { echo "$procd_env|$procd_command" >> /tmp/userland.instances; }

# run an init script's own start_service, then launch the instances it opened that are in $SERVICES
service() {
    : > /tmp/userland.instances
    (. /etc/init.d/$1; start_service) >> $O/start_service.txt 2>&1
    while IFS='|' read -r env command; do
        name=${command%% *}
        name=${name##*/}
        echo "$name: $ENV $env $command" >> $O/instances.txt
        case " $SERVICES " in
            *" $name "*)
                $ENV $env $command > $O/$name.console 2>&1 &
                echo $! >> /tmp/userland.pids ;;
        esac
    done < /tmp/userland.instances
}

case $1 in
start)
    mkdir -p $O /var/run/ubus
    # the keybox stand-in, at the absolute path the services call
    cp /harness/bin/get_sn_mac.sh /usr/bin/get_sn_mac.sh
    if [ "$K2_BOOT_ASK" = print ]; then
        job=/mnt/UDISK/printer_data/gcodes/print_play.gcode
        mkdir -p "${job%/*}" && cp /userland/print_play.gcode $job
        # its first self-test is done; before that a printer refuses to print. The other settings take their defaults
        config=/mnt/UDISK/creality/userdata/config
        mkdir -p $config && echo '{"user_info":{"self_test_sw":0}}' > $config/system_config.json
        /usr/bin/python3 /userland/print_play.py /tmp/klippy_uds 2> $O/print_play.console &
        echo $! > /tmp/userland.play
        until [ -e /tmp/klippy_uds.klippy ] && [ -S /tmp/klippy_uds ]; do kill -0 $! || exit 1; sleep 1; done
    fi
    /usr/bin/python3 /userland/uds_proxy.py /tmp/klippy_uds $O/uds.jsonl &
    echo $! > /tmp/userland.proxy
    until [ -e /tmp/klippy_uds.real ] && [ -S /tmp/klippy_uds ]; do kill -0 $! || exit 1; sleep 1; done
    # procd starts ubusd on the printer
    $ENV /sbin/ubusd > $O/ubusd.console 2>&1 &
    echo $! > /tmp/userland.pids
    until [ -S /var/run/ubus/ubus.sock ]; do kill -0 $! || exit 1; sleep 1; done
    for script in device_manager refresh_device_status app; do service $script; done
    [ -z "$K2_BOOT_ASK" ] || /usr/bin/python3 /userland/ask.py $O/answers.jsonl $job > $O/ask.console 2>&1
    ;;
stop)
    mkdir -p $O/shm
    cp /dev/shm/* $O/shm/
    cat /proc/sysvipc/msg > $O/sysvipc_msg.txt
    # stock stops the services with killall -9 (/etc/init.d/app stop_apps)
    kill -9 $(cat /tmp/userland.pids)
    sleep 1
    tar -cf $O/files.tar -C / mnt/UDISK/creality $(cd / && find tmp -type f ! -name 'userland.*')
    kill $(cat /tmp/userland.proxy /tmp/userland.play 2>/dev/null)
    ;;
esac
