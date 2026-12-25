# Builds the camera programs with the compiler and the libraries of the Linux they run on, a 32-bit ARM one. build.sh makes stock's own
# bytes instead, with stock's compiler and libraries, for the comparison.
#   make -C programs/camera WEBRTC=... OUT=...
# WEBRTC the folder webrtc/ that headers.sh fills: libpeer, the RTP library of media-server, httpserver.h
# OUT    gets cam_app, cam_sub_app, capture and webrtc_local; what stock has in libdelivery, libshm and libCrLog lies in each
# It wants pkg-config, the headers of json-c, GLib, libnice, libsrtp2, OpenSSL, libwebsockets and cJSON, and the logger of programs/fmtlog/.
OUT ?= out
PACKAGES := glib-2.0 gobject-2.0 nice libsrtp2 libssl libcrypto libwebsockets libcjson

logger := ../services/libCrLog/CrLog.c ../services/libCrLog/CrPthread.c
delivery := $(wildcard libdelivery/deliveryOperation/*.cpp libdelivery/deliveryStation/*.cpp libdelivery/localData/*.cpp libdelivery/timer/*.cpp) \
  libdelivery/localSocket/localSocket.cpp libdelivery/localSocket/localServer.cpp
peer := $(filter-out %_test.c,$(wildcard $(WEBRTC)/libpeer/src/*.c)) $(WEBRTC)/libpeer/examples/video_on_demand/h264_parser.c
rtp := $(wildcard $(WEBRTC)/media-server/librtp/payload/*.c) $(addprefix $(WEBRTC)/media-server/librtp/source/,rtp-packet.c rtp-profile.c)

programs := cam_app cam_sub_app capture webrtc_local
cam_app := $(wildcard cam_app/*.c*) common/cam_support.c common/local_socket.c common/ai_image.c libshm/shm.c $(logger) $(delivery)
cam_sub_app := cam_sub_app/allwinner_sub_video.c common/cam_support.c common/ai_image.c libshm/shm.c $(logger)
capture := capture/capture.c libshm/shm.c
webrtc_local := webrtc/webrtc_video_local.cpp webrtc/h264_packetizer.c webrtc/signaling_mqtt.c webrtc/signaling_websockets.c \
  common/local_socket.c $(peer) $(rtp) $(logger) $(delivery)
$(addprefix $(OUT)/,cam_app cam_sub_app capture): LIBRARIES := $(shell pkg-config --libs json-c)
$(OUT)/webrtc_local: LIBRARIES := $(shell pkg-config --libs json-c $(PACKAGES))

own := -Iinclude -Icommon -I../services/libCrLog -Ilibdelivery -Ilibdelivery/include -I../master_server/include $(shell pkg-config --cflags json-c)
fetched := $(addprefix -isystem $(WEBRTC)/,media-server/librtp/include media-server/librtp/payload httpserver libpeer/src \
  libpeer/examples/video_on_demand) $(shell pkg-config --cflags $(PACKAGES)) -I$(shell pkg-config --variable=includedir libsrtp2)/srtp2
# Optimised as stock is: the programs' own files not at all. GLib's newer headers do not stand the extern "C" of webrtc_video_local.cpp.
flags = $(if $(filter $(WEBRTC)/%,$1),-Os -w -Iwebrtc $(own) $(fetched),$(if $(filter webrtc/%,$1),-O0 $(if $(filter %.cpp,$1),-include nice/agent.h) -Iwebrtc $(own) $(fetched),\
  $(if $(filter libdelivery/% ../services/%,$1),-Os,-O0 -DSTATION_FIRST) $(own)))
object = $(OUT)/$(subst /,_,$(basename $(patsubst $(WEBRTC)/%,%,$(patsubst ../%,%,$1)))).o
sources := $(sort $(foreach p,$(programs),$($p)))

all: $(addprefix $(OUT)/,$(programs))

define link
$(OUT)/$1: $(foreach s,$($1),$(call object,$s))
	$(CXX) $(LDFLAGS) -o $$@ $$^ $$(LIBRARIES) -lfmtlog-wrapper -lpthread -lrt -lm
endef
$(foreach p,$(programs),$(eval $(call link,$p)))

define compile
$(call object,$1): $1 | $(OUT)
	$(if $(filter %.cpp,$1),$(CXX) -std=gnu++17 $(CXXFLAGS),$(CC) $(CFLAGS)) $(CPPFLAGS) $(call flags,$1) -MMD -c -o $$@ $$<
endef
$(foreach s,$(sources),$(eval $(call compile,$s)))

$(OUT):
	mkdir -p $@

.PHONY: all
-include $(foreach s,$(sources),$(patsubst %.o,%.d,$(call object,$s)))
