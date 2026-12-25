# Run a harness probe against our mymovie instead of stock's (tests/harness/ours.py does this for extras):
#
#     tests/harness/run.sh tests/klipper/mymovie_ours.py <our mymovie, container path> <probe, repo-relative> [probe args ...]
#
# In the run's throwaway overlay it replaces mymodule/mymovie.cpython-39.so with ours, then runs the
# probe as __main__ with the remaining arguments. The real tree is never touched.
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import os, runpy, shutil, sys

KLIPPY = '/usr/share/klipper/klippy'
ours, probe, *rest = sys.argv[1:]
os.remove(f'{KLIPPY}/mymodule/mymovie.cpython-39.so')
shutil.copy(ours, f'{KLIPPY}/mymodule/mymovie.cpython-39.so')
sys.argv = ['/repo/' + probe, *rest]
runpy.run_path(sys.argv[0], run_name='__main__')
