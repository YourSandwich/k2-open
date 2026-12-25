# Sourced by tests/master_server/build.sh: the address of Creality's test server comes out of the user's image.
case " ${srcs[*]} " in *" programs/services/wifi-server//Message/ServerMessage.c "*)
  python3 -I programs/services/wifi-server/gen_address.py "$ROOTFS/usr/bin/wifi-server" "$OUT/WifiServerAddress.h" ;;
esac
