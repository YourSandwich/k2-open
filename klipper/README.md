# Klipper: what Creality added

The parts of the printer's Klipper that Creality ships without source, and where each belongs on the printer. What a part
does is on its page behind the link.

| Here | On the printer, below `/usr/share/klipper/klippy` | What it does |
|---|---|---|
| [`modules/box_wrapper.py`](modules/box_wrapper.py) | `extras/box_wrapper` | the [CFS](../docs/cfs/README.md): load, cut, flush, refill |
| [`modules/motor_control_wrapper.py`](modules/motor_control_wrapper.py) | `extras/motor_control_wrapper` | the [closed-loop motors](../docs/motors.md) |
| [`modules/prtouch_v3_wrapper.py`](modules/prtouch_v3_wrapper.py) | `extras/prtouch_v3_wrapper` | the [nozzle probe](../docs/probe.md): Z homing, bed mesh |
| [`modules/serial_485_wrapper.py`](modules/serial_485_wrapper.py) | `extras/serial_485_wrapper` | the [RS485 bus](../docs/rs485.md) |
| [`modules/filament_rack_wrapper.py`](modules/filament_rack_wrapper.py) | `extras/filament_rack_wrapper` | the [spool holder](../docs/spool_holder.md) and its tag reader |
| [`modules/mymodule/move.pyx`](modules/mymodule/move.pyx) | `mymodule/mymovie` | the [move planner](../docs/move_planner.md) |
| [`chelper/`](chelper/README.md) | `chelper/c_helper.so` | three objects of the C library: bus queue, frame check, [flush volume](../docs/flush_volume.md) |

`./build.sh` builds all of them, [`toolchain/`](toolchain) has its containers. The modules also run as plain Python files.
[deviations.md](deviations.md) lists where they cannot do exactly the same as Creality's compiled files.

They need Creality's version of Klipper around them: they import names that upstream Klipper does not have, such as
`extras.base_info`.
