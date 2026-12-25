#!/bin/bash
# materialManager.cpp replay: builds materialmanager_diff.so with stock's compiler line, extracts the box and rack
# pushes from the log K2_P1_LOG names into OUT_DIR, runs stock master-server under qemu-arm-static with the shim
# preloaded (main never runs); exit 0 only when every scenario matches, 5 when the build fails. --mutant ENTRY breaks
# our function of that stock entry. K2_P1_POD and K2_P1_SCOPE name the build container and the qemu scope, for a
# launcher that stops them by name.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
LOG=${K2_P1_LOG:?a master-server.log with CFS and rack pushes}
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
[ -f "$LOG" ] || { echo "no night log at $LOG" >&2; exit 2; }
mkdir -p "$OUT/src" "$OUT/in"
M=programs/master_server/Control/MultiColor
cp "$M"/{materialManager,modifyFile,multiColor}.cpp "$M"/{materialManager,modifyFile,rfidMaterial,condTask,open_contracts}.hpp \
  programs/master_server/include/*.h programs/master_server/include/Json{Get,Set}.hpp \
  tests/master_server/materialmanager_standins/*.hpp \
  tests/master_server/materialmanager_diff.cpp "$OUT/src/"
LC_ALL=C grep -a -F '[GcodeCmdResAnl.c:5763] boxParam : ' "$LOG" | sed 's/^.*boxParam : //' > "$OUT/in/box.txt"
LC_ALL=C grep -a -F '] rackMaterial parse : ' "$LOG" | sed 's/^.*rackMaterial parse : //' > "$OUT/in/rack.txt"
W=
if [ "${2:-}" = --mutant ]; then
  W=-Wno-unused-parameter # a mutant may drop a parameter's only use
  case "${3:-}" in
    0x18433c) f=condTask.hpp edit='s/running = false;\n        notified = false;/running = false;\n        notified = true;/' ;;
    0x184580) f=condTask.hpp edit='s/waitSeconds = seconds;/waitSeconds = seconds + 1;/' ;;
    0x1a0998) f=condTask.hpp edit='s/running = true;/(void)0;/' ;;
    0x1844b8) f=condTask.hpp edit='s/if \(running\) \{/if (!running) {/' ;;
    0x184524) f=condTask.hpp edit='s/condMutex\);\n        notified = true;/condMutex);/' ;;
    0x1a08c0) f=condTask.hpp edit='s/if \(taskInit\(\) != 0\)/if (taskInit() == 0)/' ;;
    0x1a0ab4) f=condTask.hpp edit='s/notified = false;\n        return 0;/return 0;/' ;;
    0x1a0a88) f=condTask.hpp edit='s/return notified; \}/return !notified; }/' ;;
    0x1a0b50) f=materialManager.hpp edit='s/json_object \*json\) : name\(name\), json\(json\)/json_object *json) : name(name), json(nullptr)/' ;;
    0x1a0ba0) f=materialManager.hpp edit='s/json\(json\), data\(data\)/json(nullptr), data(data)/' ;;
    0x1a0bf4) f=materialManager.hpp edit='s/json\(nullptr\), data\(data\)/json(nullptr), data(nullptr)/' ;;
    0x180ca8) f=modifyFile.cpp edit="s/\(char\)i \+ 'A'/(char)i + 'a'/" ;;
    0x181c00) f=modifyFile.cpp edit='s/json_object \*root = json_object_from_file\(FileManagerGetMaterialModifyInfoPath\(\)\);\n    return root;/return nullptr;/' ;;
    0x181c34) f=JsonSet.hpp edit='s/(unsigned int value\)\n\{\n.*json_object_new_int\(value)\)/$1 + 1)/' ;;
    0x181d18) f=materialManager.cpp edit='s/boxlist.loadModifyFile\(\);/(void)0;/' ;;
    0x181f18) f=materialManager.cpp edit='s/taskMap\["rack"\]/taskMap["racks"]/' ;;
    0x181d48) f=materialManager.cpp edit='s/boxlist.parse\(task.json\);/boxlist.parse(nullptr);/' ;;
    0x181d98) f=materialManager.cpp edit='s/boxlist.parseRack\(task.json\);/boxlist.parseRack(nullptr);/' ;;
    0x181de8) f=materialManager.cpp edit='s/boxlist.modify\(task.json\);/boxlist.modify(nullptr);/' ;;
    0x181e38) f=materialManager.cpp edit='s/boxlist.updateTnnMap\(\);\n        updateToFileAddShm\(\);/boxlist.updateTnnMap();/' ;;
    0x181e7c) f=materialManager.cpp edit='s/boxlist.getRackInfo\(\);/(void)0;/' ;;
    0x181eb0) f=materialManager.cpp edit='s/if \(changed\)/if (!changed)/' ;;
    0x182358) f=materialManager.cpp edit='s/logcImpl\(3, "Control\/MultiColor\/materialManager.cpp:53"/logcImpl(2, "Control\/MultiColor\/materialManager.cpp:53"/' ;;
    0x1824f4) f=materialManager.cpp edit='s/taskQueue.push_back\(task\);\n    notify\(\);/taskQueue.push_back(task);/' ;;
    0x182568) f=materialManager.cpp edit='s/boxlist.getSlotInfo\(box, slot, info\)/boxlist.getSlotInfo(box, slot + 1, info)/' ;;
    0x1825b0) f=materialManager.cpp edit='s/MSG_ORIGIN_CONTROLLER, 0x213a\)/MSG_ORIGIN_CONTROLLER, 0x213b)/' ;;
    0x19fec4) f=multiColor.cpp edit='s/multicolorManager.start\(\);/(void)0;/' ;;
    0x19fee0) f=multiColor.cpp edit='s/multiColor.cpp:21"/multiColor.cpp:22"/' ;;
    0x19ffdc) f=multiColor.cpp edit='s/multiColor.cpp:30"/multiColor.cpp:31"/' ;;
    0x1a0120) f=multiColor.cpp edit='s/multiColor.cpp:41"/multiColor.cpp:42"/' ;;
    0x1a022c) f=multiColor.cpp edit='s/request\(path, count\)/request(path, nullptr)/' ;;
    0x1a0264) f=multiColor.cpp edit='s/getSlotInfo\(box, slot, info\)/getSlotInfo(box + 1, slot, info)/' ;;
    0x1a02a8) f=multiColor.cpp edit='s/std::string\("T"\)/std::string("B")/' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  perl -0pi -e "$edit" "$OUT/src/$f"
  if cmp -s "$OUT/src/$f" "$(find programs/master_server -name "$f" | head -1)"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm ${K2_P1_POD:+--name "$K2_P1_POD"} --arch arm --network none --memory 2g --env W="$W" -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
g++-8 -shared -fPIC -std=gnu++14 -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall \
  -Wextra -Werror $W -I . -I /headers -o /w/materialmanager_diff.so materialManager.cpp modifyFile.cpp multiColor.cpp \
  materialmanager_diff.cpp -lpthread -ldl' || { echo "build failed" >&2; exit 5; }
timeout 900 systemd-run --user --scope --quiet --expand-environment=no ${K2_P1_SCOPE:+--unit="$K2_P1_SCOPE"} -p MemoryMax=2G -p MemorySwapMax=0 -- \
  qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/materialmanager_diff.so" -E K2_P1_IN="$OUT/in" ${K2_P1_DUMP:+-E K2_P1_DUMP=1} \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
