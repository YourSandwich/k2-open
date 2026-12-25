# The replay's own proof that it sees how the rack's flush tests box's check (stock: `if ret is False:`): our rack
# with that test turned into `if not ret:`, put in the throwaway overlay in place of the stock blob, through drive.py.
# Run: tests/harness/run.sh tests/klipper/filament_rack_wrapper_replay_mutant.py filament_rack_wrapper
import os, runpy, sys

KLIPPY = '/usr/share/klipper/klippy'
TEST, MUTANT = 'if ret is False:', 'if not ret:'
module = sys.argv[1]
with open(f'/repo/klipper/modules/{module}.py') as f:
    source = f.read()
if source.count(TEST) != 1:
    print(f'replay mutant: no single {TEST!r} in klipper/modules/{module}.py', file=sys.stderr)
    sys.exit(2)
os.remove(f'{KLIPPY}/extras/{module}.cpython-39.so')
with open(f'{KLIPPY}/extras/{module}.py', 'w') as f:
    f.write(source.replace(TEST, MUTANT))
sys.argv = ['/repo/tests/harness/drive.py', module, 'stock', f'tests/klipper/{module}_replay.py']
runpy.run_path(sys.argv[0], run_name='__main__')
