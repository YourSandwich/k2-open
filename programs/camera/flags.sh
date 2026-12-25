# Sourced by tests/master_server/build.sh. No unwind tables but those that exceptions need, as stock's .ARM.exidx shows.
opt=-O0 pic=-fPIC more="-I common -I /src/programs/services/libCrLog -Wno-unused-result -Wno-format-overflow"
case $s in
  ai_capture/decode_h264.c) more="$more -fmacro-prefix-map=ai_capture/include/=$BUILT_IN" ;;
  cam_app/allwinner_video.cpp) more="$more -fpermissive -Wno-error" ;; # its gotos jump over the making of an object, which has no -W option
  libdelivery/*) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2" more="-I libdelivery -I libdelivery/include -Wno-unused-result" ;;
  webrtc/*)
    more="-I webrtc -I libdelivery/include -I /src/programs/services/libCrLog"
    for h in glib libnice/agent libnice libsrtp/include libsrtp/crypto/include media-server/librtp/include cJSON libwebsockets/include \
      libpeer/src libpeer/examples/video_on_demand; do more="$more -isystem /headers/webrtc/$h"; done
    case $s in
      webrtc/signaling_*) # built with libpeer, by its full path
        opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2" pic=-fno-pie more="$more -fmacro-prefix-map=webrtc/=$BUILT_IN -Wno-unused-result" ;;
      *) more="$more -fmacro-prefix-map=webrtc/=" ;;
    esac ;;
  cam_util/cam_util.c | cam_util/error.c | cam_util/hid_ota.c) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2" pic=-fno-pie ;;
  cam_util/*) pic=-fno-pie ;;
esac
