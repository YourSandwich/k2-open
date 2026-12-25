# Sourced by tests/master_server/build.sh. ai_engine and EMdetection were built without optimisation, the others for size.
# -Wall is in stock's build of ai_engine and not in that of EMdetection: it decides the order in which the templates come out.
std=-std=gnu++11 more="-Wno-psabi -Wno-missing-field-initializers -isystem /headers/opencv4 -isystem /headers/ncnn/include/ncnn -isystem /headers/minizip -fmacro-prefix-map=/headers/=$BUILT_IN"
case $s in
  ai_engine/cflags/cflags.c | ../camera/*) std= opt=-O0 more=-Wno-sign-compare ;;
  ai_engine/*) std=-std=gnu++14 opt=-O0 more="$more -isystem /headers/nlohmann-3.10.4-dev -fmacro-prefix-map=/headers/nlohmann-3.10.4-dev/=./3rd-party/ -I ncnn_yolov5" ;;
  EMdetection/*) std=-std=gnu++14 opt=-O0 more="$more -Wno-all -Wno-extra" ;;
  *) opt="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -DNDEBUG -fopenmp" more="$more -isystem /headers/nlohmann-3.11.3 -I ncnn_yolov5" ;;
esac
case $s in ncnn_yolov5/* | ai_engine/* | ../camera/*) pic=-fPIC ;; esac
case $s in
  ai_engine/detector.cpp) more="$more -Wno-format" ;; # stock prints a string object where its text is meant
  yolo_attention/*) more="$more -Wno-sign-compare" ;;
esac
