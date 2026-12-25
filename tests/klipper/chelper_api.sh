#!/bin/bash
# Static API check of klipper/chelper/src against the stock headers and cdef, on the stock interpreter.
set -euo pipefail
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
podman run --rm --network none -v "$PWD/tests/klipper/chelper_api.py":/t.py:ro -v "$PWD/klipper/chelper/src":/src:ro \
  --rootfs "$ROOTFS:O" /usr/bin/python3 -B /t.py | command grep -v 'GCC compiler not found'
