"""Where the lifter finds the repository, stock's program, what prepare.sh made of them, and the notes of one file.

K2_LIFT_PROGRAM names the program, master-server without it; the other names follow from it as in prepare.sh.
"""
import functools
import os
from pathlib import Path

TOOL = Path(__file__).resolve().parent
ROOT = TOOL.parents[2]
PROGRAM = os.environ.get('K2_LIFT_PROGRAM') or 'master-server'
CAMERA = PROGRAM in ('cam_app', 'cam_sub_app', 'ai_capture', 'libai_capture', 'cam_util', 'webrtc', 'webrtc_local', 'libdelivery')
FOLDER = 'camera' if CAMERA else PROGRAM.replace('-', '_')
INCLUDE = ROOT / 'programs' / FOLDER / 'include'
SHARED = [INCLUDE] if PROGRAM == 'master-server' else [INCLUDE, ROOT / 'programs/master_server/include']
if CAMERA:
    SHARED = [INCLUDE, ROOT / 'programs/camera/common', ROOT / 'programs/services/libCrLog']
if PROGRAM == 'cam_util':
    SHARED = [ROOT / 'programs/camera/cam_util']
TABLES = ROOT / 'tests' / FOLDER / 'parity'
STOCK = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs') / (f'usr/lib/{PROGRAM}.so' if PROGRAM.startswith('lib') else f'usr/bin/{PROGRAM}')
CACHE = Path.home() / '.cache/k2-open'
WORK = Path(os.environ.get('K2_MS_LIFT') or CACHE / ('ms_lift' if PROGRAM == 'master-server' else f'lift_{PROGRAM.replace("-", "_")}'))
LVGL = Path(os.environ.get('K2_MS_HEADERS') or CACHE / 'ms_headers') / 'lvgl/src'
LIBRARY = ROOT / 'tests' / FOLDER / 'lvgl_1.1.8.0.tsv'    # names of a library the program holds
STOCK_DATA = ROOT / 'programs' / FOLDER / 'stock_data.tsv'
notes = None    # the folder with one file's notes; a command sets it before it imports lift


def table(stem):
    """The parity table of a source file."""
    return TABLES / PROGRAM / f'{stem}.tsv' if CAMERA else TABLES / stem / 'parity.tsv'


@functools.cache
def headers():
    """Every header whose prototypes the program can use: path, whether its addresses are this program's, text."""
    out = [(h, folder == INCLUDE, h.read_text()) for folder in SHARED for h in sorted(folder.glob('*.h'))]
    if PROGRAM == 'display-server':
        out += [(h, False, h.read_text()) for h in sorted(LVGL.rglob('*.h'))]
    return out
