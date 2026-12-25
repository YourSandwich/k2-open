"""Pins time.strftime()'s default time to K2_VERSION_TIME (YYYYmmdd_HHMMSS, from the board's .board file), the stamp
in stock's dictionary version (scripts/buildcommands.py build_version); nothing else. On PYTHONPATH of the build's
python only (build.sh); without a well-formed K2_VERSION_TIME every python of the build stops at its start."""
import os
import re
import time

_raw = os.environ.get("K2_VERSION_TIME", "")
if not re.fullmatch(r"[0-9]{8}_[0-9]{6}", _raw):
    raise SystemExit("sitecustomize: K2_VERSION_TIME is %r, not YYYYmmdd_HHMMSS" % _raw)
_strftime = time.strftime
_PINNED = time.struct_time(time.strptime(_raw, "%Y%m%d_%H%M%S")[:8] + (0,))


def _pinned_strftime(fmt, t=None):
    return _strftime(fmt, _PINNED if t is None else t)


time.strftime = _pinned_strftime
