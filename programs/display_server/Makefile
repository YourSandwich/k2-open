# Builds display-server with the compiler and the libraries of the Linux it runs on, a 32-bit ARM one. build.sh makes stock's
# own bytes instead, with stock's compiler and libraries, for the comparison.
#   make -C programs/display_server LVGL=... DATA=... KEYS=... OUT=...
# LVGL  the folder tests/display_server/headers.sh fills: lvgl/ and lv_drivers/ are taken from it
# DATA  what tests/display_server/stock_data.py writes: the texts, and out of your own stock image pictures, small fonts and three passwords
# KEYS  a folder with SystemCmdKeys.h, which ../master_server/SystemCmd/gen_keys.py writes from the same image
# OUT   the program is OUT/display-server
# It wants pkg-config, protoc-c and the headers of json-c, protobuf-c, OpenSSL, libjpeg, libpng, FreeType and inotify-tools,
# and the logger of programs/fmtlog/.
OUT ?= out
PACKAGES := json-c libprotobuf-c libcrypto libssl libjpeg libpng freetype2
LIBRARIES := $(shell pkg-config --libs $(PACKAGES)) -linotifytools -lfmtlog-wrapper -lpthread -lrt -lm

CPPFLAGS += -DK2_PROGRAM_DISPLAY_SERVER -DLV_CONF_INCLUDE_SIMPLE -DLV_DRV_CONF_INCLUDE_SIMPLE -Iinclude -I../master_server/include \
  -I$(DATA) -I$(KEYS) -I$(LVGL) $(shell pkg-config --cflags $(PACKAGES))
# Optimised as stock is: the pages not at all, the helpers for size. LVGL, which stock does not optimise either, draws faster so.
plain := -O0 -funwind-tables
small := -Os
library := -O2 -w
flags = $(if $(filter ConfigFile/% utils/% SystemCmd/% SystemProto/%,$1),$(small),$(if $(filter $(LVGL)/%,$1),$(library),$(plain)))

listed := $(shell grep -v -e '^\#' -e '^DATA' sources.txt)
lvgl := $(shell find $(LVGL)/lvgl/src $(LVGL)/lvgl/demos -name '*.c' | LC_ALL=C sort)
# a file of the list is here, among the helpers master-server and app-server share, or a driver of LVGL's
found = $(firstword $(wildcard $1 ../master_server/$1 ../app_server/$1 $(LVGL)/$1) $1)
sources := $(filter-out LVGL,$(listed))
object = $(OUT)/$(subst /,_,$(basename $1)).o
objects := $(foreach s,$(sources),$(call object,$s)) $(patsubst $(LVGL)/%.c,$(OUT)/%.o,$(lvgl))
data := $(patsubst $(DATA)/%.S,$(OUT)/%.o,$(wildcard $(DATA)/*.S))

$(OUT)/display-server: $(objects) $(data)
	$(CXX) $(LDFLAGS) -no-pie -o $@ $^ $(LIBRARIES)

define compile
$(call object,$1): $(call found,$1) | $(OUT)
	$(if $(filter %.cpp,$1),$(CXX) -std=gnu++14 $(CXXFLAGS),$(CC) $(CFLAGS)) $(CPPFLAGS) $(call flags,$(if $(filter lv_drivers/%,$1),$(LVGL)/)$1) -fno-pie -MMD -c -o $$@ $$<
endef
define messages
$(call object,$1): $(patsubst %.pb-c.c,%.proto,$(firstword $(wildcard $(1:.pb-c.c=.proto) ../master_server/$(1:.pb-c.c=.proto)))) | $(OUT)
	cd $$(<D) && protoc-c --c_out=$(abspath $(OUT)) $$(<F)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(call flags,$1) -fno-pie -c -o $$@ $(OUT)/$(notdir $1)
endef
$(foreach s,$(sources),$(eval $(call $(if $(filter %.pb-c.c,$s),messages,compile),$s)))

$(OUT)/lvgl/%.o: $(LVGL)/lvgl/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(library) -fno-pie -c -o $@ $<

$(OUT)/%.o: $(DATA)/%.S | $(OUT)
	$(CC) -c -o $@ $<

$(OUT):
	mkdir -p $@

-include $(objects:.o=.d)
