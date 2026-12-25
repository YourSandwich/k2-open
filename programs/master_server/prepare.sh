# Sourced by tests/master_server/build.sh: the two keys of SystemCmd.c come out of the user's image.
case " ${srcs[*]} " in *" programs/master_server//SystemCmd/SystemCmd.c "*)
  python3 -I programs/master_server/SystemCmd/gen_keys.py "$ROOTFS/usr/bin/master-server" "$OUT/SystemCmdKeys.h" ;;
esac
