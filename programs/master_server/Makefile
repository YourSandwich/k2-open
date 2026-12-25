# Builds master-server with the compiler and the libraries of the Linux it runs on, a 32-bit ARM one. build.sh makes
# stock's own words instead, with stock's compiler and libraries, for the comparison.
#   make -C master_server MINI=... KEYS=... OUT=...
# MINI  the folder tests/master_server/headers.sh fills; only mini/ini.h is taken from it
# KEYS  a folder with SystemCmdKeys.h, which SystemCmd/gen_keys.py writes from your own stock image
# OUT   the program is OUT/master-server
# VIDEO empty leaves FFmpeg's three libraries out; then a time-lapse video has no length in the list
# It wants pkg-config, protoc-c and the headers of json-c, protobuf-c, OpenSSL, libjpeg, libpng, JsonCpp, libavformat,
# inotify-tools, libubox and ubus, and the logger of programs/fmtlog/.
OUT ?= out
VIDEO ?= yes
PACKAGES := json-c libprotobuf-c libcrypto libjpeg libpng jsoncpp $(if $(VIDEO),libavformat libavcodec libavutil)
LIBRARIES := $(shell pkg-config --libs $(PACKAGES)) -linotifytools -lfmtlog-wrapper -lubus -lblobmsg_json -lubox -lpthread -lrt -lm -latomic

CPPFLAGS += $(if $(VIDEO),-DSYSTEM_LIBAVFORMAT,-DWITHOUT_LIBAVFORMAT) -Iinclude -I$(KEYS) -idirafter $(MINI) $(shell pkg-config --cflags $(PACKAGES))
# Optimised as stock is: most files not at all, the helpers for size. Some of the first lean on what C leaves open.
plain := -O0 -funwind-tables
small := -Os
flags = $(if $(filter ConfigFile/% utils/% cpp_tool/% SystemCmd/% SystemProto/%,$1),$(small),$(plain)) $(if $(filter Control/EmptyPrintDetect.c,$1),-fwrapv)

sources := $(shell grep '^[A-Za-z]' sources.txt)
object = $(OUT)/$(subst /,_,$(basename $1)).o
objects := $(foreach s,$(sources),$(call object,$s))

$(OUT)/master-server: $(objects)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBRARIES)

define compile
$(call object,$1): $1 | $(OUT)
	$(if $(filter %.cpp,$1),$(CXX) -std=gnu++14 $(CXXFLAGS),$(CC) $(CFLAGS)) $(CPPFLAGS) $(call flags,$1) -I$(dir $1) -MMD -c -o $$@ $$<
endef
define messages
$(call object,$1): $(1:.pb-c.c=.proto) | $(OUT)
	cd $(dir $1) && protoc-c --c_out=$(abspath $(OUT)) $(notdir $(1:.pb-c.c=.proto))
	$(CC) $(CFLAGS) $(CPPFLAGS) $(call flags,$1) -c -o $$@ $(OUT)/$(notdir $1)
endef
$(foreach s,$(sources),$(eval $(call $(if $(filter %.pb-c.c,$s),messages,compile),$s)))

$(OUT):
	mkdir -p $@

-include $(objects:.o=.d)
