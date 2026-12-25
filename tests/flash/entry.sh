#!/bin/sh
# In-container half of run.sh: S10boot's /var dirs, keybox stand-in, PTY peers, then the command.
mkdir -p /var/lock /var/log /var/run /var/state /var/tmp
chmod 1777 /var/lock
cat > /usr/bin/keybox <<EOF
#!/bin/sh
case \$2 in
    model) echo "model = ${K2_MODEL-F008}" ;;
    board) echo "board = ${K2_BOARD-CR0CN240110C10}" ;;
    struct_ver) [ -z "$K2_STRUCT_VER" ] || echo "struct_ver = $K2_STRUCT_VER" ;;
esac
EOF
[ -d /tmp_in ] && cp -a /tmp_in/. /tmp/
[ -n "$K2_FLASH_FWROOT" ] && [ -d /tmp_in ] && rm -rf /usr/share/klipper/fw && cp -a /tmp_in /usr/share/klipper/fw
for t in mcu_util mcu_util_485; do
    if [ -f /tools/$t ]; then
        cp /tools/$t /usr/bin/$t
    elif [ -e /tools/$t.py ]; then
        cp /tools/$t.py /usr/bin/$t && chmod 755 /usr/bin/$t
    fi
done
if [ -e /stub.tsv ]; then
    mkdir /stubstate
    for t in mcu_util mcu_util_485; do
        cat > /usr/bin/$t <<'EOF'
#!/bin/sh
mode=-; [ -e /stubstate/t ] && mode=t
argv="${0##*/} $*"
echo "$mode $argv" >> /out/calls
while IFS='	' read -r pat code out; do
    case "$mode $argv" in
    $pat)
        [ -z "$out" ] || printf '%b\n' "$out"
        [ $code = 0 ] && case $argv in *" -t") touch /stubstate/t ;; *" -e") rm -f /stubstate/t ;; esac
        exit $code ;;
    esac
done < /stub.tsv
exit 99
EOF
    done
fi

/usr/bin/python3 /harness/peer.py /spec.py /out/peer &
peer=$!
while [ ! -e /out/peer/peer.ready ]; do kill -0 $peer || exit 3; sleep 0.1; done
env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin TZ=UTC \
    ${K2_FLASH_STRACE:+QEMU_LOG=strace QEMU_LOG_FILENAME=/out/strace/%d} "$@" > /out/stdout 2> /out/stderr
echo $? > /out/exit_code
kill $peer
wait $peer
mkdir /out/tmp && cp -a /tmp/. /out/tmp/
