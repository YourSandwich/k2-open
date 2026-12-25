# prtouch_v3_wrapper: behaviour

You need this page when you check or change the source of `prtouch_v3_wrapper`: every method, with the evidence. What the
module does is on [Nozzle probe](../docs/probe.md).

Stock `1.1.7.0`, `extras/prtouch_v3_wrapper.cpython-39.so` (Cython 0.29.21, `language_level=2`): the strain-gauge Z probe and Z endstop. Inputs from the surface:
`prtouch_v3_wrapper.surface.{txt,md}`, `prtouch_v3_wrapper.init*.txt`. Claims marked *inference* are not established and must not be cited as stock behaviour.

This file keeps the evidence, the decoded logic of every method, the branches and edges driven, the motion it commands, the MCU
probe protocol, the confidence and the stock line numbers. The reimplementation is `klipper/modules/prtouch_v3_wrapper.py`.
Every motion, heater, fan and MCU row is decoded and driven against stubs only; what it does on a printer was not checked.

## Evidence and commands

Run from the repo root, bash:

```bash
OUT=~/k2-notes/prtouch; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so; mkdir -p $OUT
GCC='GCC compiler not found. Skipping compilation.'
python3 tools/decompile/cython_tables.py $B > $OUT/prtouch.tables
for n in 1 2; do d=$OUT/decomp$([ $n = 2 ] && echo 2); mkdir $d $OUT/g$n && /opt/ghidra/support/analyzeHeadless $OUT/g$n ghidra \
  -import $B -overwrite -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonDecompile.java $OUT/prtouch.tables $d extras.prtouch_v3_wrapper 3600 -deleteProject; done
tests/harness/run.sh $OUT/varnames.py | grep -vxF "$GCC" > $OUT/v.txt   # varnames.py is not in this repository
tests/harness/run.sh tests/harness/drive.py prtouch_v3_wrapper stock tests/klipper/prtouch_v3_wrapper_scenarios.py \
  2>$OUT/drive.stock.cpu | grep -vxF "$GCC" > tests/recorded/prtouch_v3_wrapper.drive.txt
```

- **D** (static): `$OUT/decomp/<Class>.<method>.c`, one file per method
  (`CythonDecompile.java`), default 2 GB heap, retry 3600 s.
  Citations read `D <function>@<entry> py N`. The full output stays outside the repo.
- **S** (runtime, wins over D): `prtouch_v3_wrapper.drive.txt`, the scenarios of
  `tests/klipper/prtouch_v3_wrapper_scenarios.py` run against the genuine blob. Citations read
  `S <Class>.<method>/<case>`. The scenarios build the object on the stock board's `printer.cfg`
  values (`BOARD`) or the four required overrides (`PT`), with stock `pins.PrinterPins` over the two
  MCU chips, per-chip oids from 0, the board's steppers (step distances by stock
  `stepper.parse_step_distance`, `is_active_axis` by stock chelper) and `CLOCK_FREQ` 120 MHz.
  Every scenario swaps in fresh copies of the module's `PR_ERR_CODE_*` dicts, because
  `check_reise` edits the dict it is given (issues).
- **V**: `varnames.py` (one-off, in `$OUT`) prints `co_firstlineno`, `co_argcount`,
  `co_varnames` and `__defaults__` for every method of the four classes: 62 methods, two runs
  identical. Nested functions and lambdas have no code object until their method runs.
- **MCU formats**: the data dictionaries extracted from the stock MCU images
  (`~/.cache/k2-open/boot/dict/{mcu,nozzle_mcu}.dict`, `proof.txt`).
- **Source**: stock `mcu.py`, `stepper.py`, `toolhead.py`, `gcode.py`, `configfile.py`,
  `kinematics/corexy.py`, `extras/probe.py`, `extras/homing.py`, `extras/bed_mesh.py`,
  `extras/prtouch_v3.py`, `extras/virtual_sdcard.py`;
  the board's
  `config/F008_CR0CN240319C13/printer.cfg`.

Line numbers come from `AddTraceback`'s `py_line` argument. A number in parentheses is inferred
from the gap between reported lines: a statement that cannot fail (`else:`, `try:`, `return
<local>`, a constant assignment, `break`, `continue`) reports none. `cmd_AUTO_APAX` passes its line
through a variable, so its lines are read from the `local_12c` stores.

The decode was made per method, as pseudo-code from D only; every reading below was checked
against D and settled by S where D left a choice.

## The tools (proof of method)

- **Two runs, one result.** Two runs (default 2 GB heap, retry 3600 s)
  are byte-identical (`diff -r decomp decomp2` empty): 81 files, no `DECOMPILE FAILED`. In both,
  the same four functions needed the retry (120 s timeout, then decompiled): `__init__`,
  `cmd_BED_MESH_CALIBRATE`, `probe_outlier_check`, `PrtouchApax.cmd_AUTO_APAX`.
- **The five `Contains` calls.** Each third argument the tool prints matches the `r2` read before each `bl 16b50` with
  `arm-none-eabi-objdump -d` (no branch target in between; the helper returns
  `PySequence_Contains(seq, item) == (op == 2)`):

  | Call | Method | py | `r2` | Reading |
  |------|--------|----|------|---------|
  | `0x29714` | `__init__.lambda6` | 880 | 2 | `in` |
  | `0x7c56c` | `print_msg` | 1252 | 3 | `not in` |
  | `0x81350` | `_handle_home_rails_end` | 960 | 3 | `not in` |
  | `0x81c2c` | `_handle_home_rails_begin` | 944 | 3 | `not in` |
  | `0x10a914` | `PrtouchApax.cmd_AUTO_APAX` | 518 | 2 | `in` |

- **Every entry point is covered.** Of the 145 PyMethodDef and impl addresses of the
  `surface.md` entry map, 136 head a D function. The other nine are trampolines (objdump): eight
  `b <impl>` (`__init__.lambda4` `0x1ada0`, `lambda5` `0x18c28`, `get_bst_zoft.lambda2`
  `0x1dc44`, `probe_abnormal_retry.lambda9` `0x1e680`, `lambda10` `0x1e58c`,
  `PrtouchPres._handle_resault.lambda` `0x3571c`, `get_regional_cal_data` `0x4e42c`,
  `syn_probe` `0x55884`) and `mov r0, r1; b 0xfd360` (`PrtouchPres.get_bst_time` pw
  `0x10a240`); each target heads a D function.
- `module_exec` decompiled to its end (module level, below).
- **Helpers the tool leaves unnamed**, identified per use (method sections cite them):
  `FUN_00019ee4` `x == N` and `FUN_000fd28c` `x != 0` (int fast paths); `FUN_0001d5b4` `x % N`;
  `FUN_0001d254` `x // N`; `FUN_000162b4` C floor division of `Py_ssize_t`; `FUN_0009bbb0` and
  `FUN_000b0368` float `x / c` and `x - c`; `FUN_000b24c0` `c + x`; `FUN_000cd9e4` `c - x`;
  `FUN_00017a50` `abs` of a negative int; `FUN_00017d2c` bool from a C int; `FUN_0001d850`
  `o[i] = v` with a C index; `FUN_00017cb4` list slice with C bounds; `FUN_00020438`
  `L.pop(0)`; `FUN_000b031c` `del L[0]`; `FUN_0001c920` an unbound C-method call (`list.index`);
  `FUN_00016c40` `list.extend`; `FUN_000193c4` `hasattr`; `FUN_00016758` `UnboundLocalError`;
  `FUN_00016584` `None` not iterable; `FUN_00017c78` a CyFunction's defaults tuple; the
  closure-scope allocators `FUN_000180fc`, `FUN_0001807c`, `FUN_00018174`, `FUN_00018274`,
  `FUN_000182f4`, `FUN_00018374`, `FUN_00017ffc`. These come from read-only `objdump -d` over each
  address range; every reading that changes behaviour is settled by S.
- **V and S.** V gives every method's `def` line and locals; S settles every reading D left
  open (named per method below).

## Module level (D `_module.c` `module_exec@0000ed38`, V)

`module_exec` runs to the module's last `def` (py 2093), so the whole module level is in D.

```
1    (module header)
11   import sys
12   sys.path.append('../')
13   import logging, statistics, time, socket, math, datetime, random
14   from . import bed_mesh, homing, heaters, print_stats, virtual_sdcard, manual_probe
15   from . import probe as probes
16   import copy
17   from mcu import *
18   from gcode import *
19   from toolhead import *
20   from stepper import *
21   from configfile import *
22   from reactor import *
23   import numpy as np
25   PRTOUCH_V3_VERSION = 78
27   PR_ERR_CODE_SWAP_PIN_DETECTI = {'code': 'key761', 'msg': ..., 'values': []}
28   PR_ERR_CODE_PRES_NOT_BE_SENSED = {'code': 'key762', ...}
29   PR_ERR_CODE_REGION_G29 = {'code': 'key763', ...}
30   PR_ERR_CODE_OUT_MAX_TILT = {'code': 'key764', ...}
31   PR_ERR_CODE_G28_ACCU_FAILE = {'code': 'key765', ...}
32   PR_ERR_CODE_NEED_RESET_XYZ = {'code': 'key766', ...}
33   PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT = {'code': 'key768', ...}
34   PR_ERR_CODE_PLATFORM_DETECTI = {'code': 'key769', ...}
36   class PrtouchPres(object):
303  class PrtouchStep(object):
364  class PrtouchApax(object):
736  class PRTouchEndstopWrapper(MCU_endstop):
```

- The `msg` texts are in `surface.txt`; there is no `key767`. The star imports give the module
  namespace the long list `surface.txt` shows (mcu, gcode, toolhead, stepper, configfile, reactor
  and what those import); `numpy`, `mymodule.mymovie` and `ctypes` arrive that way, unused here.
- `def` lines (module_exec, V): Pres 37, 93, 110, 133, 207, 228, 292; Step 304, 323, 341; Apax 365,
  413, 425, 465, 484, 510, 721; Wrapper 737 ... 2093. Each command's `*_help` string is the line
  before its `def`.
- `__init__` of `PrtouchPres` carries an annotation that references `ConfigWrapper` (py 37);
  no runtime effect.

## PrtouchPres

### `__init__(self, config, prtouch)` - pw `0xf7544`, impl `0xf2970`, lines 37-89

```
38  self.printer = config.get_printer()
39  self.prtouch = prtouch
40  self.cmd_start, self.cmd_stop, self.cmd_read = None, None, None
41  self.mcu_freq = 0
42  self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
44  self.adc_pins, self.csx_pins = [], []
(45) for i in range(4):
46      x = config.get('pres_adc%d_pin' % i, default=None);  if x: self.adc_pins.append(x)
47      x = config.getlist('pres_cs%d_pin' % i, default=None, sep=',', count=2);  if x: self.csx_pins.append(x)
50  self.prtouch.check_reise(len(self.adc_pins) == 0 and len(self.csx_pins) == 0, 'PRES',
                            {'msg': 'The GPIO port of the ADC or CS1237 must be specified.'})
51  self.use_adcx = len(self.adc_pins) > 0
52  self.sen_cout = len(self.adc_pins) if self.use_adcx else len(self.csx_pins)      # form *inference* (1 in every capture)
54  self.swap_pin = config.get('pres_swap_pin')
55  self.ppins = self.printer.lookup_object('pins')
56  self.mcu = self.ppins.parse_pin(self.swap_pin, True, True)['chip']
57  self.oid = self.mcu.create_oid()
59  self.use_hx711 = config.getboolean('pres_use_hx711', default=False)
60  self.cfg_regs = config.getint('pres_cfg_regs', default=60)
61  self.acq_tkms = config.getfloat('pres_acq_tkms', default=1.0 if self.use_adcx else 12.0 if self.use_hx711
                                    else (0.78125 if self.cfg_regs & 48 == 48 else 1.5625), minval=0.1, maxval=1000)
62  self.tri_hold = list(config.getintlist('pres_tri_hold', default=(3, 3072, 0) if self.use_adcx else (2000, 20000, 1000)))
63  self.tri_fter = config.getfloatlist('pres_tri_fter', sep=',', default=(5, 1, 0.8), count=3)
64  self.cal_fter = config.getfloatlist('pres_cal_fter', sep=',', default=(5, 1, 0), count=3)
65  self.ded_tkms = config.getfloat('pres_ded_tkms', default=12.0 if self.use_hx711 else 128.0, minval=0, maxval=2000)
66  self.chk_hold = config.getint('pres_chk_hold', default=15000, minval=0)
67  self.test_pres_amplitude_cnt = config.getint('TEST_PRES_AMPLITUDE_CNT', default=20)
68  self.test_pres_amplitude_threshold = config.getint('TEST_PRES_AMPLITUDE_THRESHLD', default=3000)
69  self.test_pres_amplitude_scale = config.getint('TEST_PRES_AMPLITUDE_SCALE', default=60)
70  self.test_pres_amplitude_read_cnt = config.getint('TEST_PRES_AMPLITUDE_READ_CNT', default=128)
72  self.mcu.register_config_callback(self._build_config)
73  self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
75  self.gcode = self.printer.lookup_object('gcode')
76  self.gcode.register_command('TEST_PRES', self.cmd_TEST_PRES, desc=self.cmd_TEST_PRES_help)
77  self.gcode.register_command('READ_PRES', self.cmd_READ_PRES, desc=self.cmd_READ_PRES_help)
78  self.gcode.register_command('TEST_PRES_AMPLITUDE', self.cmd_TEST_PRES_AMPLITUDE, desc=self.cmd_TEST_PRES_AMPLITUDE_help)
80  self.cmd_test = None
81  self.test_pres_amplitude_file = None
82  self.test_pres_amplitude_loop_cnt = 0
83  self.pres_data_amplitude = [[], [], [], []]
84  self.pres_diff_isOK_cnt = [0, 0, 0, 0]
88  self.prtouch.prtouch_state['pres_state'] = True
89  self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]
```

- **D** `PrtouchPres___init__@000f2970`: the line of every statement from the names its error
  branches reference; the calls, their arguments, order and results are the surface's `init*.txt`
  (the default, `pres_use_hx711-True` and `pres_adc0_pin-set` captures give the three default
  branches of 61, 62 and 65). 45-49 is one loop over `range(4)`; the two appends' exact form is
  not observable (S shows the lists). 50 runs before `msg_show` exists: the surface's
  `AttributeError` (issues).
- **S** `PRTouchEndstopWrapper.__init__/{required, board, pres_use_hx711, pres_adc0_pin,
  pres_cfg_regs_12, pres_cfg_regs_28, pres_cfg_regs_44, pres_cfg_regs_56}`, `/no_pres_pins`: the
  four `pres_cfg_regs` runs settle 61: `0.78125` only when `cfg_regs & 48 == 48`, `1.5625` for
  12, 28 and 44.
- **MCU traffic:** `nozzle_mcu.create_oid()`; the config callback and the response handler for
  `resault_prtouch_pres` on that oid.
- **WALL:** none. **Confidence:** high.


### `_build_config(self)` - pw `0x3adc4` (METH_O, one function), lines 93-106

```
94  self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')
95  swap_par = self.ppins.parse_pin(self.swap_pin, True, True)
96  for idx, adc in enumerate(self.adc_pins):
97      adc_par = self.ppins.parse_pin(adc, True, True)
98      self.mcu.add_config_cmd('config_prtouch_pres oid=%d idx=%d swp_pin=%s clk_pin=%s sdo_pin=%s' % (self.oid, idx, swap_par['pin'], adc_par['pin'], adc_par['pin']))
(99)
100 for idx, csx in enumerate(self.csx_pins):
101     clk_par, sdo_par = self.ppins.parse_pin(csx[0], True, True), self.ppins.parse_pin(csx[1], True, True)
102     self.mcu.add_config_cmd('config_prtouch_pres oid=%d idx=%d swp_pin=%s clk_pin=%s sdo_pin=%s' % (self.oid, idx, swap_par['pin'], clk_par['pin'], sdo_par['pin']))
(103)
104 self.cmd_start = self.mcu.lookup_query_command('start_prtouch_pres oid=%c cfg_regs=%c acq_tick=%u ned_tftr=%c ned_hftr=%c ned_lftr=%u min_hold=%i max_hold=%i add_hold=%i lmt_dead=%u', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
105 self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_pres oid=%c sta_swap=%c', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
106 self.cmd_read = self.mcu.lookup_query_command('read_prtouch_pres oid=%c is_src=%c ch=%c idx=%c len=%c', 'resault_prtouch_pres oid=%c tri_chxs=%c buf_len=%c ch=%c idx=%c len=%c ticks=%.*s datas=%.*s', oid=self.oid)
```

- **D** `PrtouchPres__build_config@0003adc4`: `param_2` is `self` (METH_O body). Py 95: the
  parse_pin call packs `(swap_pin, True, True)` (three slots, the 2nd and 3rd `&_Py_TrueStruct`;
  the `Py_INCREF(a0)` beside them is a decompiler alias). Py 96 and 100: a counter starting at
  `int_0`, `PyInt_AddObjC(.., int_1)` per item, the pre-increment value used as `idx` (Cython's
  `enumerate` lowering). Py 98 tuple slots: `0xc`=`self.oid`, `0x10`=`idx`, `0x14`=`swap_par['pin']`,
  `0x18` and `0x1c` both `adc_par['pin']` (two separate `Pyx_PyDict_GetItem(pvVar1,n_pin)`).
  Py 101: both parse_pin calls report 101 (`GetItemInt_Fast(csx,0)` then `(csx,1)`); tuple
  assignment or two statements on one line, same behaviour. Py 102 slots: `clk_par['pin']`,
  `sdo_par['pin']`. Py 104-106: kwargs dict `{'oid': self.oid}`, positional tuples
  `tuple_0014cd14/1c/28` (legend at the end of the file).
- **Branches:** none besides the two loop bodies (empty list: no config command from that loop).
  Both loops run unconditionally; `use_adcx` is not consulted. With both an ADC and CS pins set,
  both loops emit commands and both restart `idx` at 0 (two `idx=0` lines).
- **Calls out:** `self.mcu.get_constant_float('CLOCK_FREQ')`; `self.ppins.parse_pin(x, True, True)`
  (stock `pins.py:67`, `can_invert=True, can_pullup=True`); `self.mcu.add_config_cmd(str)`
  (one argument, `is_init`/`on_restart` default False -> `_config_cmds`, `mcu.py:974-980`);
  `self.mcu.lookup_query_command(msg, resp, oid=self.oid)`.
- **MCU traffic:** config `config_prtouch_pres`: `oid` = `self.oid` (`nozzle_mcu.create_oid()`
  in `__init__`), `idx` = position in `adc_pins` or `csx_pins`, `swp_pin` = `parse_pin(pres_swap_pin)['pin']`
  (board `PA15`; any `!`/`^` on the config value is parsed and **dropped**: only `['pin']` is
  sent), `clk_pin`/`sdo_pin` = `pres_cs<n>_pin` pair (board `PB13`, `PB14`) or, for an ADC pin,
  the ADC pin twice. `mcu_freq` = `CLOCK_FREQ` (120 MHz per dict); not used by this class's tick
  conversions, which go through `self.mcu.seconds_to_clock`.
- **WALL:** py 98/102 configure the pressure MCU's swap (sync) pin and sensor pins; runs once at
  MCU config (connect).
- **G-code emitted / Logs:** none.
- **S** `PrtouchPres._build_config/board`: `config_prtouch_pres oid=1 idx=0 swp_pin=PA15
  clk_pin=PB13 sdo_pin=PB14` on `nozzle_mcu`, the three query commands, `mcu_freq` 120000000.0.
  `/adc_and_cs` (`pres_adc0_pin` and `pres_cs0_pin` both set): two `config_prtouch_pres` lines, both
  `idx=0`, the ADC one with the ADC pin as `clk_pin` and `sdo_pin` (`PA0`), then the CS one.
- **Confidence:** high (straight-line, every slot read).

### `_handle_resault(self, params)` - pw `0x38938`, impl `0x35720`, lines 110-130

```
111 ch = params['ch']
112 self.pres_time[ch].extend([self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d)) for d in self.prtouch.unzip_data(params['ticks'], False)[1]])
113 self.pres_data[ch].extend(self.prtouch.unzip_data(params['datas'], True)[1])
(114)
115 cnt = self.test_pres_amplitude_read_cnt
116 if len(self.pres_time[0]) >= cnt and self.test_pres_amplitude_loop_cnt > 0:
117     self.test_pres_amplitude_file.write('TEST_PRES_AMPLITUDE_%d,' % (self.test_pres_amplitude_cnt - self.test_pres_amplitude_loop_cnt) + '\n')
118     info_fun = lambda d: 'CFG,0x%02X,MIN,%.4f,MAX,%.4f,DIF,%.4f,AVG,%.4f\n' % (self.cfg_regs, min(d), max(d), max(d) - min(d), sum(d) / len(d))
119     for i in range(self.sen_cout):
120         diff = max(self.pres_data[i][-cnt:]) - min(self.pres_data[i][-cnt:])
121         self.pres_diff_isOK_cnt[i] += 1 if diff < self.test_pres_amplitude_threshold else 0
122         self.pres_data_amplitude[i].append(diff)
123         self.test_pres_amplitude_file.write('PRES_DATA_CH%d_INFO,' % i + info_fun(self.pres_data[i][-cnt:]))
(124)
125     for i in range(self.sen_cout):
126         self.test_pres_amplitude_file.write('PRES_DATA_CH%d_SRC,' % i + str(self.pres_data[i][-cnt:]).replace('[', '').replace(']', '') + '\n')
(127)
128     self.test_pres_amplitude_loop_cnt -= 1
(129)
130     self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
```

Lambda (`_handle_resault.<locals>.<lambda>`, pw `0x3571c`, impl `0x35444`, line 118): as written
at 118; evaluation order `self.cfg_regs`, `min(d)`, `max(d)`, `max(d)`, `min(d)`, `sum(d)`, `len(d)`
(D `PrtouchPres__handle_resault_lambda@00035444` py 118); `/` is `PyNumber_TrueDivide` (runtime,
"same"). The lambda parameter name is not in V; `d` is a placeholder.

- **D** `PrtouchPres__handle_resault@00035720`: entry allocates a closure scope
  (`FUN_00018374`, *inference*: scope-struct `tp_new`) holding `self` at `+8` (the lambda reads
  `self` from it, `RaiseClosureNameError("self")`). Py 112: `unzip_data(params['ticks'], False)`
  with `&_Py_FalseStruct` as 2nd positional, then `GetItemInt_Fast(..,1)`, iterated with
  `ListComp_Append`; each item goes `clock32_to_clock64` then `clock_to_print_time`, both on
  `self.mcu`. Py 113: `unzip_data(params['datas'], True)` (`&_Py_TrueStruct`) `[1]`, passed
  straight to `extend`. Py 116: `RichCompare(len, cnt, 5)` (`>=`), then
  `RichCompare(loop_cnt, int_0, 4)` (`>`); false on either jumps to `return None`
  (`LAB_00036430`). Py 120: `PyNumber_Negative(cnt)` as slice start, `max` first then `min`
  (single-argument builtins, not inlined). Py 121: `RichCompare(diff, threshold, 0)` (`<`),
  `int_1` else `int_0`, `PyNumber_InPlaceAdd`, `PyObject_SetItem` (so the element is rebound).
  Py 126: `str(...)` then `.replace('[','')` (`tuple_0014cd34` = `('[', '')`), `.replace(']','')`
  (`tuple_0014cd3c`). Py 130: two `PyList_New(4)` of four empty lists, `SetAttr pres_time` then
  `pres_data`.
- **V / names:** locals `self, params, ch, cnt, info_fun, i, diff, d`. The 112 comprehension
  variable is `d` (*inference*: the only name V leaves, and Cython declares comprehension targets
  after statement targets, which matches `d` being last).
- **Branches:**
  - py 116 `len(self.pres_time[0]) >= cnt and self.test_pres_amplitude_loop_cnt > 0`: true ->
    one amplitude round (117-130); false -> return `None` after 113 (data stays accumulated).
  - py 121 `diff < self.test_pres_amplitude_threshold`: +1 else +0.
  - loops 119/125 over `range(self.sen_cout)`.
- **Edges:** `ch` outside `0..3` -> `IndexError` (4-slot lists). Only channel 0's length gates a
  round. `test_pres_amplitude_file` is `None` (init) if `loop_cnt > 0` while no file is open
  (e.g. `open` failed after py 233 of `cmd_TEST_PRES_AMPLITUDE` set `loop_cnt`) ->
  `AttributeError` inside the serial callback. An empty slice (cnt 0) -> `ValueError` from `max`.
- **Calls out:** `self.prtouch.unzip_data(bytes, False)` / `(bytes, True)`;
  `self.mcu.clock32_to_clock64(t)`, `self.mcu.clock_to_print_time(clock)`;
  `self.test_pres_amplitude_file.write(str)` (3 sites).
- **MCU traffic (response handling):** `resault_prtouch_pres` (registered on `nozzle_mcu` in
  `__init__`, re-registered by `cmd_READ_PRES` py 209 and `cmd_TEST_PRES_AMPLITUDE` py 236, also
  called directly by `get_bst_time`). Fields read: `ch` (index into the 4 channel lists),
  `ticks` (unsigned delta stream -> 32-bit MCU clocks -> 64-bit -> print time seconds),
  `datas` (signed delta stream -> raw sensor values). Not read: `tri_chxs`, `buf_len`, `idx`,
  `len`, `oid`. Thresholds in the amplitude round: `test_pres_amplitude_threshold` (key
  `TEST_PRES_AMPLITUDE_THRESHLD`, default 3000) on `max - min` over the last
  `test_pres_amplitude_read_cnt` (key `TEST_PRES_AMPLITUDE_READ_CNT`, default 128) samples.
- **WALL:** none.
- **G-code emitted:** none. **Logs:** none (file writes only, CSV lines as above).
- **S** `PrtouchPres._handle_resault/accumulate`: four samples appended to channel 0 (times
  0.1 + k * 0.00078125 s, data as sent), no round. `/amplitude_quiet` and `/amplitude_noisy`
  (`read_cnt` 4, `loop_cnt` 2, `cnt` 3): one round over the last 4 samples, `diff` 3 counts as OK and
  4901 does not (threshold 3000); the CSV lines `TEST_PRES_AMPLITUDE_1,`, `PRES_DATA_CH0_INFO,...`
  and `PRES_DATA_CH0_SRC,...`; `loop_cnt` 2 -> 1; the buffers emptied. `/amplitude_short` (3 of 4
  samples): no round, the data stays.
- **Confidence:** high.

### `get_bst_time(self)` - pw `0x10a240`, impl `0xfd360`, lines 133-204

```
135 params = self.cmd_read.send([self.oid, 2, 0, 0, 0])
136 buf_len, tri_chxs = params['buf_len'], params['tri_chxs']
(137)
138 if self.prtouch.msg_show:
139     self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
140     for i in range(self.sen_cout):
(141)       idx = 0
142         while idx < buf_len:
143             params = self.cmd_read.send([self.oid, 0, i, idx, buf_len - idx])
144             self._handle_resault(params)
145             idx += params['len']
(146)
147     for i in range(self.sen_cout):
148         self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
149         self.prtouch.print_msg('PRES_TIME_CH%d_FTR' % i, msg=str([round(t, 4) for t in self.pres_time[i]]))
150         self.prtouch.print_msg('PRES_DATA_CH%d_FTR_WAVE' % i, msg=str(self.pres_data[i]))
(151)
152 self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
153 for i in range(self.sen_cout):
(154)   idx = 0
155     while idx < buf_len:
156         params = self.cmd_read.send([self.oid, 1, i, idx, buf_len - idx])
157         self._handle_resault(params)
158         idx += params['len']
(159-160)
161 for i in range(self.sen_cout):
162     self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
163     self.prtouch.print_msg('PRES_TIME_CH%d_SRC' % i, msg=str([round(t, 4) for t in self.pres_time[i]]))
164     self.prtouch.print_msg('PRES_DATA_CH%d_SRC_WAVE' % i, msg=str(self.pres_data[i]))
(165-166)
167 for i in range(len(self.pres_data)):
168     if ((1 << i) & tri_chxs) == 0:
(169)       continue
170     self.pres_data[i] = self.pres_data[i] if self.pres_data[i][0] < self.pres_data[i][-1] else [-x for x in self.pres_data[i]]
(171)
172     if self.cal_fter[0] != 0:
173         self.pres_data[i][0] = sorted(self.pres_data[i][:5])[2]
174         for j in range(1, len(self.pres_data[i]) - 2, 1):
175             p_abs = [abs(p - self.pres_data[i][j - 1]) for p in self.pres_data[i][j:(j + self.cal_fter[0] if j + self.cal_fter[0] <= len(self.pres_data[i]) else len(self.pres_data[i]))]]
176             self.pres_data[i][j] = self.pres_data[i][j:j + self.cal_fter[0]][p_abs.index(min(p_abs))]
(177)
178     if self.cal_fter[1] != 0:
179         min_data = sorted(self.pres_data[i])[int(len(self.pres_data[i]) / 3):int(len(self.pres_data[i]) * 2 / 3)]
180         min_val = sum(min_data) / len(min_data)
181         self.pres_data[i] = [d - min_val for d in self.pres_data[i]]
(182)
183     if self.cal_fter[2] != 0:
184         for j in range(1, len(self.pres_data[i])):
185             self.pres_data[i][j] = self.pres_data[i][j] * self.cal_fter[2] + self.pres_data[i][j - 1] * self.cal_fter[2]
(186-187)
188 bst_times, tri_time, bst_indx = [], 0, 0
189 for i in range(len(self.pres_time)):
190     if ((1 << i) & tri_chxs) == 0:
(191)       continue
192     self.pres_time[i] = [t - self.pres_time[i][-1] for t in self.pres_time[i]]
193     self.prtouch.print_msg('PRES_DATA_CH%d_CAL_WAVE' % i, msg=str([round(d, 0) for d in self.pres_data[i]]))
194     d_min, d_max = min(self.pres_data[i]), max(self.pres_data[i])
195     self.pres_data[i] = [(d - d_min) / (d_max - d_min) for d in self.pres_data[i]]
196     angle = math.atan((self.pres_data[i][-1] - self.pres_data[i][0]) / 1.0) * 1.2
197     sin_angle, cos_angle = math.sin(-angle), math.cos(-angle)
198     self.pres_data[i] = [(j / len(self.pres_data[i]) - 0) * sin_angle + (p - 0) * cos_angle + 0 for j, p in enumerate(self.pres_data[i])]
199     bst_indx = self.pres_data[i].index(min(self.pres_data[i]))
200     bst_times.append(self.pres_time[i][bst_indx])
201     self.prtouch.print_msg('PRES_BEST_CH%d' % i, 'best_indx=%d best_time=%.3f tri_time=%.3f' % (bst_indx, bst_times[-1], tri_time))
202     self.prtouch.print_msg('PRES_DATA_CH%d_CAL_TURN' % i, msg=str(bst_indx))
(203)
204 return bst_indx, sum(bst_times) / len(bst_times) if tri_chxs else -1, tri_time, buf_len
```

- **D** `PrtouchPres_get_bst_time@000fd360` (the pw at `0x10a240` is not in the file; impl
  `param_1` = `self`):
  - Py 135 list slots `[oid, int_2, int_0, int_0, int_0]`; py 143 `[oid, int_0, i, idx, buf_len - idx]`;
    py 156 `[oid, int_1, i, idx, buf_len - idx]` (`PyNumber_Subtract(a0, local_6c)`, `a0` = buf_len).
  - Py 138 `IsTrue(self.prtouch.msg_show)`; false jumps to py 152 (`LAB_000fe054`); the 147 loop's
    exit also jumps there, so 152-158 run in both cases.
  - Py 144/157 `self._handle_resault(params)` (attribute lookup on `self`, one argument).
  - Py 148/162/192: `GetItemInt_Fast(self.pres_time[i], -1)` fetched inside the comprehension for
    every element; the result is stored back with `PyObject_SetItem(self.pres_time, i, list)`.
  - Py 149/163 `round(t, int_4)`, py 193 `round(d, int_0)`; py 149/150/163/164/193/202 call
    `print_msg(title, msg=...)` (`PyTuple_New(1)` + kwargs dict `{'msg': ...}`); py 201 calls
    `print_msg(title, text)` with two positionals.
  - Py 168/190: `PyNumber_Lshift(int_1, i)`, `PyNumber_And(.., tri_chxs)`, `FUN_00019ee4(x, int_0, 0)`
    = `x == 0` (objdump below); true -> next iteration (`continue`).
  - Py 170: `RichCompare(pres_data[i][0], pres_data[i][-1], 0)` (`<`); true keeps the list
    (`LAB_000ff338` store), false builds `[-x ...]` (`PyNumber_Negative`); store at py 170.
  - Py 172/178/183: `FUN_000fd28c(cal_fter[k], int_0)` = `x != 0` (objdump below).
  - Py 173: `PyObject_GetSlice(.., 0, 5, .., 0x14cd40)` (`[:5]`), `PySequence_List` + `PyList_Sort`
    (`sorted`), `GetItemInt_List_Fast(..,2)`, `FUN_0001d850(pres_data[i], 0, v)` = `__Pyx_SetItemInt_Fast`
    (`[0] = v`).
  - Py 174: `range(1, len - 2, 1)` (3-tuple `(int_1, len-2, int_1)`).
  - Py 175: `j + cal_fter[0]` compared `<=` (`RichCompare(..,1)`) with `len`; the conditional picks
    the recomputed `j + cal_fter[0]` or `len`; element op `abs(p - pres_data[i][j - 1])`
    (`PyInt_SubtractObjC(j, 1)`, `PyNumber_Absolute`, negative-int path `FUN_00017a50`).
  - Py 176: slice `[j : j + cal_fter[0]]` (no clamp), `FUN_0001c920(p_abs, min(p_abs))` =
    unbound `list.index` call (`n_index` in legend; *inference*: `__Pyx_CallUnboundCMethod1`).
  - Py 179: `FUN_000162b4(len, 3)` and `FUN_000162b4(len << 1, 3)` = `__Pyx_div_Py_ssize_t`
    (C floor division, objdump below), each wrapped in `int(...)` (`CallOneArg(&PyLong_Type, ..)`),
    then `FUN_00017cb4(sorted_list, start, stop)` = list slice (*inference*: callees
    `PyList_New` + the slice-bounds clamp `0x162d4`); `None` bounds would become `0`/`0x7fffffff`.
  - Py 180 `sum(min_data) / len(min_data)` true division.
  - Py 185: both products use `cal_fter[2]` (`GetItemInt_Fast(.., 2)` twice), no `1 - a`.
  - Py 188: `PyList_New(0)` (py 188) then `local_a8 = int_0` (no line) before py 189;
    `tri_time` is never assigned a Python object: py 201 and 204 box it with `PyLong_FromLong(0)`
    (a C-typed local fixed at 0, *inference*). V order `bst_times, tri_time, bst_indx` matches
    one tuple assignment on 188 (*inference* on form).
  - Py 196: `(pres_data[i][-1] - pres_data[i][0])` then `FUN_0009bbb0(x, float_1_0)` =
    `__Pyx_PyFloat_TrueDivideObjC` with constant 1.0 (objdump below), `math.atan`, `* float_1_2`.
  - Py 197: `math.sin(-angle)` then `math.cos(-angle)` (two `PyNumber_Negative`).
  - Py 198: enumerate counter (starts `int_0`, `PyInt_AddObjC(..,1)`) stored in the C slot of `j`
    (`local_40`, the same slot as `j` at 174-185); `counter / len(self.pres_data[i])` (true div,
    `len` re-evaluated per element on the old list), `- 0`, `* sin_angle`, `+ (p - 0) * cos_angle`,
    `+ 0`.
  - Py 199: `self.pres_data[i].index(min(self.pres_data[i]))` (`GetAttrStr(.., n_index)` call).
  - Py 204: `IsTrue(tri_chxs)`; true: `sum(bst_times) / len(bst_times)` (`PyNumber_TrueDivide`),
    false: `int_m1`; tuple `(bst_indx, that, PyLong_FromLong(0), buf_len)`.
- **V / names:** comprehension variables are not separable by D; V's leftovers `t, x, p, d`
  (declared after all statement targets) and the C slots give: 148/149/162/163/192 one name
  (`t`, slot `local_78`), 170 `x` (`local_80`), 175 and 198-element `p` (`local_8c`), 181/193/195 `d`
  (`local_88`) (*inference*, not observable).
- **Branches:** py 138 msg_show (adds the `is_src=0` dump + 147-150 prints); py 142/155 `idx < buf_len`
  (read loop; `buf_len` 0 -> no reads); py 168/190 channel bit clear -> skip; py 170 rising vs
  falling data (sign flip); py 172/178/183 the three `cal_fter` stages; py 175 window clamp;
  py 204 `tri_chxs` truthy vs 0.
- **Edges:** `params['len'] == 0` from the MCU with `idx < buf_len` -> endless read loop (no
  guard). A set `tri_chxs` bit with an empty channel list -> `IndexError` at 170. `d_max == d_min`
  -> `ZeroDivisionError` at 195. `tri_chxs` non-zero but no bit in `0..3` -> `bst_times` empty
  -> `ZeroDivisionError` at 204. `cal_fter[1]` set and `len < 3` -> empty `min_data` ->
  `ZeroDivisionError` at 180. Default `cal_fter` `(5, 1, 0)` (key `pres_cal_fter`): stages 1 and
  2 run, stage 3 skipped. Returned `bst_indx` is the **last** triggered channel's index (or 0);
  `tri_time` is always 0.
- **Calls out:** `self.cmd_read.send(list)` (3 sites); `self._handle_resault(params)`;
  `self.prtouch.print_msg(...)` (7 sites); `math.atan/sin/cos`.
- **MCU traffic:**
  - Py 135 `read_prtouch_pres oid=<self.oid> is_src=2 ch=0 idx=0 len=0` -> `resault_prtouch_pres`;
    fields read: `buf_len` (samples per channel held by the MCU), `tri_chxs` (bit mask of
    triggered channels). `is_src=2` is a header-only query (`notes/prtouch_mcu_firmware.md`,
    "Buffers and the read-back").
  - Py 143 (only with `msg_show`) `is_src=0 ch=i idx=idx len=buf_len-idx`; py 156 `is_src=1`
    with the same fields. Each response goes through `_handle_resault` (`ch`, `ticks`, `datas`)
    and advances `idx` by the response's `len`. `is_src=0` returns filtered data (`..._FTR`),
    `is_src=1` raw data (`..._SRC`), as the print titles say and the firmware decode confirms
    (same section); the second pass is what the computation uses.
  - Times are relative to each channel's last sample (148/162), so `bst_time` is negative or 0:
    seconds before the last buffered sample.
  - Each `.send` pops the `('resault_prtouch_pres', oid)` handler afterwards (see notes at end).
- **WALL:** none (reads only).
- **G-code emitted:** none. **Logs:** `print_msg` titles `PRES_TIME_CH%d_FTR`, `PRES_DATA_CH%d_FTR_WAVE`
  (msg_show only), `PRES_TIME_CH%d_SRC`, `PRES_DATA_CH%d_SRC_WAVE`, `PRES_DATA_CH%d_CAL_WAVE`,
  `PRES_BEST_CH%d` (`'best_indx=%d best_time=%.3f tri_time=%.3f'`), `PRES_DATA_CH%d_CAL_TURN`
  (msg `str(bst_indx)`).
- **objdump** (read-only, listed per the rules):
  `arm-none-eabi-objdump -d --start-address=0x19ee4 --stop-address=0x19fdc ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so`
  (identity -> GOT `+0x2a0` True; long: size/digit compared with `r2`; float compare; fallback
  `PyObject_RichCompare(.., 2)`: `x == N`);
  `... --start-address=0xfd28c --stop-address=0xfd360` (identity -> `+0x284` False; long size 0
  -> False; float `== 0.0` -> False; fallback `RichCompare(.., 3)`: `x != 0`);
  `... --start-address=0x162b4 --stop-address=0x162d4` (`sdiv`/`mls` + floor fix-up);
  `... --start-address=0x9bbb0 --stop-address=0x9bcf8` (`vdiv d8/d9`, d9 = `d0` constant;
  fallback `PyNumber_TrueDivide(r0, r1)`) and its call site
  `... --start-address=0x102380 --stop-address=0x1023a4` (`r0` = the difference, `r1` = module
  float constant, `d0` = 1.0); `... --start-address=0x1c920 --stop-address=0x1c9a0` (cached
  unbound C-method call, METH_O/FASTCALL dispatch); `0x17cb4`, `0x17788`, `0x1d850`, `0x17a50`
  (callee sets only: list slice, `PyNumber_Index`+`PyLong_AsSsize_t`, set-item-int with
  `sq_ass_item`, `_PyLong_Copy` + negate).
- **S** `PrtouchPres.get_bst_time/{rising, falling, two_chunks, not_triggered, msg_show,
  cal_fter_off, cal_fter_smoothing, flat, empty_buffer_triggered, mask_outside_channels}` on
  8 samples 0.78125 ms apart:
  - `rising` returns `(4, -0.00234375, 0, 8)`: the index of the turn, its time before the last
    sample, `tri_time` 0, `buf_len`; `falling` (the same wave negated) gives the same calibrated
    wave and result (170's sign flip); `two_chunks` (5 + 3 samples, second read `idx=5 len=3`)
    the same as `rising`.
  - `not_triggered` (`tri_chxs` 0): `(0, -1, 0, 8)`, the source pass only.
  - `msg_show`: the filtered pass (`is_src=0`, titles `..._FTR`) before the source pass.
  - `cal_fter_off` `(0, 0, 0)`: the calibrated wave is the source wave; `cal_fter_smoothing`
    `(5, 1, 0.5)`: stage 3 changes the wave, not the result here.
  - Edges as listed: `flat` -> `ZeroDivisionError: float division by zero` (195),
    `empty_buffer_triggered` -> `IndexError` (170), `mask_outside_channels` (`tri_chxs` 16) ->
    `ZeroDivisionError: division by zero` (204).
- **Confidence:** high (S settles the 175 conditional, the 198 reconstruction and the results; the
  `tri_time` 0 is the runtime value).

### `cmd_READ_PRES(self, gcmd)` - pw `0x9f3f8`, impl `0x9bcf8`, lines 207-224

```
208 cnt = gcmd.get_int('C', default=128)
209 self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
210 self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
211 self.prtouch.print_msg('READ_PRES', 'Pres acq_tkms:{} ded_tkms:{}'.format(self.acq_tkms, self.ded_tkms))
212 self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0), 0, 0, 0, 128, 128, 0, int(self.ded_tkms)])
213 while len(self.pres_time[0]) < cnt:
214     self.prtouch.delay_s(0.05)
215 self.cmd_stop.send([self.oid, 1])
216 info_fun = lambda lst, ft: ('[CFG=0x%02X MIN=%.4f MAX=%.4f DIF=%.4f AVG=%.4f] ' if ft else '[CFG=0x%02X MIN=%.0f MAX=%.0f DIF=%.0f AVG=%.0f] ') % (self.cfg_regs, min(lst), max(lst), max(lst) - min(lst), sum(lst) / len(lst))
217 for i in range(self.sen_cout):
218     self.pres_time[i] = [t - self.pres_time[i][idx] for idx, t in enumerate(self.pres_time[i][1:])]
219     self.prtouch.print_msg('PRES_TIME_CH%d_SRC_WAVE' % i, msg=str([round(t, 4) for t in self.pres_time[i][-cnt:]]), force=True)
220     self.prtouch.print_msg('PRES_DATA_CH%d_FTR_WAVE' % i, msg=str(self.pres_data[i][-cnt:]), force=True)
221 for i in range(self.sen_cout):
222     self.prtouch.print_msg('PRES_TIME_CH%d_INFO' % i, msg=info_fun(self.pres_time[i][-cnt:], True), force=True)
223 for i in range(self.sen_cout):
224     self.prtouch.print_msg('PRES_DATA_CH%d_INFO' % i, msg=info_fun(self.pres_data[i][-cnt:], False), force=True)
```

Lambda `lambda1` (pw `0x35290`, impl `0x34eb8`, line 216): parameter names `lst`, `ft` (pw keyword
table `n_lst`, `n_ft`); `IsTrue(ft)` picks the `%.4f` text when true, `%.0f` when false; then the
same 5-tuple evaluation order as the `_handle_resault` lambda.

- **D** `PrtouchPres_cmd_READ_PRES@0009bcf8`: closure scope (`FUN_000182f4`, *inference*) holds
  `self`. Py 208 `PyObject_Call(get_int, ('C',), {'default': 128})` (`tuple_0014cd48`). Py 209
  three positionals `(self._handle_resault, n_resault_prtouch_pres, self.oid)`. Py 211
  `'Pres acq_tkms:{} ded_tkms:{}'.format(acq_tkms, ded_tkms)`, `print_msg(n_READ_PRES, text)`
  positional. Py 212 `PyList_New(10)` slots `0` oid, `1` cfg_regs, `2`
  `seconds_to_clock(FUN_0009bbb0(acq_tkms, 1000.0))` (= `acq_tkms / 1000.0`), `3..5` `int_0`,
  `6..7` `int_128`, `8` `int_0`, `9` `int(ded_tkms)` (`PyLong_Type` check else `PyNumber_Long`).
  Py 213 `RichCompare(len(pres_time[0]), cnt, 0)` (`<`); py 214 `delay_s(float_0_05)`.
  Py 215 list `[oid, int_1]`. Py 218 `pres_time[i][1:]` (`GetSlice(..,1,..)`), enumerate counter
  from `int_0`, element `t - self.pres_time[i][idx]` (old list, re-fetched per element).
  Py 219/220/222/224 kwargs `{'msg': .., 'force': True}`; 222 passes `True`, 224 `False` to the
  lambda positionally.
- **V:** `self, gcmd, cnt, info_fun, i, idx, t`; 218 `for idx, t in enumerate(...)` (V order
  `idx, t`), 219 reuses `t` (same C slot `local_88`), *inference* on 219.
- **Branches:** py 213 loop until channel 0 holds `cnt` samples; py 216 `ft` in the lambda;
  loops over `sen_cout`.
- **Edges:** no timeout: no data -> loops forever in 0.05 s steps. `C=` unparsable -> Creality
  `get_int` returns `None` -> `TypeError` at 213 (`int < None`) -> non-`CommandError` out of a
  G-code handler (shutdown path). `cnt` larger than the data the handler delivers in
  practice still terminates only by count.
- **Calls out:** `gcmd.get_int`; `self.mcu.register_response(cb, name, oid)`;
  `self.mcu.seconds_to_clock`; `self.cmd_start.send`, `self.cmd_stop.send`;
  `self.prtouch.print_msg` (7 sites); `self.prtouch.delay_s(0.05)`.
- **MCU traffic:**
  - Re-registers `_handle_resault` for `('resault_prtouch_pres', oid)` (undoes the pop left by
    earlier `cmd_read` queries).
  - `start_prtouch_pres oid=<oid> cfg_regs=<pres_cfg_regs, default 60> acq_tick=<int(acq_tkms/1000 * CLOCK_FREQ)>
    ned_tftr=0 ned_hftr=0 ned_lftr=0 min_hold=128 max_hold=128 add_hold=0 lmt_dead=<int(pres_ded_tkms)>`;
    defaults: `acq_tkms` 0.78125 ms -> 93750 ticks at 120 MHz (HX711: 12.0 -> 1440000; ADC: 1.0
    -> 120000), `ded_tkms` 128.0 -> 128 (HX711 12.0 -> 12). Reply `ack_prtouch` (fields not read).
  - Then samples arrive unsolicited as `resault_prtouch_pres` into `_handle_resault`: holds
    128/128 select the firmware's streaming mode, which packs each sample's tick and value and
    sends them once past 41 bytes (`notes/prtouch_mcu_firmware.md`, "The trigger").
  - `stop_prtouch_pres oid=<oid> sta_swap=1` -> `ack_prtouch` (not read).
- **WALL:** py 212 starts pressure acquisition on `nozzle_mcu` (with zero filter values and
  128/128 holds: streaming, the trigger skipped and `PA15` untouched, same section); py 215 stops
  it (`sta_swap=1`).
- **G-code emitted:** none. **Logs:** `print_msg('READ_PRES', 'Pres acq_tkms:{} ded_tkms:{}')`;
  titles `PRES_TIME_CH%d_SRC_WAVE`, `PRES_DATA_CH%d_FTR_WAVE`, `PRES_TIME_CH%d_INFO`,
  `PRES_DATA_CH%d_INFO`, all `force=True`.
- **S** `PrtouchPres.cmd_READ_PRES/two_frames` (board, `C=6`, two frames of 4 samples, one per
  0.05 s wait): `start_prtouch_pres [1, 60, 93750, 0, 0, 0, 128, 128, 0, 128]`, two waits,
  `stop_prtouch_pres [1, 1]`; 218 leaves 7 intervals of 0.00078125 s and 219-224 print the last 6
  (`PRES_DATA_CH0_INFO` `[CFG=0x3C MIN=101 MAX=600 DIF=499 AVG=271] `); `pres_data` keeps all 8.
- **Confidence:** high.

### `cmd_TEST_PRES_AMPLITUDE(self, gcmd)` - pw `0xa4dcc`, impl `0x9f5a4`, lines 228-288

```
229 self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='Start', force=True)
(230)
231 self.prtouch.prtouch_state['pres_state'] = True
232 self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]
233 self.test_pres_amplitude_loop_cnt = self.test_pres_amplitude_cnt
(234) try:
(235)     base_dir = '/mnt/UDISK'
236     self.mcu.register_response(self._handle_resault, 'resault_prtouch_pres', self.oid)
237     test_pres_amplitude_path = os.path.join(base_dir, 'creality/userdata/pres_test/')
238     if not os.path.exists(test_pres_amplitude_path):
239         os.mkdir(test_pres_amplitude_path)
(240)
241     self.test_pres_amplitude_file = open(test_pres_amplitude_path + 'test_pres_amplitude.csv', 'w')
(242)
243     self.gcode.run_script_from_command('M104 S50')
244     self.prtouch.disturb_ctl(True)
245     self.prtouch.delay_s(10)
246     self.pres_diff_isOK_cnt = [0, 0, 0, 0]
247     self.pres_data_amplitude = [[], [], [], []]
248     self.pres_time, self.pres_data = [[], [], [], []], [[], [], [], []]
249     self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0), 0, 0, 0, 128, 128, 0, int(self.ded_tkms)])
(250-251)
252     time_out = self.test_pres_amplitude_cnt * 20
253     while self.test_pres_amplitude_loop_cnt:
254         self.prtouch.delay_s(0.05)
255         time_out -= 1
(256)
257         if time_out == 0:
258             raise ValueError('TEST_PRES_AMPLITUDE TIMEOUT')
(259)
260     self.cmd_stop.send([self.oid, 1])
(261-262)
263     for i in range(self.sen_cout):
264         scale = self.pres_diff_isOK_cnt[i] / self.test_pres_amplitude_cnt * 100
265         data_str = 'CH{},PASS,{},Scale,{:.2f}%,ok_cnt,{},test_cnt,{},ok_thrs,{},(>={}% is PASS),pres_data_amplitude,{}\n'.format(
266             i, 'True' if scale >= self.test_pres_amplitude_scale else 'False', scale, self.pres_diff_isOK_cnt[i], self.test_pres_amplitude_cnt, self.test_pres_amplitude_threshold, self.test_pres_amplitude_scale, str(self.pres_data_amplitude[i]).replace('[', '').replace(']', ''))
267         self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg=data_str, force=True)
268         self.test_pres_amplitude_file.write(data_str)
269         if i == 0:
270             self.prtouch.prtouch_state['pres_state'] = True if scale >= self.test_pres_amplitude_scale else False
271             self.prtouch.prtouch_state['pres_data'] = [data for data in self.pres_data_amplitude[i]]
(272)
273     self.gcode.run_script_from_command('M104 S0')
274     self.prtouch.disturb_ctl(False)
275     if self.test_pres_amplitude_file is not None:
276         self.test_pres_amplitude_file.close()
277     self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='Finish', force=True)
(278)
279 except Exception as err:
280     self.prtouch.print_msg('TEST_PRES_AMPLITUDE', msg='ERROR', force=True)
281     self.cmd_stop.send([self.oid, 1])
282     self.prtouch.prtouch_state['pres_state'] = False
283     self.prtouch.prtouch_state['pres_data'] = [0 for i in range(self.test_pres_amplitude_cnt)]
284     self.gcode.run_script_from_command('M104 S0')
285     self.prtouch.disturb_ctl(False)
286     if self.test_pres_amplitude_file is not None:
287         self.test_pres_amplitude_file.close()
288     logging.error(err)
```

- **D** `PrtouchPres_cmd_TEST_PRES_AMPLITUDE@0009f5a4`: py 229/267/277/280 `PyObject_Call(print_msg,
  ('TEST_PRES_AMPLITUDE',), {'msg': .., 'force': True})` (`tuple_0014cd54`; `n_Start`/`n_Finish`/
  `n_ERROR` are interned strings). Py 232/283 `ListComp_Append(.., int_0)` over
  `range(test_pres_amplitude_cnt)`. `ExceptionSave` after py 233 opens the `try`; `base_dir` is a
  **local** set to the literal `'/mnt/UDISK'` (V lists `base_dir`; `k__mnt_UDISK`), not the
  module global. Py 238 `IsTrue(exists(...))`, false -> 239. Py 241 `builtin_open(path + 'test_pres_amplitude.csv', 'w')`.
  Py 243/273/284 `self.gcode.run_script_from_command(..)` (the stock `GCodeDispatch` method,
  `gcode.py:420`, attribute `gcode` of this class). Py 245 `delay_s(int_10)`. Py 249 list as
  `cmd_READ_PRES` py 212. Py 252 `test_pres_amplitude_cnt * int_20`. Py 253 `IsTrue(loop_cnt)`.
  Py 255 `PyInt_SubtractObjC(time_out, 1)` (in-place). Py 257 `FUN_00019ee4(time_out, int_0)`
  (`== 0`). Py 258 `ValueError(('TEST_PRES_AMPLITUDE TIMEOUT',))` + `Raise`, caught by 279.
  Py 264 `isOK_cnt[i] / cnt` true division, `* int_100`. Py 265 `.format` with 8 positionals in
  the order shown; `'True'`/`'False'` are the interned strings `n_True`/`n_False` (strings, not
  bools). Py 269 `FUN_00019ee4(i, int_0)`. Py 270 `RichCompare(scale, scale_cfg, 5)` (`>=`) ->
  `Py_True`/`Py_False`. Py 279 `ExceptionMatches(.., PyExc_Exception)`, `GetException`;
  py 288 `logging.error(err)` (module global `logging`). Py 275/286 `!= None` identity test.
- **V:** `self, gcmd, base_dir, test_pres_amplitude_path, time_out, i, scale, data_str, err, data`;
  271's comprehension variable is `data` (the only comprehension-level name; 232/283 reuse `i`).
- **Branches:** py 238 directory missing -> mkdir; py 253 loop while `loop_cnt` truthy (decremented
  by `_handle_resault` py 128 per completed round); py 257 timeout; py 266/270 `scale >= scale_cfg`;
  py 269 channel 0 only updates `prtouch_state`; py 275/286 file open; any `Exception` in 235-277
  -> 280-288 (then returns `None`; the exception is swallowed).
- **Edges:** `gcmd` unused. Timeout: `cnt*20` polls of `delay_s(0.05)` (defaults 20 rounds -> 400
  polls, about 20 s plus delay overhead); round size `TEST_PRES_AMPLITUDE_READ_CNT` 128 samples.
  `loop_cnt` is **not** reset on the error path: if the error happened before the rounds finished,
  later unsolicited `resault_prtouch_pres` frames keep running rounds against a **closed** file
  (`ValueError: I/O operation on closed file` in the handler). `open` failing -> file stays `None`
  and the same handler path raises `AttributeError`. `cmd_start.send` error (no ack) -> caught,
  `cmd_stop.send` in the handler can raise again (escapes, shutdown path).
- **Calls out:** `self.prtouch.print_msg` (5 sites), `self.prtouch.prtouch_state[...] = ...`
  (5 stores), `self.mcu.register_response`, `os.path.join/exists`, `os.mkdir`, `open`,
  `self.gcode.run_script_from_command` (3), `self.prtouch.disturb_ctl(True/False)` (3),
  `self.prtouch.delay_s(10)` and `(0.05)`, `self.cmd_start.send`, `self.cmd_stop.send` (2),
  file `write` (via the handler and py 268), `close`, `logging.error`.
- **MCU traffic:** `register_response(_handle_resault, 'resault_prtouch_pres', oid)`; start as in
  `cmd_READ_PRES` (`ned_*` 0, holds 128/128/0, `lmt_dead` int(ded_tkms)); unsolicited
  `resault_prtouch_pres` stream consumed by `_handle_resault` rounds; `stop_prtouch_pres
  oid=<oid> sta_swap=1` on success and on error.
- **WALL:** py 243 `M104 S50` (nozzle heater target 50); py 244 `disturb_ctl(True)` (*inference*
  from the help text: E motor fan and heating fan on); py 249 pressure acquisition start; py 260
  stop; py 273 `M104 S0`; py 274 `disturb_ctl(False)`; error path py 281 stop, 284 `M104 S0`,
  285 `disturb_ctl(False)`.
- **G-code emitted:** `M104 S50` (always, before the test), `M104 S0` (success or error).
- **Logs:** `print_msg` title `TEST_PRES_AMPLITUDE` with `Start`, the per-channel `data_str`,
  `Finish` or `ERROR`; `logging.error(err)` (ERROR level, the exception object). File
  `/mnt/UDISK/creality/userdata/pres_test/test_pres_amplitude.csv`.
- **S** `PrtouchPres.cmd_TEST_PRES_AMPLITUDE/{quiet, quiet_and_noisy, timeout}` (board, `cnt` 2,
  `read_cnt` 4, `os` stubbed so the directory test fails and `mkdir` is recorded, not run):
  - `quiet`: `M104 S50`, `disturb_ctl(True)` (fan 1.0 -> 0.6), `delay_s(10)`, start as
    `cmd_READ_PRES`, two rounds, stop, `CH0,PASS,True,Scale,100.00%,...,pres_data_amplitude,3, 4`,
    `M104 S0`, `disturb_ctl(False)`, `Finish`; `prtouch_state['pres_data']` `[3, 4]`; the CSV file
    holds rounds `_0` and `_1` and the CH0 line.
  - `quiet_and_noisy`: `PASS,False,Scale,50.00%`, `pres_state` `False`, data `[3, 4901]`.
  - `timeout` (no samples): 20 polls, then `ERROR`, `stop_prtouch_pres`, `M104 S0`,
    `disturb_ctl(False)`, `logging.error(ValueError('TEST_PRES_AMPLITUDE TIMEOUT'))`, returns
    `None`; `pres_state` `False`, `pres_data` `[0, 0]`, and `test_pres_amplitude_loop_cnt` stays 2
    (issues).
- **Confidence:** high.

### `cmd_TEST_PRES(self, gcmd)` - pw `0xa69f8`, impl `0xa4f74`, lines 292-300

```
293 self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0),
294                      int(self.tri_fter[0]), int(self.tri_fter[1]), int(self.tri_fter[2] * 1000),
295                      self.tri_hold[0], self.tri_hold[1], self.tri_hold[2], int(self.ded_tkms)])
296 while self.cmd_read.send([self.oid, 2, 0, 0, 0])['tri_chxs'] == 0:
297     self.prtouch.delay_s(0.1)
298 self.cmd_stop.send([self.oid, 1])
299 bst_indx, bst_time, tri_time, buf_len = self.get_bst_time()
300 self.prtouch.print_msg('DEBUG', 'bst_time=%.4f, tri_time=%.4f' % (bst_time, tri_time))
```

- **D** `PrtouchPres_cmd_TEST_PRES@000a4f74`: py 293 `PyList_New(10)` (error line 293) slots
  `[oid, cfg_regs, seconds_to_clock(acq_tkms / 1000.0), int(tri_fter[0]), int(tri_fter[1]),
  int(tri_fter[2] * int_1000), tri_hold[0], tri_hold[1], tri_hold[2], int(ded_tkms)]`; element
  reads report 294/295, so one statement spanning 293-295. Py 296 list `[oid, int_2, int_0, int_0, int_0]`,
  `['tri_chxs']`, `FUN_00019ee4(.., int_0)` (`== 0`); false -> 298. Py 298 `[oid, int_1]`.
  Py 299 4-way unpack (`RaiseNeedMoreValuesError`/`RaiseTooManyValuesError(4)`). Py 300 tuple
  slots: 2nd and 3rd unpacked values; `print_msg(n_DEBUG, text)` two positionals.
- **Branches:** py 296 poll until any channel bit set.
- **Edges:** `gcmd` unused; no timeout (never triggered -> loops forever at 0.1 s);
  `get_bst_time` errors propagate.
- **Calls out:** `self.cmd_start.send`, `self.cmd_read.send`, `self.cmd_stop.send`,
  `self.mcu.seconds_to_clock`, `self.prtouch.delay_s(0.1)`, `self.get_bst_time()`,
  `self.prtouch.print_msg`.
- **MCU traffic:** `start_prtouch_pres oid cfg_regs=<pres_cfg_regs 60> acq_tick=<93750 default>
  ned_tftr=int(pres_tri_fter[0]) (5) ned_hftr=int(pres_tri_fter[1]) (1)
  ned_lftr=int(pres_tri_fter[2]*1000) (800) min_hold=pres_tri_hold[0] (2000)
  max_hold=pres_tri_hold[1] (20000) add_hold=pres_tri_hold[2] (1000) lmt_dead=int(pres_ded_tkms) (128)`
  (defaults from `init.txt`; ADC variant `pres_tri_hold` (3, 3072, 0)). Then header polls
  `read_prtouch_pres is_src=2 ch=0 idx=0 len=0` reading `tri_chxs`; `stop_prtouch_pres sta_swap=1`;
  then the `get_bst_time` reads.
- **WALL:** py 293 arms the pressure trigger on `nozzle_mcu` (thresholds above; *inference*: the
  MCU drives the swap pin on trigger, which the step MCU sees); py 298 stops it.
- **G-code emitted:** none. **Logs:** `print_msg('DEBUG', 'bst_time=%.4f, tri_time=%.4f')`.
- **S** `PrtouchPres.cmd_TEST_PRES/triggered_second_poll` (board): `start_prtouch_pres
  [1, 60, 93750, 5, 1, 800, 4000, 10000, 500, 128]` (the board's `pres_tri_hold` 4000/10000/500),
  two header polls (`tri_chxs` 0, then 1), `stop_prtouch_pres [1, 1]`, the `get_bst_time` reads
  (filtered pass first: the board sets `prth_msg_show`), `DEBUG` `bst_time=-0.0023,
  tri_time=0.0000`.
- **Confidence:** high.

---

## PrtouchStep

### `__init__(self, config, prtouch)` - pw `0x9b98c`, impl `0x9a7ec`, lines 304-320

```
305 self.printer, self.config = config.get_printer(), config
306 self.prtouch = prtouch
307 self.toolhead = None
308 self.cmd_start, self.cmd_stop = None, None
309 self.cmd_read, self.cmd_cnt, self.per_step_mm, self.mcu_freq, self.acq_tkms = None, None, 0, 0, 1.0
311 self.steppers = [None, None, None]
312 self.tri_sped, self.rdy_sped = config.getfloat('speed', default=1.0, above=0.0), config.getsection('bed_mesh').getfloat('speed', default=100)
313 self.stp_base = config.getfloat('step_stp_base', default=2 if config.has_section('tmc2209 stepper_z') else 1)
315 self.ppins = self.printer.lookup_object('pins')
316 self.swap_pin = self.ppins.parse_pin(config.get('step_swap_pin'), True, True)
317 self.mcu = self.swap_pin['chip']
318 self.oid = self.mcu.create_oid()
320 self.mcu.register_config_callback(self.build_config)
```

- **D** `PrtouchStep___init__@0009a7ec`, calls and values as `init.txt` (`PrtouchStep`); 313 default
  2 with `[tmc2209 stepper_z]` (`init.tmc2209_stepper_z-section.txt`). Both `speed` reads report
  312; the 309/312 groupings are *inference* on form.
- **S** the `__init__` re-runs above. **MCU:** `mcu.create_oid()`. **Confidence:** high.


### `build_config(self)` - pw `0xa8dc8` (METH_O, one function), lines 323-338

```
324 self.acq_tkms = self.config.getfloat('step_acq_tkms', default=self.prtouch.pres.acq_tkms / 2.0, minval=0.01, maxval=1000)
325 self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')
326 self.toolhead = self.printer.lookup_object('toolhead')
327 for stepper in self.toolhead.get_kinematics().get_steppers():
328     self.steppers[0] = stepper if stepper.is_active_axis('x') else self.steppers[0]
329     self.steppers[1] = stepper if stepper.is_active_axis('y') else self.steppers[1]
330     self.steppers[2] = stepper if stepper.is_active_axis('z') else self.steppers[2]
331 self.per_step_mm = self.stp_base * self.steppers[2].get_step_dist()
(332)
333 self.mcu.add_config_cmd('config_prtouch_step oid=%d oid_xstp=%d oid_ystp=%d oid_zstp=%d swp_pin=%s' % (self.oid, self.steppers[0].get_oid(), self.steppers[1].get_oid(), self.steppers[2].get_oid(), self.swap_pin['pin']))
(334)
335 self.cmd_start = self.mcu.lookup_query_command('start_prtouch_step oid=%c aqc_tick=%u', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
336 self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_step oid=%c', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
337 self.cmd_read = self.mcu.lookup_query_command('read_prtouch_step oid=%c idx=%c len=%c', 'resault_prtouch_step oid=%c buf_len=%c idx=%c len=%c ticks=%.*s datas=%.*s', oid=self.oid)
338 self.cmd_cnt = self.mcu.lookup_query_command('cont_prtouch_step oid=%c', 'resault_prtouch_step_cnt oid=%c cnt_x=%i cnt_y=%i cnt_z=%i', oid=self.oid)
```

- **D** `PrtouchStep_build_config@000a8dc8` (`param_2` = self): py 324 kwargs `default` =
  `FUN_0009bbb0(self.prtouch.pres.acq_tkms, 2.0)` (`acq_tkms / 2.0`), `minval` `float_0_01`,
  `maxval` `int_1000`; positional `('step_acq_tkms',)` (`tuple_0014cd74`). Py 328-330: on
  `IsTrue(is_active_axis(..)) == 0` the value is `self.steppers[k]` (re-read), else `stepper`;
  both arms store through `FUN_0001d850(self.steppers, k, value)` (set-item-int), i.e. a
  conditional expression, not an `if` statement. Py 331 `stp_base * steppers[2].get_step_dist()`.
  Py 333 tuple slots `oid, steppers[0].get_oid(), steppers[1].get_oid(), steppers[2].get_oid(), swap_pin['pin']`
  (the three `get_oid` calls in that order).
- **Branches:** per stepper and axis: active -> replace slot, else keep. The last stepper active on
  an axis wins (settles the surface *inference*); on corexy `stepper_x` and `stepper_y` are both
  active on x and y, so slots 0 and 1 end on the later one in `get_steppers()` order.
- **Edges:** no stepper active on an axis -> slot stays `None` -> `AttributeError` at 331 (z) or
  333. The `step_acq_tkms` default is **computed at run time** from `pres.acq_tkms`
  (`0.78125/2 = 0.390625`; HX711 `6.0`; ADC `0.5`), not a compiled constant.
- **Calls out:** `self.config.getfloat(...)`, `self.mcu.get_constant_float('CLOCK_FREQ')`,
  `self.printer.lookup_object('toolhead')`, `toolhead.get_kinematics().get_steppers()`,
  `stepper.is_active_axis('x'|'y'|'z')`, `steppers[2].get_step_dist()`, `get_oid()` x3,
  `self.mcu.add_config_cmd(str)`, `self.mcu.lookup_query_command` x4.
- **MCU traffic:** config `config_prtouch_step oid=<step oid on mcu> oid_xstp=<x stepper oid>
  oid_ystp=<y stepper oid> oid_zstp=<z stepper oid> swp_pin=<step_swap_pin pin, board PC7>`
  (the `!` invert of `!PC7` is parsed in `__init__` and **not** sent). Query wrappers built; none
  sent here. `mcu_freq` stored for the tick conversions elsewhere.
- **WALL:** py 333 makes the main MCU watch the x/y/z step counters and the swap pin.
- **G-code emitted / Logs:** none.
- **S** `PrtouchStep.build_config/board`: `config_prtouch_step oid=6 oid_xstp=1 oid_ystp=1
  oid_zstp=3 swp_pin=PC7`: `steppers` `[stepper_y, stepper_y, stepper_z1]` (the last stepper
  active on each axis; corexy, issues), `acq_tkms` 0.390625 (half the pressure rate),
  `per_step_mm` 0.0025, `mcu_freq` 120000000.0, the four query commands.
- **Confidence:** high.

### `get_bst_zoft(self, pres_bst_time)` - pw `0x34d08`, impl `0x32134`, lines 341-362

```
342 params = self.cmd_read.send([self.oid, 0, 0])
343 buf_len, idx, step_time, step_data = params['buf_len'], 0, [], []
344 while idx < buf_len:
345     params = self.cmd_read.send([self.oid, idx, buf_len - idx])
346     step_time.extend([self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d)) for d in self.prtouch.unzip_data(params['ticks'], False)[1]])
347     step_data.extend([round(self.steppers[2].mcu_to_commanded_position(d), 3) for d in self.prtouch.unzip_data(params['datas'], True)[1]])
348     idx += params['len']
(349-350)
351 step_time = [t - step_time[-1] for t in step_time]
352 if pres_bst_time <= -1:
353     return step_time[-1], step_data[-1], 0, -1, 0
(354)
355 bst_indx = min(enumerate(step_time), key=lambda x: abs(x[1] - pres_bst_time))[0]
356 bst_zpos = step_data[bst_indx]
357 bst_zoft = step_data[-1] - bst_zpos
(358)
359 self.prtouch.print_msg('STEP_TIME', msg=str([round(t, 4) for t in step_time]))
360 self.prtouch.print_msg('STEP_DATA', msg=str([round(t, 4) for t in step_data]))
(361)
362 return bst_indx, step_time[bst_indx], step_data[-1], bst_zpos, abs(bst_zoft)
```

Lambda `lambda2` (pw `0x1dc44`, impl `0x1db10`, line 355): `abs(x[1] - pres_bst_time)`
(`GetItemInt_Fast(arg, 1)`, closure cell `pres_bst_time`, `PyNumber_Absolute`).

- **D** `PrtouchStep_get_bst_zoft@00032134`: closure scope (`FUN_00018274`, *inference*) holds
  `pres_bst_time`. Py 342 list `[oid, int_0, int_0]`. Py 343: `params['buf_len']`, then
  `local_58 = int_0`, two `PyList_New(0)` all on 343; V order `params, buf_len, idx, step_time,
  step_data` matches one tuple assignment (*inference* on form). Py 344 `RichCompare(idx, buf_len, 0)`
  (`<`). Py 345 `[oid, idx, buf_len - idx]`. Py 346/347 `FUN_00016c40(list, newlist)` =
  `list.extend` fast path (objdump `0x16c40`: calls `_PyList_Extend`). Py 347 `round(.., int_3)`
  on `self.steppers[2].mcu_to_commanded_position(d)`. Py 351 indexed loop over the old list,
  `GetItemInt_List_Fast(step_time, -1)` per element, result rebinds `step_time` (later uses read
  the new list). Py 352 `RichCompare(pres_bst_time, int_m1, 1)` (`<=`). Py 353 tuple
  `(step_time[-1], step_data[-1], int_0, int_m1, int_0)`. Py 355 `min(enumerate(step_time),
  key=<lambda>)` via `PyObject_Call(builtin_min, (enumerate(..),), {'key': f})`, then `[0]`.
  Py 359/360 `round(t, int_4)`, kwargs `{'msg': ..}`, titles `n_STEP_TIME`/`n_STEP_DATA`.
  Py 362 tuple `(bst_indx, step_time[bst_indx], step_data[-1], bst_zpos, abs(bst_zoft))`.
- **V / names:** `self, pres_bst_time, params, buf_len, idx, step_time, step_data, bst_indx,
  bst_zpos, bst_zoft, d, t`; 346/347 share one C slot (`local_5c`) and 351/359/360 another
  (`local_70`); with V order `d, t` this gives `d` and `t` as written (*inference*, not observable).
- **Branches:** py 344 read loop; py 352 `pres_bst_time <= -1` (`get_bst_time` returned -1: no
  trigger) -> early return; else best match by nearest time.
- **Edges:** `buf_len` 0 -> `IndexError` at 351/353 (`step_time[-1]` on empty). `params['len']`
  0 with `idx < buf_len` -> endless loop. The early return's first element is `step_time[-1]`,
  which after 351 is `0` (or `0.0`), not an index.
- **Calls out:** `self.cmd_read.send` (2 sites); `self.prtouch.unzip_data` (2);
  `self.mcu.clock32_to_clock64`, `self.mcu.clock_to_print_time`;
  `self.steppers[2].mcu_to_commanded_position(steps)` (stock `MCU_stepper`); `print_msg` x2.
- **MCU traffic:** `read_prtouch_step oid=<step oid> idx=0 len=0` -> `resault_prtouch_step`, field
  `buf_len`; then `idx=idx len=buf_len-idx` chunks; fields read `ticks` (unsigned delta stream
  -> MCU clock -> print time), `datas` (signed delta stream -> z stepper position in steps ->
  `mcu_to_commanded_position` -> mm, rounded to 3 places), `len` (advance). Not read:
  `buf_len` of the later replies, `idx`, `oid`. Times made relative to the last sample (351);
  `pres_bst_time` (from `get_bst_time`, relative to the pressure MCU's last sample) is matched
  against these relative step times (*inference*: the two buffers are assumed to end at the same
  moment).
- **WALL:** none (reads; the result feeds the z offset the caller applies).
- **G-code emitted:** none. **Logs:** `print_msg('STEP_TIME', msg=...)`, `print_msg('STEP_DATA', msg=...)`.
- **S** `PrtouchStep.get_bst_zoft/{matched, no_pressure_trigger, two_chunks, empty_buffer}`
  (Z 2.0 -> 1.93 mm in 0.01 mm steps): `matched` (-0.002 s) -> `(4, -0.00234375, 1.93, 1.96,
  0.03)`; `no_pressure_trigger` (-1) -> `(0.0, 1.93, 0, -1, 0)` (353, no logs); `two_chunks`
  (reads `idx=0 len=8` then `idx=3 len=5`) -> index 2 for -0.004 s; `empty_buffer` ->
  `ValueError: min() arg is an empty sequence` (355; 351 passes on an empty list).
- **Confidence:** high.

---

## PrtouchApax

### `__init__(self, config, prtouch)` - pw `0xfbb94`, impl `0xf7768`, lines 365-410

```
366 self.printer = config.get_printer()
367 self.prtouch = prtouch
368 self.cmd_start, self.cmd_stop = None, None
369 self.toolhead = None
370 self.mcu_freq, self.oid_estp = None, None
371 self.mcu = prtouch.pres.mcu
372 self.oid = prtouch.pres.oid
373 self.per_step_mm, self.activate = 0, False
374 self.chk_info = [[0x0FFFFFFF, -0x0FFFFFFF, 0, 0, 0, False, []] for _ in range(prtouch.pres.sen_cout)]
376 self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
377 self.dbg_file, self.sys_limt, self.pas_fila = [], [], {}
379 self.run_limt = config.getfloatlist('apax_run_limt', default=[5000, 5000, 500, 5])
380 self.apa_limt = config.getfloatlist('apax_apa_limt', default=[20, 180])
381 self.run_cont = config.getint('apax_run_cont', default=51, minval=3, maxval=100)
382 self.run_pose = config.getfloatlist('apax_pos_star', default=[10.8, 20, 0.28, 180])
383 self.run_frdo = config.getfloat('apax_run_frdo', default=1.0, minval=..., maxval=5.0)
385 self.max_pavl = config.getfloatlist('apax_max_pavl', default=[0.1, 0.16])
386 self.ned_hold = config.getint('apax_ned_hold', default=50000, minval=6000, maxval=100000)
387 self.oft_rest = config.getfloat('apax_oft_rest', default=0.0, minval=-0.1, maxval=0.1)
389 self.stp_base = config.getfloat('apax_stp_base', default=2 if config.has_section('tmc2209 extruder') else 1)
390 self.spx_cont = config.getint('apax_spx_cont', default=3, minval=..., maxval=10)
391 self.sys_pavl = 0.04 if prtouch.std_prfs is None else prtouch.std_prfs.getfloat('apax_sys_pavl', 0.04)
392 self.cal_fter = config.getfloatlist('apax_cal_fter', sep=',', default=..., count=2)
394 self.cfg_regs = config.getint('pres_cfg_regs', default=60)
395 self.acq_tkms = config.getfloat('apax_acq_tkms', default=<as PrtouchPres 61, on prtouch.pres.use_adcx>, minval=0.1, maxval=1000)
396 self.rdy_sped = config.getsection('bed_mesh').getfloat('speed', default=100)
398 self.mcu.register_config_callback(self._build_config)
399 self.mcu.register_response(self._handle_resault, 'resault_prtouch_apax', self.oid)
401 self.ppins = self.printer.lookup_object('pins')
402 self.activate = self.mcu == self.ppins.parse_pin(config.getsection('extruder').get('step_pin'), True, True)['chip']
404 if self.activate:
405     self.gcode = self.printer.lookup_object('gcode')
407     self.gcode.register_command('WAVE_APAX', self.cmd_WAVE_APAX, desc=self.cmd_WAVE_APAX_help)
408     self.gcode.register_command('AUTO_APAX', self.cmd_AUTO_APAX, desc=self.cmd_AUTO_APAX_help)
409     self.gcode.register_command('TEST_APAX', self.cmd_TEST_APAX, desc=self.cmd_TEST_APAX_help)
410     self.gcode.register_command('PRES_CHECK', self.cmd_PRES_CHECK, desc=self.cmd_PRES_CHECK_help)
```

- **D** `PrtouchApax___init__@000f7768`: lines from the names each line's error branches reference;
  keys, defaults and bounds are `init.txt`'s (`PrtouchApax`) where the `...` stands. 371-372: no
  oid of its own (S: `config_prtouch_apax oid=<pres oid>`). 391 reads the second `[prtouch*]`
  section's `apax_sys_pavl` (wrapper `__init__` 752-753). 394 reads the pressure section's own
  `pres_cfg_regs` again.
- **S** `PRTouchEndstopWrapper.__init__/saved_prtouch_default_as_read` (`apax.sys_pavl` 0.04 ->
  0.07), `/saved_prtouch_default_as_written` (a `sys_pavl` option, as `AUTO_APAX IS_SAVE` writes
  it, leaves 0.04: issues), `/tmc2209_extruder` (`stp_base` 2), the `pres_cfg_regs_*` runs (395).
- **Branches:** 402 the extruder step pin on the pressure MCU's chip (board: both on `nozzle_mcu`)
  -> the four APAX/PRES_CHECK commands; else none.
- **Confidence:** high (`...` defaults as `init.txt`).


### `_build_config(self)` - pw `0x9a7e4` (METH_O, one function), lines 413-421

```
414 self.toolhead = self.printer.lookup_object('toolhead')
415 p_extruder = self.printer.lookup_object('extruder')
416 self.per_step_mm = self.stp_base * p_extruder.extruder_stepper.stepper.get_step_dist()
417 self.oid_estp = p_extruder.extruder_stepper.stepper.get_oid()
418 self.mcu.add_config_cmd('config_prtouch_apax oid=%d oid_estp=%d' % (self.oid, self.oid_estp))
419 self.cmd_start = self.mcu.lookup_query_command('start_prtouch_apax oid=%c cfg_regs=%c acq_tick=%u', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
420 self.cmd_stop = self.mcu.lookup_query_command('stop_prtouch_apax oid=%c', 'ack_prtouch oid=%c err=%c expar0=%u expar1=%u', oid=self.oid)
421 self.mcu_freq = self.mcu.get_constant_float('CLOCK_FREQ')
```

- **D** `PrtouchApax__build_config@0009a7e4`: straight line, `tuple_0014ce24`/`2c` legends; py 418
  reads `self.oid_estp` back after storing it.
- **Branches:** none. **Edges:** no `extruder` object -> stock lookup error at connect.
- **Calls out:** `lookup_object('toolhead')`, `lookup_object('extruder')`,
  `extruder.extruder_stepper.stepper.get_step_dist()` / `.get_oid()`, `add_config_cmd`,
  `lookup_query_command` x2, `get_constant_float('CLOCK_FREQ')`.
- **MCU traffic:** config `config_prtouch_apax oid=<pres oid> oid_estp=<extruder stepper oid>`
  (same oid as `PrtouchPres`, established). `per_step_mm` = `apax_stp_base` (default 1, 2 with
  `[tmc2209 extruder]`) x extruder step distance; `mcu_freq` = `CLOCK_FREQ` (used by
  `_handle_resault`).
- **WALL:** py 418 makes `nozzle_mcu` watch the extruder stepper.
- **G-code emitted / Logs:** none. **Confidence:** high.
- **S** `PrtouchApax._build_config/board`: `config_prtouch_apax oid=1 oid_estp=0` on `nozzle_mcu`
  (the pressure oid, the extruder stepper's oid), `per_step_mm` 0.00215625 (the extruder's step
  distance), `mcu_freq` 120000000.0, `toolhead`, the two query commands.

### `_handle_resault(self, params)` - pw `0x31f84`, impl `0x2ac20`, lines 425-460

```
426 sen_idx, len_data = params['ch'], params['len']
427 tmp_time = [self.mcu.clock_to_print_time(self.mcu.clock32_to_clock64(d)) for d in self.prtouch.unzip_data(params['ticks'], False)[1]]
428 tmp_data = self.prtouch.unzip_data(params['datas'], True)[1]
429 tmp_espd = [round(self.per_step_mm / (v / self.mcu_freq) if v else 0, 3) for v in self.prtouch.unzip_data(params['espds'], False)[1]]
(430)
431 if self.chk_info[sen_idx][5] is True:
432     self.chk_info[sen_idx][6].extend(tmp_data)
433     if len(self.chk_info[sen_idx][6]) < 6: return
434     for i in range(1, len(self.chk_info[sen_idx][6]) - 5, 1):
435         v_abs = [abs(self.chk_info[sen_idx][6][i + j] - self.chk_info[sen_idx][6][i]) for j in range(5)]
436         self.chk_info[sen_idx][6][i] = self.chk_info[sen_idx][6][i + v_abs.index(min(v_abs))]
437     for v in self.chk_info[sen_idx][6][:-6]:
438         self.chk_info[sen_idx][4] += 1
439         if self.chk_info[sen_idx][4] >= 32:
440             self.chk_info[sen_idx][0] = min(self.chk_info[sen_idx][0], v)
441             self.chk_info[sen_idx][1] = max(self.chk_info[sen_idx][1], v)
442             self.chk_info[sen_idx][3] += v
(443-444)
445     self.chk_info[sen_idx][6] = self.chk_info[sen_idx][6][len(self.chk_info[sen_idx][6]) - 6:]
(446)   return
(447)
448 self.apax_time[sen_idx].extend(tmp_time)
449 self.apax_data[sen_idx].extend(tmp_data)
450 self.apax_espd[sen_idx].extend(tmp_espd)
451 max_cnt = int(60.0 / self.acq_tkms)
452 self.apax_time[sen_idx] = self.apax_time[sen_idx][len(self.apax_time[sen_idx]) - max_cnt:] if len(self.apax_time[sen_idx]) > int(max_cnt * 1.2) else self.apax_time[sen_idx]
453 self.apax_data[sen_idx] = self.apax_data[sen_idx][len(self.apax_data[sen_idx]) - max_cnt:] if len(self.apax_data[sen_idx]) > int(max_cnt * 1.2) else self.apax_data[sen_idx]
454 self.apax_espd[sen_idx] = self.apax_espd[sen_idx][len(self.apax_espd[sen_idx]) - max_cnt:] if len(self.apax_espd[sen_idx]) > int(max_cnt * 1.2) else self.apax_espd[sen_idx]
(455)
456 if self.prtouch.msg_show and len(self.dbg_file):
457     for i in range(len_data):
458         self.dbg_file[sen_idx].write('%.3f\t%d\t%.6f\n' % (self.apax_time[sen_idx][-len_data + i], self.apax_data[sen_idx][-len_data + i], self.apax_espd[sen_idx][-len_data + i]))
459     self.prtouch.print_msg('APAX_CH%d_CHART' % sen_idx, str([a for a in self.apax_data[sen_idx][-len_data:]]))
460     self.prtouch.print_msg('APAX_CH%d_CHART' % (sen_idx + 2), str([a for a in self.apax_espd[sen_idx][-len_data:]]))
```

- **D** `PrtouchApax__handle_resault@0002ac20`: py 426 `params['ch']` then `params['len']`.
  Py 427/428/429: `unzip_data(.., False)`, `(.., True)`, `(.., False)`, each `[1]`. Py 429 element:
  `IsTrue(v)`; false -> `int_0`; true -> `PyNumber_TrueDivide(per_step_mm, PyNumber_TrueDivide(v, mcu_freq))`;
  then `round(.., int_3)`. Py 431 pointer compare with `&_Py_TrueStruct` (identity, `is True`).
  Py 433 `PyObject_Size(..) < 6` -> `LAB_0002cc44` (`return None`). Py 434 `range(int_1, len-5, int_1)`.
  Py 435 C-int loop `0..4` (`PyLong_FromLong(iVar1)`, `while (iVar1 != 5)`): `j` is a C long.
  Py 436 `FUN_0001c920(v_abs, min(v_abs))` (`list.index`). Py 437 slice `[:-6]` (`0x14ce34` cached
  slice). Py 438/442 `FUN_0001d850(.., 4|3, .., 1)` set-item-int after
  `PyInt_AddObjC`/`PyNumber_InPlaceAdd`. Py 439 `RichCompare(cnt, int_32, 5)` (`>=`). Py 440/441:
  `chk[0]` fetched once, `RichCompare(v, chk[0], 0)` (`<`) / `RichCompare(v, chk[1], 4)` (`>`),
  result `v` or the fetched value, extra INCREF/DECREF of `v`: Cython's inlined `min`/`max` with
  two arguments (*inference*; a conditional expression would fetch `chk[k]` twice). Py 445
  `PyObject_GetSlice(.., size - 6, ..)` where `size` comes from a second attribute fetch: written
  as `[len(...) - 6:]`, not `[-6:]` (same value). Py 451 `FUN_0001c5d4(float_60_0, acq_tkms)`
  (*inference*: `60.0 / x` float-constant division with a zero check, `vcmp #0.0` in objdump) then
  `int(...)`. Py 452-454 `RichCompare(len, int(max_cnt * float_1_2), 4)` (`>`); false keeps the
  list, true slices `[len - max_cnt:]`. Py 456 `IsTrue(msg_show)` then `PyObject_Size(dbg_file) != 0`;
  false -> `return None` (`LAB_0002d844`). Py 458 `GetItem(self.dbg_file, sen_idx).write(...)`,
  indices `PyNumber_Add(-len_data, i)`. Py 459/460 `print_msg(title, text)` two positionals; 460
  title `% PyInt_AddObjC(sen_idx, 2)`.
- **V / names:** `self, params, sen_idx, len_data, tmp_time, tmp_data, tmp_espd, i, v_abs, v,
  max_cnt, d, j, a`. 434 `i`, 437 `v` (statement-level, between `v_abs` and `max_cnt`),
  435 `j`, 459/460 `a` (shared slot `local_78`). 427 `d` and 457 `i` are *inference*: with `d`
  as the first comprehension-level name, V order holds; the alternative (`d` as the 457 loop
  target) also fits V. Not observable.
- **Branches:** py 429 `v` falsy -> speed 0; py 431 check mode (`PRES_CHECK RUN=1` set
  `chk_info[k][5] = True`) -> 432-446 and return, else the APAX buffers (448-460); py 433 fewer than
  6 buffered -> return; py 439 skip the first 31 samples counted; py 452-454 trim; py 456 debug
  output (msg_show and an open debug file list).
- **Edges:** `chk_info` has one entry after `__init__` (`[[268435455, -268435455, 0, 0, 0, False, []]]`)
  -> `ch >= 1` raises `IndexError` at 431 until `PRES_CHECK RUN=1` rebuilds it per `sen_cout`.
  The 434-436 filter is a no-op: `j = 0` gives `v_abs[0] = 0`, always the minimum, so index 0
  is chosen (*inference* from arithmetic; differs only for NaN). Samples are processed with a
  6-sample lag (437 excludes the last 6, 445 keeps them). `dbg_file` has fewer entries than
  `sen_idx + 1` -> `IndexError` at 458. `acq_tkms` 0 is blocked by its `minval=0.1`.
- **Calls out:** `self.prtouch.unzip_data` x3; `self.mcu.clock32_to_clock64`,
  `self.mcu.clock_to_print_time`; `self.dbg_file[sen_idx].write`; `self.prtouch.print_msg` x2.
- **MCU traffic (response handling):** `resault_prtouch_apax` (registered in `__init__`, never
  popped: no query uses it). Fields read: `ch` (channel, index into `chk_info`/`apax_*`), `len`
  (samples in this frame, used by the debug dump), `ticks` (unsigned deltas -> print time),
  `datas` (signed deltas -> pressure), `espds` (decoded unsigned; converted to mm/s as
  `per_step_mm / (v / mcu_freq)`, 0 when the value is 0). The firmware sends the extruder
  stepper's speed term signed, negated when bit 1 of the stepper's flags is set; that it is the
  step interval in MCU ticks is that file's inference (`notes/prtouch_mcu_firmware.md`,
  "Pressure during extrusion (apax)"). 1217's mask turns a negative term `-n` into `2^32 - n`, so
  429 gives that direction about 0 mm/s (issues). Ring length `max_cnt = int(60.0 /
  apax_acq_tkms)` (default 76), trimmed once longer than `int(max_cnt * 1.2)` (91).
- **WALL:** none.
- **G-code emitted:** none. **Logs:** `print_msg('APAX_CH%d_CHART' % ch, ...)` (data) and
  `% (ch + 2)` (speeds); debug file lines `'%.3f\t%d\t%.6f\n'`.
- **objdump:** `... --start-address=0x16c40 --stop-address=0x16c90`, `0x1c5d4:0x1c700`,
  `0x1d5b4:0x1d6c0`, `0xb031c:0xb0400`, `0xb24c0:0xb2600` (callee lists only; used for the
  helper identifications in this file and in `cmd_AUTO_APAX`).
- **S** `PrtouchApax._handle_resault/{buffers, debug_dump, trim, check_short, check_counting,
  second_channel_unchecked, default_ring_100_samples}`:
  - `buffers`: step intervals `[1500, 1500, 0, 3000]` ticks become speeds `[172.5, 172.5, 0,
    86.25]` mm/s (`per_step_mm / (v / mcu_freq)`, 0 for a zero interval).
  - `debug_dump` (`msg_show`, one debug file): `APAX_CH0_CHART` (data) and `APAX_CH2_CHART`
    (speeds), channel + 2.
  - `trim` (`acq_tkms` 10: keep 6, trim past 7): 2 + 8 samples -> the last 6.
  - `check_short` (counting mode, 4 samples): kept for the next frame, nothing counted;
    `check_counting` (count at 30, 8 samples): the first two counted, only the one at count 32
    enters min/max/sum (`[102, 102, 0, 102, 32, ...]`), the last six kept, the despike changes no
    value (issues).
  - `second_channel_unchecked` (`ch` 1, `chk_info` holds one channel): `IndexError` at 431.
  - `default_ring_100_samples` (compiled `acq_tkms`): 100 samples trimmed to the last 76
    (issues).
- **Confidence:** medium (434-436 and the 440/441 inlined-min reading are slot-based; the rest high).

### `cmd_PRES_CHECK(self, gcmd)` - pw `0xabcfc`, impl `0xa8dd0`, lines 465-479

```
466 is_run = gcmd.get_int('RUN', 1)
467 if is_run:
468     self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
469     self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0) if is_run else 0])
470     self.chk_info = [[268435455, -268435455, 0, 0, 0, True, []] for _ in range(self.prtouch.pres.sen_cout)]
(471) else:
472     self.cmd_stop.send([self.oid])
473     for ch in range(self.prtouch.pres.sen_cout):
474         min_val, max_val, avg_val, sum_val, len_cnt, sta, vals = self.chk_info[ch]
475         avg_val = sum_val / (len_cnt if len_cnt > 0 else 1)
476         self.prtouch.print_msg('PRES_CHECK_INFO_CH%d' % ch, 'min=%d, max=%d, avg=%d, dif=%d, len=%d' % (min_val, max_val, avg_val, max_val - min_val, len_cnt))
477         self.prtouch.check_reise(max_val - min_val < self.prtouch.pres.chk_hold, 'PRES_CHECK', PR_ERR_CODE_PRES_NOT_BE_SENSED, [ch])
478         self.prtouch.print_msg('PRES_CHECK_STA_CH%d' % ch, 'SUCCESS: Strain gauge dynamic detection passed.')
479     self.chk_info = [[268435455, -268435455, 0, 0, 0, False, []] for _ in range(self.prtouch.pres.sen_cout)]
```

- **D** `PrtouchApax_cmd_PRES_CHECK@000a8dd0`: py 466 `PyObject_Call(get_int, ('RUN', 1))`
  (`tuple_0014ce3c` = `('RUN', int_1)`, `_module.c:4329`; positional default). Py 467 `IsTrue`;
  false -> 472. Py 469 list of 3 with `IsTrue(is_run)` again selecting `seconds_to_clock(..)` or
  `int_0`. Py 470/479 per item `PyList_New(7)` `[int_268435455, int_m268435455, int_0, int_0, int_0,
  True|False, []]`; after 470 -> `return None` (`LAB_000a96ec`). Py 472 `[oid]`. Py 474 7-way
  unpack. Py 475 `RichCompare(len_cnt, int_0, 4)` (`>`) -> `len_cnt` else `int_1`, then
  `PyNumber_TrueDivide(sum_val, ..)`. Py 476 tuple `(min, max, avg, max - min, len_cnt)`.
  Py 477 `RichCompare(max - min, chk_hold, 0)` (`<`), call slots `(cmp, n_PRES_CHECK,
  PR_ERR_CODE_PRES_NOT_BE_SENSED (module global), [ch])`. Py 478 two positionals.
- **V:** `self, gcmd, is_run, ch, min_val, max_val, avg_val, sum_val, len_cnt, sta, vals, _`.
- **Branches:** py 467 `RUN` truthy: arm the check; else evaluate and reset. Py 475 `len_cnt > 0`.
  Py 477 check result handled by `check_reise` (wrapper; *inference*: raises the coded error
  when `ck` is true).
- **Edges:** `RUN=0` before any `RUN=1`: `chk_info` holds one entry, so `sen_cout > 1` ->
  `IndexError`; with one channel the untouched extremes give `max - min = -536870910 < chk_hold`
  -> error. Fewer than 32 samples counted -> same extremes -> error. `avg` divides by all counted
  samples while `sum` only holds those from the 32nd on (*inference*: biased average, display
  only). `RUN=` unparsable -> `None` -> falsy -> takes the stop branch.
- **Calls out:** `gcmd.get_int`; `self.cmd_start.send`, `self.cmd_stop.send`;
  `self.mcu.seconds_to_clock`; `self.prtouch.print_msg` x2;
  `self.prtouch.check_reise(...)`.
- **MCU traffic:** `start_prtouch_apax oid=<pres oid> cfg_regs=<pres_cfg_regs 60> acq_tick=<int(apax_acq_tkms/1000*CLOCK_FREQ), default 93750>`
  -> `ack_prtouch` (not read); the `resault_prtouch_apax` stream then feeds
  `_handle_resault`'s check branch; `stop_prtouch_apax oid=<pres oid>` -> `ack_prtouch`.
  Threshold `pres_chk_hold` (key `pres_chk_hold`, default 15000) on `max - min`.
- **WALL:** py 469 starts APAX acquisition on `nozzle_mcu`; py 472 stops it. Consumers
  `sensorless.cfg:201/203` (`RUN=1` / `RUN=0`).
- **G-code emitted:** none. **Logs:** `print_msg('PRES_CHECK_INFO_CH%d', 'min=%d, max=%d, avg=%d, dif=%d, len=%d')`,
  `print_msg('PRES_CHECK_STA_CH%d', 'SUCCESS: Strain gauge dynamic detection passed.')`, plus
  whatever `check_reise` logs.
- **S** `PrtouchApax.cmd_PRES_CHECK/{run, passed, not_sensed, never_counted,
  not_sensed_second_time}`: `RUN=1` sends `start_prtouch_apax [1, 60, 93750]` and sets counting mode;
  `RUN=0` sends `stop_prtouch_apax [1]`, logs `PRES_CHECK_INFO_CH0` (`min=-9000, max=9000, avg=60,
  dif=18000, len=40` from sum 2400 over 40), calls `check_reise(False, ...)` on success and logs
  `PRES_CHECK_STA_CH0` `SUCCESS: Strain gauge dynamic detection passed.`, resetting `chk_info`; a
  spread of 200 or no counted sample (`dif=-536870910, len=0`) raises key762 with `values` `[0]`;
  a second failure in one run reads `Shutdown due to Shutdown due to ...` (issues).
- **Confidence:** high.

### `cmd_WAVE_APAX(self, gcmd)` - pw `0xaed0c`, impl `0xabeac`, lines 484-506

```
485 is_run = gcmd.get_int('RUN', 1)
486 if is_run:
487     if self.prtouch.msg_show:
488         for i in range(len(self.dbg_file)):
489             self.dbg_file[i].close()
490         self.dbg_file = []
491         for i in range(self.prtouch.pres.sen_cout):
(492)
493             file_path = os.path.join(os.getcwd(), 'apax_data')
494             if not os.path.exists(file_path):
495                 os.mkdir(file_path)
496             file_path = os.path.join(file_path, datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + '_CH%d.txt' % i)
497             self.dbg_file.append(open(file_path, 'w'))
498             self.dbg_file[-1].write('Time\tData\tEpsd\t')
499             self.dbg_file[-1].write('\n')
500     self.apax_time, self.apax_data, self.apax_espd = [[], [], [], []], [[], [], [], []], [[], [], [], []]
501     self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0) if is_run else 0])
(502) else:
503     self.cmd_stop.send([self.oid])
504     for i in range(len(self.dbg_file)):
505         self.dbg_file[i].close()
506     self.dbg_file = []
```

- **D** `PrtouchApax_cmd_WAVE_APAX@000abeac`: py 485 `('RUN', 1)` positional. Py 487 false ->
  `LAB_000ac6ac` (py 500). Py 491 loop exit -> py 500; item -> py 493 (the 493-499 block is the
  loop body). Py 493 `os.path.join(os.getcwd(), n_apax_data)` (the interned name used as the
  string `'apax_data'`). Py 496 `strftime('%Y-%m-%d_%H-%M-%S') + '_CH%d.txt' % i`, joined onto the
  493 path, rebinding `file_path`. Py 497 `open(file_path, 'w')` appended (`PyObject_Append`).
  Py 501 as `cmd_PRES_CHECK` py 469. Py 503 `[oid]`.
- **V:** `self, gcmd, is_run, i, file_path`.
- **Branches:** py 486 run vs stop; py 487 debug files only with `msg_show`; py 494 make the
  directory.
- **Edges:** files land under the klippy process's current directory (`os.getcwd()`); two runs in
  the same second reuse the same name (`'w'` truncates). Files opened at 497 are only closed by a
  later `WAVE_APAX` (either branch).
- **Calls out:** `gcmd.get_int`; `os.getcwd`, `os.path.join/exists`, `os.mkdir`,
  `datetime.datetime.now().strftime`, `open`, file `write`/`close`; `self.cmd_start.send`,
  `self.cmd_stop.send`; `self.mcu.seconds_to_clock`.
- **MCU traffic:** `start_prtouch_apax oid cfg_regs acq_tick` (as PRES_CHECK) on run; `stop_prtouch_apax oid`
  on stop. Data afterwards via `_handle_resault` (APAX branch).
- **WALL:** py 501 start, py 503 stop of APAX acquisition (driven from `AUTO_APAX` via G-code).
- **G-code emitted:** none. **Logs:** none (file header `Time\tData\tEpsd\t` + newline).
- **S** `PrtouchApax.cmd_WAVE_APAX/{run, run_debug_files, stop}`: `RUN=1` sends
  `start_prtouch_apax [1, 60, 93750]`; with `msg_show` it replaces `dbg_file` with one new file per
  channel, `apax_data/<date>_CH0.txt` (empty until samples arrive); `RUN=0` sends
  `stop_prtouch_apax [1]` and empties `dbg_file`.
- **Confidence:** high.

### `cmd_AUTO_APAX(self, gcmd)` - pw `0x12b894`, impl `0x10a248`, lines 510-716

This function passes its line numbers to `AddTraceback` through variables (`local_130` c-line,
`local_12c` py line), so the decompile prints no `/* py N */`; lines below come from the
`local_12c` pointer stores (e.g. `0x23c` = 572). Lines 511-596 and 702-716 are
read statement by statement; 622-699 are decoded in the subsection after this method's bullets.

```
511 run_type = gcmd.get_int('RUN_TYPE', default=0)
512 noz_dlen = gcmd.get_float('NOZ_DLEN', default=0.4)
513 fil_dlen = gcmd.get_float('FIL_DLEN', default=1.75)
514 idx_fila = gcmd.get_int('IDX_FILA', default=None)
(515)
516 self.run_cont = gcmd.get_int('CUT_CONT', self.run_cont)
(517)
518 if idx_fila and idx_fila in self.pas_fila:
519     self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.pas_fila[idx_fila])
(520)   return
(521)
522 if run_type == 0:
523     self.cmd_stop.send([self.oid])
(524)   return
(525)
526 p_extruder = self.printer.lookup_object('extruder')
527 noz_temp = gcmd.get_float('NOZ_TEMP', p_extruder.get_heater().smoothed_temp if p_extruder.get_heater().target_temp == 0 else p_extruder.get_heater().target_temp)
(528)
529 if noz_temp < p_extruder.heater.min_extrude_temp:
530     self.prtouch.print_msg('ERROR', 'The target temperature of the nozzle is lower than the temperature required for normal extrusion of consumables.')
(531)   return
(532)
533 if run_type == 3:
534     self.cmd_start.send([self.oid, self.cfg_regs, self.mcu.seconds_to_clock(self.acq_tkms / 1000.0)])
(535)   return
(536)
537 old_pose = self.toolhead.get_position()[3]
538 self.prtouch.run_script_from_command('M104 S%d' % noz_temp)
539 self.prtouch.run_script_from_command('TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d' % (noz_temp - 5, noz_temp + 5))
540 self.sys_pavl = self.printer.lookup_object('extruder').extruder_stepper.pressure_advance
541 self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % 0.0)
(542)
543 self.sys_limt = [self.toolhead.get_max_accel(), self.toolhead.requested_accel_to_decel, self.toolhead.get_max_velocity_only(), self.toolhead.square_corner_velocity]
544 self.prtouch.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (self.run_limt[0], self.run_limt[1], self.run_limt[2], self.run_limt[3]))
(545-546)
547 if run_type == 1:
548     self.prtouch.run_script_from_command('G92 E0')
549     self.prtouch.run_script_from_command('M83')
550     max_e_spd = self.apa_limt[1] * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
551     min_e_spd = self.apa_limt[0] * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
552     self.prtouch.print_msg('DEBUG', 'max_e_spd=%.3f, min_e_spd=%.3f' % (max_e_spd, min_e_spd))
(553)
554     self.prtouch.run_script_from_command('WAVE_APAX RUN=1')
555     self.prtouch.delay_s(0.1)
556     for i in range(self.run_cont):
557         self.prtouch.run_script_from_command('G1 E%.3f F%.3f' % (self.run_frdo * max_e_spd * (self.max_pavl[1] * 1.2), abs(max_e_spd) * 60))
558         self.prtouch.run_script_from_command('G1 E%.3f F%.3f' % (self.run_frdo * min_e_spd * (self.max_pavl[0] * 1.2), abs(min_e_spd) * 60))
559     self.toolhead.wait_moves()
560     self.prtouch.delay_s(0.2)
561     self.prtouch.run_script_from_command('M82')
562     self.prtouch.run_script_from_command('WAVE_APAX RUN=0')
(563-564)
565 elif run_type == 2:
566     ck_g28l = self.toolhead.kin.limits
567     if ck_g28l[0][0] > ck_g28l[0][1] or ck_g28l[1][0] > ck_g28l[1][1] or ck_g28l[2][0] > ck_g28l[2][1]:
568         self.prtouch.print_msg('ERROR', 'Run G28 to zero out their kinematic_position, or run SET_KINEMATIC_POSITION to force zero.')
(569)       return
570     self.prtouch.gcode_move(self.run_pose[:3], self.rdy_sped)
(571)
572     run_max_len = self.apa_limt[1] * self.max_pavl[1] * 1.2
573     run_min_len = self.apa_limt[0] * self.max_pavl[0] * 1.2
(574)
575     run_cnt = math.floor(self.run_pose[3] / (run_max_len + run_min_len))
576     e_max_len = run_max_len * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
577     e_min_len = run_min_len * noz_dlen * self.run_pose[2] / (math.pi * (fil_dlen / 2) ** 2)
(578)
579     max_e_spd = self.apa_limt[1] * noz_dlen * e_max_len / (math.pi * (fil_dlen / 2) ** 2)
580     min_e_spd = self.apa_limt[0] * noz_dlen * e_min_len / (math.pi * (fil_dlen / 2) ** 2)
(581)
582     self.prtouch.run_script_from_command('G92 E0\nM83\nG91\nWAVE_APAX RUN=1')
583     self.prtouch.delay_s(0.1)
584     for i in range(math.ceil(self.run_cont / run_cnt)):
585         self.prtouch.run_script_from_command('G1 X%.2f F%.3f' % (i * 2, abs(self.apa_limt[1]) * 60))
586         for j in range(run_cnt):
587             self.prtouch.run_script_from_command('G1 Y%.3f E%.3f F%.3f' % ([1, -1][i % 2] * j * run_max_len, self.run_frdo * e_max_len, abs(self.apa_limt[1]) * 60))
588             self.prtouch.run_script_from_command('G1 Y%.3f E%.3f F%.3f' % ([1, -1][i % 2] * j * run_min_len, self.run_frdo * e_min_len, abs(self.apa_limt[0]) * 60))
589     self.toolhead.wait_moves()
590     self.prtouch.delay_s(0.2)
591     self.prtouch.run_script_from_command('G90\nM82\nWAVE_APAX RUN=0')
(592-593)
594 self.prtouch.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%.3f' % (self.sys_limt[0], self.sys_limt[1], self.sys_limt[2], self.sys_limt[3]))
595 self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.sys_pavl)
596 self.prtouch.run_script_from_command('G92 E%f' % old_pose)
(597-613)
614 max_e_spd, min_e_spd = math.floor(max_e_spd), math.floor(min_e_spd)
615 fifo_cnt = int((self.max_pavl[1] + self.max_pavl[0]) * 1.1 / (self.acq_tkms / 1000))
616 if len(self.apax_time[0]) < fifo_cnt:
617     self.prtouch.print_msg('ERROR', 'Run Error!! No data was received and the PA value could not be calculated. data_len=%d, need_len=%d' % (len(self.apax_time[0]), fifo_cnt))
(618)   return
(619)
620 pa_up_vals = [self.sys_pavl]
621 pa_down_vals = [self.sys_pavl]
622-699  the per-channel analysis: subsection below
702 self.sys_pavl = (statistics.median(pa_up_vals) + statistics.median(pa_down_vals)) / 2 + self.oft_rest
703 self.sys_pavl = 0 if self.sys_pavl < 0 else self.sys_pavl
(704)
705 self.prtouch.print_msg('AUTO_APAX_PA', 'pa=%.3f, mid_up_pa=%.3f, mid_down_pa=%.3f' % (self.sys_pavl, statistics.median(pa_up_vals), statistics.median(pa_down_vals)))
706 self.prtouch.print_msg('AUTO_APAX_UPAS', 'run_cnt=%d, up_cnt=%d, up_pas=%s' % (self.run_cont, len(pa_up_vals) - 1, str([str(round(v, 3)) for v in sorted(pa_up_vals)])))
707 self.prtouch.print_msg('AUTO_APAX_DPAS', 'run_cnt=%d, down_cnt=%d, down_pas=%s' % (self.run_cont, len(pa_down_vals) - 1, str([str(round(v, 3)) for v in sorted(pa_down_vals)])))
(708)
709 if idx_fila:
710     self.pas_fila[idx_fila] = self.sys_pavl
712 self.prtouch.run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.sys_pavl)
713 if gcmd.get_int('IS_SAVE', default=0):
714     configfile = self.printer.lookup_object('configfile')
715     configfile.set('prtouch default', 'sys_pavl', self.sys_pavl)
716     self.prtouch.run_script_from_command('SAVE_CONFIG')
```

- **D** `PrtouchApax_cmd_AUTO_APAX@0010a248` (line = `local_12c` value):
  - 511-514: `PyObject_Call(get_int|get_float, (name,), {'default': ..})` with `int_0`, `float_0_4`,
    `float_1_75`, `None` (`tuple_0014ce44/4c/54/5c`). 516: positional `(n_CUT_CONT, self.run_cont)`,
    result stored to `self.run_cont`.
  - 518: `IsTrue(idx_fila)`, then `Contains(idx_fila, self.pas_fila)` at call `0x10a914`, `r2 = 2`
    (`in`, the tools section). 519: `'SET_PRESSURE_ADVANCE ADVANCE=%.3f' % self.pas_fila[idx_fila]`.
  - 522/533/547/565: `FUN_00019ee4(run_type, N)` = `run_type == N` with N 0, 3, 1, 2.
  - 523: `[oid]`. 534: `[oid, cfg_regs, seconds_to_clock(FUN_0009bbb0(acq_tkms, 1000.0))]`.
  - 527: `get_heater().target_temp == 0` first (`FUN_00019ee4`), false -> `get_heater().target_temp`
    (third `get_heater()` call), true -> `get_heater().smoothed_temp`; `get_float(n_NOZ_TEMP, value)`
    positional default.
  - 529: `RichCompare(noz_temp, p_extruder.heater.min_extrude_temp, 0)` (`<`); 530
    `print_msg(*tuple_0014ce68)` = `('ERROR', <text>)`; then `return None`.
  - 537: `get_position()[3]` (`GetItemInt_Fast(.., 3)`). 538: `'M104 S%d' % noz_temp`.
    539: `(noz_temp - 5, noz_temp + 5)` (`PyInt_SubtractObjC/AddObjC .., 5`).
  - 541: `PyUnicode_Format(k_SET_PRESSURE.., float_0_0)` (formats the constant 0.0).
  - 543: list slots `[get_max_accel(), requested_accel_to_decel, get_max_velocity_only(),
    square_corner_velocity]` (Creality toolhead has `get_max_velocity_only`, `toolhead.py:221`).
  - 544 vs 594: two different format constants, `...SQUARE_CORNER_VELOCITY=%f` (544) and
    `...=%.3f` (594).
  - 550/551 and 576/577/579/580: `(fil_dlen / 2) ** 2` is `PyNumber_Power(x, int_2, None)`,
    `math.pi` read from the module global each time; left-to-right products then one true
    division. Operand identity `noz_dlen` = the register copied from 512 (*inference*).
  - 557/558: `(run_frdo * spd) * (max_pavl[k] * 1.2)` (two products, then their product: the
    grouping matters for float rounding), `abs(spd) * int_60`.
  - 566-568: `self.toolhead.kin.limits`, three `RichCompare(lim[k][0], lim[k][1], 4)` (`>`),
    any true -> 568 `print_msg(*tuple_0014ce70)` -> return.
  - 570: `self.prtouch.gcode_move(self.run_pose[:3], self.rdy_sped)` (slice `0x14ce74`), two
    positionals.
  - 584: `range(math.ceil(self.run_cont / run_cnt))`; loop variable in slot `local_5c`.
    585: `PyNumber_Multiply(local_5c, int_2)`. 586: `range(run_cnt)`, variable in `local_58`.
    587/588: list `[int_1, int_m1]`, index `FUN_0001d5b4(local_5c, 2)` (*inference*: `i % 2`),
    `* local_58 * run_max_len|run_min_len`; E `run_frdo * e_max_len|e_min_len`; F
    `abs(apa_limt[1]|[0]) * 60`.
  - 594-596: `sys_limt[0..3]`; `self.sys_pavl`; `'G92 E%f' % old_pose`.
  - 614: `math.floor(<max_e_spd slot local_110>)`, `math.floor(<slot local_130>)` (the second
    slot is also the c-line variable: Ghidra merge, *inference* that it is `min_e_spd`).
  - 615: `(max_pavl[1] + max_pavl[0]) * float_1_1 / (acq_tkms / int_1000)`, `int(..)`.
  - 617: tuple `(len(self.apax_time[0]), fifo_cnt)`, `print_msg('ERROR', text)` (`n_ERROR`) positional.
  - 702: `statistics.median(pa_up_vals) + statistics.median(pa_down_vals)`, `/ int_2`, `+ self.oft_rest`.
  - 703: `RichCompare(sys_pavl, int_0, 0)` (`<`) -> `int_0`, else `self.sys_pavl`.
  - 705-707: `print_msg(title, text)` two positionals; 706/707 `round(v, int_3)` over
    `sorted(..)` (`PySequence_List` + `PyList_Sort`), each wrapped in `str`, list wrapped in `str`;
    `len(pa_*_vals) - 1`.
  - 709: `IsTrue(idx_fila)`; 710 `PyObject_SetItem(self.pas_fila, idx_fila, self.sys_pavl)`.
  - 713: `get_int(('IS_SAVE',), {'default': 0})` (`tuple_0014ce84`), `IsTrue`.
  - 715: `configfile.set(k_prtouch_default, n_sys_pavl, self.sys_pavl)` (strings
    `'prtouch default'`, `'sys_pavl'`). 716: `run_script_from_command(n_SAVE_CONFIG)`.
- **V:** `self, gcmd, run_type, noz_dlen, fil_dlen, idx_fila, p_extruder, noz_temp, old_pose,
  max_e_spd, min_e_spd, i, ck_g28l, run_max_len, run_min_len, run_cnt, e_max_len, e_min_len, j,
  fifo_cnt, pa_up_vals, pa_down_vals, ch_time, ch_espd, ch_data, p_abs, fifo_time, fifo_espd,
  fifo_data, t, e, d, espd_min_indx, fifo_espd_temp, fifo_data_cut, angle, sin_angle, cos_angle,
  data_min_indx, data_max_indx, configfile, p, idx, v`.
- **Branches:** 518 stored PA for this filament index -> apply and return; 522 `RUN_TYPE=0` ->
  stop APAX and return; 529 nozzle target below `min_extrude_temp` -> error message, return;
  533 `RUN_TYPE=3` -> start APAX only (in-print mode) and return; 547 `RUN_TYPE=1` extrude-only
  test; 565 `RUN_TYPE=2` XY+E test (567 unhomed -> error, return); any other `RUN_TYPE`
  (e.g. 4) runs no moves but still restores (594-596) and evaluates whatever is buffered;
  616 too little data -> error, return; 622-699 per channel (outline); 703 negative -> 0;
  709 store per filament vs apply (+713 save).
- **Edges:** `IDX_FILA=0` is falsy: never looked up (518) and never stored (709), the result is
  applied instead. `get_float` failures return `None` (Creality): `noz_temp None` -> `TypeError`
  at 529. `run_cnt` 0 (run_pose[3] shorter than one pair) -> `ZeroDivisionError` at 584.
  Errors after 541/544 leave PA 0 and the run velocity limits in place (no `try`). 716 runs
  `SAVE_CONFIG` (klippy restart) from inside the command.
- **Calls out:** `gcmd.get_int` x4, `gcmd.get_float` x3; `self.prtouch.run_script_from_command`
  (538, 539, 541, 544, 548, 549, 554, 557, 558, 561, 562, 582, 585, 587, 588, 591, 594, 595, 596,
  712, 716, 519); `self.prtouch.print_msg` (530, 552, 568, 617, 632, 705, 706, 707);
  `self.prtouch.delay_s` (555, 560, 583, 590); `self.prtouch.gcode_move` (570);
  `self.toolhead.get_position/get_max_accel/get_max_velocity_only/wait_moves`, attributes
  `requested_accel_to_decel`, `square_corner_velocity`, `kin.limits`;
  `self.printer.lookup_object('extruder')` (526, 540), `('configfile')` (714);
  `p_extruder.get_heater()` x3, `.heater.min_extrude_temp`, `.extruder_stepper.pressure_advance`;
  `configfile.set(...)`; `statistics.median` x4; `math.floor/ceil/atan/sin/cos/pi`;
  `self.cmd_stop.send([oid])` (523), `self.cmd_start.send(...)` (534).
- **MCU traffic:** direct: 523 `stop_prtouch_apax oid`; 534 `start_prtouch_apax oid cfg_regs
  acq_tick=int(apax_acq_tkms/1000*CLOCK_FREQ)`. Indirect via G-code: 554/582 `WAVE_APAX RUN=1`
  (start + buffer reset), 562/591 `WAVE_APAX RUN=0` (stop). Data: `self.apax_time/espd/data`
  filled by `_handle_resault` while the moves run; `fifo_cnt` window = `(apax_max_pavl[0] +
  apax_max_pavl[1]) * 1.1` seconds of samples (default `0.26 * 1.1 / 0.00078125` -> 366).
- **WALL:**
  - 519 `SET_PRESSURE_ADVANCE ADVANCE=<pas_fila[idx]>` when a stored value exists.
  - 523 stop APAX acquisition (`RUN_TYPE=0`); 534 start it (`RUN_TYPE=3`).
  - 538 `M104 S<noz_temp>`; 539 `TEMPERATURE_WAIT SENSOR=extruder MINIMUM=<t-5> MAXIMUM=<t+5>` (blocks).
  - 541 `SET_PRESSURE_ADVANCE ADVANCE=0.000`; 544 `SET_VELOCITY_LIMIT` from `apax_run_limt`
    (default 5000/5000/500/5).
  - `RUN_TYPE=1`: 548 `G92 E0`, 549 `M83`, 554 `WAVE_APAX RUN=1`, 557/558 extrude-only `G1 E..`
    pairs x `run_cont` (default 51), 559 `wait_moves`, 561 `M82`, 562 `WAVE_APAX RUN=0`.
  - `RUN_TYPE=2`: 570 `gcode_move` to `apax_pos_star[:3]` (default X10.8 Y20 Z0.28) at `rdy_sped`
    (bed_mesh speed, default 100); 582 `G92 E0`/`M83`/`G91`/`WAVE_APAX RUN=1`; 585 relative
    `G1 X`; 587/588 relative `G1 Y.. E..` printing moves; 589 `wait_moves`; 591 `G90`/`M82`/`WAVE_APAX RUN=0`.
  - 594 restore `SET_VELOCITY_LIMIT` (saved 543), 595 restore PA (saved 540), 596 `G92 E<old E>`.
  - 712 `SET_PRESSURE_ADVANCE ADVANCE=<result>`; 715 config write; 716 `SAVE_CONFIG`.
  - Not reset anywhere here: `M104` target stays at `noz_temp`.
- **G-code emitted:** exactly the format strings above: `SET_PRESSURE_ADVANCE ADVANCE=%.3f`,
  `M104 S%d`, `TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d`,
  `SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f` (544) /
  `...=%.3f` (594), `G92 E0`, `M83`, `WAVE_APAX RUN=1`, `G1 E%.3f F%.3f`, `M82`, `WAVE_APAX RUN=0`,
  `G92 E0\nM83\nG91\nWAVE_APAX RUN=1`, `G1 X%.2f F%.3f`, `G1 Y%.3f E%.3f F%.3f`,
  `G90\nM82\nWAVE_APAX RUN=0`, `G92 E%f`, `SAVE_CONFIG`; all through the wrapper's
  `run_script_from_command` (one argument, `showlog` default).
- **Logs:** `print_msg` titles/texts: `ERROR` (3 fixed texts + the data_len one), `DEBUG`
  `'max_e_spd=%.3f, min_e_spd=%.3f'`, `AUTO_APAX_PA`, `AUTO_APAX_UPAS`, `AUTO_APAX_DPAS`.
- **S** `PrtouchApax.cmd_AUTO_APAX/*` (20 cases; PA 0.04 is the compiled default):
  - Entry: `stored_filament` (`IDX_FILA=2` stored 0.035) -> `SET_PRESSURE_ADVANCE ADVANCE=0.035`
    and return; `unknown_filament_stop` (`IDX_FILA=3` not stored), `filament_zero_stop`
    (`IDX_FILA=0`, falsy) and `stop` reach `RUN_TYPE=0`: `stop_prtouch_apax`, return;
    `too_cold` (`NOZ_TEMP=160`) -> the min-extrude `ERROR` text; `start_only` (`RUN_TYPE=3`) ->
    the start only.
  - Runs: `extrude_only_no_data` (`RUN_TYPE=1 CUT_CONT=2`) and `xy_moves_no_data` (`RUN_TYPE=2
    CUT_CONT=3`) emit the G-code listed below in that order (`M104 S220`, `TEMPERATURE_WAIT ...
    MINIMUM=215 MAXIMUM=225`, PA 0, the 5000/5000/500/5 limits, the moves, the limits restored to
    30000/10000/800/10, PA restored, `G92 E5.000000`), then the data_len `ERROR` (`data_len=0,
    need_len=366`); `xy_not_homed` stops with the kinematic-position `ERROR` after the limits and returns with PA 0,
    the reduced limits and the 220 target left in place (issues);
    `other_type_no_data` (`RUN_TYPE=4`) runs no move and ends in the same data_len `ERROR`.
  - Analysis (`RUN_TYPE=4`, `fifo_cnt` 5, PA 0.5 before the run, the subsection below):
    `one_channel` -> `pa=3.000, mid_up_pa=6.250, mid_down_pa=-0.250`, up `['0.5', '12.0']`, down
    `['-1.0', '0.5']`, `SET_PRESSURE_ADVANCE ADVANCE=3.000`, `IS_SAVE` read, `sys_pavl` 3.0;
    `falling_data` -> `pa=1.250` (up 4.0, down 0.0); `speed_rounding` (2.04 vs 2.0) -> as
    `one_channel`; `despike` (`cal_fter` (1, 0)) -> no value, `pa=0.500` (the seed);
    `empty_first_channel` -> no value from channel 1 (the loop stops at the empty channel 0;
    issues); `no_extrusion` (`ned_hold` 1) -> the no-extrusion `ERROR`, no PA from the analysis (595 already
    restored 0.5).
  - Store and save (709-716): `stored_per_filament` (`IDX_FILA=3`) stores `pas_fila[3] = 3.0`
    **and** applies `SET_PRESSURE_ADVANCE ADVANCE=3.000`; `stored_and_saved` adds
    `configfile.set('prtouch default', 'sys_pavl', 3.0)` and `SAVE_CONFIG`; `saved`
    (`oft_rest` -5) clamps to `0` (703: the int 0, saved as `0`).
  - `defaults_ring_too_short` (a full ring of 76 at the compiled `acq_tkms`) -> `data_len=76,
    need_len=366` (issues).
- **Confidence:** high for 511-596 and 702-716 (S drives every entry branch, both run types and the
  store/save tail); medium for 614-699 (S confirms the results on synthetic buffers; the forms
  U1-U6 below are not observable).

#### `cmd_AUTO_APAX` lines 622-699: the analysis

##### Correction to the section above (context for 614-660)

Lines `(545-546)`, missing from that section: before the `run_type == 1` test D stores
`int_1` into the slots of both speeds (f5168-5174: `puVar13 = int_1; local_4c = puVar13;
local_48 = puVar13; puVar16 = local_48; puVar14 = local_4c;`), i.e.

```
(545-546) max_e_spd = min_e_spd = 1
```

(a constant store, no line; chained or tuple form not decidable). The stores follow 544's error
path (`0x220` at f5154) and precede the `run_type == 1` test. D shows `Py_INCREF(int_1)` and a
`Py_INCREF(a0_02)` with `a0_02` never assigned (Ghidra lost the register); the disassembly settles
it: at `0x10c548` `r6 = [r5, #0xcc]` is stored to `[sp, #0xfc]`, INCREF'd by `0x17a8c` (a bare
`Py_INCREF` that keeps `r0`), stored to `[sp, #0x100]`, INCREF'd again, and the same `r6` is then
passed as the constant of `run_type == 1` (`FUN_00019ee4(.., r6, 1)` at `0x10c584`). Both slots
hold `int_1`. This is why 614 carries no
unbound-local check (disassembly of 614: the c-lines are `0x63d3`, `0x63d5`, `0x63e4`, `0x63e7`,
`0x63e9`, `0x63f8`, with no extra error branch between the `floor` lookup and its call), and it
means **any `RUN_TYPE` other than 0, 1, 2, 3 reaches 614 with `max_e_spd = min_e_spd = 1`**
(after 537-544 and 594-596 have run). For `RUN_TYPE=4` this makes the 660 threshold
`(1 - 1) / 2 = 0` and the 658/659 speed tests compare against `1`.

##### Decode

```
622 for ch_time, ch_espd, ch_data in zip(self.apax_time, self.apax_espd, self.apax_data):
623     if len(ch_espd) < 1 or len(ch_data) < 1:
(624)       break
(625)
626     for i in range(1, len(ch_espd), 1):
627         if round(ch_espd[i]) != round(ch_espd[i - 1]):
628             ch_time, ch_espd, ch_data = ch_time[i:], ch_espd[i:], ch_data[i:]
(629)           break
(630)
631     if abs(max(ch_data[:int(len(ch_data) / 3)]) - min(ch_data[:int(len(ch_data) / 3)])) < self.ned_hold:
632         self.prtouch.print_msg('ERROR', 'Run Error!! No filament extrusion was detected, or the consumable extrusion was abnormal.')
(633)       return
(634)
635     if self.cal_fter[0] != 0:
636         ch_espd[0] = sorted(ch_espd[:5])[2]
637         for j in range(1, len(ch_espd) - 2, 1):
638             p_abs = [abs(p - ch_espd[j - 1]) for p in ch_espd[j:j + 3]]
639             ch_espd[j] = ch_espd[j:j + 3][p_abs.index(min(p_abs))]
(640)
641     if self.cal_fter[0] != 0:
642         ch_data[0] = sorted(ch_data[:5])[2]
643         for j in range(1, len(ch_data) - 2, 1):
644             p_abs = [abs(p - ch_data[j - 1]) for p in ch_data[j:j + 3]]
645             ch_data[j] = ch_data[j:j + 3][p_abs.index(min(p_abs))]
(646)
647     if self.cal_fter[1] != 0:
648         for j in range(1, len(ch_data)):
649             ch_data[j] = ch_data[j] * self.cal_fter[1] + ch_data[j - 1] * self.cal_fter[1]
(650)
651     fifo_time, fifo_espd, fifo_data = [], [], []
652     for t, e, d in zip(ch_time, ch_espd, ch_data):
653         fifo_time.append(t); fifo_espd.append(e); fifo_data.append(d)
(654)
655         if len(fifo_time) > fifo_cnt:
656             del fifo_time[0], fifo_espd[0], fifo_data[0]
(657)
658         if len(fifo_espd) >= fifo_cnt and fifo_espd[0] >= max_e_spd and \
659                 fifo_espd[1] < max_e_spd and fifo_espd[2] < max_e_spd and fifo_espd[-1] >= max_e_spd and \
660                 max(fifo_espd) - min(fifo_espd) > (max_e_spd - min_e_spd) / 2:
(661-663)       espd_min_indx = -1
664             for i in range(len(fifo_espd) - 1, 1, -1):
665                 if round(fifo_espd[i], 1) != round(fifo_espd[i - 1], 1) and fifo_espd[i] > 0.1:
(666)                   espd_min_indx = i
(667)                   break
(668)
669             if espd_min_indx <= 0 or espd_min_indx > len(fifo_espd) * 2 / 3:
(670)               continue
(671)
672             fifo_espd_temp = fifo_espd[:espd_min_indx]
673             if max(fifo_espd_temp) == min(fifo_espd_temp):
(674)               continue
675             fifo_espd_temp = [(e - min(fifo_espd_temp)) / (max(fifo_espd_temp) - min(fifo_espd_temp)) for e in fifo_espd_temp]
676             fifo_espd_temp = [(j / len(fifo_espd_temp) - 0) * -0.707 + (p - 0) * 0.707 + 0 for j, p in enumerate(fifo_espd_temp)]
677             espd_min_indx = fifo_espd_temp.index(min(fifo_espd_temp))
(678)
679             if fifo_data[espd_min_indx] > fifo_data[-1]:
680                 fifo_data = [-1 * d for d in fifo_data]
(681-683)
684             fifo_data_cut = fifo_data[:espd_min_indx]
685             fifo_data_cut = [(d - min(fifo_data_cut)) / (max(fifo_data_cut) - min(fifo_data_cut)) for d in fifo_data_cut]
686             angle = math.atan((fifo_data_cut[-1] - fifo_data_cut[0]) / 1.0)
687             sin_angle, cos_angle = -math.sin(angle), +math.cos(angle)
688             fifo_data_cut = [idx / len(fifo_data_cut) * sin_angle + (fifo_data_cut[idx] - 0) * cos_angle + 0 for idx, d in enumerate(fifo_data_cut)]
689             data_min_indx = 0 + fifo_data_cut.index(min(fifo_data_cut))
690             pa_down_vals.append(fifo_time[data_min_indx] - fifo_time[1])
(691-692)
693             fifo_data_cut = fifo_data[espd_min_indx:]
694             fifo_data_cut = [(d - min(fifo_data_cut)) / (max(fifo_data_cut) - min(fifo_data_cut)) for d in fifo_data_cut]
695             angle = math.atan((fifo_data_cut[-1] - fifo_data_cut[0]) / 1.0)
696             sin_angle, cos_angle = -math.sin(angle), +math.cos(angle)
697             fifo_data_cut = [idx / len(fifo_data_cut) * sin_angle + (fifo_data_cut[idx] - 0) * cos_angle + 0 for idx, d in enumerate(fifo_data_cut)]
698             data_max_indx = espd_min_indx + fifo_data_cut.index(max(fifo_data_cut))
699             pa_up_vals.append(fifo_time[data_max_indx] - fifo_time[espd_min_indx])
```

##### D bullets

- **622** `0x26e (622)` f7264-7396: `zip(self.apax_time, self.apax_espd, self.apax_data)` (tuple
  slots `[3]` apax_time, `[4]` apax_espd, `[5]` apax_data, f7389-7391); 3-way unpack with
  `IternextUnpackEndCheck(.., 3)` (f7525) and the list/tuple fast path (f7613-7622).
- **623** `0x26f (623)` f7640-7661: `PyObject_Size(ch_espd)` then `PyObject_Size(ch_data)`, each
  `if (iVar6 < 1) goto LAB_001115a8`. `LAB_001115a8` (f8650) is the code after the loop
  (`statistics.median`, `0x2be` = 702), the same place the iterator's `StopIteration` reaches via
  `LAB_00111590` (f8627-8650). So the test leaves the channel loop: **`break`**, not `continue`.
  `ch_time` is not tested. `< 1` vs `<= 0` / `== 0`: same C test for a size.
- **626** `0x272 (626)` f7662-7752: `range(int_1, len(ch_espd), int_1)` (3-tuple, f7696-7700).
- **627** `0x273 (627)` f7801-7886: `round(ch_espd[i])` (one argument, `CallOneArg(builtin_round, ..)`),
  `round(ch_espd[i - 1])`, `RichCompare(.., 3)` (`!=`); `while (iVar7 == 0)` loops on equal.
- **628** `0x274 (628)` f7887-7929: three `PyObject_GetSlice(x, .., &i, NULL)` (`[i:]`) on
  `ch_time`, `ch_espd`, `ch_data`, stored back into the three loop-variable slots, then straight
  to 631 (`LAB_00112218`, f7930). Loop exhaustion also jumps to 631 **skipping 628**, so 628 runs
  only on the first change: an `if` body ending in `break` (629).
- **631** `0x277 (631)` f7933-8139: `FUN_000162b4(len(ch_data), 3)` (C floor division) wrapped in
  `int(..)` (`CallOneArg(&PyLong_Type, ..)`, f7956), slice `ch_data[:that]` (stop pointer only,
  f7969), `max`; the same again for `min` (f7997-8047); `abs` (`PyNumber_Absolute`, negative-int
  path `FUN_00017a50`); `RichCompare(.., self.ned_hold, 0)` (`<`). True -> 632.
- **632** `0x278 (632)` f8578-8615: `print_msg(*tuple_0014ce7c)` = `('ERROR', <text>)`, then
  `puVar20 = None; goto LAB_0010ab5c` (f27539, the function's normal return).
- **635/641** `0x27b (635)` f8143-8193, `0x281 (641)` f22227-22277: both
  `FUN_000fd28c(self.cal_fter[0], int_0)` (`!= 0`; `GetItemInt_Fast(.., 0)` both times, f8154 and
  f22239). False at 635 -> `LAB_00112b60` (641); false at 641 -> `LAB_001133b4` (647).
- **636/642** `0x27c`/`0x282`: `x[:5]` (cached slice `0x14cd40`), `PySequence_List` + `PyList_Sort`,
  `GetItemInt_List_Fast(.., 2)`, `FUN_0001d850(x, 0, v)` (`x[0] = v`); `x` = `ch_espd` (f8196) /
  `ch_data` (f22278).
- **637/643** `0x27d`/`0x283`: `range(int_1, len(x) - 2, int_1)` (`PyLong_FromSsize_t(size + -2)`,
  f8284, f22361).
- **638/644** `0x27e`/`0x284` f8389-8550, f22454-22612: new list; slice `x[j:j + 3]`
  (`PyInt_AddObjC(j, int_3)`, f8400, f22465) - a fixed window of 3, not `cal_fter[0]`; element op
  `abs(p - x[j - 1])` with `x[j - 1]` re-read per element.
- **639/645** `0x27f`/`0x285` f26458-26546, f26310-26395: `x[j:j + 3]` sliced first, then
  `min(p_abs)`, `FUN_0001c920(p_abs, ..)` (`list.index`), `GetItem(slice, idx)`,
  `PyObject_SetItem(x, j, v)`; back to the loop head (`LAB_00112860`, `LAB_0011301c`). In-place:
  later windows read already-filtered values.
- **647-649** `0x287`-`0x289` f22642-22923: `FUN_000fd28c(self.cal_fter[1], 0)`;
  `range(int_1, len(ch_data))` (2-tuple, f22718-22719); `ch_data[j] * cal_fter[1] +
  ch_data[j - 1] * cal_fter[1]` (two separate `cal_fter[1]` reads, f22804-22897), `SetItem`.
  Same shape as `get_bst_time` 185: both terms use the same factor.
- **651** `0x28b (651)` f22937-22976: three `PyList_New(0)` into `fifo_time`, `fifo_espd`, `fifo_data`.
- **652** `0x28c (652)` f22980-23202: `zip(ch_time, ch_espd, ch_data)` (f22983-22987), 3-way unpack.
- **653** `0x28d (653)` f23213-23251: `Pyx_PyList_Append(fifo_time, t)`, `(fifo_espd, e)`,
  `(fifo_data, d)`, all reporting 653.
- **655** `0x28f (655)` f23252-23305: `PyList_GET_SIZE(fifo_time)`, `RichCompare(.., fifo_cnt, 4)` (`>`).
- **656** `0x290 (656)` f23306-23344: `FUN_000b031c(fifo_time)`, `(fifo_espd)`, `(fifo_data)` =
  `del x[0]` (identified below), all reporting 656.
- **658** `0x292 (658)` f23345-23443: `RichCompare(len(fifo_espd), fifo_cnt, 5)` (`>=`), then
  `RichCompare(fifo_espd[0], max_e_spd, 5)` (`>=`).
- **659** `0x293 (659)` f23444-23573: `fifo_espd[1] < max_e_spd` (op 0), `fifo_espd[2] < max_e_spd`
  (op 0), `fifo_espd[-1] >= max_e_spd` (op 5, `GetItemInt_List_Fast(.., -1, 1)`).
- **660** `0x294 (660)` f23574-23673: `max(fifo_espd) - min(fifo_espd)` (max first),
  `(max_e_spd - min_e_spd) / int_2` (true division), `RichCompare(.., 4)` (`>`). Every test is
  short-circuit in this order; any false -> next 652 iteration (`goto LAB_00113b98`, f26259).
- **661-667** f23671-23996: `puVar8 = int_m1` right after the 660 test, copied into the
  `espd_min_indx` slot at each loop step (f23784); on exit by break `local_11c = local_5c`
  (f23996, `= i`); on exhaustion the slot keeps -1 (`LAB_001147d4`, f23998).
- **664** `0x298 (664)` f23677-23776: `range(len(fifo_espd) - 1, int_1, int_m1)`
  (`PyLong_FromSsize_t(size + -1)`, slots f23715-23722).
- **665** `0x299 (665)` f23824-23994: `round(fifo_espd[i], int_1)`, `round(fifo_espd[i - 1], int_1)`
  (2-tuples with `int_1`, f23849-23852, f23904-23907), `RichCompare(.., 3)` (`!=`); inner
  `while (iVar7 == 0)` = next `i` when equal; then `RichCompare(fifo_espd[i], float_0_1, 4)` (`>`),
  outer `while (iVar7 == 0)` = next `i` when not greater. Both tests on line 665: one `if ... and ...`.
- **669** `0x29d (669)` f24001-24087: `RichCompare(espd_min_indx, int_0, 1)` (`<=`) true -> skip;
  else `FUN_000162b4(len(fifo_espd) << 1, 3)` (C floor division of `len * 2` by 3, **no `int()`**),
  `RichCompare(espd_min_indx, that, 4)` (`>`) true -> skip. Skip target: the 652 loop head
  (closing braces then `goto LAB_00113b98`, f26252-26259) = `continue`.
- **672** `0x2a0 (672)` f24088-24127: `FUN_00017cb4(fifo_espd, 0, PyIndex(espd_min_indx))`
  (list slice `[:espd_min_indx]`, `None` -> `0x7fffffff`).
- **673** `0x2a1 (673)` f24130-24190: `max(..)` then `min(..)`, `RichCompare(.., 2)` (`==`); true
  skips to the loop head (`continue`).
- **675** `0x2a3 (675)` f24191-24317: element `e` (slot `local_c8`), `min(temp)` re-evaluated per
  element on the old list, `e - min`, `max(temp) - min(temp)`, true division.
- **676** `0x2a4 (676)` f24322-24509: enumerate counter in `j`'s slot from `int_0`;
  `j / len(temp)` (true div, `len` of the 675 list per element), `- int_0`
  (`PyInt_SubtractObjC(.., 0)`), `* float__0_707` (-0.707); `(p - int_0) * float_0_707` (0.707);
  `PyNumber_Add`; `+ int_0` (`PyInt_AddObjC(.., 0)`).
- **677** `0x2a5 (677)` f24515-24544: `min(temp)`, `FUN_0001c920(temp, min)` (`list.index`); result
  into the `espd_min_indx` slots (`puVar10`, `local_104`); read by 679, 684, 693, 698, 699.
- **679** `0x2a7 (679)` f24547-24598: `RichCompare(fifo_data[espd_min_indx], fifo_data[-1], 4)` (`>`).
- **680** `0x2a8 (680)` f24599-24648: `PyNumber_Multiply(int_m1, d)` per element (element in `d`'s
  slot `local_dc`, f24617); the new list is stored into `fifo_data`'s slot (`local_d0 = puVar8`,
  f24648): **`fifo_data` itself is replaced**, not a copy for this window only.
- **684** `0x2ac (684)` f24651-24682: `FUN_00017cb4(fifo_data, 0, PyIndex(espd_min_indx))`.
- **685** `0x2ad (685)` f24684-24803: element `d`; `min(cut)`, `max(cut)`, `min(cut)` per element
  (old list); true division.
- **686** `0x2ae (686)` f24806-24940: `math.atan(FUN_0009bbb0(cut[-1] - cut[0], 1.0))` (`/ 1.0`);
  **no `* 1.2`** here (unlike `get_bst_time` 196).
- **687** `0x2af (687)` f24941-25091: `PyNumber_Negative(math.sin(angle))`,
  `PyNumber_Positive(math.cos(angle))`; written `-math.sin(angle)`, `+math.cos(angle)` (same
  values as `math.sin(-angle)`, `math.cos(-angle)`).
- **688** `0x2b0 (688)` f25095-25295: counter `idx` (slot `local_f4`) from `int_0`; `idx / len(cut)`
  multiplied by `sin_angle` **without** a `- 0` (f25170-25185); value taken as `cut[idx]`
  (`GetItem(local_108, idx)`, f25200), not the loop element; `- int_0`, `* cos_angle`, `+`, `+ int_0`.
- **689** `0x2b1 (689)` f25303-25355: `min(cut)`, `FUN_0001c920(cut, ..)` (`index`),
  `FUN_000b24c0(int_0, idx, 0)` = `0 + idx` (identified below).
- **690** `0x2b2 (690)` f25359-25427: `GetItem(fifo_time, data_min_indx)` minus
  `GetItemInt_List_Fast(fifo_time, 1, 0)` (**index 1**), `Pyx_PyList_Append(local_110, ..)` =
  **`pa_down_vals`** (the list created at 621).
- **693** `0x2b5 (693)` f25430-25466: `FUN_00017cb4(fifo_data, PyIndex(espd_min_indx), 0x7fffffff)`
  (`[espd_min_indx:]`).
- **694-697** `0x2b6`-`0x2b9`: as 685-688 on the 693 list (`a0_06`), same weights, `idx` counter.
- **698** `0x2ba (698)` f26145-26190: `max(cut)`, `FUN_0001c920(cut, max)`, `PyNumber_Add(espd_min_indx, ..)`.
- **699** `0x2bb (699)` f26189-26248: `fifo_time[data_max_indx] - fifo_time[espd_min_indx]`,
  `Pyx_PyList_Append(local_128, ..)` = **`pa_up_vals`** (the list created at 620); then
  `goto LAB_00113b98` (next 652 iteration). The 652 loop's end (`LAB_00113d2c`, f26423) goes to
  `LAB_00111384` (next 622 channel, f26430).

##### Branches

- 622 per channel of the 4 `apax_*` lists; 623 empty `ch_espd` or `ch_data` -> **leave the loop**
  (later channels never analysed).
- 626/627 first index where the integer-rounded speed changes -> trim all three lists to start
  there (628); no change -> no trim.
- 631 first-third `ch_data` span `< self.ned_hold` (`apax_ned_hold`, default 50000) -> ERROR,
  `return` from the command (no 702-716: PA was already restored at 595, no new PA applied).
- 635 / 641 `cal_fter[0] != 0` -> despike `ch_espd` / `ch_data` (median-of-5 head, then
  closest-to-previous over a 3-sample window). 647 `cal_fter[1] != 0` -> 649 recursion on
  `ch_data`. (`cal_fter` here is `apax_cal_fter`, default `(1, 0)`: the two despikes run, 649 does not.)
- 655 window longer than `fifo_cnt` -> drop the oldest sample of each FIFO.
- 658-660 window qualifies (all six tests, short-circuit in order) -> analyse, else next sample.
- 664/665 scan from the end for a 1-decimal speed change at a speed above 0.1.
- 669 change index not in `1 .. len * 2 // 3` -> next sample.
- 673 flat speed segment -> next sample.
- 679 pressure at the change index above the window's last pressure -> negate `fifo_data` (680).
- Each analysed window appends exactly one value to each of `pa_down_vals` (690) and `pa_up_vals` (699).

##### Edges

- `_handle_resault` extends `apax_*[params['ch']]` (448-450) and `WAVE_APAX RUN=1` resets all four
  to `[]` (500): when the MCU reports only channel 0, channel 0 is analysed and the loop breaks at
  623 on channel 1.
- Outside 622-699, from the decodes above 451-454 and 615-616 with init defaults
  (`apax_max_pavl` `[0.1, 0.16]`, `apax_acq_tkms` 0.78125): `fifo_cnt` = 366, but each channel ring
  is cut back to 76 once it exceeds 91 samples, so 616 (`len(apax_time[0]) < fifo_cnt`) is always
  true at stock defaults and the analysis never runs. Worth a check against the shipped
  `printer.cfg` values.
- 680 rebinds `fifo_data` for the rest of the channel: later samples are appended un-negated to a
  negated FIFO, and a second flip negates everything again.
- 677 returns an index below the 669-checked `espd_min_indx` (at most `len * 2 // 3 - 1`):
  `0` -> 684 empty -> 685 `[]` (body never runs) -> 686 `cut[-1]` `IndexError`; `1` -> one element
  -> 685 `ZeroDivisionError`. 693 always keeps at least 2 samples, so 694 fails only on a flat
  pressure tail; a flat head fails 685 the same way. None of these is caught: the exception leaves
  `AUTO_APAX` after 594-596 already ran (PA, velocity limits, E restored) and before 702-716.
- `fifo_cnt <= 2`: windows never exceed `fifo_cnt` samples (655), so once 658's first two tests
  pass, 659 raises `IndexError` on `fifo_espd[1]` (`fifo_cnt` 1) or `fifo_espd[2]` (`fifo_cnt` 2).
- 631 with `len(ch_data) < 3` slices `[:0]` -> `max()` of an empty list -> `ValueError`.
- 638/644 and 675/680/685/688/694/697 rebind function locals at language level 2 (`p`, `e`, `d`,
  `j`, `idx`); `e`, `d`, `j` are reassigned before any later read, so not observable.
- `fifo_time[1]` at 690 is the window's second sample time (not the first); `fifo_time[espd_min_indx]`
  at 699 is the sample at the speed change.

##### FUN identifications (read-only objdump)

- **`FUN_000b031c` = `del o[0]`** (Cython `__Pyx_DelItemInt_Fast` with the index folded to 0):
  loads `type(o)->tp_as_sequence` (`[r2, #52]`), and if `sq_ass_item` (`[.., #20]`) is set
  tail-calls it with `(o, 0, NULL)` (delete item 0); otherwise `PyLong_FromSsize_t(0)` and a
  tail call to `0x16c18`, which is `PyObject_DelItem(o, key)` + `Py_DECREF(key)` (the generic
  delete). Returns a C int (`< 0` checked at 656). So 656 is `del fifo_time[0], fifo_espd[0],
  fifo_data[0]` (or three `del` statements on one line; same effect).
  - `arm-none-eabi-objdump -d --start-address=0xb031c --stop-address=0xb0368 ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so`
  - `arm-none-eabi-objdump -d --start-address=0x16c18 --stop-address=0x16c40 ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so`
- **`FUN_000b24c0` = `C + x` with the constant on the left** (`__Pyx_PyInt_AddCObj(op1, op2, intval)`):
  checks `type(op2) == PyLong_Type`, fast paths for up to 2 digits compute `intval + value(op2)`
  (`add r0, r4, r0`, `PyLong_FromLong`/`PyLong_FromLongLong`), larger ints go to
  `PyLong_Type.tp_as_number->nb_add(op1, op2)` (`[r9, #48]` then `[r3]`); the non-int branch at
  `0xb2694` was not followed (the operand here is a `list.index` result, always an int). Called
  as `(int_0, idx, 0)`: 689 is `0 + fifo_data_cut.index(..)`.
  - `arm-none-eabi-objdump -d --start-address=0xb24c0 --stop-address=0xb26a0 ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so`
- Unbound-local check at 614 (for the correction above):
  `arm-none-eabi-objdump -d --start-address=0x10a248 --stop-address=0x12b894 ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so | command grep -n '#25555\|#25543\|0x63d3\|0x63c7'`,
  the same range with `command grep -o 'movw	r[0-9], #255[5-9][0-9]	@ 0x63[c-f][0-9a-f]'`, and
  `arm-none-eabi-objdump -d --start-address=0x125bcc --stop-address=0x125d40 ...` (614's error
  branches). Strings: `command grep -a -b -o "local variable '%s' referenced before assignment" <so>`,
  `command grep -a -b -o 'min_e_spd[^a-zA-Z_=]\|max_e_spd[^a-zA-Z_=]\|...' <so>`,
  `od -A d -c -j 1246940 -N 140 <so>` (the interned-name table; not decisive).
- The 545-546 `int_1` stores: the c-line `0x5d03` (544's error branch) located with
  `arm-none-eabi-objdump -d --start-address=0x10a248 --stop-address=0x12b894 <so> | command grep -n 'movw	r[0-9], #23811	'`,
  its branch source with the same listing `| command grep -n -B2 -A2 'beq	11c640 \|...'` and
  `--start-address=0x11c5f0 --stop-address=0x11c650` (the `beq 11c63c` at `0x10c528`), then
  `arm-none-eabi-objdump -d --start-address=0x10c51c --stop-address=0x10c5c0 <so>` (the stores)
  and `--start-address=0x17a8c --stop-address=0x17aa0` (`Py_INCREF`).
- The `[sp, #24]` save in 614's error stubs: the 614 listing above with
  `| command grep -n -B3 'movw	r0, #25577	\|movw	r0, #25592	\|movw	r0, #25575	\|movw	r0, #25572	'`.
- Helpers named in the section above and used here unchanged: `FUN_000162b4` (C floor division),
  `FUN_00017cb4` (list slice), `FUN_00017788` (`PyIndex`), `FUN_0001c920` (`list.index`),
  `FUN_0001d850` (set item int), `FUN_00017a50` (negative-int `abs`), `FUN_00019ee4` (`== N`),
  `FUN_000fd28c` (`!= 0`), `FUN_0009bbb0` (`x / c`).

##### Resolved here

- **614's second `math.floor` argument is `min_e_spd`** (the section above: slot `local_130`, flagged
  *inference*). `local_130` is a real variable slot (`[sp, #24]`) that Ghidra merged with the
  c-line variable: every error stub saves `[sp, #24]` before writing the c-line there
  (`ldr r3, [sp, #24]` at `0x125cdc`, `0x125d68`, `0x125df4`, `0x125e7c`). 614 floors `local_110`
  (f6337) and `local_130` (f6476). 579 (`0x243`, f12808) ends in `local_110 = ...` (f13141), and
  580 (`0x244`, f13318) ends in `local_130 = local_50` with `Py_DECREF(local_b8)` (the old
  `int_1`) at f13551, right before 582 (`0x246`, f13558). On the `RUN_TYPE=4` path the two `int_1`
  slots reach the same pair (`local_130 = local_b8` f5354, `local_110 = puVar14` f5361). The 552
  DEBUG print names them on the `RUN_TYPE=1` path: tuple `(puVar21, puVar3)` (f18122-18124) =
  `(max_e_spd, min_e_spd)`.
- **`pa_up_vals` = `local_128`, `pa_down_vals` = `local_110`** from D, not only from creation
  order: UPAS prints `len(local_128) - 1` (`PyLong_FromSsize_t(local_128[2] + -1)` f9243, format
  `k_run_cnt__d__up_cnt__d__up_pas__s` f26626) and DPAS prints `len(local_110) - 1` (f26772,
  `..._down_cnt_...` f26897); 705's tuple is `(sys_pavl, median(local_128), median(local_110))`
  (f8978, f9042, f9076-9079). So 690 really appends to `pa_down_vals` and 699 to `pa_up_vals`.

##### Unclear

1. **U1** Placement of `espd_min_indx = -1` (inside the 658 body at 661-663, or before 658):
   a constant store, not observable (every path to 664 sets it first).
2. **U2** Form of 653 (three `;`-separated calls or one tuple expression), 656 (one `del` with
   three targets or three `del`s) and 687/696 (tuple assignment or two statements): not observable.
3. **U3** Comprehension and loop variable names (`p`, `e`, `d`, `idx`, `j` reuse) come from slot
   sharing plus V order; not observable.
4. **U4** 677's target is read as a rebinding of `espd_min_indx` (same slots as the -1/`i`
   value; V has no other free statement-level name). Every later use reads 677's value, so not
   observable.
5. **U5** 631 `int(len(ch_data) / 3)` and 669 `len(fifo_espd) * 2 / 3` are C floor divisions on
   the C-typed `len()` (source `/` or `//`, not decidable). Not a `cython_build.md` row. For
   non-negative lengths and an integer `espd_min_indx` the results equal plain CPython's
   `int(len / 3)` and `idx > len * 2 / 3`, so behaviour is not affected.
6. **U6** 689's `0 +`: a literal `0 + ...` (or an expression Cython reduced to it); behaviour
   identical to the bare index.

None of U1-U6 changes behaviour, so no scenario can separate them. S `cmd_AUTO_APAX/analysis_*`
(the method's S bullet) confirms the decoded operands that are surprising or easy to misread.

### `cmd_TEST_APAX(self, gcmd)` - pw `0x2aa70`, impl `0x29b68`, lines 721-733

```
722 run_type = gcmd.get_int('RUN_TYPE', default=0)
723 run_cont = gcmd.get_int('RUN_CONT', default=1)
724 cut_cont = gcmd.get_int('CUT_CONT', self.run_cont)
725 if run_type == 0 or run_cont == 0:
(726)   return
727 pas = []
728 for i in range(run_cont):
729     self.prtouch.run_script_from_command('AUTO_APAX RUN_TYPE=%d CUT_CONT=%d' % (run_type, cut_cont))
730     pas.append(self.printer.lookup_object('extruder').extruder_stepper.pressure_advance)
(731-732)
733 self.prtouch.print_msg('TEST_APAX', 'pas=%s' % str(pas))
```

- **D** `PrtouchApax_cmd_TEST_APAX@00029b68`: 722/723 kwargs `default` `int_0`/`int_1`; 724
  positional `(n_CUT_CONT, self.run_cont)`; 725 `FUN_00019ee4(run_type, 0)` true -> return, else
  `FUN_00019ee4(run_cont, 0)` true -> return; 727 `PyList_New(0)` then 728 `range(run_cont)`;
  729 tuple `(run_type, cut_cont)`; 730 `Pyx_PyList_Append`; 733 `'pas=%s' % str(pas)`,
  `print_msg(n_TEST_APAX, text)`.
- **V:** `self, gcmd, run_type, run_cont, cut_cont, pas, i`.
- **Branches:** 725 either zero -> nothing.
- **Edges:** `pressure_advance` read after each nested `AUTO_APAX`; with `IS_SAVE` absent the
  nested call applies the value via `SET_PRESSURE_ADVANCE`, so `pas` records each run's result
  (*inference*). Errors in the nested command propagate out of `run_script_from_command`.
- **Calls out:** `gcmd.get_int` x3, `self.prtouch.run_script_from_command`, `lookup_object('extruder')`,
  `self.prtouch.print_msg`.
- **MCU traffic:** none directly (all inside the nested `AUTO_APAX`).
- **WALL:** 729 runs `AUTO_APAX RUN_TYPE=<n> CUT_CONT=<m>` `run_cont` times (all of AUTO_APAX's
  heating, PA and motion side effects each time).
- **G-code emitted:** `AUTO_APAX RUN_TYPE=%d CUT_CONT=%d`. **Logs:** `print_msg('TEST_APAX', 'pas=%s')`.
- **S** `PrtouchApax.cmd_TEST_APAX/{nothing, no_runs, two_runs}`: no `RUN_TYPE` or `RUN_CONT=0`
  run nothing; `RUN_TYPE=2 RUN_CONT=2 CUT_CONT=4` runs `AUTO_APAX RUN_TYPE=2 CUT_CONT=4` twice.
- **Confidence:** high.

---

### Cross-method notes (pressure, step and APAX)


1. **The pressure handler is popped by every pressure query** (*inference* from open stock code,
   to drive): `cmd_read`/`cmd_start`/`cmd_stop` sends run `SerialRetryCommand`, which registers
   itself for `(resp, oid)` (`serialhdl.py:334`) and on completion calls
   `register_response(None, resp, oid)` (`:347`, `:350`), which pops the entry (`:249-255`).
   For `cmd_read` the response is `resault_prtouch_pres`, so after `get_bst_time` or
   `cmd_TEST_PRES` the `__init__` registration of `PrtouchPres._handle_resault` is gone and later
   unsolicited frames reach `handle_default` (`WARNING got {...}`, `serialhdl.py:315-316`).
   `get_bst_time` feeds the replies to `_handle_resault` itself; `cmd_READ_PRES` (209) and
   `cmd_TEST_PRES_AMPLITUDE` (236) re-register before streaming. `ack_prtouch` is shared by the
   start/stop queries of Pres and Apax (same oid on `nozzle_mcu`) and by Step's on `mcu`.
2. Sequence of a probe-time pressure read (callers in other sections): `cmd_TEST_PRES` shows
   the pattern: `start_prtouch_pres` (with trigger thresholds) -> poll header `is_src=2` until
   `tri_chxs != 0` -> `stop_prtouch_pres sta_swap=1` -> `get_bst_time` (header, optional
   `is_src=0` dump, `is_src=1` reads) -> result `(bst_indx, bst_time, 0, buf_len)`;
   `get_bst_zoft(bst_time)` then reads the step buffer on `mcu` and returns
   `(bst_indx, step_time[bst_indx], z_now, z_at_best, abs(z_now - z_at_best))`.
3. Tick conversions: acquisition periods go host -> MCU as `seconds_to_clock(tkms / 1000)`
   (ms -> s -> ticks); sample times come back as 32-bit clocks via `clock32_to_clock64` and
   `clock_to_print_time` of the same MCU object; extruder intervals (`espds`) are divided by
   `mcu_freq` (the `CLOCK_FREQ` read in `_build_config`).

## PRTouchEndstopWrapper

### `__init__(self, config)` - pw `0x99a34`, impl `0x8835c`, lines 737-882

The decompile needed the retry (120 s timeout, decompiled with 3600 s). Structure:

```
738 self.printer = config.get_printer()
739 self.config = config
741 self.g28_adjz, self.g29_adjz, self.g28_temp, self.bak_zacc, self.bak_fans, self.pro_idxs, self.lst_temp, self.now_comp = 0, 0, 0, [], 0, [], 0, 0
742 self.g28_nacc = False
743 self.toolhead = None                       (744 bed_mesh, 745 heater, 746 print_stats, 747 vir_sdcd, 748 probe: None)
749 phelper = None                             # a local never read (V; D below)
750 self.g28_stat, self.pos_home, self.g29_stat, self.adj_matx, self.on_turb = False, None, False, None, False
751 self.zmesh_calc_z, self.lst_mesh, self.bed_mesh_probe_finalize, self.heater_fan = None, None, None, None
752 self.std_prfs = config.get_prefix_sections('prtouch')
753 self.std_prfs = self.std_prfs[1] if len(self.std_prfs) > 1 else None          # comparison form *inference*
754 self.z_full_movement_flag = False
755 self.isCalibrateFlg = False
756 self.g28_ing = False
757 self.g28_nacc = False
758 self.bed_mesh_save_file = None
759 self.bed_mesh_save_file_conut = 0
760 self.platform_board_status = False
761 self.platform_det_status = False
762 self.suspended_det_status = False
763 self.start_print_temp = 0
764 self.chamber_temp_now = 0
765 self.comp_value = 0
767 self.prtouch_state = {'on_turb': False, 'pres_state': True, 'pres_data': [], 'g28_nacc': False}
770 self.ppins = self.printer.lookup_object('pins')
771 pin_params = self.ppins.parse_pin(config.get('step_swap_pin'), True, True)
772 MCU_endstop.__init__(self, pin_params['chip'], pin_params)
774 self.step = PrtouchStep(config, self)
775 self.pres = PrtouchPres(config, self)
776 self.apax = PrtouchApax(config, self)
777 self.webhooks = self.printer.lookup_object('webhooks')
778-845  the [prtouch_v3] reads in the table below
848 self.printer.register_event_handler('homing:homing_move_begin', self._handle_homing_move_begin)
849 self.printer.register_event_handler('homing:homing_move_end', self._handle_homing_move_end)
850 self.printer.register_event_handler('homing:home_rails_begin', self._handle_home_rails_begin)
851 self.printer.register_event_handler('homing:home_rails_end', self._handle_home_rails_end)
852 self.printer.register_event_handler('stepper_enable:motor_off', self._handle_motor_off)
853 self.webhooks.register_endpoint('platform_board_state_get', self.platform_board_state_get)
855 self.gcode = self.printer.lookup_object('gcode')
857-868 self.gcode.register_command(<11 commands>, desc=<help>)   (863 TEST_PRTOUCH and 868 SET_CUMULATIVE_HEATING_TIME without desc)
870 if self.nag_zend:
871     self.nag_zend = [MCU_endstop(self.ppins.parse_pin(p, True, True)['chip'], self.ppins.parse_pin(p, True, True)) for p in self.nag_zend]
872 if self.gas_calr:
873     cal_fun = lambda x, y: math.e ** (-(x ** 2 + y ** 2) / (2 * self.gas_calr ** 2)) / (2 * math.pi * self.gas_calr ** 2)
874     self.gas_calm = [[cal_fun(x, line) for x in [-1, 0, 1]] for line in [-1, 0, 1]]
875     self.gas_calm = [[x / sum([x for line in self.gas_calm for x in line]) for x in line] for line in self.gas_calm]   # x leaks: the kernel's last value
877 self.get_z_compensation_value = lambda pos: self.g29_adjz
878 self.get_position_endstop = lambda: self.pos_zoft
880 self.str_round = lambda x, n: ('' if '-' in '{:.2f}'.format(round(x, n)) else '+') + '{:.2f}'.format(round(x, n))
882 self.printer.register_event_handler('klippy:ready', self.register_chamber_temp_comp)
```

Reads 778-845 (D lines, surface `init.txt` calls and results on the default config, in order):

| Line | Attribute | Read (surface capture, default config) |
|------|-----------|-----------------------------------------|
| 778 | `def_hmvz` | `config.getsection('bed_mesh')` -> `<config[bed_mesh]>`; `config[bed_mesh].getfloat('horizontal_move_z', 5)` -> `5` |
| 779 | `rdy_sped` | `config.getsection('bed_mesh')` -> `<config[bed_mesh]>`; `config[bed_mesh].getfloat('speed', default=100)` -> `100` |
| 780 | `pos_zoft` | `config.getfloat('z_offset', default=0.0, minval=-2.0, maxval=2.0)` -> `0.0` |
| 781 | `enable_bedmesh_offset` | `config.getboolean('enable_bedmesh_offset', default=False)` -> `False` |
| 782 | `enable_accu_g28` | `config.getboolean('enable_accu_g28', default=True)` -> `True` |
| 783 | `msg_show` | `config.getboolean('prth_msg_show', default=False)` -> `False` |
| 784 | `dbg_ippt` | `config.get('prth_dbg_ippt', default=None)` -> `None` |
| 785 | `tri_zacc` | `config.getsection('printer')` -> `<config[printer]>`; `config[printer].getfloat('max_z_accel', 50)` -> `50`; `config.getfloat('prth_tri_zacc', default=25.0, minval=1, maxval=1000)` -> `25.0` (default = `max_z_accel / 2`, D `PyNumber_TrueDivide(.., 2)`) |
| 786 | `tmp_comp` | `config.getfloatlist('prth_tmp_comp', sep=',', default=(26, 300, 0, 0.135), count=4)` -> `(26, 300, 0, 0.135)` |
| 787 | `nag_zend` | `config.get('prth_nag_zend', default=None)` -> `None` |
| 788 | `nag_zspd` | `config.getfloat('prth_nag_zspd', default=10, minval=1, maxval=50)` -> `10` |
| 789 | `nag_zpos` | `None if self.std_prfs is None else self.std_prfs.getfloat('prth_nag_zpos', default=None)` (D; S `__init__/saved_prtouch_default_as_read`: 1.5) |
| 790 | `min_fans` | `config.getfloat('prth_min_fans', default=None, minval=0.01, maxval=1.0)` -> `None` |
| 791 | `gas_calr` | `config.getfloat('prth_gas_calr', default=None, minval=0.001, maxval=10)` -> `None` |
| 792 | `err_trys` | `config.getint('prth_err_trys', default=8, minval=0, maxval=99999)` -> `8` |
| 793 | `err_rhld` | `config.getfloat('prth_err_rhld', default=1, minval=1.0, maxval=5.0)` -> `1` |
| 794 | `err_dead` | `config.getfloat('prth_err_dead', default=0.2, minval=-1.0, maxval=1.0)` -> `0.2` |
| 795 | `err_vari` | `config.getfloat('prth_err_vari', default=3, minval=0, maxval=10.0)` -> `3` |
| 796 | `max_chps` | `config.getint('prth_max_chps', default=None, minval=3, maxval=999)` -> `None` |
| 797 | `g2x_ahig` | `config.getfloat('prth_g28_ahig', default=1, minval=0.1, maxval=5.0)` -> `1` |
| 798 | `g28_prec` | `config.getfloat('prth_g28_prec', default=0.006, minval=0.001, maxval=0.1)` -> `0.006` |
| 799 | `accu_g28_retry_times` | `config.getint('accu_g28_retry_times', default=3, minval=1, maxval=10)` -> `3` |
| 800 | `g28_retry_times` | `config.getint('g28_retry_times', default=20, minval=1, maxval=50)` -> `20` |
| 801 | `g28_retry_zthr` | `config.getfloat('g28_retry_zthr', default=0.1, minval=0.001, maxval=1)` -> `0.1` |
| 802 | `g28_retry_okthr` | `config.getint('g28_retry_okthr', default=0, minval=0, maxval=20)` -> `0` |
| 804 | `clr_brush_pos` | `config.getfloatlist('prth_clr_brush_pos', default=[162, 378])` -> `[162, 378]`, wrapped in `list()` (D `PySequence_List`) |
| 805 | `clr_probe_pos` | `config.getfloatlist('prth_clr_probe_pos', default=[185, 345])` -> `[185, 345]`, wrapped in `list()` (D; S `__init__/board`: `[150.0, 355.0]`) |
| 806 | `clr_pose` | `config.getfloatlist('prth_clr_pose', default=[185, 355.5, 10])` -> `[185, 355.5, 10]`, wrapped in `list()` (D) |
| 807 | `clr_tnoz` | `config.getfloatlist('prth_clr_tnoz', default=[140, 180])` -> `[140, 180]` |
| 808 | `clr_zpre` | `config.getfloat('prth_clr_zpre', default=-0.6, minval=-1, maxval=5)` -> `-0.6` |
| 809 | `clr_rhld` | `config.getfloat('prth_clr_rhld', default=2, minval=1.0, maxval=5.0)` -> `2` |
| 810 | `clr_sped` | `config.getfloat('prtouch_clr_sped', default=200, minval=1, maxval=300)` -> `200` |
| 811 | `clr_cnt` | `config.getint('prtouch_clr_cnt', default=14, minval=1, maxval=50)` -> `14` |
| 812 | `def_hmvz_quick` | `config.getfloat('horizontal_move_z_quick', default=5)` -> `5` (default = `self.def_hmvz`, D) |
| 814 | `regional_prtouch_switch` | `config.getboolean('regional_prtouch_switch', default=True)` -> `True` |
| 815 | `high_low_temp_leveling` | `config.getboolean('high_low_temp_leveling', default=False)` -> `False` |
| 816 | `quick_lift_speed` | `config.getfloat('quick_lift_speed', default=5.0, minval=1.0, maxval=100.0)` -> `5.0` |
| 818 | `temp_non_linaer_a` | `config.getfloat('temp_non_linaer_a', default=5.1e-06)` -> `5.1e-06` |
| 819 | `temp_non_linaer_b` | `config.getfloat('temp_non_linaer_b', default=0.0)` -> `0.0` |
| 820 | `temp_non_linaer_c` | `config.getfloat('temp_non_linaer_c', default=0.017316)` -> `0.017316` |
| 821 | `enable_not_linear_comp` | `config.getboolean('enable_not_linear_comp', default=True)` -> `True` |
| 823 | `cumulative_heating_time` | `config.getintlist('cumulative_heating_time', sep=',', default=None)` -> `None` |
| 824 | `temp_non_linaer_a_list` | `config.getfloatlist('temp_non_linaer_a_list', sep=',', default=None)` -> `None` |
| 825 | `temp_non_linaer_b_list` | `config.getfloatlist('temp_non_linaer_b_list', sep=',', default=None)` -> `None` |
| 826 | `temp_non_linaer_c_list` | `config.getfloatlist('temp_non_linaer_c_list', sep=',', default=None)` -> `None` |
| 828 | `slot_height_range` | `config.getfloatlist('slot_height_range', sep=',', default=(0.55, 2.2), count=2)` -> `(0.55, 2.2)` |
| 829 | `platform_det_retry` | `config.getint('platform_det_retry', default=3, minval=0, maxval=20)` -> `3` |
| 830 | `slot_depth` | `config.getfloat('slot_depth', default=2.5, minval=0, maxval=3)` -> `2.5` |
| 831 | `slot_left_pos` | `config.getint('slot_left_pos', default=225, minval=0, maxval=350)` -> `225` |
| 832 | `slot_mid_pos` | `config.getint('slot_mid_pos', default=190, minval=0, maxval=225)` -> `190` |
| 834 | `elevated_chamber_temp` | `config.getboolean('elevated_chamber_temp', default=False)` -> `False` |
| 835 | `chamber_temp_comp_status` | `config.getboolean('chamber_temp_comp_status', default=False)` -> `False` |
| 836 | `chamber_temp_max` | `config.getfloat('chamber_temp_max', default=35.0, minval=0.0, maxval=50.0)` -> `35.0` |
| 837 | `chamber_comp_value` | `config.getfloat('chamber_comp_value', default=0.005, minval=0.005, maxval=0.02)` -> `0.005` |
| 838 | `chamber_comp_inc` | `config.getfloat('chamber_temp_max', default=1.0, minval=0.0, maxval=5.0)` -> `1.0` |
| 840 | `reg_prtouch_percentage` | `config.getfloat('regional_prtouch_percentage', default=-1, minval=0.0, maxval=1.0)` -> `-1` |
| 841 | `need_steady_regional` | `config.getfloat('need_steady_regional', default=0.0, minval=0.0, maxval=1.0)` -> `0.0` |
| 843 | `fall_comp_diagonal_value` | `config.getlist('bed_mesh_fall_comp_diagonal', default=None, sep=',')` -> `None` |
| 845 | `fall_comp_axis_value` | `config.getlist('bed_mesh_fall_comp_axis', default=None, sep=',')` -> `None` |

- **D** `PRTouchEndstopWrapper___init__@0008835c`: each line's statement from the names its error
  branches reference, paired in order with `init.txt`'s calls (all 62 reads of the default
  capture land on a line naming that attribute); the constant values are `init.txt`'s; the
  grouping of several targets on one line (741, 750, 751) is *inference* on form. 753 `len(std_prfs)` and `std_prfs[1]` (S below).
  789 reads only when `std_prfs` is not `None`. 838 reads `chamber_temp_max` again (the key tuple
  of 836, `tuple_0014d054`): the surface's finding, now in D. 871 iterates `self.nag_zend` itself,
  the pin string, and builds one `MCU_endstop` per character, each from `parse_pin` of that
  character (D: the comprehension's item is `parse_pin`'s argument, two calls; S
  `__init__/prth_nag_zend` three for `'PA0'`, `/prth_nag_zend_PA10` four; issues); nothing else in
  the blob reads `nag_zend`. 874 builds
  the 3 x 3 Gaussian kernel with `lambda3`. 875 walks the kernel's rows and entries and, per
  entry, flattens the whole kernel again for its total; the flatten loop writes the entry's own
  slot (`local_70`: comprehension variables are function locals at `language_level=2`), so each
  entry reads the kernel's last value, `gauss(1, 1)`. S `__init__/prth_gas_calr_1`: all nine
  entries 0.07511360795411151 = `gauss(1, 1) / total` at `prth_gas_calr` 1, a uniform box whose
  weights sum to 0.676 (issues). The division is `PyNumber_TrueDivide(local_70, sum(..))`, the
  entry by the total (S also at `prth_gas_calr` 0.5, 2.0, 7.3). Line 741 is one chained assignment (eight attributes, one constant, one line).
  Names from V (`phelper pin_params cal_fun p line x`): Cython 0.29.21 (the build's sdist) lists a
  function's plain targets in source order, then its comprehension targets in tree order, outer
  loop first (C generated from test functions), so 873's lambda is `cal_fun`, 874's targets are
  `line` (outer) and `x`, and 875 reuses both (`x` is `local_70`, the last local the exit
  releases). `phelper` is a plain target before `pin_params` with no marked line: its slot
  (`puVar14`, the first of the six locals released at exit) is still NULL on 748's error path
  and holds `None` on 750's, and the 750 block takes one `None` reference more than its two
  `None` constants need, so 749 is `phelper = None` (*inference*: a constant store has no error
  path, so no line marker). 874's outer target could also reuse `p`, with `line` first bound at
  875; the same values either way, the `line`/`x` pair is the reading taken (*inference*).
- **S** `__init__/{required, board, pres_use_hx711, pres_adc0_pin, tmc2209_stepper_z,
  tmc2209_extruder, prth_nag_zend, prth_nag_zend_PA10, chamber_temp_max_35, prth_gas_calr_1,
  prth_gas_calr_0.5, prth_gas_calr_2.0, prth_gas_calr_7.3, pres_cfg_regs_*,
  saved_prtouch_default_*}` (re-runs on a config built as drive.py's), `/no_pres_pins`
  (construction raises), `str_round/*`, `get_position_endstop/init` (0.0),
  `get_z_compensation_value/init` (0).
- **Interface:** `get_position_endstop` is `pos_zoft` = `[prtouch_v3] z_offset` (780), the key stock
  `PrinterProbe` also reads; `get_z_compensation_value(pos)` ignores `pos` and returns the last
  `probe_finish`'s `g29_adjz`; `str_round(x, n)` rounds to `n` and formats with two decimals and a
  sign (`-0.00` for small negatives, S).
- **MCU traffic:** `MCU_endstop.__init__` on `mcu:PC7` (oid, `MCU_trsync`), then the three
  helpers' (above).
- **WALL:** none at construction. **Confidence:** high (875's source spelling aside, its value is
  S).

### `_build_config(self)` - pw `0x88354` (METH_O, one function), lines 885-903

```
886 MCU_endstop._build_config(self)
887 self.toolhead = self.printer.lookup_object('toolhead')
888 self.bed_mesh = self.printer.lookup_object('bed_mesh')
889 self.print_stats = self.printer.lookup_object('print_stats')
890 self.probe = self.printer.lookup_object('probe', None)
891 self.phelper = self.bed_mesh.bmc.probe_helper
892 self.heater = self.printer.lookup_object('extruder').get_heater()
893 self.heater_fan = [self.printer.objects[n] for n in self.printer.objects if n.startswith('heater_fan ')]
894 self.heater_bed = self.printer.lookup_object('heater_bed').heater
895 self.vir_sdcd = self.printer.lookup_object('virtual_sdcard', None)
896 self.chamber_temp = self.printer.lookup_object('temperature_sensor chamber_temp') \
897     if self.printer.objects.get('temperature_sensor chamber_temp') else None
899 self.gcode.register_command('BED_MESH_CALIBRATE', None)
900 self.gcode.register_command('BED_MESH_CALIBRATE', self.cmd_BED_MESH_CALIBRATE, desc=self.cmd_BED_MESH_CALIBRATE_help)
902 self.gcode.register_command('BED_MESH_PROFILE', None)
903 self.gcode.register_command('BED_MESH_PROFILE', self.cmd_BED_MESH_PROFILE, desc=self.cmd_BED_MESH_PROFILE_help)
```

- **D** `PRTouchEndstopWrapper__build_config@00088354`: tuples `('probe', None)`,
  `('virtual_sdcard', None)`, `('BED_MESH_CALIBRATE', None)`, `('BED_MESH_PROFILE', None)`; 897 is
  evaluated before 896's lookup (a conditional expression). 900's first argument is a register
  copy in D; S settles it as `'BED_MESH_CALIBRATE'`.
- **S** `PRTouchEndstopWrapper._build_config/board` (`config_endstop oid=4 pin=PC7 pull_up=0`,
  `endstop_home ... on_restart`, the two fans, the chamber sensor, the four `register_command`
  calls), `/no_fans_no_chamber_temp` (`heater_fan` `[]`, `chamber_temp` `None`).
- **Branches:** 893 objects named `heater_fan *`; 896-897 a `temperature_sensor chamber_temp`
  object.
- **Calls out:** stock `MCU_endstop._build_config` (the endstop's config commands, `mcu.py:166-182`);
  `lookup_object` x8; `gcode.register_command` x4. Takes over `BED_MESH_CALIBRATE` and
  `BED_MESH_PROFILE` from `bed_mesh` at connect (stock `register_command(cmd, None)` removes the
  old handler, `gcode.py:173-180`).
- **MCU traffic:** `config_endstop`, `endstop_home` (restart), and the `endstop_home` /
  `endstop_query_state` command lookups (stock).
- **WALL:** none directly; from here on `BED_MESH_CALIBRATE` and `BED_MESH_PROFILE` are this
  module's.
- **Confidence:** high.

### Endstop, homing and probing path: event order, MCU order, external writes

#### Who runs first on the homing events

`extras/prtouch_v3.py:14-17` builds the wrapper (whose `__init__` registers
`_handle_homing_move_begin/_end`, `_handle_home_rails_begin/_end`, `init.txt:159-162`) and
then `probes.PrinterProbe(config, prtouch)`, whose `__init__` registers its own four
handlers (`probe.py:56-63`). `klippy.py:318-321` appends and calls handlers in registration
order. So on every homing event the wrapper's handler runs **before** PrinterProbe's
(`probe_prepare`, `probe_finish`, `multi_probe_begin`, `multi_probe_end`). Established from the
stock source (`extras/prtouch_v3.py:15-17`, `probe.py:56-63`, `klippy.py:318-321`).

#### G28 Z, as the stock callers drive these methods (D + stock source)

1. `homing.py:229` `homing:home_rails_begin` -> `_handle_home_rails_begin` (BED_MESH_CLEAR,
   Z rail speeds, fans off, `disturb_ctl(True)`, `cmd_TEST_SWAP` = 4 MCU queries, `g28_stat =
   True`) -> PrinterProbe `multi_probe_begin` -> wrapper `multi_probe_begin` (returns at once:
   `g28_stat`).
2. `homing.py:243` `HomingMove.__init__` sets `z_full_movement_flag = False` (`homing.py:47`).
3. `homing.py:85` `homing:homing_move_begin` -> `_handle_homing_move_begin` (log only) ->
   PrinterProbe -> `probe_prepare`: `wait_moves()` (`cont_prtouch_step` polling), then `start_prtouch_pres`, then `start_prtouch_step`.
4. `homing.py:101` inherited `MCU_endstop.home_start` on `mcu:PC7` (`endstop_home`, trsync),
   `drip_move`, `home_wait` - stock `mcu.py`, not this module.
5. `homing.py:165` `homing:homing_move_end` -> `_handle_homing_move_end` (only when
   `z_full_movement_flag`: re-probe loop with nested `run_probe` moves, each nested move
   running steps 2-5 inside it) -> PrinterProbe -> `probe_finish`:
   `stop_prtouch_step`, `stop_prtouch_pres(sta_swap=1)`, `get_bst_time()` (reads
   `read_prtouch_pres`, `PrtouchPres`), `get_bst_zoft()` (reads `read_prtouch_step`, `PrtouchStep`), `g28_adjz`/`g29_adjz`.
6. Second homing move (`homing.py:250-265`): steps 2-5 again. `homing.py:267-269` sends
   `homing:homing_move_end` a third time (outside `homing_move`) with
   `z_full_movement_flag = True` when the second move did not move: step 5 runs again,
   including `probe_finish`'s MCU stops and reads.
7. `homing.py:288` `homing:home_rails_end` -> `_handle_home_rails_end`
   (`adjust_pos['stepper_z'] = g28_adjz`, `pos_home`, `apax.pas_fila = {}`) -> PrinterProbe
   `multi_probe_end` -> wrapper `multi_probe_end` (G28 branch: optional `prec_get_zeor_z()`
   with its own probing moves, `disturb_ctl(False)`, optional
   `BED_MESH_PROFILE LOAD="default"`). Only after the event returns does `homing.py:289-299`
   apply `adjust_pos` to the toolhead position.

Live items this creates (also under the methods): in step 5 the nested probes call
`probe_prepare` (start pres/step) while the outer move's `probe_finish` has not run; the
outer `probe_finish` then stops and reads after the nested ones.

#### MCU commands sent directly by these methods (formats from `mcu.dict` / `nozzle_mcu.dict`)

| Site | Command (chip) | Arguments |
|------|----------------|-----------|
| `probe_prepare` 981-984 | `start_prtouch_pres oid=%c cfg_regs=%c acq_tick=%u ned_tftr=%c ned_hftr=%c ned_lftr=%u min_hold=%i max_hold=%i add_hold=%i lmt_dead=%u` (nozzle_mcu) | 10 values, method section |
| `probe_prepare` 985 | `start_prtouch_step oid=%c aqc_tick=%u` (mcu) | `[step.oid, mcu.seconds_to_clock(step.acq_tkms / 1000.0)]` |
| `probe_finish` 989 | `stop_prtouch_step oid=%c` | `[step.oid]` |
| `probe_finish` 990 | `stop_prtouch_pres oid=%c sta_swap=%c` | `[pres.oid, 1]` |
| `cmd_TEST_SWAP` 1476 / 1481 | `stop_prtouch_pres` | `[pres.oid, 0]`, `[pres.oid, 1]` |
| `cmd_TEST_SWAP` 1478 / 1482 | `stop_prtouch_step` | `[step.oid]` |
| `cmd_SAFE_MOVE_Z` 1720 / 1722 | `stop_prtouch_pres` | `[pres.oid, 0]`, 0.2 s pause, `[pres.oid, 1]` |

All four are query commands answered by `ack_prtouch oid=%c err=%c expar0=%u expar1=%u`
(`PrtouchPres._build_config` / `PrtouchStep.build_config` call
`lookup_query_command(<cmd>, <ack>, oid=self.oid)`, no `is_async`; `send()` blocks in stock
`serialhdl.SerialRetryCommand` and returns the response dict, `mcu.py:527-557`). Only
`cmd_TEST_SWAP` reads the answers (`expar0`, `expar1`); `err` is never read anywhere in these
methods.

#### Attributes these methods write that other code reads

| Attribute | Written at | Read by |
|-----------|-----------|---------|
| `prtouch_state['on_turb']` (`get_status` key `on_turb`) | `disturb_ctl` 1166, 1177 | `master-server` (surface consumers) |
| `prtouch_state['g28_nacc']` (`get_status` key `g28_nacc`) | `multi_probe_end` 1144, `cmd_NEXT_HOMEZ_NACCU` 2011 | `master-server` |
| `g29_adjz` | `probe_finish` 1000 | `__init__.lambda4` (`D __init__.lambda4@0001ad18 py 877` returns `self.g29_adjz`; that it is `get_z_compensation_value` is *inference* from line order 877/878 and `init.txt` attribute order), which `probe.py:143-152` adds to every probe result |
| `homing_state.adjust_pos['stepper_z']` | `_handle_home_rails_end` 963 | `homing.py:289-299` (Z position offset after G28) |
| Z rail `homing_speed`, `second_homing_speed`, `homing_retract_speed`, `homing_retract_dist` | `_handle_home_rails_begin` 947-950 | `stepper.py:378-384` `get_homing_info()` -> `homing.py:237-265` |
| `bed_mesh` object state (`set_mesh`, `build_mesh`, `save_profile`) | `multi_probe_end` 1154-1156, `probe_outlier_check` 1086, 1109 | `gcode_move.py`, `bed_mesh` itself, configfile (SAVE_CONFIG) |
| `vir_sdcd.run_dis` (`virtual_sdcard` status key `run_dis`, `virtual_sdcard.py:446`) | `syn_probe` 1693, 1714 | `virtual_sdcard.get_status` |
| `pres.tri_hold` | `probe_outlier_check` 1051, 1115; `cmd_NOZZLE_CLEAR` 1607, 1621; `syn_probe` 1708, 1711 | next `probe_prepare` 984 (MCU thresholds) |

Not written in these methods: `z_full_movement_flag` (only read, at 914; written by
`homing.py:47,134,268` and `__init__`), `pres_state`, `pres_data`, `bed_mesh` (the
attribute itself is set in `_build_config`).

---

### `_handle_homing_move_begin(self, hmove)` - pw `0x1ba08`, impl `0x1b5b8`, lines 906-907

```
907 self.print_msg('DEBUG', '_handle_homing_move_begin')
```

- **D** `_handle_homing_move_begin@0001b5b8 py 907`: `PyObject_Call(print_msg, tuple_0014d0a8)`,
  `tuple_0014d0a8 = ('DEBUG', '_handle_homing_move_begin')`. The pw passes only `self` to the
  impl: `hmove` is unused.
- **Branches:** none.
- **Calls out:** `self.print_msg('DEBUG', '_handle_homing_move_begin')`.
- **MCU traffic:** none. (The probe start of a homing move is PrinterProbe's handler calling
  `probe_prepare`, after this one: the opening of this group.)
- **WALL:** none.
- **G-code emitted:** none.
- **Logs:** `print_msg('DEBUG', '_handle_homing_move_begin')`.
- **S** `_handle_homing_move_begin/log`: the one `DEBUG` line.
- **Confidence:** high - one call.

### `_handle_homing_move_end(self, hmove)` - pw `0x86b50`, impl `0x83034`, lines 910-938

```
911 self.print_msg('DEBUG', '_handle_homing_move_end')
914 if self.z_full_movement_flag:
915     pos = self.toolhead.get_position()
916     rail_z = [r for r in self.toolhead.kin.rails if r.get_name() == 'stepper_z']
917     position_min, position_max = rail_z[0].get_range()
918     prozs, self.pro_idxs, bst_cnt = [], [], 0
919     for i in range(self.g28_retry_times):
920         self.toolhead.set_position(pos[:2] + [position_max, pos[3]], homing_axes=[2])
921         gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
922         prozs.append(self.probe.run_probe(gcode_cmd)[2] - (position_max - self.g2x_ahig))
923         bst_cnt += 1 if len(self.pro_idxs) > 0 and self.pro_idxs[-1][2] <= (self.max_chps if self.max_chps else 0) else 0
924         if len(prozs) > 3:
925             prozs.pop(0)
927         avg = abs(sum(prozs) / len(prozs))
928         can_brk = bst_cnt >= self.g28_retry_okthr and avg < self.g28_retry_zthr
929         self.toolhead.set_position(pos[:2] + [0, pos[3]], homing_axes=[2])
931         self.print_msg('DEBUG', '_handle_homing_move_end try reprobe:{} prozs:{} avg:{:.3f} g28_retry_zthr:{:.3f} bst_cnt:{}'.format(i, [round(j, 4) for j in prozs], avg, self.g28_retry_zthr, bst_cnt), force=True)
932         if can_brk:
933             self.toolhead.set_position(pos[:2] + [prozs[-1], pos[3]], homing_axes=[2])
(934)           break
937         self.toolhead.manual_move([pos[0], pos[1]] + [self.g2x_ahig], self.probe.lift_speed)
938         self.check_reise(i >= self.g28_retry_times - 1, 'G28_RETRY_TIMEOUT', PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT, vals=['G28 retry out of:{} times still error!!'.format(self.g28_retry_times)])
```

- **D** `@00083034`: impl takes only `self` (`hmove` unused). 914 `IsTrue(z_full_movement_flag)`,
  false -> return `None`; form `if ...:` versus `if not ...: return` compiles alike
  (*inference* on form). 916 `PyUnicode_Equals(name, 'stepper_z', 2)` (`==`). 917 2-tuple
  unpack into `local_94`/`local_74` (`position_min`, `position_max`). 918: two
  `PyList_New(0)` then `int_0`; the second list stored as `self.pro_idxs` (one line, three
  targets; tuple-assignment form is *inference*). 920 list `[local_74, pos[3]]`,
  kwargs `homing_axes=[int_2]`. 921 dict keys in insertion order `PROBE_SPEED`, `LIFT_SPEED`,
  `SAMPLES` (`k_1` = `'1'`), positional `('PROBE', 'PROBE', dict)`. 922
  `run_probe(...)[2] - (local_74 - g2x_ahig)`, appended with `Pyx_PyList_Append`. 923
  `PyObject_Size(pro_idxs) > 0`, `GetItemInt_Fast(pro_idxs, -1)[2]`, `RichCompare(.., op 1)`
  (`<=`) against `max_chps` if truthy else `int_0`, result `int_1`/`int_0`,
  `PyNumber_InPlaceAdd`. 924 `3 < len` (`>`); 925 `FUN_00020438(prozs, int_0)` =
  `prozs.pop(0)` (disassembly below). 927 `sum`, `PyNumber_TrueDivide`, `PyNumber_Absolute`
  or `FUN_00017a50` (abs of a negative int). 928 `RichCompare(bst_cnt, g28_retry_okthr, 5)`
  (`>=`), if false `can_brk` is that `False`, else `RichCompare(avg, g28_retry_zthr, 0)`
  (`<`): value-producing `and`. 929 list `[int_0, pos[3]]`. 931 `.format` with 5 args, the
  comprehension `round(j, 4)` (`j` in V), `print_msg('DEBUG', msg, force=True)`. 933
  `GetItemInt_List_Fast(prozs, -1)`, then `goto` out of the loop (break, 934 no line). 937
  `[pos[0], pos[1]]` (two `GetItemInt_Fast`) `+ [g2x_ahig]`, then `probe.lift_speed`. 938
  `PyInt_SubtractObjC(g28_retry_times, 1)`, `RichCompare(i, .., 5)` (`>=`), module global
  `PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT`, kwargs `vals=[...]`. Lines 912-913, 926, 930,
  935-936 report nothing.
- **Disassembly:** `arm-none-eabi-objdump -d --start-address=0x20438 --stop-address=0x20500
  ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so` (`FUN_00020438`: list
  pop-index fast path with `memmove`, fallback to `PopIndex`; index folded to 0) and
  `--start-address=0x17a50 --stop-address=0x17a8c` (`FUN_00017a50`: `_PyLong_Copy` with the
  size negated = `abs` of a negative int).
- **Branches:**
  - 914 `self.z_full_movement_flag` truthy -> retry loop; else return `None` (log only).
  - 919 `range(self.g28_retry_times)` (default 20): loop; exhausting it returns `None`
    (the last iteration's 938 has raised by then if `check_reise` raises on `True`).
  - 923 `len(self.pro_idxs) > 0` and `self.pro_idxs[-1][2] <= (max_chps or 0)` -> +1 else +0.
    `max_chps` falsy (default `None`) -> compares with `0`.
  - 924 `len(prozs) > 3` -> drop the oldest: `prozs` holds at most 3 entries after this
    line, so `avg` is over the last 3 probes.
  - 928 `can_brk` is the `bst_cnt >= g28_retry_okthr` result when false, else
    `avg < g28_retry_zthr`.
  - 932 `can_brk` truthy -> 933 then break; else 937, 938.
  - 938 `ck = i >= g28_retry_times - 1`: only the last iteration passes `True`.
  - Edges: `rail_z` empty -> `IndexError` at 917; `self.probe` `None` -> `AttributeError` at
    921; `run_probe` raising propagates out of the handler (inside the outer
    `homing_move`, `homing.py:164-168` turns it into the homing error).
- **Calls out:** `self.toolhead.get_position()`; `r.get_name()` for each
  `self.toolhead.kin.rails`; `rail_z[0].get_range()`; `self.toolhead.set_position(...,
  homing_axes=[2])` x3 (920, 929, 933); `self.gcode.create_gcode_command('PROBE', 'PROBE',
  {...})`; `self.probe.run_probe(gcode_cmd)` (stock `probe.py:170-213`, `self.probe` is the
  PrinterProbe from `_build_config`); `self.toolhead.manual_move(coord, self.probe.lift_speed)`;
  `self.print_msg(...)` x2; `self.check_reise(...)`.
- **MCU traffic:** none directly. Each `run_probe` runs a stock probing move: endstop/trsync
  on `mcu:PC7` plus, through PrinterProbe's handlers, `probe_prepare` (start pres, start
  step) and `probe_finish` (stop step, stop pres, reads) - the opening of this group. These nested
  starts happen while the enclosing Z homing move's own `probe_finish` has not run
  (the wrapper's handler runs first, established from source at the opening of this group).
- **WALL:**
  - 920, each iteration, guard 914: `set_position` Z = `position_max` (marks Z homed, no move).
  - 922, each iteration: `run_probe` = probing move down toward `position_min`
    (`probe.py:128-136`) at `self.probe.speed`, with MCU probe start/stop.
  - 929, each iteration after the probe: `set_position` Z = `0` at the trigger point.
  - 933, when `can_brk`: `set_position` Z = `prozs[-1]` (the corrected last probe).
  - 937, when not `can_brk`: `manual_move` to Z = `g2x_ahig` (default 1 mm, config
    `prth_g28_ahig`) at `probe.lift_speed`.
  - 938: `check_reise` with `True` on the last try aborts G28 (raises key768, S
    `retries_exhausted`).
- **G-code emitted:** none (moves are direct toolhead calls; `run_probe` takes a synthetic
  `GCodeCommand`).
- **Logs:** `print_msg('DEBUG', '_handle_homing_move_end')`; `print_msg('DEBUG',
  '_handle_homing_move_end try reprobe:{} prozs:{} avg:{:.3f} g28_retry_zthr:{:.3f}
  bst_cnt:{}'.format(...), force=True)` each iteration.
- **Unclear:**
  - The nested `run_probe` starts a fresh `HomingMove`, which sets
    `z_full_movement_flag = False` (`homing.py:47`); the loop here is already running, so it
    continues. Whether the outer `probe_finish` after this handler still finds usable MCU
    buffers after three-plus nested start/stop cycles is a firmware or runtime item.
- **S** `_handle_homing_move_end/{not_full_movement, first_try_agrees, fourth_try_agrees,
  retries_exhausted}` (Z rail 0..360, `g2x_ahig` 1, the board's `g28_retry_zthr` 0.1):
  - `not_full_movement`: the log line only.
  - `first_try_agrees` (probe at 359.02): Z set to 360, one probe, Z set to 0, `prozs [0.02]`,
    Z set to 0.02 (933), no lift, no `check_reise`.
  - `fourth_try_agrees` (0.6, 0.05, 0.02, 0.03): after each disagreeing try the lift and
    `check_reise(False, ...)`; the window keeps the last three (`[0.05, 0.02, 0.03]`, avg 0.033),
    Z set to 0.03.
  - `retries_exhausted` (`g28_retry_times` 2, 0.6 and 0.5): the second `check_reise` is `True`
    and raises key768 `'G28 retry out of:2 times still error!!'`.
- **Confidence:** high on calls and arguments; medium on the 918/923 source form.

### `_handle_home_rails_begin(self, homing_state, rails)` - pw `0x82e14`, impl `0x819d4`, lines 942-955

```
943 self.print_msg('DEBUG', '_handle_home_rails_begin')
944 if 'stepper_z' not in [r.get_name() for r in rails]:
(945)   return
946 self.run_script_from_command('BED_MESH_CLEAR')
947 self.toolhead.kin.rails[2].homing_speed = max(self.probe.speed, self.toolhead.kin.rails[2].homing_speed)
948 self.toolhead.kin.rails[2].second_homing_speed = self.probe.speed
949 self.toolhead.kin.rails[2].homing_retract_speed = self.probe.lift_speed
950 self.toolhead.kin.rails[2].homing_retract_dist = self.g2x_ahig
951 self.run_script_from_command('M106 S0')
952 self.run_script_from_command('M106 P2 S0')
953 self.disturb_ctl(True)
954 self.check_reise(not self.cmd_TEST_SWAP(None), 'TEST_SWAP', PR_ERR_CODE_SWAP_PIN_DETECTI)
955 self.g28_stat, self.g29_stat = True, False
```

- **D** `@000819d4`: impl takes `(self, rails)`; `homing_state` unused. 944 `Contains` at
  `0x81c2c` is `not in` (r2 3); result non-zero -> return `None`. 947:
  `rails[2].homing_speed` fetched first, then `self.probe.speed`,
  `RichCompare(homing_speed, probe.speed, 4)` -> `homing_speed` if true else `probe.speed`:
  Cython's inlined `max(a, b)` with `b` evaluated first and `b > a ? b : a`, so
  `a = self.probe.speed`, `b = rails[2].homing_speed` (`cython_build.md: max(a(), b())`
  rows; source form *inference*). Each of 947-950 re-reads `self.toolhead.kin.rails` and
  `GetItemInt_Fast(.., 2)`. 954: `cmd_TEST_SWAP` called with `Py_None`,
  `FUN_00017d2c(IsTrue(res) == 0)` = `not res`, args
  `(not res, 'TEST_SWAP', PR_ERR_CODE_SWAP_PIN_DETECTI)` (module global). 955 two stores on
  one line (`True` then `False`; tuple form *inference*).
- **Disassembly:** `--start-address=0x17d2c --stop-address=0x17d70` (`FUN_00017d2c`: returns
  `Py_True` for non-zero else `Py_False`, incref'd = bool from C int).
- **Branches:**
  - 944 `'stepper_z' not in` the rail names -> return (X/Y homing: nothing else happens).
  - 947 tie (`homing_speed == probe.speed`) -> `probe.speed` object.
  - 954 `cmd_TEST_SWAP(None)` falsy -> `check_reise(True, ...)` raises key761 (S
    `z_swap_fails`); 955 then does not run.
- **Calls out:** `r.get_name()` per rail; `self.run_script_from_command('BED_MESH_CLEAR' |
  'M106 S0' | 'M106 P2 S0')`; attribute writes on `self.toolhead.kin.rails[2]` (the Z
  `PrinterRail`, `stepper.py:340-346`); `self.disturb_ctl(True)`; `self.cmd_TEST_SWAP(None)`;
  `self.check_reise(...)`.
- **MCU traffic:** via `cmd_TEST_SWAP(None)`: `stop_prtouch_pres [pres.oid, 0]`,
  `stop_prtouch_step [step.oid]`, `stop_prtouch_pres [pres.oid, 1]`,
  `stop_prtouch_step [step.oid]` (that section).
- **WALL:** (all guarded by 944: a Z rail is in `rails`)
  - 946 `BED_MESH_CLEAR` (bed-mesh cleared before every Z home).
  - 947 Z rail `homing_speed` raised to at least `probe.speed` (persistent change to the rail
    object; never restored in these methods).
  - 948 Z `second_homing_speed = probe.speed`; 949 `homing_retract_speed = probe.lift_speed`;
    950 `homing_retract_dist = g2x_ahig` (persistent).
  - 951 `M106 S0`, 952 `M106 P2 S0` (part fan and fan P2 off).
  - 953 `disturb_ctl(True)` (heater-fan speed to `min_fans`, 2 s pause).
  - 954 swap-pin toggle through `cmd_TEST_SWAP`; `check_reise` abort on failure.
- **G-code emitted:** `BED_MESH_CLEAR`, `M106 S0`, `M106 P2 S0` via
  `self.run_script_from_command` (default `showlog=True`).
- **Logs:** `print_msg('DEBUG', '_handle_home_rails_begin')`.
- **S** `_handle_home_rails_begin/{xy, z, z_swap_fails}`: `xy` logs only; `z` runs
  `BED_MESH_CLEAR`, the rail writes, `M106 S0`, `M106 P2 S0`, `disturb_ctl(True)` (fan 1.0 ->
  0.6), the swap test (`stop_prtouch_pres [1, 0]` -> step `expar0` 0, `[1, 1]` -> 1),
  `check_reise(False, ...)`, `g28_stat` `True`; `z_swap_fails` (`expar0` 0 both times) raises
  key761 with `values` `[]` before 955.
- **Confidence:** high.

### `_handle_home_rails_end(self, homing_state, rails)` - pw `0x817ac`, impl `0x810f0`, lines 958-965

```
959 self.print_msg('DEBUG', '_handle_home_rails_end')
960 if 'stepper_z' not in [r.get_name() for r in rails]:
(961)   return
962 self.pro_pots = None
963 homing_state.adjust_pos['stepper_z'] = self.g28_adjz
964 self.pos_home = self.toolhead.get_position()[:2]
965 self.apax.pas_fila = {}
```

- **D** `@000810f0`: `Contains` at `0x81350` is `not in` (the tools section); non-zero -> return `None`.
  963 reads `self.g28_adjz` first, then `homing_state.adjust_pos`, `PyObject_SetItem(..,
  'stepper_z', ..)`. 964 `PyObject_GetSlice(.., slice(None, 2))` (`DAT_0014d0b8`).
- **Branches:** 960 non-Z homing -> return; else 962-965.
- **Calls out:** `r.get_name()`; `homing_state.adjust_pos[...] = ...`;
  `self.toolhead.get_position()`.
- **MCU traffic:** none.
- **WALL:** 963 (guard: Z homed in this call): `adjust_pos['stepper_z'] = g28_adjz`, which
  `homing.py:289-299` adds to `stepper_z`'s commanded position and turns into the homed Z
  (`g28_adjz = -bst_zoft` from the last `probe_finish`). Only `stepper_z` gets the offset,
  not `stepper_z1` (stock `homing.py` reads `adjust_pos.get(name, 0.)`).
- **G-code emitted:** none. **Logs:** `print_msg('DEBUG', '_handle_home_rails_end')`.
- **Unclear:** `pro_pots` (962) has no reader in these methods; the name differs from
  `pro_idxs`; nothing in the blob reads `pro_pots` (decompile sweep): a write-only attribute.
- **S** `_handle_home_rails_end/{xy, z}`: `xy` logs only; `z` writes
  `adjust_pos['stepper_z'] = g28_adjz` (-0.031), `pos_home` `[175.0, 175.0]`, creates `pro_pots`
  (`None`) and empties `apax.pas_fila`.
- **Confidence:** high.

### `_handle_motor_off(self, print_time)` - pw `0x1c298`, impl `0x1ac98`, lines 968-969

```
969 self.adj_matx = None
```

- **D** `@0001ac98`: one `SetAttrStr(self, 'adj_matx', None)`; `print_time` unused.
- **Branches:** none. **Calls out / MCU / WALL / G-code / Logs:** none (state only;
  registered on `stepper_enable:motor_off`, `init.txt:163`).
- **S** `_handle_motor_off/off`: `adj_matx` -> `None`, nothing else.
- **Confidence:** high.

### `multi_probe_begin(self)` - pw `0x295f0` (METH_O, one function), lines 972-975

```
973 self.print_msg('DEBUG', 'multi_probe_begin')
974 if self.g28_stat or self.g29_stat:
(974)   return
975 self.disturb_ctl(True)
```

- **D** `@000295f0`: `IsTrue(g28_stat)` true -> return `None`; else `IsTrue(g29_stat)` true
  -> return; else `disturb_ctl(True)` py 975. The `return` shares line 974 or the call is
  nested in `if not (...)`: both compile alike (*inference* on form).
- **Branches:** `g28_stat` truthy -> return; `g29_stat` truthy -> return; else 975.
- **Calls out:** `self.disturb_ctl(True)`. Caller: `probe.py:98-100` (PrinterProbe).
- **MCU traffic:** none.
- **WALL:** 975 (guard: neither G28 nor G29 in progress, i.e. `PROBE`, `PROBE_ACCURACY`,
  probes from other commands): `disturb_ctl(True)` - heater fan to `min_fans`, 2 s pause.
- **Logs:** `print_msg('DEBUG', 'multi_probe_begin')`.
- **S** `multi_probe_begin/{g28, g29, plain_probe}`: with `g28_stat` or `g29_stat` set only the log
  line; a plain probe also runs `disturb_ctl(True)`.
- **Confidence:** high.

### `probe_prepare(self, hmove)` - pw `0xb0174`, impl `0xaeeb8`, lines 978-985

```
979 self.print_msg('DEBUG', 'probe_prepare')
980 self.wait_moves()
981 self.pres.cmd_start.send([
982     self.pres.oid, self.pres.cfg_regs, self.pres.mcu.seconds_to_clock(self.pres.acq_tkms / 1000.0),
983     int(self.pres.tri_fter[0]), int(self.pres.tri_fter[1] * 1000), int(self.pres.tri_fter[2] * 1000),
984     self.pres.tri_hold[0], self.pres.tri_hold[1], self.pres.tri_hold[2], int(self.pres.ded_tkms)])
985 self.step.cmd_start.send([self.step.oid, self.step.mcu.seconds_to_clock(self.step.acq_tkms / 1000.0)])
```

- **D** `@000aeeb8`: `pres.cmd_start.send` resolved at py 981 before the items; items report
  982-984; `PyList_New(10)` py 981 with slots 0-9 in the order above (`puVar6[0..9]`).
  `FUN_0009bbb0(acq_tkms, float_1000_0)` is `x / 1000.0` (float true division by a C double,
  `PyNumber_TrueDivide` fallback). `int(...)` is the `eq(type, PyLong_Type)` /
  `PyNumber_Long` pair. `* 1000` uses `int_1000`. 985 `PyList_New(2)`.
- **Disassembly:** `--start-address=0x9bbb0 --stop-address=0x9bcf8` (`vdiv.f64 d0, d8, d9`
  for float/int operands, else `PyNumber_TrueDivide`).
- **Branches:** none (no check of either ack).
- **Calls out:** `self.wait_moves()`; `self.pres.mcu.seconds_to_clock(...)`,
  `self.step.mcu.seconds_to_clock(...)` (stock `mcu.py:989-990`: `int(time * mcu_freq)`).
- **MCU traffic:**
  1. via `wait_moves()` (another section): `cont_prtouch_step` queries until the step counters
     settle (*inference* from its labels).
  2. 981 `start_prtouch_pres` on nozzle_mcu: `oid = pres.oid`; `cfg_regs = pres.cfg_regs`
     (`pres_cfg_regs`, default 60); `acq_tick = nozzle_mcu.seconds_to_clock(pres_acq_tkms /
     1000.0)` (default 0.78125 ms; 12.0 with `pres_use_hx711`; 1.0 with an ADC pin);
     `ned_tftr = int(pres_tri_fter[0])` (default 5); `ned_hftr = int(pres_tri_fter[1] * 1000)`
     (default 1000 into a `%c` field); `ned_lftr = int(pres_tri_fter[2] * 1000)` (default
     800); `min_hold, max_hold, add_hold = pres.tri_hold[0..2]` (default 2000, 20000, 1000;
     board `pres_tri_hold: 4000, 10000, 500`; runtime-scaled by the callers listed in the
     table at the opening of this group); `lmt_dead = int(pres_ded_tkms)` (default 128). Answer
     `ack_prtouch`, discarded.
  3. 985 `start_prtouch_step` on mcu: `oid = step.oid`, `aqc_tick =
     mcu.seconds_to_clock(step_acq_tkms / 1000.0)` (default 0.390625 ms). Answer discarded.
- **WALL:** 981 and 985, every homing/probing move that includes this endstop (caller
  `probe.py:79-81`): pressure-trigger and step-capture start on both MCUs.
- **Logs:** `print_msg('DEBUG', 'probe_prepare')`.
- **Unclear:** none left. `ned_hftr` is a `%c` field and receives 1000 with the defaults (board
  config does not set `pres_tri_fter`); the host encodes it as a VLQ without truncation
  (`msgproto.py:37-70`), the firmware's parser keeps all 32 bits and the trigger uses the value only
  as a switch (`notes/prtouch_mcu_firmware.md`, "The trigger").
- **S** `probe_prepare/board`: `wait_moves` (one `cont_prtouch_step` poll), `start_prtouch_pres
  [1, 60, 93750, 5, 1000, 800, 4000, 10000, 500, 128]`, `start_prtouch_step [6, 46875]` (0.390625
  ms).
- **Confidence:** high.

### `probe_finish(self, hmove)` - pw `0x80f48`, impl `0x7f660`, lines 988-1000

```
989  self.step.cmd_stop.send([self.step.oid])
990  self.pres.cmd_stop.send([self.pres.oid, 1])
992  pres_bst_indx, pres_bst_time, tri_time, buf_len = self.pres.get_bst_time()
993  now_pos = self.toolhead.get_position()
994  self.pro_idxs.append(now_pos[:2] + [buf_len - pres_bst_indx - 1])
996  step_bst_indx, step_bst_time, tri_pose, bst_pose, bst_zoft = self.step.get_bst_zoft(pres_bst_time)
997  self.print_msg('PROBE_PRES_INFO', 'pres_bst_indx=%d pres_bst_time=%.3f' % (pres_bst_indx, pres_bst_time))
998  self.print_msg('PROBE_STEP_INFO', 'step_bst_indx=%d step_bst_time=%.3f tri_pose=%.3f bst_pose=%.3f bst_zoft=%.3f POS=[%.2f,%.2f,%.4f]' % (step_bst_indx, step_bst_time, tri_pose, bst_pose, bst_zoft, now_pos[0], now_pos[1], now_pos[2]))
1000 self.g28_adjz, self.g29_adjz = -bst_zoft, bst_zoft
```

- **D** `@0007f660`: 989 `PyList_New(1)`; 990 `PyList_New(2)` with `int_1`. 992 4-value
  unpack (`IternextUnpackEndCheck(.., 4)`, tuple/list fast path). 994 `GetAttr(pro_idxs)`
  first, then `now_pos[:2]`, `PyNumber_Subtract(buf_len, pres_bst_indx)`,
  `PyInt_SubtractObjC(.., 1)`, `[..]`, `PyNumber_Add`, `PyObject_Append`. 996 5-value
  unpack; V order names the targets. 997/998 `PyUnicode_Format` then 2-arg `print_msg`
  (title is the interned string). 1000 `PyNumber_Negative(bst_zoft)` then two stores on one
  line (tuple form *inference*). Lines 991, 995, 999 report nothing. `hmove` unused.
- **Branches:** none. Edges: a short or long tuple from either getter raises
  `ValueError` before 993/997; `self.pro_idxs` not a list raises at 994.
- **Calls out:** `self.pres.get_bst_time()`, `self.step.get_bst_zoft(pres_bst_time)` (the helper
  classes); `self.toolhead.get_position()`; `self.print_msg(...)` x2.
- **MCU traffic:**
  1. 989 `stop_prtouch_step oid=step.oid`; ack discarded.
  2. 990 `stop_prtouch_pres oid=pres.oid sta_swap=1`; ack discarded.
  3. inside `get_bst_time()` (another section): `read_prtouch_pres` queries (a 5-value list
     `[oid, is_src, ch, idx, len]` per the format; answered by `resault_prtouch_pres`).
  4. inside `get_bst_zoft()` (another section): `read_prtouch_step` queries (`[oid, idx, len]`;
     `resault_prtouch_step`).
  Read back here only the returned tuples: `pres_bst_indx`, `pres_bst_time`, `tri_time`
  (unused), `buf_len` from `self.pres`; `step_bst_indx`, `step_bst_time`, `tri_pose`,
  `bst_pose`, `bst_zoft` from `self.step`.
- **WALL:** 989/990 probe stop on both MCUs (end of every homing/probing move with this
  endstop, caller `probe.py:82-84`); 1000 `g28_adjz` (G28 Z offset via
  `_handle_home_rails_end`) and `g29_adjz` (added to every probe result through
  `get_z_compensation_value`, table at the opening of this group).
- **Logs:** the two `print_msg` lines above.
- **S** `probe_finish/triggered`: `stop_prtouch_step [6]`, `stop_prtouch_pres [1, 1]`, the pressure
  reads (`is_src=2`, `is_src=1`), the step reads, `PROBE_PRES_INFO` `pres_bst_indx=4
  pres_bst_time=-0.002`, `PROBE_STEP_INFO` `... bst_zoft=0.030 POS=[175.00,175.00,0.0000]`;
  `pro_idxs` gains `[175.0, 175.0, 3]` (`8 - 4 - 1`), `g28_adjz` -0.03, `g29_adjz` 0.03.
- **Confidence:** high.

### `probe_outlier_check(self, src_matx)` - pw `0xcd838`, impl `0xb26f0`, lines 1010-1133

Nested: `exten_matx` (pw `0x29188`, impl `0x27858`, def 1011), its lambda (`lambda7`, pw
`0x1bbb0`, impl `0x1b408`, line 1019), a genexpr at 1073 (constructor `0x1ca70`, body
`0x18cec` by disassembly). A closure scope (`FUN_000180fc`, freelist `tp_new`) holds
`std_list` (field +8) and `std_mean` (field +0xc) for the genexpr.

```
1011 def exten_matx(src_matx, row_lent, col_lent):        # body below
1034 src_str = '\n'.join([','.join([self.str_round(l, 4) for l in line]) for line in src_matx])
1036 if self.bed_mesh_save_file is not None:
1037     time_str = datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S')
1038     self.bed_mesh_save_file.write(time_str + ',%d' % self.bed_mesh_save_file_conut + '\n')
1039     self.bed_mesh_save_file.write(src_str + '\n')
1040     self.bed_mesh_save_file_conut += 1
1043 pos_matx = [self.phelper.probe_points[i:i + len(src_matx[0])][::1 if math.floor(i / len(src_matx[0])) % 2 == 0 else -1]
1044             for i in range(0, len(self.phelper.probe_points), len(src_matx[0]))]
1047 if self.err_trys > 0:
1048     old_hold = [v for v in self.pres.tri_hold]
1049     for try_idx in range(self.err_trys):
1051         self.pres.tri_hold = [int(v * (self.err_rhld + (self.err_rhld - 1.0) * (try_idx / self.err_trys))) for v in old_hold]
1053         ext_matx = exten_matx(src_matx, pos_matx[0][1][0] - pos_matx[0][0][0], pos_matx[1][0][1] - pos_matx[0][0][1])
1054         ext_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ext_matx])
1056         ftr_matx = []
1057         for i, row in enumerate(ext_matx[1:-1]):
1058             ftr_matx.append([])
1059             for j, col in enumerate(row[1:-1]):
1061                 tmp_matx = [ext_matx[m][n] for m in range(1 + i - 1, 1 + i + 2) for n in range(1 + j - 1, 1 + j + 2)]
1063                 ftr_matx[-1].append(round(sorted(tmp_matx)[4], 2))
1065         ftr_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ftr_matx])
1067         dif_matx = [[round(s - o, 2) for s, o in zip(line_src, line_ftr)] for line_src, line_ftr in zip(src_matx, ftr_matx)]
1068         dif_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in dif_matx])
1070         cld_list = [(y, x, v) for y, line in enumerate(dif_matx) for x, v in enumerate(line)]
1071         std_list = [round(v, 2) for y, line in enumerate(dif_matx) for x, v in enumerate(line)]
1072         std_mean = sum(std_list) / len(std_list)
1073         variance = (sum((<g> - std_mean) ** 2 for <g> in std_list) / len(std_list)) ** 0.5
1074         up_err, down_err = max(+self.err_dead, std_mean + self.err_vari * variance), min(-self.err_dead, std_mean - self.err_vari * variance)
1075         err_points = [(xyv[0], xyv[1], src_matx[xyv[0]][xyv[1]]) for xyv in cld_list if xyv[2] < down_err or xyv[2] > up_err]
1076         err_str = 'up_err=%.2f, down_err=%.2f, err_point=%s' % (up_err, down_err, str(err_points))
1078         if len(err_points) == 0:
1080             self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.phelper.lift_speed)
(1081)           break
(1084)       if len(err_points) > 0:
1085             old_mesh = self.bed_mesh.get_mesh()
1086             self.bed_mesh.set_mesh(None)
(1087)           for pt in err_points:
1088                 probe_pos = pos_matx[pt[0]][pt[1]]
1089                 self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
1090                 self.gcode_move([probe_pos[0], probe_pos[1]], self.phelper.speed)
1091                 prozs, self.pro_idxs, bst_cnt = [], [], 0
1092                 for pos in [[-0.25, 0.25], [0.25, 0.25], [0.25, -0.25], [-0.25, -0.25], [0, 0]]:
1093                     gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
1094                     probe_z = self.probe.run_probe(gcode_cmd)[2]
1095                     prozs.append(probe_z)
1096                     bst_cnt += 1 if len(self.pro_idxs) > 0 and self.pro_idxs[-1][2] <= (self.max_chps if self.max_chps else 0) else 0
1097                     can_brk = bst_cnt >= 3 or len(prozs) == 5
1098                     self.gcode_move([probe_pos[0] + (0 if can_brk else pos[0]), probe_pos[1] + (0 if can_brk else pos[1])]
1099                                     + [self.def_hmvz if can_brk else probe_z + self.g2x_ahig], self.probe.lift_speed)
1100                     if can_brk:
(1101)                       break
1103                 bst_zps = [prozs[idx] for idx in [idx for idx, v in enumerate([xyv[2] for xyv in self.pro_idxs]) if v < self.max_chps]]
1104                 bst_z = sum(prozs) / len(prozs) if len(bst_zps) == 0 else (sum(bst_zps) / len(bst_zps) if len(bst_zps) < 3 else statistics.median(bst_zps))
1105                 self.print_msg('G29_RE_CHECK', msg='try=%d, pos=%s, old_z=%.3f, new_z=%.3f, Pro_zs=[%s], Pro_idxs=[%s]' %
1106                                (try_idx, str(probe_pos), src_matx[pt[0]][pt[1]], bst_z, ','.join([str(round(v, 3)) for v in prozs]), ','.join([str(xyv[2]) for xyv in self.pro_idxs])), force=True)
1107                 src_matx[pt[0]][pt[1]] = round(bst_z, 3)
1109             self.bed_mesh.set_mesh(old_mesh)
1111         aft_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in src_matx])
1112         self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.phelper.lift_speed)
1113         self.print_msg('RE_POINT_MESH', '\nTRY=%d\nSRC_MATX=\n%s\n\nEXT_MATX==\n%s\n\nFTR_MATX=\n%s\n\nDIF_MATX=\n%s\n\nERR_STR=\n%s\n\nAFT_MATX=\n%s\n\n' % (try_idx, src_str, ext_str, ftr_str, dif_str, err_str, aft_str))
1115     self.pres.tri_hold = [v for v in old_hold]
1119 if self.gas_calr is not None:
1120     gas_cal = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in self.gas_calm])
1121     ext_matx = exten_matx(src_matx, pos_matx[0][1][0] - pos_matx[0][0][0], pos_matx[1][0][1] - pos_matx[0][0][1])
1122     ext_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in ext_matx])
1123     out_matx = []
1124     for i, row in enumerate(ext_matx[:-2]):
1125         out_matx.append([])
1126         for x in range(len(row) - 2):
1127             out_matx[-1].append(round(sum([[l[x:x + 3] for l in ext_matx[i:i + 3]][m][n] * self.gas_calm[m][n] for m in range(3) for n in range(3)]), 3))
1129     gas_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in out_matx])
1130     dif_matx = [[round(s - o, 2) for s, o in zip(line_src, line_out)] for line_src, line_out in zip(src_matx, out_matx)]   # S gauss_filter: source minus filtered
1131     dif_str = '\n'.join(['\t'.join([self.str_round(l, 2) for l in line]) for line in dif_matx])
(1132)   src_matx = out_matx
1133     self.print_msg('FTR_GAUSS_MESH', '\nGAS_CAL=\n%s\n\nSRC_MATX=\n%s\n\nEXT_MATX=\n%s\n\nGAS_MATX=\n%s\n\nERR_MATX=\n%s\n\n' % (gas_cal, src_str, ext_str, gas_str, dif_str))
(1134) return src_matx
```

`exten_matx` (nested, impl `@00027858`, lines 1011-1032; params from the pw: `src_matx,
row_lent, col_lent`):

```
1013 <m> = [[<v> for <v> in <row>] for <row> in src_matx]
1014 <m> = [<m>[0]] + <m> + [<m>[-1]]
1015 <m> = [[<r>[0]] + <r> + [<r>[-1]] for <r> in <m>]
1017 <diag> = math.sqrt(row_lent ** 2 + col_lent ** 2)
1019 <f> = lambda x1, y1, x2, y2, x: round((y2 - y1) / (x2 - x1) * (x - x1) + y1, 2)
1021 for <i> in range(1, len(<m>) - 1):
1022     <m>[<i>][0] = <f>(0, <m>[<i>][2], row_lent, <m>[<i>][1], 2 * row_lent)
1023     <m>[<i>][-1] = <f>(0, <m>[<i>][-3], row_lent, <m>[<i>][-2], 2 * row_lent)
1024 for <j> in range(len(<m>[0])):
1025     <m>[0][<j>] = <f>(0, <m>[2][<j>], row_lent, <m>[1][<j>], 2 * col_lent)
1026     <m>[-1][<j>] = <f>(0, <m>[-3][<j>], row_lent, <m>[-2][<j>], 2 * col_lent)
1028 <m>[0][0] = <f>(0, <m>[2][2], <diag>, <m>[1][1], 2 * <diag>)
1029 <m>[-1][-1] = <f>(0, <m>[-3][-3], <diag>, <m>[-2][-2], 2 * <diag>)
1030 <m>[0][-1] = <f>(0, <m>[2][-3], <diag>, <m>[1][-2], 2 * <diag>)
1031 <m>[-1][0] = <f>(0, <m>[-3][2], <diag>, <m>[-2][1], 2 * <diag>)
(1032) return <m>
```

- **D** (main, `@000b26f0`; this function annotates few branches, so lines are read from the
  `local_164` store before each error exit):
  - 1010: `FUN_000180fc(..)` allocates the closure scope; 1011 `CyFunction_New(exten_matx)`
    with no closure.
  - 1034: inner `PyUnicode_Join(k__ /* ',' */, ..)` over `str_round(l, int_4)`, outer
    `PyUnicode_Join(k__n, ..)` (`@000b37e8` region).
  - 1036 `GetAttrStr(bed_mesh_save_file) == Py_None` -> skip: `is not None` or `!= None`,
    both compile to the identity test (Unclear). 1038 `PyUnicode_Format(',%d', conut)`,
    `time_str + .. + '\n'`. 1040 `PyInt_AddObjC(.., 1, inplace)`.
  - 1043-1044: `range(int_0, len(probe_points), len(src_matx[0]))` reports 1044; the element
    expression reports 1043: slice `probe_points[i:i + len(src_matx[0])]`,
    `math.floor(i / len(src_matx[0]))`, `FUN_0001d5b4(.., int_2)` = `% 2`,
    `FUN_00019ee4(.., int_0)` = `== 0`, step `int_1` / `int_m1`, `PySlice_New(None, None,
    step)`, `GetItem`.
  - 1047 `RichCompare(err_trys, int_0, 4)` (`>`), false -> `LAB_000bb3f8` (1119).
  - 1049 `range(self.err_trys)`, target `local_b8` (`try_idx`, V order). 1051:
    `FUN_000b0368(err_rhld, float_1_0)` = `err_rhld - 1.0`, `try_idx / err_trys`,
    `(..) * (..)`, `err_rhld + ..`, `v * ..`, `int()`; list assigned to `pres.tri_hold`.
  - 1053/1121: row spacing `pos_matx[0][1][0] - pos_matx[0][0][0]`, column spacing
    `pos_matx[1][0][1] - pos_matx[0][0][1]` (two `GetItemInt` chains each).
  - 1056-1063: 1057 `ext_matx[1:-1]` (`DAT_0014d120` = `slice(1, -1)`) with enumerate counter
    from `int_0` (`PyInt_AddObjC(.., 1)`), 1058 `Pyx_PyList_Append(ftr_matx, [])`, 1059
    `row[1:-1]` with its counter, 1061 `FUN_000b24c0(int_1, i, 1)` = `1 + i` then `- 1` /
    `+ 2` into `range(a, b)` (same for `j`), `GetItem(ext_matx, m)`, `GetItem(.., n)`;
    1063 `ftr_matx[-1]`, `PySequence_List` + `PyList_Sort` (`sorted`), `[4]`,
    `round(.., int_2)`, `PyObject_Append`. Regular targets `i, row, j, col, tmp_matx` follow
    V's order (`ftr_matx, i, row, j, col, tmp_matx, ftr_str`).
  - 1067 `zip(src_matx, ftr_matx)` outer, inner `zip(..)` 2-unpack, `PyNumber_Subtract(first,
    second)` (src minus filtered), `round(.., 2)`.
  - 1070 tuple `(outer counter, inner counter, value)`; 1071 the same double enumerate with
    `round(value, 2)`, stored in scope field +8 (`std_list`); 1072 `sum(field+8) /
    len(field+8)` into field +0xc (`std_mean`).
  - 1073 genexpr (body `0x18cec`: iterate scope +8, `PyNumber_Subtract(item, std_mean)`,
    `PyNumber_Power(.., int_2)`), `sum`, `/ len(std_list)`, `** float_0_5`.
  - 1074: `std_mean + err_vari * variance` computed first, then `PyNumber_Positive(err_dead)`,
    `RichCompare(first, second, 4)` -> first if true else second; then
    `std_mean - err_vari * variance`, `PyNumber_Negative(err_dead)`, `RichCompare(.., 0)` ->
    first if true else second. Cython inlined `max(a, b)` / `min(a, b)` evaluate `b` first
    and pick `b` on a strict win, so `a = +err_dead` / `-err_dead`
    (`cython_build.md: max(a(), b())`, ties rows). Both on line 1074.
  - 1075 `pt[2] < down_err` (op 0) or `pt[2] > up_err` (op 4); tuple `(pt[0], pt[1],
    src_matx[pt[0]][pt[1]])`; `pt` is the V name for this target or for the 1088 loop
    (Unclear).
  - 1076 `str(err_points)` (`CallOneArg(&PyUnicode_Type, ..)`), 3-tuple format.
  - 1078-1086: `len(err_points)` read once at 1078 (`local_164 = 0x436`); `!= 0` and then
    `0 < len` tests; the `== 0` path is the block at 1080 followed by the exit to 1115; the
    `> 0` path runs 1085-1109 and then 1111-1113 unconditionally.
  - The loop over `err_points` iterates the list by index (cannot fail, no line; 1087 is
    inferred); `probe_pos = GetItem(GetItem(pos_matx, pt[0]), pt[1])` reports 1088. 1089/1090/1098 two positional args to `gcode_move` (`wait`, `showlog`
    defaults).
  - 1091 `prozs` list, `pro_idxs` list, `int_0` (one line). 1092 a constant 5-tuple of
    2-lists iterated by pointer (`local_fc`), loop exit on 5 items or `can_brk`; target `pos`
    by V order (`bst_cnt, pos, gcode_cmd`).
  - 1097 `RichCompare(bst_cnt, int_3, 5)`; if false `FUN_00017d2c(len(prozs) == 5)`:
    value-producing `or`.
  - 1098: `IsTrue(can_brk)`; false -> `pos[0]` / `pos[1]` (with a `None` check, `pos` typed
    as list), true -> `int_0`. 1099: false -> `probe_z + g2x_ahig`, true -> `def_hmvz`; speed
    `self.probe.lift_speed` (reported 1099).
  - 1100 `IsTrue(can_brk)` decides the loop exit (break).
  - 1103: three nested comprehensions on one line: `[xyv[2] for xyv in self.pro_idxs]`,
    enumerate over it keeping counters where `v < self.max_chps` (op 0), then
    `prozs[idx]`. 1104: `len(bst_zps)` tested `< 3` and `== 0` (order in the binary is
    `< 3` then `== 0`; same value); `sum/len` on `prozs` when 0, on `bst_zps` when 1-2,
    `statistics.median(bst_zps)` when 3+.
  - 1105-1106: args `tuple_0014d128 = ('G29_RE_CHECK',)`, kwargs `msg=`, `force=True`; the
    6-tuple is `(try_idx, str(probe_pos), src_matx[pt[0]][pt[1]], bst_z, <prozs str>,
    <pro_idxs str>)`.
  - 1107 `round(bst_z, int_3)`, `PyObject_SetItem(src_matx[pt[0]], pt[1], ..)`: the caller's
    `src_matx` list is changed in place.
  - 1115 copies `old_hold` element by element into a new list (`LAB_000b7d98`).
  - 1119 `GetAttrStr(gas_calr) == Py_None` -> `LAB_000be054`: return the local that started
    as `param_2` (`local_70`, `src_matx`). On the gas path `local_70` is replaced by the
    1127 result list (`local_16c`) just before 1133 (`D @000b26f0` raw line 18388), so
    the function returns the filtered matrix (form of that assignment *inference*).
  - 1124 `ext_matx[:-2]` (`DAT_0014d130`) with an enumerate counter; 1126
    `range(len(row) - 2)`; 1127 `PyInt_AddObjC(i, 3)` / `(x, 3)` slices, nested C
    loops over 3 (`PyLong_FromLong(local_110 / local_104)`), `GetItem` on the window and on
    `gas_calm`, `PyNumber_Multiply`, `sum`, `round(.., int_3)`, `PyObject_Append`.
  - 1133 5-tuple `(local_15c, local_134, local_130, local_170, puVar12)` =
    `(gas_cal, src_str, ext_str, gas_str, dif_str)`.
- **D** (`exten_matx@00027858`): 1013 nested list copy; 1014 `[m[0]] + m` then `+ [m[-1]]`;
  1015 rows padded the same way; 1017 `math.sqrt(row_lent ** 2 + col_lent ** 2)` (`int_2`);
  1019 `CyFunction_New(lambda)`, but the calls at 1022-1031 go straight to the lambda's impl
  `@0001b408` with five arguments; stores through `FUN_0001d850(obj, index, value, ..)`
  (`SetItemInt_Fast`, *inference*, disassembly below). 1021 `for i in 1 .. len(m)-2` as a C
  loop. 1025/1026 pass `row_lent` as `x2` and `2 * col_lent` as `x` (Unclear).
  `lambda7@0001b408 py 1019`: `round((p4 - p2) / (p3 - p1) * (p5 - p1) + p2, int_2)`, pw
  argument names `x1, y1, x2, y2, x`.
- **Disassembly:** `--start-address=0x1d5b4 --stop-address=0x1d850` (`FUN_0001d5b4`: int fast
  path, fallback `PyNumber_Remainder` = `% N`); `--start-address=0xb0368
  --stop-address=0xb04b0` (`FUN_000b0368`: `vsub.f64` = `x - c`, float constant);
  `--start-address=0xb24c0 --stop-address=0xb2560` (`FUN_000b24c0`: int add with the
  constant as the first operand = `1 + x`, *inference*); `--start-address=0x1d850
  --stop-address=0x1d990` (`FUN_0001d850`: list fast path with decref of the old item,
  `sq_ass_item`, generic fallback via `PyLong_FromSsize_t`); `--start-address=0x19ee4
  --stop-address=0x19fdc` (`FUN_00019ee4`: identity -> `Py_True`, int fast path compare,
  fallback `PyObject_RichCompare(.., 2)` = `== N`); genexpr: `--start-address=0x1ca70
  --stop-address=0x1cb20`, `--start-address=0x1ca38 --stop-address=0x1ca70`,
  `--start-address=0x1c9a0 --stop-address=0x1ca38` (body pointer `pc + 0xffffc32c` =
  `0x18cec`), `--start-address=0x18cec --stop-address=0x19000`, `--start-address=0x18e40
  --stop-address=0x18e74`, `-s --start-address=0x18efc --stop-address=0x18f10` and
  `--start-address=0x8000 --stop-address=0x16000 | grep -B6 -A2 'PySlice_New@plt>$'` (the
  exponent slot `0x14cbf8 + 0x4bc` is the `int_2` that `module_exec` passes to
  `PySlice_New(None, int_2, None)` stored at `+0x4c0` = `DAT_0014d0b8`).
- **Branches:**
  - 1036 `bed_mesh_save_file` not `None` -> append two lines to the open file and count.
  - 1047 `err_trys > 0` (default 8) -> re-probe loop; else straight to 1119.
  - 1049 up to `err_trys` passes; each pass raises the trigger thresholds
    (`tri_hold * (err_rhld + (err_rhld - 1.0) * try_idx / err_trys)`, default `err_rhld`
    1 -> factor 1.0 on every pass).
  - 1078 no outliers -> lift move, leave the loop (1115).
  - 1084 (the `> 0` test) -> remove mesh, re-probe each outlier, restore mesh.
  - 1092 per outlier up to 5 probes; stop early when `bst_cnt >= 3` or 5 probes.
  - 1096 as in `_handle_homing_move_end` 923.
  - 1098-1099 last move of an outlier (`can_brk`) goes to `def_hmvz` at the probe XY; else
    to the next offset XY at `probe_z + g2x_ahig`.
  - 1103 `self.max_chps` `None` with a non-empty `pro_idxs` -> `TypeError` (`int < None`,
    `cython_build.md` "None < 1" row: runtime values raise). The board config sets
    `prth_max_chps: 8`.
  - 1104 three-way choice on `len(bst_zps)`: 0 / 1-2 / 3+.
  - 1119 `gas_calr` not `None` -> Gaussian 3x3 filter and the filtered matrix is returned;
    else the in-place corrected `src_matx` is returned.
  - Edges: `len(std_list) == 0` (empty `dif_matx`) -> `ZeroDivisionError` at 1072;
    `self.phelper` unset (`None`) -> `AttributeError` at 1044; `bed_mesh_save_file` write
    errors propagate.
- **Calls out:** `datetime.datetime.now().strftime(..)`; `self.bed_mesh_save_file.write(..)`
  x2; `math.floor`, `math.sqrt`; `self.str_round` (`__init__.lambda6`); `self.bed_mesh.
  get_mesh()`, `.set_mesh(None)`, `.set_mesh(old_mesh)`; `self.toolhead.get_position()`;
  `self.gcode_move(..)` (1080, 1089, 1090, 1098, 1112); `self.gcode.create_gcode_command(..)`;
  `self.probe.run_probe(gcode_cmd)`; `statistics.median`; `self.print_msg(..)` (1105, 1113,
  1133). Caller: `multi_probe_end` 1153, `cmd_BED_MESH_CALIBRATE` (another section).
- **MCU traffic:** none directly; each `run_probe` (1094) runs a probing move with
  `probe_prepare` / `probe_finish`, which use the `pres.tri_hold` set at 1051; each
  `gcode_move` with `wait=True` runs `wait_moves` (`cont_prtouch_step`, *inference*).
- **WALL:** (all under 1047 `err_trys > 0`)
  - 1051 trigger thresholds changed for the following probes; restored at 1115.
  - 1080 (no outliers): lift to `def_hmvz` at `phelper.lift_speed`.
  - 1086 `bed_mesh.set_mesh(None)` before re-probing (mesh compensation off); 1109
    `set_mesh(old_mesh)` after.
  - 1089 per outlier: lift to `def_hmvz` at `probe.speed`; 1090 XY to the outlier's probe
    point at `phelper.speed`.
  - 1094 per probe: probing move.
  - 1098-1099 per probe: XY offset move with Z `probe_z + g2x_ahig` or `def_hmvz`.
  - 1107 mesh value replaced (feeds `build_mesh` in the caller).
  - 1112 per pass: lift to `def_hmvz` at `phelper.lift_speed`.
  - 1119-1133 (gas path): the returned mesh is the filtered matrix.
- **G-code emitted:** `G1 ...` through `gcode_move` (format in the Conventions).
- **Logs:** `print_msg('G29_RE_CHECK', msg=..., force=True)` per outlier;
  `print_msg('RE_POINT_MESH', ...)` per pass; `print_msg('FTR_GAUSS_MESH', ...)`.
- **Names** from V, by the order rule in `__init__`'s D bullet: the plain targets end
  `out_matx x gas_str`, so 1126's `for` target is `x` and the 1124 and 1130/1131 targets reuse
  plain names bound earlier; the comprehension targets are first bound in the order `line`, `l`
  (1034), `v` (1048), `m`, `n` (1061), `line_src`, `line_ftr`, `s`, `o` (1067), `y` (1070), `xyv`
  (1075), `idx` (1103), `line_out` (1130), and every later comprehension reuses them. With no
  plain `w`, 1127 builds its 3 x 3 window inside the summed element. The port's C from the same
  Cython has stock's V order for this method. `exten_matx` and 1073's generator have no V; their
  names stay placeholders.
- **Unclear:**
  - Where V admits more than one name, the reading taken (*inference*, same behaviour): 1043
    `i`, 1070/1071 `line` for the row (`l` fits too), 1106 `v`, 1124 `i, row`, 1127 `l`,
    1130/1131 `dif_matx`, `dif_str` (any plain names bound earlier fit), and 1075 `xyv` rather
    than `pt` (with `pt` there, `xyv` would be first bound as 1103's outer target, `prozs[xyv]`).
  - 1078/1084 source form: `if len(err_points) == 0: ...; break` then
    `if len(err_points) > 0:` (or `elif`), with GCC having removed the second length's
    `-1` check, versus `<= 0` / `> 0` forms. Same behaviour.
  - exten_matx 1025/1026: `x2 = row_lent` with `x = 2 * col_lent` (rows use `row_lent`
    for both): linear extrapolation is wrong when the spacings differ. D only: every scenario
    mesh has equal spacings (issues).
  - 1036/1119: `is not None` versus `!= None` (both identity in Cython; not in the
    `cython_build.md` table).
- **S** `probe_outlier_check/{no_checks, flat, one_outlier, gauss_filter}` (3 x 3 mesh, board):
  - `no_checks` (`err_trys` 0): the matrix back unchanged, no move.
  - `flat` (`err_trys` 2): no outlier, the closing lift only.
  - `one_outlier` (centre 0.5, `err_vari` 1): one re-probe at (175, 175): probes at the point,
    then at (-0.25, +0.25) and (+0.25, +0.25) offsets, the third probe agreeing (`bst_cnt` 3) and
    the return to the point at `def_hmvz`; `G29_RE_CHECK` `try=0, pos=(175.0, 175.0), old_z=0.500,
    new_z=0.012, ...`; the offsets are applied here, unlike `prec_get_zeor_z` (issues).
  - `gauss_filter` (`prth_gas_calr` 1): `FTR_GAUSS_MESH` prints `GAS_CAL` (nine `+0.08`: the
    uniform kernel, `__init__` 875), `SRC_MATX`, `EXT_MATX` (the 5 x 5 extrapolation), `GAS_MATX`
    and `ERR_MATX` = source minus filtered (0.50 - 0.04 -> `+0.46`); the method returns the
    filtered matrix (`[[-0.072, 0.007, -0.062], [0.007, 0.044, 0.007], [-0.062, 0.007, -0.072]]`).
- **Confidence:** high for the re-probe path and the filters' results (S `one_outlier`,
  `gauss_filter`); comprehension names are not observable.

### `multi_probe_end(self)` - pw `0x7f658` (METH_O, one function), lines 1136-1160

```
1137 self.print_msg('DEBUG', 'multi_probe_end')
1138 if self.g28_stat:
1139     self.g28_ing = True
1140     self.g28_temp, self.lst_temp, self.now_comp, self.g28_stat = self.heater.smoothed_temp, 0, 0, False
1141     if self.g28_nacc:
1142         self.prec_get_zeor_z()
1143         self.g28_nacc = False
1144         self.prtouch_state['g28_nacc'] = self.g28_nacc
1145     self.g28_ing = False
1146     self.disturb_ctl(False)
1147     if not self.bed_mesh.get_mesh() and self.bed_mesh.pmgr.profiles.get('default', None):
1148         self.run_script_from_command('BED_MESH_PROFILE LOAD="default"')
1151 elif self.g29_stat and self.bed_mesh.z_mesh is not None:
1152     src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
1153     ent_src_matx = self.probe_outlier_check(src_matx)
1154     self.bed_mesh.z_mesh.build_mesh(ent_src_matx)
1155     self.bed_mesh.set_mesh(self.bed_mesh.z_mesh)
1156     self.bed_mesh.save_profile('default')
1157 elif not (self.g28_ing or self.isCalibrateFlg):
1158     self.disturb_ctl(False)
1160 self.g29_stat = False
```

- **D** `@0007f658`: 1140 reads `heater.smoothed_temp`, then stores `g28_temp`, `lst_temp`
  (`int_0`), `now_comp` (`int_0`), `g28_stat` (`False`) in that order, all py 1140
  (tuple form *inference*). 1147 `IsTrue(get_mesh())` true -> 1160; else
  `pmgr.profiles.get` with `tuple_0014d140 = ('default', None)`, falsy -> 1160. 1151
  `IsTrue(g29_stat)` false -> 1157; `bed_mesh.z_mesh == Py_None` -> 1157. 1152
  `PySequence_List`. 1157 `IsTrue(g28_ing)` true -> 1160, `IsTrue(isCalibrateFlg)` true ->
  1160, else 1158. Every branch ends at the 1160 store. Lines 1149-1150, 1159 report
  nothing.
- **Branches:**
  - 1138 G28 in progress (`g28_stat`, set by `_handle_home_rails_begin`): 1139-1148.
  - 1141 `g28_nacc` (set by `NEXT_HOMEZ_NACCU`) -> accuracy re-check and clear the flag.
  - 1147 no active mesh and a stored `default` profile -> reload it.
  - 1151 G29 (`g29_stat`, set by `cmd_BED_MESH_CALIBRATE`) with a mesh -> outlier check,
    rebuild, apply, save.
  - 1157 neither: `disturb_ctl(False)` unless a G28 is mid-flight (`g28_ing`) or a
    calibration (`isCalibrateFlg`, `cmd_NOZZLE_CLEAR`, `cmd_PRTOUCH_PLATFORM_DET`) runs.
  - 1160 always.
  - Edges: `heater` `None` (before `_build_config`) -> `AttributeError` at 1140 after
    `g28_ing = True`; `prec_get_zeor_z` raising leaves `g28_ing` True and `g28_nacc` True.
- **Calls out:** `self.prec_get_zeor_z()`; `self.disturb_ctl(False)` (1146, 1158);
  `self.bed_mesh.get_mesh()`, `.pmgr.profiles.get('default', None)`,
  `.z_mesh.get_probed_matrix()`, `.z_mesh.build_mesh(..)`, `.set_mesh(..)`,
  `.save_profile('default')` (`bed_mesh.py:118` binds `pmgr.save_profile`);
  `self.probe_outlier_check(src_matx)`; `self.run_script_from_command(..)`. Caller:
  `probe.py:101-104` (PrinterProbe, after `_handle_home_rails_end`).
- **MCU traffic:** none directly (through `prec_get_zeor_z` and `probe_outlier_check`).
- **WALL:**
  - 1142 (guard `g28_stat` and `g28_nacc`): `prec_get_zeor_z()` - moves, probing,
    `set_position`, possibly `NOZZLE_CLEAR`.
  - 1146 (guard `g28_stat`): `disturb_ctl(False)` (heater fan restored).
  - 1148 (guard `g28_stat`, no mesh, profile exists): `BED_MESH_PROFILE LOAD="default"`.
  - 1153 (guard `g29_stat`, mesh present): `probe_outlier_check` - moves and probes.
  - 1154-1156: mesh rebuilt from the checked matrix, applied (`set_mesh`), saved to the
    `default` profile (configfile pending SAVE_CONFIG).
  - 1158 (guard not G28/G29 and not calibrating): `disturb_ctl(False)`.
- **G-code emitted:** `BED_MESH_PROFILE LOAD="default"` (1148).
- **Logs:** `print_msg('DEBUG', 'multi_probe_end')`.
- **Unclear:** 1157 form `elif not (A or B)` versus `elif not A and not B` (compile alike).
  The `prec_get_zeor_z` moves run inside the `homing:home_rails_end` event, before
  `homing.py:289-299` applies `adjust_pos`: the order of the two Z corrections is a
  runtime item.
- **S** `multi_probe_end/{g28_reload_default, g28_mesh_active, g28_no_profile, g28_accuracy_check,
  g29_checked_mesh, plain_probe, during_calibration}`:
  - G28: `g28_temp` 26.0 (`heater.smoothed_temp`), `g28_stat` `False`, `disturb_ctl(False)`;
    `BED_MESH_PROFILE LOAD="default"` only with no active mesh and a `default` profile
    (`g28_reload_default`); `g28_accuracy_check` runs `prec_get_zeor_z()` (here disabled,
    returns 0) and clears `g28_nacc`.
  - `g29_checked_mesh`: `get_probed_matrix`, `probe_outlier_check`, `build_mesh`, `set_mesh`,
    `save_profile('default')`, `g29_stat` `False`.
  - `plain_probe`: `disturb_ctl(False)` (fan restored); `during_calibration`
    (`isCalibrateFlg`): the log line only, the fan stays lowered.
- **Confidence:** high.

### `disturb_ctl(self, is_set: bool)` - pw `0x276a8`, impl `0x26bcc`, lines 1163-1177

```
1164 if is_set and not self.on_turb:
1165     self.on_turb = True
1166     self.prtouch_state['on_turb'] = self.on_turb
1167     if self.min_fans and len(self.heater_fan) > 0:
1168         self.bak_fans = self.heater_fan[0].fan_speed
1169         self.heater_fan[0].fan_speed = self.min_fans
1170         self.print_msg('DISTUURB_CTL', 'SET_FANS=%.2f bak_fans=%.2f' % (self.min_fans, self.bak_fans))
1171         self.delay_s(2.0)
1173 elif not is_set and self.on_turb:
1174     if len(self.heater_fan) > 0 and self.min_fans:
1175         self.heater_fan[0].fan_speed = self.bak_fans
1176     self.on_turb = False
1177     self.prtouch_state['on_turb'] = self.on_turb
```

- **D** `@00026bcc`: 1164 `IsTrue(is_set)`, then `IsTrue(on_turb)`; `on_turb` true falls to
  the 1173 test (`IsTrue(is_set)` again): `if ... elif ...`. 1167 `len(..) < 1` -> skip
  (`> 0`). 1174 `len(heater_fan)` tested before `min_fans`. 1171 `delay_s(float_2_0)`.
  Line 1172 reports nothing. The pw (`pw_..disturb_ctl@000276a8`) passes `is_set` straight
  to the impl with no argument type test (unlike `check_reise`'s annotated `str`/`dict`/
  `list` arguments), so the `bool` annotation is not enforced: any object is truth-tested.
- **Branches:**
  - 1164 set and not on -> 1165-1171.
  - 1167 `min_fans` truthy (board 0.6; default `None`) and at least one heater fan -> back
    up and lower the fan, log, wait 2 s; else only the flag.
  - 1173 clear and currently on -> 1174-1177.
  - 1174 heater fan present and `min_fans` -> restore `bak_fans`.
  - Set while on, or clear while off: nothing.
- **Calls out:** `self.heater_fan[0].fan_speed` read/write (`heater_fan.py:19`, read by its
  1 s callback); `self.print_msg(..)`; `self.delay_s(2.0)`.
- **MCU traffic:** none.
- **WALL:** 1169 heater-fan speed set to `min_fans` (guard 1164 and 1167); 1171 2 s pause;
  1175 heater-fan speed restored (guard 1173 and 1174).
- **G-code emitted:** none. **Logs:** `print_msg('DISTUURB_CTL', 'SET_FANS=%.2f
  bak_fans=%.2f' % ..)`.
- **S** `disturb_ctl/{set, set_no_fans, set_no_min_fans, set_while_on, clear, clear_while_off}`
  (board `min_fans` 0.6): `set` lowers `heater_fan hotend_fan` 1.0 -> 0.6, logs `DISTUURB_CTL`
  `SET_FANS=0.60 bak_fans=1.00`, waits 2 s; without fans or `min_fans` only the flag; a second set
  and a clear while off do nothing; `clear` restores 1.0.
- **Confidence:** high.

### `get_temperature_compensate(self, noz_temp)` - pw `0x1e1dc`, impl `0x1dc48`, lines 1220-1222

```
1221 noz_comp = (self.tmp_comp[3] - self.tmp_comp[2]) * (noz_temp - self.tmp_comp[0]) / (self.tmp_comp[1] - self.tmp_comp[0]) + self.tmp_comp[2]
1222 return max(self.tmp_comp[2], min(noz_comp, self.tmp_comp[3]))
```

- **D** `@0001dc48`: 1221 operation order `(t3 - t2) * (noz - t0)` then `/ (t1 - t0)` then
  `+ t2`. 1222: `tmp_comp[3]` fetched, `RichCompare(t3, noz_comp, 0)` -> `t3` if `t3 <
  noz_comp` else `noz_comp`; then `tmp_comp[2]` fetched, `RichCompare(inner, t2, 4)` ->
  inner if greater else `t2`. Matches inlined `min(noz_comp, t3)` / `max(t2, inner)` with
  the second argument evaluated first (`cython_build.md: max(a(), b())`, ties rows: on a
  tie the first argument wins).
- **Branches:** clamp to `[tmp_comp[2], tmp_comp[3]]` (default `(26, 300, 0, 0.135)`).
  `tmp_comp[1] == tmp_comp[0]` -> `ZeroDivisionError`.
- **Calls out / MCU / WALL / G-code / Logs:** none. Callers: `calc_z` 1303,
  `get_z_now_comp` 1314.
- **S** `get_temperature_compensate/{room, mid, above_range, below_range}` (defaults `(26, 300, 0,
  0.135)`): 26 -> int `0`, 163 -> 0.0675, 350 -> 0.135, 0 -> int `0` (the clamp's tie and lower
  rows return the int).
- **Confidence:** high.

### `get_temp_compensate(self, noz_temp, start_temp)` - pw `0x1bebc`, impl `0x1af78`, lines 1225-1231

```
1227 noz_comp = self.temp_non_linaer_a * (noz_temp - start_temp) ** 2 + self.temp_non_linaer_b * (noz_temp - start_temp) + self.temp_non_linaer_c
1228 if noz_temp <= start_temp:
(1229)   return 0
1231 return max(0, min(noz_comp, 0.181))
```

- **D** `@0001af78`: 1227 `PyNumber_Power(.., int_2)`, two `noz_temp - start_temp`
  computations. 1228 `RichCompare(noz_temp, start_temp, 1)` (`<=`) -> return `int_0`.
  1231: `PyFloat_FromDouble(0.181)` built at run time, `RichCompare(0.181, noz_comp, 0)` ->
  a new `0.181` if true else `noz_comp`; `PyLong_FromLong(0)`, `RichCompare(inner, 0, 4)` ->
  inner if true else a new int `0` (inlined `max`/`min` with constant C temporaries; tie
  rows: `noz_comp == 0.181` returns `noz_comp`, `inner == 0` returns int `0`). Line 1230
  reports nothing.
- **Branches:** 1228 not hotter than the start temperature -> int `0`. 1231 clamp to
  `[0, 0.181]`; results at or below 0 return the int `0`.
- **Calls out / MCU / WALL / G-code / Logs:** none. Callers: `calc_z` 1301,
  `get_z_now_comp` 1312, `cmd_SET_TEMP_NOT_LINEAR` (another section).
- **S** `get_temp_compensate/{cooler, equal, hotter, clamped, int_temps}`: not hotter -> int `0`;
  220 over 30 -> 0.181 (clamped) with the scenario's coefficients; int arguments give the same.
- **Confidence:** high.

### `calc_z(self, x, y)` - pw `0x252c0`, impl `0x243d8`, lines 1295-1306

```
1296 z = self.zmesh_calc_z(x, y)
1297 if self.print_stats and self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
(1298)   return z
1299 if self.heater.target_temp != self.lst_temp:
1300     if self.enable_not_linear_comp:
1301         self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
(1302)   else:
1303         self.now_comp = self.get_temperature_compensate(self.heater.target_temp) - self.get_temperature_compensate(self.g28_temp)
1304     self.now_comp = max(0, min(self.now_comp, 0.2))
1305     self.lst_temp = self.heater.target_temp
1306 return z + self.now_comp
```

- **D** `@000243d8`: 1297 `print_stats.state` fetched twice with
  `PyUnicode_Equals(.., 'printing', 3)` and `(.., 'paused', 3)` (`!=`): two explicit
  comparisons, not a `not in` (which Cython would compile with one attribute read). 1299
  `RichCompare(target_temp, lst_temp, 3)`. 1304 runtime `PyFloat_FromDouble(0.2)` and
  `PyLong_FromLong(0)`, same clamp pattern as `get_temp_compensate` 1231.
- **Branches:** 1297 a `print_stats` object whose state is neither `printing` nor `paused`
  -> raw mesh `z`; 1299 target temperature changed since the last call -> recompute
  `now_comp` (non-linear or linear model), clamp to `[0, 0.2]`, remember the target.
- **Calls out:** `self.zmesh_calc_z(x, y)`; `get_temp_compensate` /
  `get_temperature_compensate`.
- **MCU / G-code / Logs:** none.
- **WALL:** none directly; if installed as a mesh `calc_z`, its result shifts Z of every
  move (*inference*: see Unclear).
- **Unclear:** no caller found. `zmesh_calc_z` is `None` after `__init__` (`init.txt:202`)
  and no function in the decompile stores it (only `__init__` and `calc_z` reference the
  name), and no function references `calc_z` as an attribute; the stock tree's only
  `.calc_z(` callers are `bed_mesh.py:225` and `prtouch.py:557` on `z_mesh`. Calling it
  raises `TypeError: 'NoneType' object is not callable` at 1296 (S `calc_z/unset`). Dead by
  scenario and a whole-blob reference sweep.
- **Confidence:** high.

### `get_z_now_comp(self)` - pw `0x243d0` (METH_O, one function), lines 1307-1319

```
1308 if self.print_stats and self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
(1309)   return 0.0
1310 if self.heater.target_temp != self.lst_temp:
1311     if self.enable_not_linear_comp:
1312         self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
(1313)   else:
1314         self.now_comp = self.get_temperature_compensate(self.heater.target_temp) - self.get_temperature_compensate(self.g28_temp)
1315     self.now_comp = max(0, min(self.now_comp, 0.2))
1316     self.lst_temp = self.heater.target_temp
1317     self.print_msg('WHY_DEBUG', 'get_z_now_comp now_comp:{:.3f} target_temp:{:.2f} G28_temp:{:.2f}'.format(self.now_comp, self.heater.target_temp, self.g28_temp))
1319 return self.now_comp
```

- **D** `@000243d0`: as `calc_z` with `float_0_0` (cached constant) returned at 1309; 1317
  `.format` with three args then 2-arg `print_msg`. Line 1318 reports nothing.
- **Branches:** as `calc_z` 1297/1299/1300; 1309 returns `0.0`.
- **Calls out:** the two compensate methods; `self.print_msg(..)`. Callers:
  `cmd_BED_MESH_CALIBRATE`, `cmd_BED_MESH_PROFILE` (other sections).
- **MCU / WALL / G-code:** none (the value feeds mesh Z offsets in the callers).
- **Logs:** `print_msg('WHY_DEBUG', ...)` when the target changed.
- **S** `get_z_now_comp/{not_printing, printing_target_changed, paused_target_changed_linear,
  printing_target_unchanged, no_print_stats}`: not printing -> 0.0; a changed target while
  printing (or with no `print_stats`) -> non-linear 0.181, `lst_temp` 220, `WHY_DEBUG` line; paused
  with the linear model -> 0.0936 (`get_temperature_compensate(220) - (30)`); target unchanged ->
  the stored `now_comp` (0.05), no log.
- **Confidence:** high.

### `prec_get_zeor_z(self, max_try=5)` - pw `0x7b168`, impl `0x754f8`, lines 1320-1351

```
1321 if not self.enable_accu_g28:
(1322)   return 0
1323 nps, last_msg = self.pos_home, []
1324 self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
1325 self.gcode_move(nps[:2] + [self.def_hmvz], self.rdy_sped)
1326 self.g28_temp, self.lst_temp, self.now_comp = self.heater.smoothed_temp, 0, 0
1328 for Retry in range(self.accu_g28_retry_times):
1329     for loop in range(max_try):
1330         prozs, self.pro_idxs = [], []
1331         for idx, pos in enumerate([[-0.25, 0], [0.25, 0], [0, 0]]):
1332             gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
1333             probe_z = self.probe.run_probe(gcode_cmd)[2]
1334             prozs.append(probe_z)
1335             self.gcode_move([nps[0] + (pos[0] if idx == 2 else 0), nps[1] + (pos[1] if idx == 2 else 0)] + [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig], self.probe.lift_speed)
1337         bst_zps = [prozs[i] for i in [i for i, v in enumerate([v[2] for v in self.pro_idxs]) if v < self.max_chps]]
1338         bst_z = sum(prozs) / len(prozs) if len(bst_zps) == 0 else (sum(bst_zps) / len(bst_zps) if len(bst_zps) < 3 else statistics.median(bst_zps))
1339         last_msg.append('bst_z=%.3f bst_zps=[%s] pro_zs=[%s] pro_idxs=[%s]' % (bst_z, ','.join([str(round(v, 3)) for v in bst_zps]), ','.join([str(round(v, 3)) for v in prozs]), ','.join([str(v[2]) for v in self.pro_idxs])))
1340         pos = self.toolhead.get_position()
1341         self.toolhead.set_position(pos[:2] + [pos[2] - bst_z, pos[3]], homing_axes=[2])
1342         self.print_msg('G28_RE_CHECK', msg='\nTry Times=%d\n' % (Retry * max_try + loop + 1) + '\n'.join(last_msg), force=True)
1343         if len(bst_zps) > 0 and abs(bst_z) <= self.g28_prec:
(1344)           break
1346     if not loop >= max_try - 1:
(1347)       return
1348     self.check_reise(Retry >= self.accu_g28_retry_times - 1, 'G28_RETRY_TIMEOUT', PR_ERR_CODE_G28_Z_DETECTION_TIMEOUT, vals=['ACCURACY G28 retry out of:{} times still error!!'.format(self.g28_retry_times)])
1349     self.run_script_from_command('NOZZLE_CLEAR HOT_MIN_TEMP=%.2f' % self.g28_temp)
1350     self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
1351     self.gcode_move(nps[:2] + [self.def_hmvz], self.rdy_sped)
```

- **D** `@000754f8` (lines from `local_b8`): 1321 false -> return `int_0`. 1323 both
  targets report 1323. 1330 `prozs` = `a0`, `pro_idxs` stored. 1331 `PyList_New(3)` of
  `[float__0_25, int_0]`, `[float_0_25, int_0]`, `[int_0, int_0]`, enumerate counter from
  `int_0` (`local_94` = `idx`, `local_84` = `pos`). 1335 (`0x537`): `FUN_00019ee4(idx,
  int_2)` (`idx == 2`) three times; X/Y: `puVar3 = int_0; if (cond == 0) {} else { pos[0] }`,
  i.e. `pos[0]` only when `idx == 2` (raw lines 1786-1830); Z: false ->
  `probe_z + g2x_ahig`, true -> `def_hmvz`; speed `probe.lift_speed`. 1337 (`0x539`) as
  `probe_outlier_check` 1103, targets `i`, `v` (V's last two names). 1338 (`0x53a`).
  1339 (`0x53b`) 4-tuple `(bst_z, .., .., ..)` and `Pyx_PyList_Append(last_msg, ..)`.
  1341 (`0x53d`) `PyNumber_Subtract(pos[2], bst_z)`, `homing_axes=[int_2]`. 1342 (`0x53e`)
  `Retry * max_try + loop + 1`, `'\n'.join(last_msg)`, args `tuple_0014d14c =
  ('G28_RE_CHECK',)`, kwargs `msg`, `force=True`. 1343 (`0x53f`): `len(bst_zps) == 0` ->
  next `loop`; `abs(bst_z)` (`PyNumber_Absolute` / `FUN_00017a50`), `RichCompare(.., g28_prec,
  1)` (`<=`) true -> leave the inner loop. 1346 (`0x542`): `loop` unbound ->
  `FUN_00016758('loop')` (`UnboundLocalError`); `RichCompare(loop, max_try - 1, 5)` false
  -> return `None` (`LAB_00076660`). 1348-1351 then the next `Retry`; the outer loop
  ending returns `None`.
- **Disassembly:** `--start-address=0x19ee4 --stop-address=0x19fdc` (`== N`);
  `--start-address=0x16758 --stop-address=0x16790` plus `strings -t x` on the `.so`
  (`PyErr_Format(UnboundLocalError?, "local variable '%s' referenced before assignment",
  name)`; the format string at `0x1319fb`, `'loop'` at `0x133230`).
- **Branches:**
  - 1321 `enable_accu_g28` falsy -> int `0`, nothing else (default `True`).
  - 1328 up to `accu_g28_retry_times` (default 3) rounds; 1329 up to `max_try` (default 5)
    tries per round; 1331 three probes per try.
  - 1335 `idx == 2` (last probe of a try): move Z to `def_hmvz`; other probes: Z to
    `probe_z + g2x_ahig`. X/Y are `nps` plus `pos` only on the last probe, whose `pos` is
    `[0, 0]`: all three probes of a try land on `nps` X/Y (S `first_try_ok`; issues).
  - 1337 `v < self.max_chps` raises `TypeError` when `max_chps` is `None` and
    `pro_idxs` is non-empty (board sets 8).
  - 1338 0 / 1-2 / 3+ entries as in `probe_outlier_check` 1104.
  - 1343 good try -> break; `bst_zps` empty -> never accepted.
  - 1346 broke before the last try -> return `None`; broke on the last try or ran out ->
    1348-1351 and the next round (S `ok_only_on_last_try`; issues).
  - 1348 `ck` true only in the last round.
  - Edges: `max_try <= 0` -> the inner loop never binds `loop` -> `UnboundLocalError` at 1346
    in the first round; `pos_home` `None` (no Z home seen) -> `TypeError` at 1325.
- **Calls out:** `self.gcode_move(..)` (1324, 1325, 1335, 1350, 1351);
  `self.toolhead.get_position()`, `.set_position(.., homing_axes=[2])`;
  `self.gcode.create_gcode_command(..)`; `self.probe.run_probe(..)`; `statistics.median`;
  `self.print_msg(..)`; `self.check_reise(..)`; `self.run_script_from_command(..)`.
  Callers: `multi_probe_end` 1142, `cmd_BED_MESH_CALIBRATE` (another section).
- **MCU traffic:** none directly; each `run_probe` runs a probing move (`probe_prepare`/
  `probe_finish`), each `gcode_move` with `wait=True` runs `wait_moves`.
- **WALL:** (guard 1321 `enable_accu_g28`)
  - 1324 lift to `def_hmvz` at `probe.speed`; 1325 XY to `pos_home` at `def_hmvz`,
    `rdy_sped` (bed_mesh `speed`, default 100).
  - 1333 three probing moves per try.
  - 1335 after each probe: lift to `probe_z + g2x_ahig` or `def_hmvz`.
  - 1341 per try: `set_position` Z shifted by `-bst_z` (redefines Z, no move).
  - 1348 `check_reise` abort in the last round.
  - 1349 per failed round: `NOZZLE_CLEAR HOT_MIN_TEMP=<g28_temp>` (heats, wipes, probes:
    `cmd_NOZZLE_CLEAR`).
  - 1350-1351 per failed round: lift and return to `pos_home`.
- **G-code emitted:** `NOZZLE_CLEAR HOT_MIN_TEMP=%.2f` (`% self.g28_temp`); `G1` moves via
  `gcode_move`.
- **Logs:** `print_msg('G28_RE_CHECK', msg=..., force=True)` per try.
- **Unclear:**
  - 1346 form `if not loop >= max_try - 1: return` versus `if loop >= ...: ... else:
    return` (compile alike).
  - 1343 form: D tests `len(bst_zps) == 0` -> next try, before `abs(bst_z)`;
    `len(bst_zps) > 0`, `!= 0` and plain `len(bst_zps)` truthiness all compile alike.
  - 1348 message uses `g28_retry_times`, not `accu_g28_retry_times` (stock text).
- **S** `prec_get_zeor_z/{disabled, first_try_ok, ok_only_on_last_try, rounds_exhausted}`:
  - `disabled`: int `0`, nothing else.
  - `first_try_ok`: the lift and the move to `pos_home`, three probes all at `pos_home` X/Y (the
    two lifts to `probe_z + g2x_ahig`, then `def_hmvz`), `set_position` Z shifted by `-bst_z`,
    `G28_RE_CHECK` `Try Times=1`, return `None`.
  - `ok_only_on_last_try` (`max_try` 2: try 1 off by 0.3, try 2 agrees): try 2 is
    `loop == max_try - 1`, so 1348 `check_reise(False, ...)`, `NOZZLE_CLEAR HOT_MIN_TEMP=26.00`,
    the lift and return, and a third try in round 2 before returning (issues).
  - `rounds_exhausted`: the last round's `check_reise(True, ...)` raises key768 with
    `'ACCURACY G28 retry out of:20 times still error!!'` (the message counts
    `g28_retry_times`, issues).
- **Confidence:** high (S settles the offsets, the last-try branch and the list expressions'
  results).

### `cmd_TEST_REPROBE(self, gcmd)` - pw `0x73be0`, impl `0x6a2b0`, lines 1404-1473

```
1405 self.run_script_from_command('G28')
1406 self.run_script_from_command('BED_MESH_CLEAR')
1407 loopcnt = gcmd.get_int('C', default=1)
1408 move_xy_flag = gcmd.get_int('XY', default=1)
1409 move_z_flag = gcmd.get_int('Z', default=1)
1410 RETRACT_DIST = gcmd.get_float('RDIST', 5)
1412 home_pos = self.toolhead.get_position()
1413 home_pos[2] = 5
1415 file_path = os.path.join(os.getcwd(), 'home_probedata')
1416 if not os.path.exists(file_path):
1417     os.mkdir(file_path)
(1419) profile_str = ''
1420 profile_str += '%dC_' % int(self.heater.smoothed_temp)
1421 if move_xy_flag == 1:
1422     profile_str += 'XY_'
1423 if move_z_flag == 1:
1424     profile_str += 'Z_'
1426 file_path = os.path.join(file_path, profile_str + datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + 'probedata.csv')
1427 save_file = open(file_path, 'w')
1429 save_file.write('timestamp,max_value,min_value,range_value,avg_value,median,sigma,positions,Z_data\n')
1431 self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only(), self.toolhead.square_corner_velocity,
1432                 self.toolhead.kin.get_max_z_velocity(), self.toolhead.kin.get_max_z_accel()]
1433 cfg_printer = self.config.getsection('printer')
1434 self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
1436     cfg_printer.getfloat('max_accel', default=self.toolhead.get_max_accel()),
1437     cfg_printer.getfloat('max_accel_to_decel', default=self.toolhead.get_max_accel()),
1438     cfg_printer.getfloat('max_velocity', default=self.toolhead.get_max_velocity_only()),
1439     cfg_printer.getfloat('square_corner_velocity', default=self.toolhead.square_corner_velocity)))
1440 self.toolhead.kin.set_max_z_accel(self.tri_zacc)
1441 self.toolhead.kin.set_max_z_velocity(cfg_printer.getfloat('max_z_velocity', default=self.toolhead.kin.get_max_z_velocity()))
1443 self.run_script_from_command('G1 X{:.2f} Y{:.2f} Z{:.2f} F1800'.format(home_pos[0], home_pos[1], home_pos[2]))
1445 self.run_script_from_command('M400')
1446 for cnt in range(loopcnt):
1447     gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '%.3f' % self.probe.speed, 'SAMPLE_RETRACT_DIST': '{}'.format(RETRACT_DIST), 'SAMPLES': '10'})
1448     max_value, min_value, range_value, avg_value, median, sigma, positions = self.probe.cmd_PROBE_ACCURACY(gcode_cmd)
1450     time_str = datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S')
1451     write_srt = '{},{:.4f},{:.4f},{:.4f},{:.4f},{:.4f},{:.4f},[x:{:.2f} y:{:.2f}],'.format(time_str, max_value, min_value, range_value, avg_value, median, sigma, positions[0][0], positions[0][1])
1452     z_data_str = ', '.join(map(str, [round(p[2], 4) for p in positions]))
1453     write_srt += z_data_str
1454     save_file.write(write_srt + '\n')
1455     if move_xy_flag == 1:
1456         self.run_script_from_command('G1 X10 Y10 F18000')
1457         self.run_script_from_command('G1 X300 Y10 F18000')
1458         self.run_script_from_command('G1 X300 Y300 F18000')
1459         self.run_script_from_command('G1 X10 Y300 F18000')
1461     if move_z_flag == 1:
1462         self.run_script_from_command('G1 Z200 F1800')
1464     if move_z_flag == 1 or move_xy_flag == 1:
1465         self.run_script_from_command('G1 X{:.2f} Y{:.2f} Z{:.2f} F1800'.format(home_pos[0], home_pos[1], home_pos[2]))
1466     self.run_script_from_command('M400')
1468 self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' %
1469     (self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.bak_acc[3]))
1470 self.toolhead.kin.set_max_z_velocity(self.bak_acc[4])
1471 self.toolhead.kin.set_max_z_accel(self.bak_acc[5])
1473 save_file.close()
```

- **D** `@0006a2b0` (lines from `/* py */` and `local_f4`; the loop body 1452-1466 is placed
  after the main return block, raw lines 6476-7080): 1407-1409 kwargs `default=int_1` with
  `tuple_0014cd48 = ('C',)`, `('XY',)`, `('Z',)`; 1410 positional `('RDIST', int_5)`
  (`tuple_0014d180`). 1413 `FUN_0001d850(home_pos, 2, int_5)`. 1415 join args `(getcwd(),
  'home_probedata')`. 1420 `k_` `''` then `PyNumber_InPlaceAdd(.., '%dC_' % int(..))`
  (line 1419 reports nothing). 1421/1423/1455/1461/1464 `FUN_00019ee4(flag, int_1)`
  (`== 1`), 1464 tests `move_z_flag` first. 1427 `open(file_path, 'w')` (cached builtin).
  1431-1432: `PyList_New(6)` reported 1431, the kin getters 1432. 1434-1439: the call
  reports 1434, the 4-tuple 1436, each `getfloat` its own line; 1437's default is
  `get_max_accel()` (not `_to_decel`). 1447 dict `PROBE_SPEED`, `SAMPLE_RETRACT_DIST`
  (`'{}'.format(RETRACT_DIST)`), `SAMPLES` = `'10'`; positional `('PROBE', 'PROBE', dict)`
  as in the other probe calls (S `defaults`). 1448 7-value unpack. 1452
  `map(str, ..)` (`builtin_map`, `&PyUnicode_Type`), `', '.join`. Lines 1411, 1414,
  1418-1419, 1425, 1428, 1430, 1435, 1442, 1444, 1449, 1460, 1463, 1467, 1472 report nothing.
- **Branches:**
  - 1416 directory missing -> `os.mkdir`.
  - 1421/1423 profile name parts.
  - 1446 `range(loopcnt)`; `C` parse error -> `get_int` returns `None` (Creality's) ->
    `TypeError` at 1446.
  - 1455 `XY == 1` -> four-corner XY moves; 1461 `Z == 1` -> Z to 200; 1464 either -> back
    to `home_pos`.
  - Edges: `open` failure propagates before any probing; `positions` empty -> `IndexError`
    at 1451 after the file header; no restore of limits if any step raises (no `try`).
- **Calls out:** `self.run_script_from_command(..)` (many); `gcmd.get_int`, `get_float`;
  `os.path.join`, `os.getcwd`, `os.path.exists`, `os.mkdir`; `datetime.datetime.now()
  .strftime`; `open`, `.write`, `.close`; toolhead getters; `self.toolhead.kin.
  get_max_z_velocity`, `get_max_z_accel`, `set_max_z_accel`, `set_max_z_velocity`
  (`corexy.py:42-52`); `self.config.getsection('printer').getfloat(..)`;
  `self.gcode.create_gcode_command`; `self.probe.cmd_PROBE_ACCURACY(gcode_cmd)`
  (`probe.py:231-273`: `multi_probe_begin`, 10 probes with retract moves,
  `multi_probe_end`).
- **MCU traffic:** none directly (probing inside `cmd_PROBE_ACCURACY`).
- **WALL:** (G-code `TEST_REPROBE`; no guard beyond the command)
  - 1405 `G28` (all axes); 1406 `BED_MESH_CLEAR`.
  - 1434 `SET_VELOCITY_LIMIT` from `[printer]` values; 1440 Z accel set to `tri_zacc`
    (default 25, board `prth_tri_zacc: 1000`); 1441 Z max velocity from `[printer]`.
  - 1443 `G1` to `home_pos` X/Y with Z 5 at F1800; 1445 `M400`.
  - 1448 per loop: `PROBE_ACCURACY` (10 probes, `RETRACT_DIST` retracts).
  - 1456-1459 per loop (XY): corner moves at F18000; 1462 (Z): `G1 Z200 F1800`; 1465:
    back to `home_pos`; 1466 `M400`.
  - 1468 `SET_VELOCITY_LIMIT` restore; 1470-1471 Z limits restore.
  - The probe session (`cmd_PROBE_ACCURACY`) calls `multi_probe_begin`/`end`:
    `disturb_ctl(True/False)` (fan).
- **G-code emitted:** `G28`, `BED_MESH_CLEAR`, `SET_VELOCITY_LIMIT ACCEL=%.3f
  ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f` (twice), `G1 X{:.2f}
  Y{:.2f} Z{:.2f} F1800` (1443, 1465), `M400` (1445, 1466), `G1 X10 Y10 F18000`,
  `G1 X300 Y10 F18000`, `G1 X300 Y300 F18000`, `G1 X10 Y300 F18000`, `G1 Z200 F1800`.
- **Logs:** none of its own (file writes to `<cwd>/home_probedata/<..>probedata.csv`).
- **Unclear:** the `cmd_TEST_SWAP` decompile's header lists py lines 1440, 1443, 1458, 1461
  (this method's lines): a decompiler artefact of shared code, not behaviour of either
  (the same in both final runs: a decompiler artefact of shared error-path code).
- **S** `cmd_TEST_REPROBE/{defaults, no_moves_two_rounds}`: `G28`, `BED_MESH_CLEAR`, `bak_acc`
  stored (`[20000.0, 10000.0, 600.0, 10.0, 20.0, 500.0]`), then the `[printer]` limits set
  (`SET_VELOCITY_LIMIT ACCEL=30000.000 ACCEL_TO_DECEL=30000.000 VELOCITY=800.000
  SQUARE_CORNER_VELOCITY=10.000000`, Z accel 1000, Z velocity 30), `G1 X175.00 Y175.00 Z5.00
  F1800`, `M400`; per round `create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '5.000',
  'SAMPLE_RETRACT_DIST': '5', 'SAMPLES': '10'})` and `probe.cmd_PROBE_ACCURACY`, the CSV row,
  the four corner moves and `G1 Z200 F1800` (defaults) or none (`XY=0 Z=0`), `M400`; at the end
  the backed-up limits restored (`SET_VELOCITY_LIMIT ACCEL=20000.000 ... SQUARE_CORNER_VELOCITY=
  10.000000`, Z velocity 20, Z accel 500). The CSV,
  `home_probedata/<temp>C_[XY_][Z_]<date>probedata.csv`, holds the header and one row per round.
- **Confidence:** high (S).

### `cmd_TEST_SWAP(self, gcmd)` - pw `0x22dfc`, impl `0x21f50`, lines 1475-1486

```
1476 parms = self.pres.cmd_stop.send([self.pres.oid, 0])
1477 pres_ver = parms['expar1']
1478 parms = self.step.cmd_stop.send([self.step.oid])
1479 sta0, step_ver = parms['expar0'], parms['expar1']
1481 parms = self.pres.cmd_stop.send([self.pres.oid, 1])
1482 parms = self.step.cmd_stop.send([self.step.oid])
1483 sta1 = parms['expar0']
1485 res = sta0 == 0 and sta1 == 1
1486 self.print_msg('TEST_SWAP', 'PY_VER=%d, PRES_VER=%d, STEP_VER=%d\n' % (PRTOUCH_V3_VERSION, pres_ver, step_ver) + ('---Swap Test Success---' if res else '!!!Swap Test ERROR!!!'), force=True)
(1487) return res
```

- **D** `@00021f50`: impl takes only `self` (`gcmd` unused; `_handle_home_rails_begin`
  passes `None`). Subscripts use `Pyx_PyDict_GetItem` for a dict, `PyObject_GetItem`
  otherwise. 1479 two reads on one line, `expar0` -> `local_38` (later `== 0`), `expar1` ->
  `a0` (later formatted as `STEP_VER`); V order `sta0, step_ver`. 1481's result is not
  kept past 1482 (whether it is bound to `parms` is not observable). 1485
  `FUN_00019ee4(sta0, int_0)`; false -> `res` is that `False`; else `FUN_00019ee4(sta1,
  int_1)`. 1486 module global `PRTOUCH_V3_VERSION` (78), 3-tuple format, `+` the literal
  chosen by `IsTrue(res)`, call `('TEST_SWAP', msg, force=True)` (S: `force` is a keyword).
  Lines 1480, 1484 report nothing; the header's 1440-1461 entries: Unclear above.
- **Branches:** 1485 `res` true only for `sta0 == 0` and `sta1 == 1`; 1486 text chosen by
  `res`. Edges: a missing key in an answer -> `KeyError`.
- **Calls out:** `self.print_msg(..)`.
- **MCU traffic (in order):**
  1. `stop_prtouch_pres oid=pres.oid sta_swap=0` (nozzle_mcu) -> `ack_prtouch`; reads
     `expar1` as `pres_ver`.
  2. `stop_prtouch_step oid=step.oid` (mcu) -> reads `expar0` as `sta0`, `expar1` as
     `step_ver`.
  3. `stop_prtouch_pres oid=pres.oid sta_swap=1` -> answer unused.
  4. `stop_prtouch_step oid=step.oid` -> reads `expar0` as `sta1`.
  Firmware side (`notes/prtouch_mcu_firmware.md`, "Stop and the acks"): the pressure
  stop sets the swap pin `PA15` (`pres_swap_pin`) to `sta_swap`, and `expar0` of the step stop is
  the `PC7` input level (`step_swap_pin`).
- **WALL:** swap-pin set low (1476) then high (1481); both probe front ends stopped.
- **Logs:** `print_msg('TEST_SWAP', ..., True)` (positional `force`).
- **S** `cmd_TEST_SWAP/{pass, stuck_high, stuck_low}` (called with `None`, as
  `_handle_home_rails_begin` does): `stop_prtouch_pres [1, 0]`, `stop_prtouch_step [6]`,
  `stop_prtouch_pres [1, 1]`, `stop_prtouch_step [6]`; `expar0` 0 then 1 -> `PY_VER=78,
  PRES_VER=30, STEP_VER=31\n---Swap Test Success---`; 1/1 or 0/0 -> `!!!Swap Test ERROR!!!`
  (`force=True`).
- **Confidence:** high.

### `cmd_NOZZLE_CLEAR(self, gcmd)` - pw `0x62fa0`, impl `0x55888`, lines 1569-1675

```
1570 min_temp = gcmd.get_float('HOT_MIN_TEMP', self.clr_tnoz[0])
1571 max_temp = gcmd.get_float('HOT_MAX_TEMP', self.clr_tnoz[1])
1572 COUNT = gcmd.get_int('COUNT', default=0)
1574 self.gcode.respond_info('[NOZZLE_CLEAR] START NOZZLE_CLEAR COUNT:{}'.format(COUNT))
1575 self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only()]
1577 random_float = random.uniform(-10, 10)
1578 left_pos = [self.clr_probe_pos[0] + random_float, self.clr_probe_pos[1], self.def_hmvz, 0]
1579 ck_g28xy = self.toolhead.kin.limits
1580 self.check_reise(ck_g28xy[0][0] > ck_g28xy[0][1] or ck_g28xy[1][0] > ck_g28xy[1][1] or ck_g28xy[2][0] > ck_g28xy[2][1], 'PR_ERR_CODE_NEED_RESET_XYZ', PR_ERR_CODE_NEED_RESET_XYZ,
1581                  ['X_nohome:{} Y_nohome:{} Z_nohome:{}'.format(ck_g28xy[0][0] > ck_g28xy[0][1], ck_g28xy[1][0] > ck_g28xy[1][1], ck_g28xy[2][0] > ck_g28xy[2][1])])
1584 bak_mesh_z = self.bed_mesh.get_mesh()
(1586) if bak_mesh_z is not None:
1587     self.run_script_from_command('BED_MESH_CLEAR')
1590 if self.heater.smoothed_temp >= max_temp:
1591     self.run_script_from_command('M106 S255')
1592     self.run_script_from_command('M106 P2 S255')
(1593) else:
1594     self.run_script_from_command('M106 S0')
1595     self.run_script_from_command('M106 P2 S0')
1596 self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
1597 self.run_script_from_command('M104 S%d' % max_temp)
1598 self.run_script_from_command('TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d' % (max_temp - 5, max_temp + 5))
1599 self.run_script_from_command('M106 S0')
1600 self.run_script_from_command('M106 P2 S0')
1601 self.run_script_from_command('BOX_NOZZLE_CLEAN')
1602 self.run_script_from_command('SET_LIMITS')
1604 prozs = []
1605 gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE', {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
1606 old_hold = [v for v in self.pres.tri_hold]
1607 self.pres.tri_hold = [int(v * self.clr_rhld) for v in self.pres.tri_hold]
1609 self.isCalibrateFlg = True
1611 self.gcode_move(left_pos[:2] + [self.def_hmvz], self.rdy_sped)
1612 for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
1613     probe_z = self.probe.run_probe(gcode_cmd)[2]
1614     prozs.append(probe_z)
1615     self.gcode_move([left_pos[0] + pos[0], left_pos[1] + pos[1]] + [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig * 2], self.probe.lift_speed * 2)
1617 self.isCalibrateFlg = False
1618 self.disturb_ctl(False)
1620 left_pos[2] = sum(prozs) / len(prozs)
1621 self.pres.tri_hold = [v for v in old_hold]
1623 clr_pos = [self.clr_pose[0], self.clr_pose[1], left_pos[2]]
1625 self.gcode_move([clr_pos[0], clr_pos[1]], self.rdy_sped)
1626 self.gcode_move([clr_pos[0], clr_pos[1], clr_pos[2] + self.clr_zpre], self.rdy_sped)
1628 self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=30000')
1630 clr_dis = self.clr_pose[2]
1632 for i in range(1, self.clr_cnt, 1):
1633     des_xy = [clr_pos[0] + clr_dis, clr_pos[1]] if i % 2 == 0 else [clr_pos[0], clr_pos[1]]
1634     des_z = clr_pos[2]
1635     self.gcode_move(des_xy + [des_z + self.clr_zpre], self.clr_sped, wait=False, showlog=False)
1638 self.run_script_from_command('M106 S127')
1639 self.run_script_from_command('M106 P2 S255')
1640 self.run_script_from_command('M109 S%d' % (max_temp - 10))
1641 self.gcode_move([clr_pos[0], clr_pos[1], self.def_hmvz], self.rdy_sped, wait=False, showlog=False)
1642 self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
1643 self.run_script_from_command('SET_LIMITS')
1645 YStep = 8 / self.clr_cnt
1646 for i in range(self.clr_cnt):
1647     if i % 2 == 0:
1648         self.gcode_move([self.clr_brush_pos[0] - 5, self.clr_brush_pos[1] - i * YStep], self.clr_sped, wait=False, showlog=False)
(1649)   else:
1650         self.gcode_move([self.clr_brush_pos[0] + 5, self.clr_brush_pos[1] - i * (8 / self.clr_cnt)], self.clr_sped, wait=False, showlog=False)
1653 for i in range(1, self.clr_cnt, 1):
1654     des_xy = [clr_pos[0] + clr_dis + 5, clr_pos[1]] if i % 2 == 0 else [clr_pos[0] + clr_dis * 2, clr_pos[1]]
1655     des_z = clr_pos[2]
1656     self.gcode_move(des_xy + [des_z + self.clr_zpre], self.clr_sped, wait=False, showlog=False)
1657 self.run_script_from_command('M109 S%d' % min_temp)
1658 self.run_script_from_command('M106 S0')
1659 self.run_script_from_command('M106 P2 S0')
1661 self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], self.probe.speed)
1664 self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' %
1666     (self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.toolhead.square_corner_velocity))
1669 self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
1670 self.run_script_from_command('BOX_NOZZLE_CLEAN')
1671 self.run_script_from_command('RESTORE_LIMITS')
(1672) if bak_mesh_z is not None:
1673     self.run_script_from_command('BED_MESH_PROFILE LOAD="default"')
1675 self.print_msg('NOZZLE_CLEAR', 'FINISH NOZZLE_CLEAR')
```

- **D** `@00055888` (lines from `/* py */` and `local_a4`; the loop bodies sit apart from
  their heads: 1632 head raw ~10388, body 6395-6788; 1646 head 6290-6410, body 6928-7403;
  1653 head 6826-6924, body 8284-8673; 1612-1621 at 8740-9660): locals `local_68`
  `min_temp`, `local_50` `max_temp`, `local_5c` `COUNT` (used only at 1574), `local_58`
  `random_float`, `local_60` `left_pos`, `local_64` `ck_g28xy`, `local_6c` `bak_mesh_z`,
  `local_70` `prozs`, `local_74` `gcode_cmd`, `local_7c` `old_hold`, `local_84`/`local_80`
  `idx`/`pos`, `local_88` `probe_z`, `local_90` `clr_pos`, `local_8c` `clr_dis`,
  `local_54`/`local_a0` `i`.
  - 1570/1571 positional `(name, default)`; 1572 kwargs `default=int_0`
    (`tuple_0014d1b0 = ('COUNT',)`).
  - 1577 `random.uniform` with `tuple_0014d1bc = (int_m10, int_10)` (`_module.c`).
  - 1578 `PyList_New(4)`, last slot `int_0`.
  - 1580/1581: three `RichCompare(.., 4)` chained as `or`, title is the interned string
    `'PR_ERR_CODE_NEED_RESET_XYZ'`, error dict the module global, 4th positional argument a
    1-list of the formatted string.
  - 1586/1672: `local_6c != Py_None` (identity, no line).
  - 1590 `RichCompare(smoothed_temp, max_temp, 5)` (`>=`): true -> `S255` pair (1591-1592),
    false -> `S0` pair (1594-1595).
  - 1597 `'M104 S%d' % max_temp`; 1598 `max_temp - 5`, `max_temp + 5`
    (`PyInt_SubtractObjC`/`AddObjC`); 1640 `'M109 S%d' % (max_temp - 10)`; 1657
    `'M109 S%d' % min_temp`.
  - 1607 `PyNumber_Multiply(v, clr_rhld)`, `int()`.
  - 1611 `FUN_00017cb4(left_pos, 0, 2)` = list slice `[0:2]` (disassembly), `+ [def_hmvz]`.
  - 1612 constant list `[[int_3, int_0], [int_6, int_0], [int_9, int_0]]`, enumerate from
    `int_0`.
  - 1615 X/Y `left_pos[i] + pos[i]` (no condition), Z by `FUN_00019ee4(idx, int_2)`: false ->
    `probe_z + g2x_ahig * 2`, true -> `def_hmvz`; speed `probe.lift_speed * 2`.
  - 1620 `sum(prozs) / len(prozs)` stored with `FUN_0001d850(left_pos, 2, .., list)`.
  - 1628 `self.gcode.run_script_from_command` (the G-code object's method, not this
    class's wrapper).
  - 1632 and 1653 `range(int_1, self.clr_cnt, int_1)`; 1646 `range(self.clr_cnt)`.
  - 1633 `FUN_0001d5b4(i, int_2)` then `FUN_00019ee4(.., int_0)`: false ->
    `[clr_pos[0], clr_pos[1]]`, true -> `[clr_pos[0] + clr_dis, clr_pos[1]]`; 1654 false ->
    `[clr_pos[0] + clr_dis * 2, ..]`, true -> `[clr_pos[0] + clr_dis + 5, ..]`.
  - 1635/1641/1648/1650/1656 kwargs `wait=False`, `showlog=False`.
  - 1645 `PyNumber_TrueDivide(int_8, clr_cnt)` (runtime, a variable divisor); 1648 uses
    `YStep`, 1650 recomputes `i * (8 / self.clr_cnt)`.
  - 1664-1666: the call reports 1664, the 4-tuple 1666.
  - 1675 `tuple_0014d1c8 = ('NOZZLE_CLEAR', 'FINISH NOZZLE_CLEAR')`.
  - Lines 1573, 1576, 1582-1583, 1585-1586, 1588-1589, 1593, 1603, 1608, 1610, 1616, 1619,
    1622, 1624, 1627, 1629, 1631, 1636-1637, 1644, 1649, 1651-1652, 1660, 1662-1663, 1665,
    1667-1668, 1672, 1674 report nothing.
- **Disassembly:** `--start-address=0x17cb4 --stop-address=0x17d2c` (`FUN_00017cb4`: builds
  a new list from a range of a list, `PyList_New`); `0x1d5b4-0x1d850`, `0x19ee4-0x19fdc`,
  `0x1d850-0x1d990` as above.
- **Branches:**
  - 1580 any axis unhomed (`limits[i][0] > limits[i][1]`, `corexy.py:34`) -> `check_reise`
    raises key766 before any motion (S `unhomed`).
  - 1586/1672 a mesh was active -> cleared at 1587, reloaded from `default` at 1673
    (not the mesh that was active: the `default` profile).
  - 1590 nozzle at or above `max_temp` -> fans full (cool down), else fans off.
  - 1612 three probes; 1615 last one lifts to `def_hmvz`.
  - 1633/1647/1654 even/odd zig-zag.
  - `clr_cnt` (default 14) sets the wipe counts: `clr_cnt - 1` at 1632 and 1653, `clr_cnt`
    at 1646; `clr_cnt` 1 -> 1632/1653 loops empty; `clr_cnt` 0 is rejected by config
    (`minval=1`).
  - Edges: `HOT_MAX_TEMP` parse error -> `None` -> `TypeError` at 1590 (after 1587); no
    restore of limits/velocity/tri_hold on any raise (no `try`); `prozs` from `run_probe`
    errors propagate with `tri_hold` scaled and `isCalibrateFlg` True.
- **Calls out:** `gcmd.get_float`, `get_int`; `self.gcode.respond_info`; toolhead getters,
  `square_corner_velocity`; `random.uniform`; `self.toolhead.kin.limits`;
  `self.check_reise`; `self.bed_mesh.get_mesh()`; `self.run_script_from_command` (many);
  `self.gcode.create_gcode_command`; `self.probe.run_probe` x3; `self.gcode_move` (1611,
  1615 x3, 1625, 1626, 1635 x(clr_cnt-1), 1641, 1648/1650 x clr_cnt, 1656 x(clr_cnt-1),
  1661); `self.disturb_ctl(False)`; `self.gcode.run_script_from_command`;
  `self.print_msg`.
- **MCU traffic:** none directly; three probing moves (1613) with `probe_prepare` using the
  `clr_rhld`-scaled `tri_hold` (default `clr_rhld` 2); `gcode_move` calls with the default
  `wait=True` (1611, 1615, 1625, 1626, 1661) run `wait_moves`.
- **WALL:** (G-code `NOZZLE_CLEAR`, macros and `prec_get_zeor_z` 1349; guard 1580 all axes
  homed)
  - 1587 `BED_MESH_CLEAR` (guard mesh active).
  - 1591-1592 `M106 S255`, `M106 P2 S255` or 1594-1595 `M106 S0`, `M106 P2 S0`.
  - 1596 `BOX_GO_TO_EXTRUDE_POS` (macro, moves).
  - 1597 `M104 S<max_temp>`; 1598 `TEMPERATURE_WAIT` max_temp ±5.
  - 1599-1600 fans off; 1601 `BOX_NOZZLE_CLEAN` (macro); 1602 `SET_LIMITS` (macro).
  - 1607 trigger thresholds x `clr_rhld`; restored 1621.
  - 1611 XY to `left_pos` (random X ±10 mm around `clr_probe_pos`) at `def_hmvz`,
    `rdy_sped`.
  - 1613 three probing moves; 1615 X steps of 3/6/9 mm, Z `probe_z + 2*g2x_ahig` or
    `def_hmvz`, at `2 * probe.lift_speed`.
  - 1618 `disturb_ctl(False)`.
  - 1625 XY to `clr_pose` X/Y; 1626 Z to `mean(prozs) + clr_zpre` (default -0.6 mm: below the
    probed surface, pressing on the bed) at `rdy_sped`.
  - 1628 `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=30000`.
  - 1635 zig-zag along X between `clr_pos[0]` and `clr_pos[0] + clr_dis` at that Z,
    `clr_sped` (default 200), no wait.
  - 1638 `M106 S127`, 1639 `M106 P2 S255`; 1640 `M109 S<max_temp - 10>` (blocks until
    cooled/heated).
  - 1641 lift to `def_hmvz` at `clr_pos` X/Y, no wait; 1642 `BOX_GO_TO_EXTRUDE_POS`; 1643
    `SET_LIMITS`.
  - 1648/1650 brush zig-zag around `clr_brush_pos` X ±5, Y stepping down by `8 / clr_cnt`,
    at the current Z, `clr_sped`.
  - 1656 back at `clr_pos` X + `clr_dis` (+5 / x2), Z `clr_pos[2] + clr_zpre`, `clr_sped`:
    a diagonal move from the brush position down to below-surface height (S
    `cold_mesh_active`).
  - 1657 `M109 S<min_temp>`; 1658-1659 fans off.
  - 1661 lift to `def_hmvz` at `probe.speed`.
  - 1664 `SET_VELOCITY_LIMIT` restore (`square_corner_velocity` read now, not backed up).
  - 1669 `BOX_GO_TO_EXTRUDE_POS`, 1670 `BOX_NOZZLE_CLEAN`, 1671 `RESTORE_LIMITS`.
  - 1673 `BED_MESH_PROFILE LOAD="default"` (guard mesh was active).
- **G-code emitted:** all `run_script_from_command` texts above plus `G1` moves via
  `gcode_move`; `respond_info('[NOZZLE_CLEAR] START NOZZLE_CLEAR COUNT:{}'.format(COUNT))`.
- **Logs:** `print_msg('NOZZLE_CLEAR', 'FINISH NOZZLE_CLEAR')`; `gcode_move` log lines are
  suppressed (`showlog=False`) on the wipe moves.
- **Unclear:**
  - `COUNT` only appears in the start message.
- **S** `cmd_NOZZLE_CLEAR/{unhomed, cold_mesh_active, hot_no_mesh}` (board positions, `clr_cnt` 3,
  `random.uniform` 2.5):
  - `unhomed`: `bak_acc` stored, then `check_reise(True, ...)` raises key766 with `X_nohome:True
    Y_nohome:False Z_nohome:False`, no motion.
  - `cold_mesh_active` (nozzle 26): `BED_MESH_CLEAR`, fans off, `BOX_GO_TO_EXTRUDE_POS`,
    `M104 S180`, `TEMPERATURE_WAIT ... MINIMUM=175 MAXIMUM=185`, fans off, `BOX_NOZZLE_CLEAN`,
    `SET_LIMITS`; three probes on the left pad at X 152.5, 155.5, 158.5 (lifts to `probe_z + 2`);
    the wipe at Z -0.48 (the probes' mean 0.12 + `clr_zpre` -0.6); fans on (`M106 S127`,
    `M106 P2 S255`), `M109 S170`, the brush zig-zag (`G1 X157.00 Y378.00`, `X167 Y375.33`,
    `X157 Y372.67`), then **straight** to `G1 X205.00 Y355.50 Z-0.48` (no lift) and back to
    X200, `M109 S140`, fans off, the lift to `pos_home`, the limits restored, `BOX_NOZZLE_CLEAN`,
    `RESTORE_LIMITS`, `BED_MESH_PROFILE LOAD="default"`, `FINISH NOZZLE_CLEAR`.
  - `hot_no_mesh` (nozzle 230, `HOT_MIN_TEMP=150 HOT_MAX_TEMP=200 COUNT=2`): fans to full
    first, heat to 200 (`MINIMUM=195 MAXIMUM=205`), the same probe and wipe path with
    `M109 S190` and `M109 S150`, no mesh reload.
- **Confidence:** high (S fixes the sequence, the wipe Z and the X choice per line for both
  temperature cases).

### `cmd_SAFE_MOVE_Z(self, gcmd)` - pw `0xb2310`, impl `0xb10d8`, lines 1681-1722

```
1682 run_sta = gcmd.get_int('STA', default=0)
1683 run_dis = gcmd.get_float('DIS', default=10)
1684 run_spd = gcmd.get_float('SPD', default=5.0)
1685 run_rdo = gcmd.get_float('RDO', default=1.0)
1686 if run_sta:
1687     self.run_script_from_command('M106 S0')
1688     self.run_script_from_command('M106 P2 S0')
1689     def syn_probe(eventtime):                 # body below
1717     self.printer.get_reactor().register_callback(syn_probe)
1718 elif not run_sta:
1720     self.pres.cmd_stop.send([self.pres.oid, 0])
1721     self.printer.get_reactor().pause(self.printer.get_reactor().monotonic() + 0.2)
1722     self.pres.cmd_stop.send([self.pres.oid, 1])
```

`syn_probe` (nested, impl `@00050b3c`; closure: `self`, `run_dis`, `run_spd`, `run_rdo`;
locals not in V, placeholders):

```
1691 with self.gcode.get_mutex():
1692     if hasattr(self.vir_sdcd, 'run_dis'):
1693         self.vir_sdcd.run_dis = 0
1694     <start_pos> = self.toolhead.get_position()
1695     <probe> = self.printer.lookup_object('probe', None)
1696     <limits> = self.toolhead.kin.limits
1697     if <limits>[0][0] > <limits>[0][1] or <limits>[1][0] > <limits>[1][1]:
1698         self.print_msg('ERROR', 'cmd_SAFE_MOVE_Z Run G28 XY to zero out their kinematic_position, or run SET_KINEMATIC_POSITION X_nohome={}, Y_nohome={} to force zero.'.format(<limits>[0][0] > <limits>[0][1], <limits>[1][0] > <limits>[1][1]))
(1699)       return
1700     <rail_z> = [<r> for <r> in self.toolhead.kin.rails if <r>.get_name() == 'stepper_z']
1701     <position_min>, <position_max> = <rail_z>[0].get_range()
1702     if <limits>[2][0] > <limits>[2][1]:
1703         self.run_script_from_command('SET_KINEMATIC_POSITION Z=%f' % <position_max>)
1704     <pos> = self.toolhead.get_position()
1705     <pos>[2] = min(<position_max>, max(<pos>[2] + run_dis, <position_min>))
1707     <old_hold> = [<v> for <v> in self.pres.tri_hold]
1708     self.pres.tri_hold = [int(<v> * run_rdo) for <v> in self.pres.tri_hold]
1709     <hmove> = homing.HomingMove(self.printer, [(<probe>.mcu_probe, 'probe')])
1710     <hmove>.homing_move(<pos>, run_spd, probe_pos=True, triggered=True, check_triggered=False)
1711     self.pres.tri_hold = [<v> for <v> in <old_hold>]
1712     <end_pos> = self.toolhead.get_position()
1713     if hasattr(self.vir_sdcd, 'run_dis'):
1714         self.vir_sdcd.run_dis = <end_pos>[2] - <start_pos>[2]
1715         self.print_msg('SYN_PROBE', 'start_pos:{} end_pos:{}  self.v_sd.run_dis:{}'.format(<start_pos>, <end_pos>, self.vir_sdcd.run_dis), True)
```

- **D** `cmd_SAFE_MOVE_Z@000b10d8`: `FUN_0001807c` allocates the closure scope (+8 `run_dis`,
  +0xc `run_rdo`, +0x10 `run_spd`, +0x14 `self`); `run_sta` stays a plain local. 1682-1685
  `get_int`/`get_float` with `tuple_0014d1d4..ec = ('STA',)`, `('DIS',)`, `('SPD',)`,
  `('RDO',)` and kwargs `default=` `int_0`, `int_10`, `float_5_0`, `float_1_0`. 1686
  `IsTrue(run_sta)`; false -> 1718 `IsTrue(run_sta)` again, true -> return, false -> 1720:
  `if/elif not` form (Unclear). 1689 `CyFunction_New(syn_probe, closure)`. 1721
  `PyFloat_AddObjC(monotonic(), 0.2)`. Lines 1690, 1716, 1719 report nothing.
- **D** `syn_probe@00050b3c`: 1691 `LookupSpecial(__exit__)`, `__enter__`, `ExceptionSave`;
  normal exit calls `__exit__(None, None, None)` (`tuple_0014d1cc`), an exception calls it
  with the triple and re-raises unless it returns true. 1692/1713 `FUN_000193c4(obj,
  'run_dis')` = `hasattr` (disassembly). 1695 `tuple_0014d084 = ('probe', None)`. 1697 two
  `RichCompare(.., 4)` chained as `or`. 1698 2-arg `print_msg`. 1700
  `PyUnicode_Equals(.., 'stepper_z', 2)`. 1703 `PyNumber_Float(position_max)` unless already
  a float, then `'SET_KINEMATIC_POSITION Z=%f' % ..`. 1705: `position_min` incref'd
  before `pos[2]` is read, `RichCompare(position_min, pos[2] + run_dis, 4)` -> `position_min`
  if true else the sum; then `position_max` incref'd, `RichCompare(inner, position_max, 0)`
  -> inner if true else `position_max`; store with `FUN_0001d850(pos, 2, ..)`: inlined
  `max`/`min` with the second argument evaluated first (`cython_build.md: max(a(), b())`;
  ties: first argument). 1708 `PyNumber_Multiply(v, run_rdo)`, `int()`. 1709 module global
  `homing` (`extras.homing`, `surface.txt:11`), `HomingMove(self.printer, [(probe.mcu_probe,
  'probe')])`. 1710 args `(pos, run_spd)`, kwargs `probe_pos=True, triggered=True,
  check_triggered=False`. 1715 three positional args (`True` = `force`). `RaiseClosureNameError`
  guards on every closure read.
- **Disassembly:** `--start-address=0x193c4 --stop-address=0x19448` (`FUN_000193c4`: name
  type check with `PyErr_SetString(TypeError, ..)`, attribute get, `PyErr_Clear` on
  failure: `hasattr`); `--start-address=0x1807c --stop-address=0x180fc` (scope allocator:
  freelist, `PyObject_GC_Track`).
- **Branches:**
  - 1686 `STA` truthy -> fans off and schedule `syn_probe` on the reactor (runs later, not
    inside the G-code handler); 1718 `STA` falsy (0 or a parse error `None`) -> swap-pin
    pulse.
  - 1692/1713 `virtual_sdcard` has `run_dis` -> zero it / store the travel.
  - 1697 X or Y unhomed -> log and return (no move).
  - 1702 Z unhomed -> `SET_KINEMATIC_POSITION Z=<position_max>` first.
  - 1705 target Z clamped to `[position_min, position_max]`.
  - 1710 the probe move: stops on trigger; `check_triggered=False` -> no error when it does
    not trigger (`homing.py:129`).
  - Edges: `<probe>` `None` -> `AttributeError` at 1709 inside the `with` (mutex released,
    exception into the reactor callback); `run_spd` `None` (parse error) reaches
    `homing_move`.
- **Calls out:** `gcmd.get_int`/`get_float`; `self.run_script_from_command` (1687, 1688,
  1703); `self.printer.get_reactor().register_callback(syn_probe)`, `.pause(..)`,
  `.monotonic()`; `self.gcode.get_mutex()`; `self.printer.lookup_object('probe', None)`;
  `self.toolhead.get_position()`, `.kin.limits`, `.kin.rails`; `rail.get_range()`;
  `homing.HomingMove(..)`, `.homing_move(..)`; `self.print_msg`.
- **MCU traffic:**
  - 1720 `stop_prtouch_pres oid=pres.oid sta_swap=0`, 0.2 s reactor pause, 1722
    `stop_prtouch_pres oid=pres.oid sta_swap=1`; answers discarded.
  - In `syn_probe` 1710: `homing_move` sends `homing:homing_move_begin/_end`, so
    `probe_prepare` (start pres with the `run_rdo`-scaled thresholds, start step) and
    `probe_finish` run (the opening of this group), plus the inherited endstop/trsync on `PC7`.
- **WALL:**
  - 1687-1688 (guard `STA`): `M106 S0`, `M106 P2 S0`.
  - 1693 (guard hasattr): `vir_sdcd.run_dis = 0`.
  - 1703 (guard Z unhomed, X/Y homed): `SET_KINEMATIC_POSITION Z=<position_max>`.
  - 1708 trigger thresholds x `RDO`; restored 1711 (not on an exception between them).
  - 1710 (guard X/Y homed): probe-triggered Z move by `DIS` (default +10 mm, so upward
    unless `DIS` is negative) at `SPD` (default 5), clamped to the Z range.
  - 1714 `vir_sdcd.run_dis` = travelled Z.
  - 1720-1722 (guard not `STA`): swap-pin low for 0.2 s, then high.
- **G-code emitted:** `M106 S0`, `M106 P2 S0`, `SET_KINEMATIC_POSITION Z=%f`.
- **Logs:** `print_msg('ERROR', ..)` (1698); `print_msg('SYN_PROBE', .., True)` (1715).
- **Unclear:**
  - 1686/1718 source form (`if run_sta: ... elif not run_sta:` versus `else: if not ...`).
  - 1703 `float()` coercion: written in the source or produced by Cython for `%f` (not in
    the `cython_build.md` table; same output either way).
  - Nested-function local names (placeholders; message text calls two of them `start_pos`,
    `end_pos`).
- **S** `cmd_SAFE_MOVE_Z/{swap_pulse, probe_up, probe_down_clamped, z_unhomed, xy_unhomed}`:
  - `swap_pulse` (`STA` 0): `stop_prtouch_pres [1, 0]` then `[1, 1]`, nothing else.
  - `probe_up` (`STA=1`): fans off, `syn_probe` on the reactor under the G-code mutex,
    `run_dis` 0, a probing `homing_move` to Z 15 (5 + `DIS` 10) at 5 mm/s
    (`probe_pos=True, triggered=True, check_triggered=False`), `run_dis` = end - start (4.5 here),
    `SYN_PROBE` log (positional `True`).
  - `probe_down_clamped` (`DIS=-50 SPD=2 RDO=1.5`): target clamped to `position_min` -10, speed 2;
    `tri_hold` scaled for the move and restored after it (no attribute change left).
  - `z_unhomed`: `SET_KINEMATIC_POSITION Z=360.000000` before the move.
  - `xy_unhomed`: the `cmd_SAFE_MOVE_Z Run G28 XY ...` `ERROR` (`X_nohome=True, Y_nohome=False`),
    no move.
- **Confidence:** high.

### `cmd_NEXT_HOMEZ_NACCU(self, gcmd)` - pw `0x1c0e4`, impl `0x1ada4`, lines 2009-2012

```
2010 self.g28_nacc = True
2011 self.prtouch_state['g28_nacc'] = self.g28_nacc
2012 self.print_msg('NEXT_HOMEZ_UNACCU', msg='OK, the next Z-axis reset, using coarse detection mode.')
```

- **D** `@0001ada4`: impl takes only `self`. 2012 args `tuple_0014d2e4 =
  ('NEXT_HOMEZ_UNACCU',)`, kwargs `msg=`.
- **Branches:** none.
- **Calls out:** `self.print_msg(..)`.
- **MCU traffic:** none.
- **WALL:** 2010 schedules `prec_get_zeor_z()` (moves, probes, possible `NOZZLE_CLEAR`) at the
  end of the next G28 Z (`multi_probe_end` 1141-1144).
- **G-code emitted:** none. **Logs:** `print_msg('NEXT_HOMEZ_UNACCU', msg=...)`. Consumers:
  `gcode_macro.cfg` (5x), `master-server` (surface).
- **S** `cmd_NEXT_HOMEZ_NACCU/set`: `g28_nacc` and `prtouch_state['g28_nacc']` `True`,
  `NEXT_HOMEZ_UNACCU` `OK, the next Z-axis reset, using coarse detection mode.`
- **Confidence:** high.

---

### `register_chamber_temp_comp(self)` - pw `0x7e398` (METH_O, one function), lines 1180-1183

```
1181 reactor = self.printer.get_reactor()
1182 self._chamber_comp_do_query_timer = reactor.register_timer(self._handle_check_chamber_temp_comp)
1183 reactor.update_timer(self._chamber_comp_do_query_timer, reactor.NOW)
```

- **D** `@0007e398`; registered for `klippy:ready` (`__init__` 882). **S**
  `register_chamber_temp_comp/ready`. **Confidence:** high.

### `_handle_check_chamber_temp_comp(self, eventtime)` - pw `0xb0f28`, impl `0xb05f8`, lines 1186-1198

```
1187 if self.chamber_temp_comp_status is True and self.chamber_temp is not None:
1188     self.chamber_temp_now = self.chamber_temp.get_temp(eventtime)
1189     if self.print_stats.state == 'printing' and self.chamber_temp_now[0] >= self.chamber_temp_max:
1190         if self.chamber_temp_now[0] - self.start_print_temp >= self.chamber_comp_inc and self.start_print_temp >= 27:
1191             if self.start_print_temp <= self.chamber_temp_max:
1192                 self.start_print_temp = self.chamber_temp_max + self.chamber_comp_inc
(1193)           else:
1194                 self.start_print_temp = self.start_print_temp + self.chamber_comp_inc
1195             self.run_script_from_command('SET_GCODE_OFFSET Z_ADJUST=%f MOVE=1' % self.chamber_comp_value)
1198 return eventtime + 1.0
```

- **D** `@000b05f8`: identity tests against `Py_True` and `Py_None` (1187); `PyUnicode_Equals(state,
  'printing', 2)`; `RichCompare(.., 5)` (`>=`) at 1189 and 1190, `(start, 27, 5)`; `(start, max, 1)`
  (`<=`) at 1191. The split of the conditions over 1189-1191 is read from the error-line stores;
  the arms of 1191 are settled by S.
- **S** `_handle_check_chamber_temp_comp/{status_off, no_sensor, not_printing, below_max,
  small_rise, start_below_27, start_at_or_below_max, start_at_max, start_above_max}`: 30 -> 36
  (`max + inc`) at or below `chamber_temp_max` 35, 35.5 -> 36.5 (`start + inc`) above it.
- **WALL:** 1195 `SET_GCODE_OFFSET Z_ADJUST=<chamber_comp_value> MOVE=1` (default 0.005 mm) once per
  qualifying 1 s tick while printing: a Z move. Guard: `chamber_temp_comp_status` (default `False`,
  not set on the board), a chamber sensor, printing, chamber at or above `chamber_temp_max` and at
  least `chamber_comp_inc` above `start_print_temp`, `start_print_temp >= 27`. `start_print_temp`
  is 0 from `__init__` and written only here (and by the mesh commands, the mesh commands).
- **Confidence:** high.

### `get_status(self, eventtime)` - pw `0x26a24`, impl `0x26838`, lines 1200-1204

```
1204 return copy.deepcopy(self.prtouch_state)
```

- **S** `get_status/{required, board}`. Keys `on_turb`, `pres_state`, `pres_data`, `g28_nacc`.

### `unzip_data(self, data, signed=True)` - pw `0xfd070`, impl `0xfc190`, lines 1205-1218

```
1206 data_len = data[0]
1207 ptr_bufs = math.ceil(data_len / 4) + 1
(1208) idx_data = ptr_bufs
1209 datas = []
1210 for i in range(data_len):
1211     oft_tile = i // 4 + 1
1212     v_len = ((data[ptr_bufs - oft_tile] >> ((i % 4) * 2)) & 3) + 1
1213     datas.append(int.from_bytes(data[idx_data:idx_data + v_len], byteorder='little', signed=True))
1214     if len(datas) > 1:
1215         datas[-1] += datas[-2]
         idx_data += v_len
1217 if not signed:
         datas = [int('00' + bin(d & 0xFFFFFFFF)[2:], 2) for d in datas]
1218 return data_len, datas
```

- **D** `@000fc190`: 1211 `FUN_000fbfb4(i, 2)` (a shift or floor division by 4, same for `i >= 0`),
  1212 `FUN_000f2794(i, 3)` (`& 3`), `FUN_000fbdb8(.., 1)` (`<< 1`), `PyNumber_Rshift`, `& 3`,
  `FUN_000b24c0(1, ..)` (`1 + x`); 1213 `int.from_bytes(bytes=data[idx:idx + v_len],
  byteorder='little', signed=True)` (keywords); 1214-1215 `datas[-1] += datas[-2]` after a
  `len == 1` skip; 1217 the mask `DAT_0014dc44` = `0xFFFFFFFF`, `bin(..)[2:]` prefixed `'00'`,
  `int(.., 2)`. The `idx_data` advance line is not separable (1215/1216). Operator forms of 1211
  and 1212 are *inference*; S pins the arithmetic.
- **S** `unzip_data/{empty, one_byte, one_byte_negative, delta_mixed, delta_mixed_unsigned}`:
  `(0, [])`; `(1, [5])`; `(1, [-1])`; `(5, [10, -290, -291, 69709, 69704])` for the values 10,
  -300, -1, 70000, -5 coded as differences with lengths 1, 2, 1, 3, 4; unsigned
  `[10, 4294967006, 4294967005, 69709, 69704]`.
- **Format** (the MCU's): count; length codes four to a byte counted back from `data[ceil(n/4)]`;
  values little-endian, each the difference to the previous one. Every `ticks`, `datas` and
  `espds` field of the `resault_prtouch_*` replies uses it.
- **Confidence:** high (S).

### `run_script_from_command(self, cmd_line, showlog=True)` - pw `0x2660c`, impl `0x26228`, lines 1234-1237

```
1235 if showlog:
1236     self.print_msg('GCODE', cmd_line)
1237 self.gcode.run_script_from_command(cmd_line)
```

- **S** `run_script_from_command/{showlog, no_showlog}`. **Confidence:** high.

### `delay_s(self, delay_s)` - pw `0x7dc68`, impl `0x7d714`, lines 1240-1245

```
1241 reactor = self.printer.get_reactor()
1242 eventtime = reactor.monotonic()
1243 if not self.printer.is_shutdown():
1244     self.toolhead.get_last_move_time()
1245     eventtime = reactor.pause(eventtime + delay_s)
```

- **S** `delay_s/{running, shutdown}`. 1244's result is not kept; stock
  `ToolHead.get_last_move_time` flushes the lookahead queue, so the pause follows a flush.
- **Confidence:** high.

### `print_msg(self, title, msg, force=False)` - pw `0x7d474`, impl `0x7c1b0`, lines 1248-1258

```
1249 logging.info('[%s] %s', title, msg)
1250 if self.msg_show or force:
1252     if 'CHART' not in title:
1253         self.gcode.respond_info('[' + title + ']' + msg)
1254     if self.dbg_ippt:
1256         ss = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
1257         ss.sendto((title + '$' + time.strftime('%H:%M:%S') + '$' + msg + '\n').encode(), (self.dbg_ippt, 21021))
1258         ss.close()
```

- **D** `@0007c1b0`: `Contains` at `0x7c56c` is `not in` (r2 3); the UDP block is not nested in
  1252 (S `udp_title`).
- **S** `print_msg/{quiet, forced, msg_show, chart_title, udp_title, udp_chart_quiet,
  udp_chart_msg_show, udp_chart_forced}` (`socket` and `time` stubbed).
- **Edges:** `prth_dbg_ippt` is the host only; the port is fixed at 21021 (the board's commented
  example, `printer.cfg:337`, is a bare address). Socket errors propagate to the caller.
- **Confidence:** high.

### `check_reise(self, ck, title, err_code, vals=[])` - pw `0x12ba8c`, impl `0x25b90`, lines 1261-1269

```
1262 if not ck:
(1263)   return
1265 self.disturb_ctl(False)
1266 err_code['msg'] = 'Shutdown due to ' + err_code['msg']
1267 err_code['values'] = vals
1268 self.print_msg(title, str(err_code), True)
1269 raise self.printer.command_error(str(err_code))
```

- **D** `@00025b90`; the pw type-tests `title` (`str`), `err_code` (`dict`) and `vals` (`list`),
  `None` passing (Cython typed arguments: `TypeError` for any other type). 1266-1267 store into
  the dict the caller passed.
- **S** `check_reise/{not_raised, raised, raised_default_vals}`; the typed arguments
  `/{all_none, title_int, title_int_not_raised, title_str_subclass, err_code_tuple,
  err_code_dict_subclass, vals_tuple, vals_list_subclass}`: exact types (subclasses refused),
  `None` accepted, tested before the body even with `ck` false, `TypeError: Argument 'title' has
  incorrect type (expected str, got int)` (`klipper/deviations.md` 17);
  `cmd_PRES_CHECK/not_sensed_second_time`: callers pass the module's `PR_ERR_CODE_*` dicts, so a
  second failure reads `'Shutdown due to Shutdown due to ...'` (issues).
- **Confidence:** high.

### `wait_moves(self)` - pw `0x25b88` (METH_O, one function), lines 1272-1279

```
1274 self.delay_s(0.1)
(1275) while True:
1276     params = self.step.cmd_cnt.send([self.step.oid])
1277     if params['cnt_x'] == 0 and params['cnt_y'] == 0 and params['cnt_z'] == 0:
(1278)       break
1279     self.delay_s(0.025)
```

- **D** `@00025b88`: `FUN_00019ee4(x, 0)` is `x == 0`. **S** `wait_moves/{idle, x_pending,
  y_pending, z_pending}`: any non-zero count, negative too, keeps polling.
- **MCU traffic:** `cont_prtouch_step oid=<step oid>` -> `resault_prtouch_step_cnt` (`cnt_x`,
  `cnt_y`, `cnt_z`), every 0.025 s, no timeout.
- **Confidence:** high.

### `gcode_move(self, pos, speed, wait=True, showlog=True)` - pw `0x7beb0`, impl `0x7b314`, lines 1283-1292

```
1284 gcmd = 'G1'
1285 for n, v in zip(['X', 'Y', 'Z', 'E'], pos):
1286     gcmd += ' %s%.2f' % (n, v)
1287 gcmd += ' F%.2f' % (speed * 60)
1288 if showlog:
1289     self.print_msg('PRTOUCH_MOVE', 'Start Move, gcmd=' + gcmd)
1290 self.run_script_from_command(gcmd, showlog=showlog)
1291 if wait:
1292     self.wait_moves()
```

- **S** `gcode_move/{xyz, xyze, z_only, no_wait_no_log, wait_no_log}`: `None` in `pos` raises
  `TypeError` (no axis is skipped).
- **WALL:** every call is a `G1` move.
- **Confidence:** high.

### `platform_board_state_get(self, web_request)` - pw `0x21da4`, impl `0x21a68`, lines 1489-1492

```
1490 self.gcode.run_script('PRTOUCH_PLATFORM_DET')
1491 response = {'platform_det_status': self.platform_det_status, 'platform_board_status': self.platform_board_status}
1492 web_request.send(response)
```

- **S** `platform_board_state_get/request`. **WALL:** the `platform_board_state_get` webhook
  (`master-server`) runs `PRTOUCH_PLATFORM_DET`, which moves and probes (the mesh commands).
- **Confidence:** high.

### `get_suspended_det_status(self)` - pw `0x1ac90` (METH_O, one function), lines 1494-1495

```
1495 return self.suspended_det_status
```

- **S** `get_suspended_det_status/init` (`False`). Callers `probe.py:124-126`, `homing.py:119-120`.

### Mesh and platform commands: shared behaviour

#### Takeover of stock bed_mesh commands

`_build_config` (899-903) unregisters `BED_MESH_CALIBRATE` and `BED_MESH_PROFILE`
from stock `BedMeshCalibrate` / `ProfileManager` and registers `cmd_BED_MESH_CALIBRATE` /
`cmd_BED_MESH_PROFILE` (help texts `'Perform Mesh Bed Leveling by prtouch.'`, `'Bed Mesh
Persistent Storage management by prtouch.'`, `surface.txt`). Stock's own `probe_finalize`,
`update_config`, `ProbePointsHelper` state and `ProfileManager.cmd_BED_MESH_PROFILE` are still
used from inside these methods (below). Stock caller of the regional form:
`virtual_sdcard.py:1344` builds `BED_MESH_CALIBRATE_START_PRINT GCODE_FILE='<current_file.name>'`
(a `gcode_macro.cfg:1053` macro); the path is absolute, so `os.path.join(sdcard_dirname, path)`
at 1789 returns the path unchanged (Python `os.path.join` semantics, *inference* that the macro
forwards `GCODE_FILE` unchanged).

#### Interactions with the probe path

- `cmd_BED_MESH_CALIBRATE` sets `self.g29_stat = True` (1733) and `self.isCalibrateFlg = True`
  (1833). `multi_probe_begin` returns early while `g29_stat`; `multi_probe_end` with
  `g29_stat` and a non-`None` `bed_mesh.z_mesh` runs `probe_outlier_check`, `build_mesh`,
  `set_mesh`, `save_profile('default')`, and always ends with `g29_stat = False`.
  - Full path: `self.probe.multi_probe_begin()` (1923) keeps PrinterProbe's
    `multi_probe_pending`, so `run_probe` does no per-probe begin/end; `finalize_callback` (1939)
    sets the mesh; `self.probe.multi_probe_end()` (1940) then reaches the wrapper's G29 branch:
    outlier check, rebuild and `save_profile('default')` happen there, after stock
    `probe_finalize` already saved `_profile_name`.
  - Regional path: no `multi_probe_begin`; every `run_probe` inside `probe_abnormal_retry` does
    PrinterProbe begin/end itself. The mesh is `None` (1844), so the first probe's
    `multi_probe_end` takes neither the G29 nor (because `isCalibrateFlg`) the `disturb_ctl`
    branch and clears `g29_stat`; from the second probe on, `multi_probe_begin` sees
    `g29_stat == False` and calls `disturb_ctl(True)` every probe (stock `probe.py:182-184`,
    `:208-209`: `run_probe` begins and ends a multi-probe itself when none is pending; S
    `multi_probe_begin/*`, `multi_probe_end/*` for the two handlers).
  - `PRTOUCH_PLATFORM_DET`: same per-probe begin/end; `isCalibrateFlg = True` (1518) keeps
    `multi_probe_end` from calling `disturb_ctl(False)` until 1561.
- `pro_idxs`: `probe_abnormal_retry` resets `self.pro_idxs = []` (1763) and reads
  `self.pro_idxs[-1][2]` after each `run_probe`; the appends happen in
  `probe_finish`. `PRTOUCH_PLATFORM_DET` reads `self.pro_idxs[-1][2]` without resetting it.
- `bed_mesh_save_file` (opened by `TEST_BED_MESH_CAL`) is written by
  `probe_outlier_check` (the only other function referencing `n_bed_mesh_save_file`, grep).
- `isCalibrateFlg` is read by `multi_probe_end` (grep of `n_isCalibrateFlg`).

#### Positioning mode of the moves

Every move here is a `G1` text built by `gcode_move` and run through the G-code dispatcher, so it
is interpreted in whatever `G90`/`G91` and `M82`/`M83` state stock `gcode_move` holds at that
moment, with the active `SET_GCODE_OFFSET` and bed-mesh transform applied (stock
`gcode_move.py:288-318`; no method of these methods issues `G90`, `G91`, `M82` or `M83`). Only
`cmd_TEST_PRTOUCH` passes 4 coordinates (an `E` word); all others pass 2 (XY) or 3 (XYZ).

#### MCU traffic

None sent directly by any function of these methods (no `cmd_*` `.send`, no `add_config_cmd`).
All MCU traffic is indirect: every `PROBE` goes through stock `PrinterProbe.run_probe` ->
`_probe` -> `homing.probing_move` on this endstop, which fires `probe_prepare`
(`start_prtouch_pres`, `start_prtouch_step`) and `probe_finish` (`stop_prtouch_step`,
`stop_prtouch_pres`, reads). MCU commands seen in these methods: 0.

#### Config read at runtime

Only `cmd_BED_MESH_CALIBRATE` reads config after init:

| py | Call | Section | Key | Default |
|----|------|---------|-----|---------|
| 1736 | `self.config.getsection('printer')` | `printer` | - | - |
| 1739 | `cfg_printer.getfloat('max_accel', default=...)` | `printer` | `max_accel` | `self.toolhead.get_max_accel()` |
| 1740 | `cfg_printer.getfloat('max_accel_to_decel', default=...)` | `printer` | `max_accel_to_decel` | `self.toolhead.get_max_accel_to_decel()` |
| 1741 | `cfg_printer.getfloat('max_velocity', default=...)` | `printer` | `max_velocity` | `self.toolhead.get_max_velocity_only()` |
| 1742 | `cfg_printer.getfloat('square_corner_velocity', default=...)` | `printer` | `square_corner_velocity` | `self.toolhead.square_corner_velocity` |
| 1744 | `cfg_printer.getfloat('max_z_velocity', default=...)` | `printer` | `max_z_velocity` | `self.toolhead.kin.get_max_z_velocity()` |
| 1835 | `self.config.getsection('bed_mesh')` | `bed_mesh` | - | - |
| 1835 | `bed_mesh.parse_config_pair(<section>, 'probe_count', 3, minval=3)` -> stock `getintlist('probe_count', (3, 3))` (`bed_mesh.py:41`) | `bed_mesh` | `probe_count` | `(3, 3)`, `minval=3` |

`self.config` is the `[prtouch_v3]` ConfigWrapper (`__init__` 739). Each default expression is
evaluated before the `getfloat` call (Cython builds the kwargs dict first:
`D cmd_BED_MESH_CALIBRATE@000cdc1c py 1739` `PyDict_SetItem(.., n_default, <get_max_accel()>)`
then `PyObject_Call(getfloat, tuple_0014d188 = ('max_accel',), kwargs)`).

#### Files read or written

| Method | Path | Mode / format | When |
|--------|------|---------------|------|
| `cmd_TEST_BED_MESH_CAL` 1384-1392 | dir `os.path.join(os.getcwd(), 'bed_mesh_data')` (created with `os.mkdir` if missing); file `<dir>/<'%dC_' % int(heater.smoothed_temp)><datetime.now().strftime('%Y-%m-%d_%H-%M-%S')>bed_mesh_data.csv` | `open(.., 'w')`, handle kept in `self.bed_mesh_save_file`; content written by `probe_outlier_check` | `RUN=1` and no file open; closed by `RUN` != 1 |
| `get_regional_cal_data` 1789-1802 | `os.path.join(virtual_sdcard.sdcard_dirname, GCODE_FILE)` | `open(.., 'r')`, `readline()` until EOF or a raw line starting `G0`/`G1`; each stripped line parsed for prefixes `'; MINX ='`, `'; MINY ='`, `'; MAXX ='`, `'; MAXY ='` (`float(line.removeprefix(p).strip())`) | `BED_MESH_CALIBRATE GCODE_FILE=...` with a current mesh |
| `cmd_BED_MESH_CAL_LOOP` 2121, 2137, 2161 | `/mnt/UDISK/creality/userdata/bed_mesh_cal_loop` | `'w'` (truncate, writes `''`) on iteration 0; `'a'` text blocks on later iterations | `BED_MESH_CAL_LOOP` |
| `cmd_BED_MESH_CALIBRATE` 1939 (via stock `probe_finalize` -> `save_profile`) and 1940 (via `multi_probe_end` -> `save_profile('default')`) | `configfile` in-memory `[bed_mesh <profile>]` | `configfile.set` only; no `SAVE_CONFIG` anywhere in these methods | full path |
| `cmd_BED_MESH_PROFILE` 1991 (stock `ProfileManager`) | `configfile` in-memory | `SAVE` -> `configfile.set`, `REMOVE` -> `configfile.remove_section` | per command |

#### Attributes these methods write that other code reads

| Attribute | Written at | Read by |
|-----------|-----------|---------|
| `g29_stat` | 1733 (`True`) | `multi_probe_begin` / `multi_probe_end` |
| `isCalibrateFlg` | 1518/1560 (PLATFORM_DET), 1833/1945 (BED_MESH_CALIBRATE) | `multi_probe_end` |
| `bak_zacc` (6-list), `bak_acc` (3-list) | 1734, 1501 | these methods only (1948-1951, 1563-1565) |
| `pro_idxs` | 1763 (`[]`) | `probe_finish` (appends), these methods |
| `suspended_det_status` | 1533 `True`, 1547 `False` | `get_suspended_det_status` -> stock `probe.py:124-133` (ZMAX_DIST depth limit), `homing.py:119-120` |
| `platform_det_status`, `platform_board_status` | 1551, 1554 | webhook `platform_board_state_get` -> `master-server` |
| `now_comp`, `lst_temp` | SET_TEMP_NOT_LINEAR 1368-1372 | `get_z_now_comp` -> mesh `set_z_temp_compensation_callbak` |
| `temp_non_linaer_a/b/c` | SET_TEMP_NOT_LINEAR 1365-1367, SET_CUMULATIVE_HEATING_TIME 2036-2038 | `get_temp_compensate` (another section) |
| `g28_temp` | 1931 | `get_temp_compensate` callers (another section) |
| `lst_mesh` | 1968 | these methods (1958) |
| `start_print_temp` | 1985 | `_handle_check_chamber_temp_comp` |
| `bed_mesh_save_file`, `bed_mesh_save_file_conut` | 1380-1399 | `probe_outlier_check` |
| `bed_mesh.bmc._profile_name` | 1900 | stock `probe_finalize` -> `save_profile(self._profile_name)` (`bed_mesh.py:798`) |
| `phelper.results` | 1905, 1937 | stock `probe_finalize` (via 1939) |
| `virtual_sdcard.bed_mesh_calibate_state` | 1980 (`True`) | `virtual_sdcard.py:447` (status), `:544` (skips forced leveling), reset `stepper_enable.py:94` |

---

### `cmd_SET_TEMP_NOT_LINEAR(self, gcmd)` - pw `0x1ffb4`, impl `0x1e788`, lines 1356-1373

```
1357 not_linear_a = gcmd.get_float('A', default=5.1e-06)
1358 not_linear_b = gcmd.get_float('B', default=0.0)
1359 not_linear_c = gcmd.get_float('C', default=0.017316)
1361 comp_z = gcmd.get_float('COMP_Z', default=0)
1362 self.print_msg('WHY_DEBUG', 'not_linear_a:{:.6f} not_linear_b:{:.6f} not_linear_c:{:.6f} comp_z:{:.3f}'.format(not_linear_a, not_linear_b, not_linear_c, comp_z))
1364 if comp_z == 0:
1365     self.temp_non_linaer_a = not_linear_a
1366     self.temp_non_linaer_b = not_linear_b
1367     self.temp_non_linaer_c = not_linear_c
1368     self.now_comp = self.get_temp_compensate(self.heater.target_temp, self.g28_temp)
1369     self.now_comp = max(0, min(self.now_comp, 0.2))
(1370) else:
1371     self.now_comp = comp_z
1372 self.lst_temp = self.heater.target_temp
1373 self.print_msg('WHY_DEBUG', 'get_z_now_comp now_comp:{:.3f} target_temp:{:.2f} G28_temp:{:.2f}'.format(self.now_comp, self.heater.target_temp, self.g28_temp))
```

- **D** `cmd_SET_TEMP_NOT_LINEAR@0001e788 py 1357-1361`: `PyDict_SetItem(.., n_default, float_5_1e_06 / float_0_0 / float_0_017316 / int_0)` with `tuple_0014d154 = ('A',)`, `('B',)`, `('C',)`, `('COMP_Z',)`: keyword `default`.
- **D** `py 1364`: `FUN_00019ee4(comp_z, int_0, 0)` then `IsTrue`. FUN_00019ee4 identified as
  `__Pyx_PyInt_EqObjC` (`x == N`): identity returns GOT `+0x2a0` (`Py_True`), fallback
  `PyObject_RichCompare(.., 2)` (objdump below). True arm stores 1365-1369; `iVar3 == 0` arm stores
  `now_comp = comp_z` (1371); both reach 1372.
- **D** `py 1369`: `RichCompare(PyFloat(0.2), now_comp, 0)` (`0.2 < now_comp`) picks `0.2` else
  `now_comp` (inline `min(self.now_comp, 0.2)`); then `RichCompare(inner, PyLong_FromLong(0), 4)`
  (`inner > 0`) picks `inner` else `0` (inline `max(0, inner)`). Spelling of the two calls is
  *inference*; the clamp is not.
- **Branches:** 1364 `comp_z == 0` (int/float zero; `None` from a Creality parse error is not
  equal) -> store A/B/C and recompute `now_comp` from `get_temp_compensate(target_temp, g28_temp)`
  clamped to `[0, 0.2]`; else `now_comp = comp_z` unclamped (negative or > 0.2 accepted).
- **Edges:** `COMP_Z` unparsable -> `None` -> 1371 stores `None`, then 1373 `'{:.3f}'.format(None)`
  raises `TypeError` (non-`CommandError` -> klippy shutdown). A/B/C unparsable with
  `COMP_Z=0` -> `None` stored and 1362 raises first (`format(None, '.6f')`). Clamp tie at 0:
  `max(0, x)` with `x == 0.0` returns the int `0` (`cython_build.md: ties between runtime values`).
- **Calls out:** `gcmd.get_float` x4; `self.print_msg` x2; `self.get_temp_compensate(self.heater.target_temp, self.g28_temp)`.
- **MCU traffic:** none.
- **WALL:** (1) 1365-1371, always: changes the temperature Z compensation `now_comp` (and on
  `COMP_Z=0` the non-linear coefficients) that `get_z_now_comp` feeds to the mesh's
  `set_z_temp_compensation_callbak` (1956/1995): it shifts Z on every later meshed move. No guard.
- **G-code emitted:** none.
- **Logs:** `print_msg('WHY_DEBUG', 'not_linear_a:{:.6f} not_linear_b:{:.6f} not_linear_c:{:.6f} comp_z:{:.3f}'.format(..))`; `print_msg('WHY_DEBUG', 'get_z_now_comp now_comp:{:.3f} target_temp:{:.2f} G28_temp:{:.2f}'.format(..))`.
- objdump: `arm-none-eabi-objdump -d --start-address=0x19ee4 --stop-address=0x19fdc ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/prtouch_v3_wrapper.cpython-39.so` (FUN_00019ee4).
- **S** `cmd_SET_TEMP_NOT_LINEAR/{defaults, fixed_comp, coefficients}`: the defaults keep
  `(5.1e-06, 0.0, 0.017316)` and recompute `now_comp` through `get_temp_compensate(220, 30)`
  (0.181); `COMP_Z=0.3` sets `now_comp` 0.3 without the model; `A`/`B`/`C` store the new
  coefficients first; each run logs the two `WHY_DEBUG` lines and sets `lst_temp`.
- **Confidence:** high - straight-line code, one branch, helper settled by objdump.

### `cmd_TEST_BED_MESH_CAL(self, gcmd)` - pw `0x75348`, impl `0x73d8c`, lines 1377-1399

```
1378 run = gcmd.get_int('RUN', default=0)
1379 if run == 1:
1380     if self.bed_mesh_save_file is not None:
1381         self.bed_mesh_save_file_conut = 0
(1382)       return
1384     file_path = os.path.join(os.getcwd(), 'bed_mesh_data')
1385     if not os.path.exists(file_path):
1386         os.mkdir(file_path)
(1388)   profile_str = ''
1389     profile_str += '%dC_' % int(self.heater.smoothed_temp)
1391     file_path = os.path.join(file_path, profile_str + datetime.datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + 'bed_mesh_data.csv')
1392     self.bed_mesh_save_file = open(file_path, 'w')
(1394) else:
1396     if self.bed_mesh_save_file is not None:
1397         self.bed_mesh_save_file.close()
1398         self.bed_mesh_save_file = None
1399         self.bed_mesh_save_file_conut = 0
```

- **D** `cmd_TEST_BED_MESH_CAL@00073d8c py 1378`: `PyDict_SetItem(.., n_default, int_0)`, `tuple_0014d168 = ('RUN',)`. `py 1379`: `FUN_00019ee4(run, int_1, 1)` (`run == 1`).
- **D** `py 1389`: `Py_INCREF(k_)` (`''`) into the local, `eq(type, &PyLong_Type)` else `PyNumber_Long` (`int(..)`), `PyUnicode_Format(k__dC_ = '%dC_', ..)`, then `PyNumber_InPlaceAdd` (`+=`). The `''` assignment reports no line (1388 inferred).
- **D** `py 1391`: `PyNumber_Add(profile_str, strftime(..))` then `+ k_bed_mesh_data_csv`, `os.path.join(file_path, ..)` stored back into `file_path` (`local_4c = pvVar9`); `py 1392`: `PyObject_Call(builtin_open, (file_path, 'w'))`.
- **Branches:** 1379 `run == 1`: 1380 file already open -> reset counter, return; else create dir if missing (1385), open a new CSV (1392). Not 1 (incl. `None`): 1396 open -> close, clear, reset; not open -> nothing.
- **Edges:** path is relative to the klippy process cwd (*inference*: unknown on the printer;
  live item). `heater.smoothed_temp` non-numeric -> `TypeError`. Re-issuing `RUN=1` while open
  only resets `bed_mesh_save_file_conut`, it does not reopen. `open` failures propagate.
- **Calls out:** `gcmd.get_int`; `os.getcwd`, `os.path.join` x2, `os.path.exists`, `os.mkdir`; `datetime.datetime.now().strftime`; `open`; `self.bed_mesh_save_file.close()`.
- **MCU traffic:** none. **WALL:** none. **G-code emitted:** none. **Logs:** none.
- **S** `cmd_TEST_BED_MESH_CAL/{open, already_open, close, close_none_open}`: `RUN=1` opens
  `bed_mesh_data/60C_<date>bed_mesh_data.csv` (empty); with a file already open it only resets
  the counter; `RUN=0` closes it and resets the counter, or does nothing when none is open.
- **Confidence:** high.

### `cmd_PRTOUCH_PLATFORM_DET(self, gcmd)` - pw `0x6a108`, impl `0x63150`, lines 1498-1566

```
1500 self.run_script_from_command('G28 Z')
1501 self.bak_acc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only()]
1503 left_pos = [self.slot_left_pos + 2, self.clr_probe_pos[1], self.def_hmvz, 0]
1505 bak_mesh_z = self.bed_mesh.get_mesh()
(1507) if bak_mesh_z is not None:
1508     self.run_script_from_command('BED_MESH_CLEAR')
1510 self.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
1511 self.run_script_from_command('M106 S0')
1512 self.run_script_from_command('M106 P2 S0')
1513 self.run_script_from_command('BOX_NOZZLE_CLEAN')
1514 self.run_script_from_command('G28 Z')
1515 self.run_script_from_command('SET_LIMITS')
1518 self.isCalibrateFlg = True
1519 for idxs in range(self.platform_det_retry):
1521     prozs_bed, prozs_bed_idxs, prozs_slot, prozs_slot_idxs = [], [], [], []
1522     gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE',
1523         {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.speed, 'SAMPLES': '1'})
1525     self.gcode_move(left_pos[:2] + [self.def_hmvz], self.rdy_sped)
1526     for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
1527         probe_z = self.probe.run_probe(gcode_cmd)[2]
1528         prozs_bed.append(probe_z)
1529         prozs_bed_idxs.append(self.pro_idxs[-1][2])
1530         self.gcode_move([left_pos[0] + pos[0], left_pos[1] + pos[1]] +
1531                         [self.def_hmvz if idx == 2 else probe_z + self.g2x_ahig * 5], self.probe.lift_speed * 2)
1532     bed_z_mid = statistics.median(prozs_bed)
1533     self.suspended_det_status = True
1535     gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE',
1536         {'PROBE_SPEED': '%.3f' % self.probe.speed, 'LIFT_SPEED': '%.3f' % self.probe.speed, 'SAMPLES': '1',
1537          'ZMAX_DIST': '%f' % (self.def_hmvz + self.slot_depth - bed_z_mid)})
1538     logging.info('[PRTOUCH_PLATFORM_DET] ZMAX_DIST is %s', self.def_hmvz + self.slot_depth - bed_z_mid)
1539     self.gcode_move([self.slot_mid_pos, self.clr_pose[1]], self.rdy_sped)
1540     for idx, pos in enumerate([[3, 0], [6, 0], [9, 0]]):
1541         probe_z = self.probe.run_probe(gcode_cmd)[2]
1542         prozs_slot.append(probe_z)
1543         prozs_slot_idxs.append(self.pro_idxs[-1][2])
1544         self.gcode_move([self.slot_mid_pos + pos[0], self.clr_pose[1] + pos[1]] + [self.def_hmvz], self.probe.lift_speed * 2)
1545     logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed is %s prozs_slot is %s', prozs_bed, prozs_slot)
1546     logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed_idxs is %s prozs_slot_idxs is %s', prozs_bed_idxs, prozs_slot_idxs)
1547     self.suspended_det_status = False
1548     slot_z_mid = statistics.median(prozs_slot)
1550     if bed_z_mid - slot_z_mid < self.slot_height_range[0]:
1551         self.platform_det_status = self.platform_board_status = True
(1552)       break
1553     elif bed_z_mid - slot_z_mid > self.slot_height_range[1]:
1554         self.platform_det_status = True; self.platform_board_status = False
(1555)       break
1558 self.print_msg('PRTOUCH_PLATFORM_DET', 'Detection status is %s' % self.platform_det_status)
1559 self.print_msg('PRTOUCH_PLATFORM_DET', 'The platform board is %s ' % self.platform_board_status)
1560 self.isCalibrateFlg = False
1561 self.disturb_ctl(False)
1563 self.run_script_from_command(
1565     'SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (self.bak_acc[0], self.bak_acc[1], self.bak_acc[2], self.toolhead.square_corner_velocity))
1566 self.run_script_from_command('M104 S0')
```

- **D** pw `@0006a108` passes only `self` to the impl: `gcmd` is unused.
- **D** `@00063150` py 1503 (`0x5df`): `PyInt_AddObjC(slot_left_pos, int_2)`, `GetItemInt_Fast(clr_probe_pos, 1)`, `def_hmvz`, and the 4th element `int_0` (`PyList_New(4)`). py 1505-1508: `get_mesh()` result compared with `&_Py_NoneStruct`; equal -> straight to 1510, else `BED_MESH_CLEAR` (`0x5e4`) then 1510.
- **D** py 1519 (`0x5ef`): `CallOneArg(builtin_range, platform_det_retry)`, Python loop; loop var
  `idxs` (V; never read). py 1521 (`0x5f1`): four `PyList_New(0)`; names by the 1545/1546 log args.
- **D** py 1522-1523: both `LIFT_SPEED` and `PROBE_SPEED` read `GetAttrStr(probe, n_speed)`
  (not `lift_speed`) with `k___3f = '%.3f'`; `SAMPLES` = `k_1 = '1'`; call
  `create_gcode_command(n_PROBE, n_PROBE, dict)`. Same at 1535-1537 plus `ZMAX_DIST` with
  `k__f = '%f'` of `PyNumber_Subtract(PyNumber_Add(def_hmvz, slot_depth), bed_z_mid)`.
- **D** py 1525: `FUN_00017cb4(left_pos, 0, 2)` + `[def_hmvz]`; FUN_00017cb4 identified as
  `__Pyx_PyList_GetSlice(L, start, stop)` (bounds clamp then `PyList_New` + copy loop, objdump).
- **D** py 1526/1540: literal `[[int_3, int_0], [int_6, int_0], [int_9, int_0]]`, counter from
  `int_0` with `PyInt_AddObjC(.., int_1)` (enumerate).
- **D** py 1530-1531: `FUN_00019ee4(idx, int_2, 2)` (`idx == 2`); false arm `PyNumber_Add(probe_z,
  PyNumber_Multiply(g2x_ahig, int_5))`, true arm `def_hmvz`; speed `PyNumber_Multiply(probe.lift_speed, int_2)`. The `A if c else B` spelling is *inference*.
- **D** py 1532/1548: `statistics.median(prozs_bed)` / `(prozs_slot)`. py 1550 `RichCompare(diff, slot_height_range[0], 0)` (`<`); py 1553 `RichCompare(diff, slot_height_range[1], 4)` (`>`), `diff` recomputed each time (`PyNumber_Subtract(bed_z_mid, slot_z_mid)` twice).
- **D** py 1551: two `SetAttrStr` (`platform_det_status`, then `platform_board_status`, both
  `Py_True`) then `goto` the 1558 block; py 1554: `True` / `False` then fall into the 1558 block;
  else `goto` the loop head. Loop exhaustion also lands at 1558. Chained-assignment spelling at
  1551 is *inference*.
- **Branches:**
  - 1507 a mesh is active -> `BED_MESH_CLEAR` (never restored afterwards).
  - 1519 `platform_det_retry` iterations (`init.txt` default 3; 0 -> no probing at all, statuses
    untouched).
  - 1530 `idx == 2` (third bed probe) -> lift to `def_hmvz`, else to `probe_z + 5 * g2x_ahig`.
  - 1550 `diff < slot_height_range[0]` (default 0.55) -> detected, board present, stop.
  - 1553 `diff > slot_height_range[1]` (default 2.2) -> detected, board absent, stop.
  - neither -> next retry. After all retries without a decision, `platform_det_status` and
    `platform_board_status` keep their previous values (initially `False`, `init.txt`; stale
    after an earlier run).
- **Edges:** `pro_idxs` empty (no `probe_finish` append) -> `IndexError` at 1529. `statistics.median([])` cannot happen (3 probes). `probe.speed`/`lift_speed` are PrinterProbe's (`[prtouch_v3] speed` 5, `lift_speed` defaults to speed). `SET_LIMITS`, `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN` are not defined in the stock `gcode_macro.cfg` copy checked (`work/mymovie_boot/.../fresh_stock/config`; only used there): presumably commands of other modules (*inference*, box_wrapper).
- **Calls out:** `self.run_script_from_command(..)` x11; `self.toolhead.get_max_accel()`, `.get_max_accel_to_decel()`, `.get_max_velocity_only()`, `.square_corner_velocity`; `self.bed_mesh.get_mesh()`; `self.gcode.create_gcode_command('PROBE', 'PROBE', {..})` x2 per retry; `self.gcode_move(..)` 1 + 3 + 1 + 3 per retry; `self.probe.run_probe(gcode_cmd)` x6 per retry; `statistics.median` x2; `logging.info` x3; `self.print_msg` x2; `self.disturb_ctl(False)`.
- **MCU traffic:** none directly (6 `PROBE`s per retry via PrinterProbe).
- **WALL:**
  1. 1500 always: `G28 Z`.
  2. 1508 mesh active: `BED_MESH_CLEAR` (mesh removed, not restored).
  3. 1510 always: `BOX_GO_TO_EXTRUDE_POS` (motion, other module).
  4. 1511 always: `M106 S0` (part fan off).
  5. 1512 always: `M106 P2 S0` (fan P2 off).
  6. 1513 always: `BOX_NOZZLE_CLEAN` (motion, other module).
  7. 1514 always: `G28 Z`.
  8. 1515 always: `SET_LIMITS` (macro/command not in this tree; velocity limits *inference*).
  9. 1525 per retry: `G1 X<slot_left_pos+2> Y<clr_probe_pos[1]> Z<def_hmvz> F<rdy_sped*60>`.
  10. 1527 per retry x3: `PROBE` (`probing_move` to stepper_z min).
  11. 1530 per retry x3: `G1` to `left_pos+{3,6,9}` X at `probe_z+5*g2x_ahig` (first two) or `def_hmvz` (third), `F<lift_speed*2*60>`.
  12. 1533 per retry: `suspended_det_status = True` (enables the `ZMAX_DIST` depth clamp in stock `probe._probe`).
  13. 1539 per retry: `G1 X<slot_mid_pos> Y<clr_pose[1]>` at current Z, `F<rdy_sped*60>`.
  14. 1541 per retry x3: `PROBE ... ZMAX_DIST=<def_hmvz+slot_depth-bed_z_mid>` (depth-limited).
  15. 1544 per retry x3: `G1` to `slot_mid_pos+{3,6,9}` X, `Z<def_hmvz>`, `F<lift_speed*2*60>`.
  16. 1547 per retry: `suspended_det_status = False`.
  17. 1561 always: `disturb_ctl(False)`.
  18. 1563 always: `SET_VELOCITY_LIMIT` back to `bak_acc` (current `square_corner_velocity`).
  19. 1566 always: `M104 S0` (extruder heater off).
  No homing check of its own (the two `G28 Z` precede probing; X/Y homing is not checked; stock
  `probe._probe` refuses only when `z` is unhomed). Exceptions skip 1558-1566 (no `try`):
  `isCalibrateFlg` stays `True`, `suspended_det_status` may stay `True`, limits not restored.
- **G-code emitted:** `G28 Z`, `BED_MESH_CLEAR`, `BOX_GO_TO_EXTRUDE_POS`, `M106 S0`,
  `M106 P2 S0`, `BOX_NOZZLE_CLEAN`, `G28 Z`, `SET_LIMITS`, the `G1 ...` moves above (via
  `gcode_move`), `SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f`, `M104 S0`. Each logged as `print_msg('GCODE', ..)` by `run_script_from_command`.
- **Logs:** `logging.info('[PRTOUCH_PLATFORM_DET] ZMAX_DIST is %s', ..)`; `logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed is %s prozs_slot is %s', ..)`; `logging.info('[PRTOUCH_PLATFORM_DET] prozs_bed_idxs is %s prozs_slot_idxs is %s', ..)` (all logging-args form, not `%`); `print_msg('PRTOUCH_PLATFORM_DET', 'Detection status is %s' % ..)`; `print_msg('PRTOUCH_PLATFORM_DET', 'The platform board is %s ' % ..)`.
- **Unclear:** none beyond the spelling notes.
- objdump: `arm-none-eabi-objdump -d --start-address=0x17cb4 --stop-address=0x17d40 <so>` (FUN_00017cb4).
- **S** `cmd_PRTOUCH_PLATFORM_DET/{board_present, board_absent, undecided}`: `G28 Z`,
  `BED_MESH_CLEAR` (a mesh was active), `BOX_GO_TO_EXTRUDE_POS`, fans off, `BOX_NOZZLE_CLEAN`,
  `G28 Z`, `SET_LIMITS`; three probes on the pad at X 227/230/233 Y 355 (lifts 5.1, 5.11), then
  three at X 193/196/199 Y 355.5; `Detection status is True` and `The platform board is True `
  or `False ` from the two medians; `undecided` repeats both triples once and ends with status
  `False`; then `disturb_ctl(False)`, the limits restored, `M104 S0`; no mesh reload (issues).
- **Confidence:** high for calls and order, medium for the exact 1551/1554 spelling.

### `cmd_BED_MESH_CALIBRATE(self, gcmd)` - pw `0xf25e4`, impl `0xcdc1c`, lines 1727-1986

```
1727 <closure scope: self, phelper, cal_bst_probe_z>
1728 gcode_file = gcmd.get('GCODE_FILE', default=None)
1729 start_time = time.time()
1730 reactor = self.printer.get_reactor()
1731 eventtime = reactor.monotonic()
1732 chamber_temp_list = []
1733 self.g29_stat = True
1734 self.bak_zacc = [self.toolhead.get_max_accel(), self.toolhead.get_max_accel_to_decel(), self.toolhead.get_max_velocity_only(), self.toolhead.square_corner_velocity,
1735                  self.toolhead.kin.get_max_z_velocity(), self.toolhead.kin.get_max_z_accel()]
1736 cfg_printer = self.config.getsection('printer')
1737 self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
1739     cfg_printer.getfloat('max_accel', default=self.toolhead.get_max_accel()),
1740     cfg_printer.getfloat('max_accel_to_decel', default=self.toolhead.get_max_accel_to_decel()),
1741     cfg_printer.getfloat('max_velocity', default=self.toolhead.get_max_velocity_only()),
1742     cfg_printer.getfloat('square_corner_velocity', default=self.toolhead.square_corner_velocity)))
1743 self.toolhead.kin.set_max_z_accel(self.tri_zacc)
1744 self.toolhead.kin.set_max_z_velocity(cfg_printer.getfloat('max_z_velocity', default=self.toolhead.kin.get_max_z_velocity()))
1746 probe = self.printer.lookup_object('probe', None)
1747 phelper = self.bed_mesh.bmc.probe_helper
1752 if self.bed_mesh.get_mesh() is not None:
1753     src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
1754     pos_pots = list(phelper.probe_points)
1755     exist_points = len(src_matx) * len(src_matx[0])
1756     config_points = len(pos_pots)
1757     self.gcode.respond_info('exist_points[%d], config_points[%d]' % (exist_points, config_points))
1759 def cal_bst_probe_z(add_pos=None, cal_pos=None): ...          # below
1762 def probe_abnormal_retry(pos_x, pos_y): ...                   # below
1787 def get_regional_cal_data(gcode_file): ...                    # below
1832 self.disturb_ctl(True)
1833 self.isCalibrateFlg = True
1834 regional_prtouch_switch = self.regional_prtouch_switch
1835 x_cnt, y_cnt = bed_mesh.parse_config_pair(self.config.getsection('bed_mesh'), 'probe_count', 3, minval=3)
1836 if gcode_file is not None and self.bed_mesh.get_mesh() is not None:
1837     start_x, start_y, end_x, end_y, re_cnt, pos_pots, reg_pos_matx = get_regional_cal_data(gcode_file)
1838     if 0 <= self.reg_prtouch_percentage <= 1 and re_cnt >= len(pos_pots) * self.reg_prtouch_percentage:
(1839)       regional_prtouch_switch = False
1840 if gcode_file is not None and self.bed_mesh.get_mesh() is not None and exist_points == config_points and regional_prtouch_switch is True:
1843     old_mesh = self.bed_mesh.get_mesh()
1844     self.bed_mesh.set_mesh(None)
1855     self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], phelper.speed)
1857     if self.high_low_temp_leveling and self.heater_bed.target_temp < 80:
1858         for x in range(start_x, end_x + 1):
1859             for y in (range(start_y, end_y + 1) if x % 2 == 0 else range(end_y, start_y - 1, -1)):
1860                 self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
1861                 src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
(1862)   else:
1864         for y in range(start_y, end_y + 1):
1866             y_range = range(start_x, end_x + 1) if y % 2 == 0 else range(end_x, start_x - 1, -1)
1867             for x in y_range:
1868                 self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
1869                 src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
1872     self.gcode_move(self.toolhead.get_position()[:2] + [self.def_hmvz], phelper.speed)
1874     for y in range(len(reg_pos_matx)):
1875         for x in range(len(reg_pos_matx[-1]) - 1, -1, -1):
1876             if (y == 0 and reg_pos_matx[y][x][0] <= 150) or (x == 0 and reg_pos_matx[y][x][1] <= 150):
1877                 self.gcode_move(reg_pos_matx[y][x][:2], phelper.speed)
1878                 src_matx[y][x] = probe_abnormal_retry(reg_pos_matx[y][x][0], reg_pos_matx[y][x][1])
1881     reg_src_matx = self.probe_outlier_check(src_matx)
1883     logging.info('[BED_MESH_FALL_COMP] self.heater_bed.target_temp is %s', self.heater_bed.target_temp)
1884     if self.heater_bed.target_temp > 80:
1885         logging.info('[BED_MESH_FALL_COMP] use comp mesh !!!')
1886         for value, func in ((self.fall_comp_diagonal_value, self.bed_mesh_fall_comp_diagonal),
1888                             (self.fall_comp_axis_value, self.bed_mesh_fall_comp_axis)):
1890             if value:
1891                 reg_src_matx = func(reg_src_matx, value)
1893     logging.info('Region Levelling is over !!!')
1894     self.bed_mesh.set_mesh(old_mesh)
1895     self.bed_mesh.z_mesh.build_mesh(reg_src_matx)
1896     self.bed_mesh.set_mesh(self.bed_mesh.z_mesh)
(1897) else:
1899     profile_name = gcmd.get('PROFILE', 'default')
1900     self.bed_mesh.bmc._profile_name = profile_name
1901     if not profile_name.strip():
1902         raise gcmd.error("Value for parameter 'PROFILE' must be specified")
1903     self.bed_mesh.set_mesh(None)
1904     self.bed_mesh.bmc.update_config(gcmd)
1905     self.phelper.results = []
1906     manual_probe.verify_no_manual_probe(self.printer)
1907     if x_cnt != y_cnt or x_cnt % 2 == 0:
1908         raise self.printer.command_error(str('错误: 由于已修改调平路径方式由S型, 改为螺旋线型, 故[bed_mesh] probe_count: x, y中, 必须x=y, x与y必须是奇数。'))
(1909)   x = y = dx = 0; dy = -1
1910     points = []
1911     for n in range(max(x_cnt, y_cnt) ** 2):
1912         if abs(x) <= x_cnt // 2 and abs(y) <= y_cnt // 2:
1913             points.append((x + math.floor(x_cnt / 2), y + math.floor(y_cnt / 2)))
1914         if x == y or (x < 0 and x == -y) or (x > 0 and x == 1 - y):
1915             dx, dy = -dy, dx
1916         x, y = x + dx, y + dy
1919     pos_pots = list(phelper.probe_points)
1920     pos_matx = [pos_pots[i:i + x_cnt][::1 if math.floor(i / x_cnt) % 2 == 0 else -1] for i in range(0, len(pos_pots), x_cnt)]
1921     src_matx = [[list(v) + [0] for v in line] for line in pos_matx]
1923     self.probe.multi_probe_begin()
1924     for idx_pt, pt in enumerate(points):
1925         pro_pos = src_matx[pt[0]][pt[1]]
1926         bst_z = cal_bst_probe_z(pro_pos[:2], ...)
1927         self.gcode_move(pro_pos[:2] + [bst_z], self.rdy_sped)
1928         src_matx[pt[0]][pt[1]][2] = probe_abnormal_retry(pro_pos[0], pro_pos[1])
1929         cal_bst_probe_z(..., src_matx[pt[0]][pt[1]])
1931     self.g28_temp = self.heater.smoothed_temp
1933     if self.enable_bedmesh_offset:
1934         bed_mesh_center_point = src_matx[math.floor(x_cnt / 2)][math.floor(y_cnt / 2)]
1935         src_matx = [[v[:2] + [v[2] - bed_mesh_center_point[2]] for v in line] for line in src_matx]
1936         self.print_msg('G29_PROBE', msg='bed_mesh_center_point=%s' % str(bed_mesh_center_point))
1937     self.phelper.results = [v for idx, line in enumerate(src_matx) for v in line[::1 if idx % 2 == 0 else -1]]
1938     self.toolhead.get_last_move_time()
1939     self.phelper.finalize_callback(self.phelper.probe_offsets, self.phelper.results)
1940     self.probe.multi_probe_end()
1941     logging.info('Entire Levelling is over !!!')
1942     if self.enable_bedmesh_offset:
1943         self.prec_get_zeor_z()
1945 self.isCalibrateFlg = False
1946 self.disturb_ctl(False)
1948 self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f' % (
1949     self.bak_zacc[0], self.bak_zacc[1], self.bak_zacc[2], self.bak_zacc[3]))
1950 self.toolhead.kin.set_max_z_velocity(self.bak_zacc[4])
1951 self.toolhead.kin.set_max_z_accel(self.bak_zacc[5])
1953 if self.bed_mesh.get_mesh() is not None:
1956     self.bed_mesh.get_mesh().set_z_temp_compensation_callbak(self.get_z_now_comp)
1958 if self.lst_mesh is not None:
(1959)   msg_lst, msg_new, msg_err = '\nLast Probed_matrix:\n', 'Now Probed_matrix:\n', 'Now - Last : \n'
1960     for line_lst, line_new in zip(self.lst_mesh, self.bed_mesh.get_mesh().probed_matrix):
1961         for x_lst, x_new in zip(line_lst, line_new):
1962             msg_lst, msg_new, msg_err = msg_lst + ('\t' + self.str_round(x_lst, 2)), msg_new + ('\t' + self.str_round(x_new, 2)), msg_err + ('\t' + self.str_round(x_new - x_lst, 2))
1963         msg_lst, msg_new, msg_err = msg_lst + '\n', msg_new + '\n', msg_err + '\n'
1964     self.print_msg('BED_MESH_VALS', msg_lst + '\n' + msg_new + '\n' + msg_err + '\n')
(1965) else:
1966     self.run_script_from_command('BED_MESH_OUTPUT')
1968 self.lst_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
1969 end_time = time.time()
1970 src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
1971 self.print_msg('G29_TIME', 'Execution time: %.3f seconds, Time spent at each point: %.3s' % (end_time - start_time, (end_time - start_time) / (len(src_matx) * len(src_matx[0]))), True)
1974 if self.chamber_temp is not None:
1975     chamber_temp_now = self.chamber_temp.get_temp(eventtime)
1976     chamber_temp_list.append(chamber_temp_now[0])
1977 self.gcode_move(self.toolhead.get_position()[:2] + [10], phelper.lift_speed)
1978 self.gcode_move(self.pos_home[:2], phelper.speed)
1979 vsd = self.printer.lookup_object('virtual_sdcard')
1980 vsd.bed_mesh_calibate_state = True
1982 if self.chamber_temp is not None:
1983     chamber_temp_now = self.chamber_temp.get_temp(eventtime)
1984     chamber_temp_list.append(chamber_temp_now[0])
1985     self.start_print_temp = statistics.median(chamber_temp_list)
1986     logging.info('chamber_temp_now is %s, self.start_print_temp is %s', chamber_temp_list, self.start_print_temp)
```

D bullets (all `D cmd_BED_MESH_CALIBRATE@000cdc1c` unless named):

- py 1727: `FUN_00017ffc(DAT_0014cc74, DAT_0014d10c, 0)` allocates the closure scope (identified as
  the scope type's `tp_new`, *inference*: only `PyObject_GC_Track` callees, objdump); scope `+0x10`
  = `self`, `+0xc` = `phelper` (stored at py 1747), `+8` = `cal_bst_probe_z`.
- py 1728: kwargs `{'default': None}`, `tuple_0014d228 = ('GCODE_FILE',)`.
- py 1734-1735: `PyList_New(6)`; elements in call order max_accel, accel_to_decel,
  velocity_only, `square_corner_velocity` (attribute), `kin.get_max_z_velocity()`,
  `kin.get_max_z_accel()`; restore order at 1948-1951 confirms the index meaning.
- py 1737-1742: `tuple_0014d188/190/198/1a0 = ('max_accel',)`, `('max_accel_to_decel',)`,
  `('max_velocity',)`, `('square_corner_velocity',)`; `PyTuple_New(4)` then
  `PyUnicode_Format(k_SET_VELOCITY_LIMIT_..)` reported at 1739; the call reports 1737.
- py 1743: `kin.set_max_z_accel(self.tri_zacc)` (`prth_tri_zacc`, stock board 1000, `init.txt`
  default 25.0). py 1744: `tuple_0014d1a8 = ('max_z_velocity',)`.
- py 1746: `tuple_0014d084 = ('probe', None)`; result never read (the method uses `self.probe`).
- py 1752: `GetAttrStr(self, n_bed_mesh).get_mesh()` compared with `&_Py_NoneStruct`; `None`
  skips straight to 1759 with the 1753-1756 locals unset.
- py 1755-1756: `PyLong_FromSsize_t(iVar18 * size)` at 1757: `exist_points` and `config_points`
  are C-typed (Cython-inferred `Py_ssize_t`); 1840 compares them as C ints. Names: unbound-local
  checks name the list at 1753 `src_matx` (string `0x13385b` at 1869/1878/1881) and `pos_pots`
  (1837 reuses the 1754 slot); V lists `exist_points config_points src_matx pos_pots` in that
  order (Unclear 4).
- py 1759/1762/1787: `CyFunction_New(..cal_bst_probe_z.., DAT_0014d238)`, then
  `FUN_00017c78(func, tuple_0014d23c)` = `__Pyx_CyFunction_SetDefaultsTuple` (stores at `+0x4c`,
  objdump) with `tuple_0014d23c = (None, None)` (`PyTuple_Pack(2, ..)`, count authoritative;
  the pw's defaults are `Py_None` x2); `probe_abnormal_retry` (`DAT_0014d26c`) and
  `get_regional_cal_data` (`DAT_0014d2c4`) without defaults. The two nested functions with
  closure access are called directly through their impls (`..._probe_abnormal_retry(local_fc,
  a, b)`, `..._get_regional_cal_data(local_c4, gcode_file)`, `..._cal_bst_probe_z(scope+8)`).
- py 1835: module global `bed_mesh` (`GetModuleGlobalName(n_bed_mesh)`, the imported stock module,
  not `self.bed_mesh`); `PyTuple_New(3) = (section, 'probe_count', int_3)`, kwargs
  `{'minval': int_3}`; 2-tuple unpack into `x_cnt` (`local_4c` -> `local_108`) and `y_cnt`.
- py 1836-1840 control flow: right after 1835, `gcode_file == Py_None` jumps straight to 1899.
  Otherwise 1836 calls `get_mesh()`; `None` jumps to 1840; else 1837 unpacks a 7-tuple (wrong
  length raises at 1837). 1838: chained `RichCompare(int_0, pct, 1)` then `RichCompare(pct,
  int_1, 1)`; true -> `len(pos_pots)` (`TypeError` text if `None`, `PyErr_SetString(TypeError,
  0x1337ac)`) `* reg_prtouch_percentage`, `RichCompare(re_cnt, product, 5)` (`>=`); true ->
  `regional_prtouch_switch = Py_False`. 1840 calls `get_mesh()` again and tests `== Py_None`,
  `exist_points != config_points` (C), `regional_prtouch_switch != Py_True` (identity, i.e.
  `is True`); any -> 1899. Rendering 1836/1840 with a repeated `gcode_file is not None` is
  *inference* (GCC can thread the second test); the evaluated calls and their order are not.
- py 1855/1872: `PyObject_GetSlice(get_position(), 0, 2)` + `[def_hmvz]`; speed
  `GetAttrStr(scope+0xc, n_speed)` = `phelper.speed` (stock `ProbePointsHelper.speed`,
  `[bed_mesh] speed`, stock board 100).
- py 1857: `IsTrue(high_low_temp_leveling)` false -> 1864; true -> `RichCompare(heater_bed.target_temp, int_80, 0)` (`<`), false -> 1864.
- py 1858-1861: `range(start_x, end_x + 1)` (unbound checks `start_x` `0x133832`, `end_x`
  `0x13383a`); 1859 `FUN_0001d5b4(x, int_2)` = `x % 2` (`__Pyx_PyInt_RemainderObjC`, fallback
  `PyNumber_Remainder`, objdump) `== 0` -> `range(start_y, end_y + 1)` else `range(end_y,
  start_y - 1, int_m1)` (checks `end_y` `0x133848`, `start_y` `0x133840`); 1860
  `GetItem(GetItem(reg_pos_matx, y), x)[:2]`; 1861 `SetItem(GetItem(src_matx, y), x, result)`.
- py 1864-1869: mirror with rows outer; 1866 stores the range object (`y_range`, V), 1867
  iterates it. `range(end_x, start_x - 1, -1)` for odd `y`.
- py 1874-1878: `range(len(reg_pos_matx))`; `range(len(reg_pos_matx[-1]) - 1, int_m1, int_m1)`;
  1876 `FUN_00019ee4(y, int_0)` true -> `RichCompare(reg_pos_matx[y][x][0], int_150, 1)` true ->
  1877; otherwise `FUN_00019ee4(x, int_0)` true -> `RichCompare(..[1], int_150, 1)` true -> 1877;
  else next `x`.
- py 1881: `probe_outlier_check(src_matx)` result kept in a separate variable (`reg_src_matx`, V
  order: after `y_range`); 1886-1891 pass and reassign it; 1895 builds from it.
- py 1883-1885: logging-args form (2 args). 1884 `RichCompare(target_temp, int_80, 4)` (`>`),
  false -> 1893.
- py 1886-1891: `PyTuple_New(2)` x3 (tuple of two pairs); per pair unpack 2 (`None` ->
  `FUN_00016584` = `__Pyx_RaiseNoneNotIterableError`, `TypeError: 'NoneType' object is not
  iterable`, objdump; unreachable); `IsTrue(value)`; call `func(reg_src_matx, value)`.
- py 1894-1896: `set_mesh(old_mesh)`, `bed_mesh.z_mesh.build_mesh(reg_src_matx)` (the old ZMesh
  object, now active, is rebuilt in place), `set_mesh(bed_mesh.z_mesh)`; then `goto` 1945.
- py 1899: `PyObject_Call(gcmd.get, tuple_0014d2cc = ('PROFILE', 'default'))` (positional
  default). py 1900 `PyObject_SetAttr(bmc, n__profile_name, ..)`. py 1901 `IsTrue(strip())`
  false -> 1902 `Raise(gcmd.error(k_Value_for_parameter__PROFILE__must_be_specified))`.
- py 1905/1937/1938-1939: `GetAttrStr(self, n_phelper)` (`self.phelper`, set in `_build_config`
  to `bed_mesh.bmc.probe_helper`) while 1919/1855/1868/1877/1977/1978 use the
  local `phelper` (scope `+0xc`): same object (*inference*).
- py 1907: `RichCompare(x_cnt, y_cnt, 3)` (`!=`) true -> 1908; else `FUN_0001d5b4(x_cnt, int_2)`
  (`% 2`) then `FUN_00019ee4(.., int_0)` (`== 0`) true -> 1908. 1908:
  `PyObject_Call(&PyUnicode_Type, tuple_0014d2d4)` (`str(<message>)`, message in `_module.c`
  legend) then `printer.command_error(..)` raised.
- py 1909-1916 (spiral): constants `int_0` -> `x`, `y`, `dx`; `int_m1` -> `dy` (no line); 1910
  `PyList_New(0)` -> `points`; 1911 `max(..)` compare then `PyNumber_Power(.., int_2, None)`,
  `range(..)`; 1912 `abs` (`PyNumber_Absolute` / `FUN_00017a50` = negate-copy of a negative
  int via `_PyLong_Copy`, objdump) `RichCompare(.., FUN_0001d254(x_cnt, int_2), 1)` -
  `FUN_0001d254` = `__Pyx_PyInt_FloorDivideObjC` (`// N`, fallback `PyNumber_FloorDivide`,
  objdump); 1913 `math.floor(PyNumber_TrueDivide(x_cnt, int_2))` and same with `y_cnt`, tuple
  appended; 1914 `RichCompare(x, y, 2)`, `RichCompare(x, int_0, 0)` and `x == -y`
  (`PyNumber_Negative(y)`), `RichCompare(x, int_0, 4)` and `x == 1 - y` (`FUN_000cd9e4(int_1, y)`
  = `__Pyx_PyInt_SubtractCObj`, fallback `PyNumber_Subtract`, objdump); 1915
  `dx_new = -dy`, `dy_new = dx`; 1916 `x + dx`, `y + dy`. Loop var `n` (V) never read.
- py 1920: `range(int_0, len(pos_pots), x_cnt)`; slice bounds via `FUN_00017788`
  (`__Pyx_PyIndex_AsSsize_t`, `PyNumber_Index`/`PyLong_AsSsize_t`, objdump) and
  `FUN_00017cb4` (list slice); `math.floor(i / x_cnt) % 2 == 0` -> `PySlice_New(None, None,
  int_1)` else `int_m1`. Comprehension target `i` (V tail).
- py 1921: inner `PySequence_List(v) + [int_0]` (`PyList_New(1)` with `int_0`); result is the
  matrix 1925-1937 read and write, stored to `local_e4` (`src_matx`, *inference* on the name).
- py 1923: `self.probe.multi_probe_begin()` (`GetAttrStr(self, n_probe)`).
- py 1924: list `points` iterated with a Python counter from `int_0` (`idx_pt`, never read).
- py 1925: `GetItem(GetItem(src_matx, pt[0]), pt[1])` -> `pro_pos` (row index from the spiral
  `x`, column from the spiral `y`).
- py 1926/1929: `PyObject_GetSlice(pro_pos, 0, 2)` (1926) and `GetItem(GetItem(src_matx, pt[0]),
  pt[1])` (1929) are evaluated, then `PRTouchEndstopWrapper_cmd_BED_MESH_CALIBRATE_cal_bst_probe_z(scope+8)`:
  GCC dropped the unused `add_pos`/`cal_pos` parameters, so the argument list is not visible
  (Unclear 3). 1926's result is the `bst_z` used at 1927; 1929's result is dropped.
- py 1927: `pro_pos[:2] + [bst_z]`, speed `self.rdy_sped` (`[bed_mesh] speed`, `init.txt` 100).
- py 1928: `FUN_0001d850(GetItem(GetItem(src_matx, pt[0]), pt[1]), 2, result, 0, 0)` =
  `__Pyx_SetItemInt_Fast(o, 2, v)` (`o[2] = v`, *inference* from arguments and use).
- py 1931: `SetAttrStr(self, n_g28_temp, heater.smoothed_temp)`.
- py 1933-1936: `IsTrue(enable_bedmesh_offset)` (`init.txt` default `False`); 1934 two
  `math.floor(TrueDivide(.., int_2))` indices (x_cnt, y_cnt); 1935 inner
  `GetSlice(v, 0, 2) + [v[2] - center[2]]`, result replaces `src_matx` (`local_e4 =
  local_5c`); 1936 `PyObject_Call(print_msg, tuple_0014d2dc = ('G29_PROBE',), {'msg': '..' %
  str(center)})` (keyword `msg`).
- py 1937: enumerate counter from `int_0`; `idx % 2 == 0` -> slice step `int_1` else `int_m1`;
  flattened with `ListComp_Append`; targets `idx`, `line` and `v`.
- py 1939: `finalize_callback(probe_offsets, results)` (2 positional, `local_148 = 1` bound-method path);
  stock `BedMeshCalibrate.probe_finalize(offsets, positions)` (`bed_mesh.py:681-798`).
- py 1942-1943: `IsTrue(enable_bedmesh_offset)` true -> `prec_get_zeor_z()` (no args, default
  `max_try=5`).
- py 1948-1951: `GetItemInt_Fast(bak_zacc, 0..5)`; `PyTuple_New(4)` + `PyUnicode_Format`.
- py 1953-1956: `get_mesh() == Py_None` -> 1958; else `get_mesh().set_z_temp_compensation_callbak(self.get_z_now_comp)`.
- py 1958-1966: `lst_mesh == Py_None` -> 1966 `BED_MESH_OUTPUT` (`iVar18 = 71999` = c-line of
  py 1966 block) then 1968; not `None` -> 1960-1964 then `goto` 1968. 1960 `zip(self.lst_mesh,
  get_mesh().probed_matrix)`, 2-unpack; 1961 `zip(line_lst, line_new)`, 2-unpack. 1962:
  `self.str_round(x, int_2)` (2 args, `n=2`), `PyNumber_Add(k__t, ..)` then
  `PyNumber_Add(acc, ..)` (plain add, not in-place) for each of the three accumulators
  (`local_12c`, `local_11c`, `local_120` = `k__nLast_Probed_matrix__n`, `k_Now_Probed_matrix__n`,
  `k_Now___Last____n`); 1963 three `PyNumber_Add(acc, k__n)`; 1964 five `PyNumber_Add`, then
  `print_msg('BED_MESH_VALS', ..)` (2 args). Tuple-assignment spelling *inference* (Unclear 5).
- py 1970: `PySequence_List(bed_mesh.z_mesh.get_probed_matrix())` into the slot freed at exit
  together with `local_158` (`local_98 = local_158` in the epilogue): `src_matx` (*inference*).
- py 1971: `PyNumber_Subtract(end_time, start_time)` twice; `len(m) * len(m[0])` C product;
  `PyNumber_TrueDivide`; `PyUnicode_Format(k_Execution_time..)`; `print_msg('G29_TIME', msg, True)`
  (3rd arg `&_Py_TrueStruct`; first arg read through a decompiler alias, `n_G29_TIME` in legend).
- py 1974/1982: `chamber_temp == Py_None` tests (`self.chamber_temp`, `_build_config`:
  `temperature_sensor chamber_temp` object or `None`). 1975/1983 `get_temp(eventtime)` with the
  1731 `eventtime` (stale by now); `[0]` appended.
- py 1977: `get_position()[:2] + [int_10]`, speed `phelper.lift_speed` (scope `+0xc`).
- py 1978: `GetSlice(self.pos_home, 0, 2)`, speed `phelper.speed`.
- py 1979-1980: `printer.lookup_object('virtual_sdcard')` (1 arg, raises if absent);
  `SetAttrStr(vsd, n_bed_mesh_calibate_state, Py_True)`.
- py 1985-1986: `statistics.median(chamber_temp_list)` -> `start_print_temp`; logging-args form
  with `chamber_temp_list` (the list, not the last reading) and `self.start_print_temp`.
- Unbound-local guards: `FUN_00016758(name)` = `__Pyx_RaiseUnboundLocalError` (`PyErr_Format(
  PyExc_UnboundLocalError, "local variable '%s' referenced before assignment", name)`, objdump +
  `readelf -rW` GOT `0x144ff8`); names at `0x133832 start_x`, `0x13383a end_x`, `0x133840 start_y`,
  `0x133848 end_y`, `0x13384e reg_pos_matx`, `0x13385b src_matx` (`objdump -s`). They guard the
  regional block, which only runs after 1837 assigned them, so they cannot fire there.

**Branches:**

- 1752 a mesh is loaded -> compute and print point counts (needed for the 1840 test).
- 1836 `GCODE_FILE` given and a mesh loaded -> parse the file region (1837). A missing/odd file
  raises out of `get_regional_cal_data` (check_reise) before any probing.
- 1838 `0 <= reg_prtouch_percentage <= 1` (stock default `-1`: false; owner cfg 0.8) and
  `re_cnt >= len(pos_pots) * pct` -> force the full mesh.
- 1840 regional path only if `GCODE_FILE` given, mesh still loaded, existing mesh point count ==
  configured point count, and `regional_prtouch_switch is True` (config `regional_prtouch_switch`,
  default `True`, and not cleared at 1839). Else the full path (1899).
- 1857 `high_low_temp_leveling` (stock board `True`) and bed target `< 80` -> column-major
  serpentine (x outer); else row-major serpentine (y outer). Target exactly 80 -> row-major.
- 1876 always-extra edge probes: row 0 points with X <= 150 and column 0 points with Y <= 150 are
  probed again (overwriting the region values for those cells; outside the region they replace the
  old mesh values).
- 1884 bed target `> 80` -> apply fall compensation; 1890 each list applied only if non-empty
  (`fall_comp_*_value` are `getlist` string lists or `None`; stock board sets both).
- 1901 empty/whitespace `PROFILE` -> `gcmd.error` after limits and flags were already changed.
- 1907 `x_cnt != y_cnt` or `x_cnt` even (config `probe_count`) -> `command_error` (same).
- 1912 spiral cell inside the grid -> appended; 1914 corner of the spiral -> turn.
- 1933/1942 `enable_bedmesh_offset` (default `False`) -> centre-relative mesh and
  `prec_get_zeor_z()`.
- 1953 mesh present -> install temp-compensation callback.
- 1958 previous mesh remembered -> print the difference table; else `BED_MESH_OUTPUT`.
- 1974/1982 chamber sensor present -> sample twice and set `start_print_temp`.

**Edges:**

- No `try`/`finally`: any raise after 1737 (PROFILE error 1902, probe_count error 1908,
  `get_regional_cal_data`'s `check_reise`, a probe failure, `probe_finalize` errors) leaves the
  1737/1743/1744 limits, `isCalibrateFlg = True`, `g29_stat` and `disturb_ctl(True)` in place
  (`check_reise` itself calls `disturb_ctl(False)`).
- `x_cnt`, `y_cnt` come from the config's `probe_count`, not from a `PROBE_COUNT=` G-code
  parameter; `update_config(gcmd)` (1904) regenerates `phelper.probe_points` from G-code
  parameters, so a `PROBE_COUNT` different from the config misaligns 1920 (slicing by config
  `x_cnt`) with the stock points, and `probe_finalize` may then raise
  (`bed_mesh: invalid x-axis table length` etc.).
- `MESH_MIN`/`MESH_MAX`/`ALGORITHM` G-code parameters are honoured via `update_config`;
  `METHOD`, `WAITTIME` of stock `start_probe` are ignored (no `start_probe` call).
- 1937 rebuilds `results` in stock zig-zag order (odd rows reversed), matching
  `phelper.probe_points` order for `probe_finalize`'s `point mismatch` check (stock
  `_generate_points`, `bed_mesh.py:404-421`).
- Regional path skips `PROFILE` handling, `save_profile`, `multi_probe_begin/end` and the stock
  `Mesh Bed Leveling Complete` message; the rebuilt mesh lives only in memory.
- 1876's `150` is a literal (no config).
- `self.pos_home` is set by `_handle_home_rails_end`; `None` (never homed through it)
  -> `TypeError` at 1978.
- `'%.3s' % float` prints the first three characters of `str(value)` (e.g. `'0.6'`), stock quirk
  in the 1971 message.
- 1971 divides by `len(m) * len(m[0])`: an empty probed matrix raises before the division
  (`IndexError`).
- Probes at regional points can leave the nozzle at `probe_z + g2x_ahig` (see
  `probe_abnormal_retry` edges) before the next XY-only move (1860/1868/1877).

**Calls out:** `gcmd.get` x2; `gcmd.error`; `time.time` x2; `self.printer.get_reactor().monotonic()`;
`self.toolhead.get_max_accel` (x2), `.get_max_accel_to_decel` (x2), `.get_max_velocity_only` (x2),
`.square_corner_velocity` (x2), `.kin.get_max_z_velocity` (x2), `.kin.get_max_z_accel`,
`.kin.set_max_z_accel` x2, `.kin.set_max_z_velocity` x2, `.get_position` x3-4,
`.get_last_move_time`; `self.config.getsection('printer'|'bed_mesh')`; `cfg_printer.getfloat` x5;
`self.run_script_from_command` x2-3; `self.printer.lookup_object('probe', None)`,
`('virtual_sdcard')`; `self.bed_mesh.get_mesh` (4-7 times), `.z_mesh.get_probed_matrix` x2,
`.set_mesh` x1-3, `.z_mesh.build_mesh`, `.bmc.update_config(gcmd)`; `phelper.probe_points`;
`self.gcode.respond_info`; `self.disturb_ctl(True|False)`; `bed_mesh.parse_config_pair`;
`get_regional_cal_data(gcode_file)`; `probe_abnormal_retry(x, y)` per point;
`cal_bst_probe_z(..)` x2 per point; `self.gcode_move(..)`; `self.probe_outlier_check(src_matx)`;
`self.bed_mesh_fall_comp_diagonal`, `self.bed_mesh_fall_comp_axis`;
`manual_probe.verify_no_manual_probe(self.printer)`; `self.printer.command_error`;
`math.floor`; `self.probe.multi_probe_begin()`, `.multi_probe_end()`;
`self.phelper.finalize_callback(self.phelper.probe_offsets, self.phelper.results)`;
`self.print_msg`; `self.prec_get_zeor_z()`; `.set_z_temp_compensation_callbak(self.get_z_now_comp)`;
`self.str_round(x, 2)`; `self.chamber_temp.get_temp(eventtime)` x2; `statistics.median`;
`logging.info`.

**MCU traffic:** none directly (probes through PrinterProbe; see the opening of this group).

**WALL:**

1. 1737 always: `SET_VELOCITY_LIMIT` to the `[printer]` config values (raises accel/velocity back
   to config if something lowered them).
2. 1743 always: `kin.set_max_z_accel(self.tri_zacc)` (stock board 1000).
3. 1744 always: `kin.set_max_z_velocity(config max_z_velocity)`.
4. 1832 always: `disturb_ctl(True)` (fans/turbulence control).
5. 1844 regional: `bed_mesh.set_mesh(None)` (mesh off during probing).
6. 1855 regional: `G1 X Y Z<def_hmvz> F<phelper.speed*60>` (Z from `[bed_mesh] horizontal_move_z`, default 5).
7. 1860/1868 regional, per region point: XY-only `G1` to the point at the current Z.
8. 1861/1869 regional, per region point: `probe_abnormal_retry` (1-5 `PROBE`s + lifts).
9. 1872 regional: `G1 X Y Z<def_hmvz>`.
10. 1877 regional, per edge point (1876): XY-only `G1`.
11. 1878 regional, per edge point: `probe_abnormal_retry`.
12. 1894 regional: `set_mesh(old_mesh)`.
13. 1895 regional: `build_mesh(reg_src_matx)` on the active mesh object (new Z map in effect).
14. 1896 regional: `set_mesh(z_mesh)` (fade/splitter re-init).
15. 1903 full: `bed_mesh.set_mesh(None)`.
16. 1904 full: `bmc.update_config(gcmd)` (regenerates probe points from G-code parameters).
17. 1923 full: `probe.multi_probe_begin()`.
18. 1927 full, per point (spiral order): `G1 X Y Z<def_hmvz_quick> F<rdy_sped*60>`.
19. 1928 full, per point: `probe_abnormal_retry`.
20. 1939 full: stock `probe_finalize` -> `ZMesh.build_mesh`, `bedmesh.set_mesh(z_mesh)`,
    `save_profile(_profile_name)` (configfile memory).
21. 1940 full: `probe.multi_probe_end()` -> the outlier check, `build_mesh`,
    `set_mesh`, `save_profile('default')`.
22. 1943 full and `enable_bedmesh_offset`: `prec_get_zeor_z()` (probing moves).
23. 1946 always (both paths): `disturb_ctl(False)`.
24. 1948 always: `SET_VELOCITY_LIMIT` back to `bak_zacc[0..3]`.
25. 1950 always: `kin.set_max_z_velocity(bak_zacc[4])`.
26. 1951 always: `kin.set_max_z_accel(bak_zacc[5])`.
27. 1956 mesh present: `set_z_temp_compensation_callbak(self.get_z_now_comp)` (Z offset on every
    meshed move from `now_comp`).
28. 1977 always: `G1 X Y Z10 F<phelper.lift_speed*60>`.
29. 1978 always: `G1 X<pos_home[0]> Y<pos_home[1]> F<phelper.speed*60>`.
30. 1980 always: `virtual_sdcard.bed_mesh_calibate_state = True` (suppresses the next forced
    leveling at print start, `virtual_sdcard.py:544`).
No homing or `homed_axes` check in this method; stock `probe._probe` refuses only when `z` is
not homed (`key96`).

**G-code emitted:** `SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f` (1737 with config values, 1948 with `bak_zacc`); `G1 ...` via `gcode_move` (1855, 1860, 1868, 1872, 1877, 1927, 1977, 1978, plus the nested functions); `BED_MESH_OUTPUT` (1966, no previous mesh); `PROBE` commands are built with `create_gcode_command` and run through `run_probe` (not via the dispatcher). Each `run_script_from_command` logs `print_msg('GCODE', ..)`. `respond_info('exist_points[%d], config_points[%d]' % ..)` (1757).

**Logs:** `logging.info('[BED_MESH_FALL_COMP] self.heater_bed.target_temp is %s', ..)` (1883); `logging.info('[BED_MESH_FALL_COMP] use comp mesh !!!')` (1885); `logging.info('Region Levelling is over !!!')` (1893); `print_msg('G29_PROBE', msg='bed_mesh_center_point=%s' % ..)` (1936); `logging.info('Entire Levelling is over !!!')` (1941); `print_msg('BED_MESH_VALS', ..)` (1964); `print_msg('G29_TIME', 'Execution time: %.3f seconds, Time spent at each point: %.3s' % .., True)` (1971, forced to the console); `logging.info('chamber_temp_now is %s, self.start_print_temp is %s', ..)` (1986).

**Unclear:**

1. 1911 `RichCompare(local_108, local_108, 4)`: both operands decompile to the `x_cnt` slot, so
   `max(x_cnt, y_cnt)` vs `max(x_cnt, x_cnt)` is not settled; same for the second `// 2` at 1912
   (`FUN_0001d254(local_108, 2)` twice) while 1913/1934 clearly use `y_cnt` for the second index.
   No behavioural difference after the 1907 check (`x_cnt == y_cnt`), so not observable.
2. 1909 constant layout (`x = y = dx = 0; dy = -1` vs several lines): no line reported; values
   settled (`int_0`, `int_m1`).
3. 1926/1929 `cal_bst_probe_z` argument lists: GCC removed the unused parameters; D shows only the
   evaluated `pro_pos[:2]` (1926) and `src_matx[pt[0]][pt[1]]` (1929). Whether 1929's result is
   assigned (e.g. to `bst_z`) is not visible (no later read either way). No runtime effect
   (returns `def_hmvz_quick`).
4. Names at 1753-1756: D types settle `src_matx`/`pos_pots` (objects) vs `exist_points`/
   `config_points` (C ints). V lists `exist_points config_points src_matx pos_pots`, and Cython
   0.29.21 orders inferred C locals by first binding too (C generated from a test function), so
   stock binds or declares both before 1752, on lines 1748-1751 that carry no marker and no store
   on the path D shows. The form is not settled: an `int` annotation would make them objects in
   that Cython (tested), against D, and a C constant store can be moved by GCC. Not observable:
   1840 reads them only after `get_mesh() is not None`, the 1752 test. Likewise V lists `y x`
   before 1858's `for x` (from 1845-1854, no markers, no code between 1844 and 1855) and `v`
   between 1911's `n` and 1920's `pos_matx` (1917-1918, no markers); the only form tested that
   declares a local and compiles to nothing is a bare annotation. The port binds none of them
   there.
5. 1962/1963 and the accumulator names: plain `PyNumber_Add` (not `InPlaceAdd`) suggests tuple
   assignment; `'\t' + str_round(..)` is evaluated before the add to the accumulator. Same text
   either way.
6. Comprehension targets at 1921/1935/1937: `line` (V tail `i line idx`) and `v`, the only V
   name left that fits; V lists `v` as a plain local (4), so the targets reuse it.
7. 1836/1840 exact source form (see D bullet); behaviour settled.
8. The per-probe `multi_probe_begin/end` interaction in the regional path (`g29_stat` cleared
   after the first probe, `disturb_ctl(True)` per later probe) is established from stock
   `probe.py:182-184`, `:208-209` and the two handlers' S cases; the regional scenarios stub the
   probe, so it is not driven end to end (not checked on a printer).

objdump / readelf used for this method:
`arm-none-eabi-objdump -d --start-address=0x16758 --stop-address=0x16790 <so>` (FUN_00016758);
`arm-none-eabi-objdump -s --start-address=0x1319f0 --stop-address=0x131a40 <so>` (its format);
`readelf -rW <so>` (GOT `0x144ff8` `PyExc_UnboundLocalError`, `0x144f74` `PyExc_TypeError`);
`arm-none-eabi-objdump -s --start-address=0x133800 --stop-address=0x133880 <so>` (unbound names);
`arm-none-eabi-objdump -d` over `0x1d5b4-0x1d850`, `0x1d254-0x1d5b4`, `0xcd9e4-0xcdc1c`,
`0x17788-0x17880`, `0x17cb4-0x17ea4`, `0x17ffc-0x18100`, `0x17c78-0x17cb4`, `0x16584-0x165b0`,
`0x17a50-0x17a8c` (PLT callees / mnemonics of the FUN_ helpers);
`arm-none-eabi-objdump -s --start-address=0x1318b0 --stop-address=0x1318e0 <so>` (FUN_00016584's
message). `-s` dumps a section, unlike `-d`.

**Confidence:** high for calls, order and results on the driven paths (S: full, regional and the
three error exits); the names at 1753-1756/1881/1970 and the 1911 operands rest on slot tracking
and are not observable.
- **S** `cmd_BED_MESH_CALIBRATE/*` (the board's `[printer]` limits, probes stubbed, `time` 1000 ->
  1004.5):
  - `full_3x3` / `gcode_file_no_mesh` (a file without a loaded mesh takes the full path): limits
    raised (`ACCEL=30000 ... VELOCITY=800`, Z accel 1000, Z velocity 30), `disturb_ctl(True)`,
    `_profile_name`, `set_mesh(None)`, `update_config`, `phelper.results = []`, the `ACCEPT`
    register/unregister, `probe.multi_probe_begin()`; nine points in the spiral from the centre
    (175,175) -> (175,345) -> (345,345) -> (345,175) -> (345,5) -> (175,5) -> (5,5) -> (5,175) ->
    (5,345); `phelper.results` in the zig-zag order, `finalize_callback((0, 0, 0), results)`,
    `multi_probe_end()`, `disturb_ctl(False)`, the limits restored, the Z-compensation callback
    on the mesh, `BED_MESH_OUTPUT`, `G29_TIME`, the lift to Z 10 and the centre,
    `virtual_sdcard.bed_mesh_calibate_state = True`. `full_3x3_chamber` also sets
    `start_print_temp` 31.0 from the chamber sensor.
  - `full_even_count` (`4,4`) raises the spiral-path error after `set_mesh(None)` and
    `full_empty_profile` (`PROFILE=" "`) raises `Value for parameter 'PROFILE' must be specified`;
    both leave `isCalibrateFlg` `True`, `on_turb` `True` and the fan at 0.6 (issues).
  - `regional` (file header `MINX=150.5 ... MAXY=220.25`, a loaded mesh): `GCODE_FILE` log
    `[START_X, START_Y, END_X, END_Y] = [0, 0, 2, 2], RE_CNT=9, PB_CNT=1`, `set_mesh(None)`, the
    nine points in column zig-zag order through `probe_abnormal_retry`, one extra probe at (5, 5)
    (1876's `<= 150` edge rule), `probe_outlier_check`, the old mesh set back, `build_mesh`,
    `set_mesh(z_mesh)` and **no** `save_profile` (issues); `regional_out_of_range` (header
    covering the whole bed) clamps to the same indices; `regional_missing_file` raises key763 with
    the `FileNotFoundError` text.
  - In every case `g29_stat` stays `True` because the probe is a stub: stock `run_probe`'s
    multi-probe end (`probe.py:208-209`) is what calls `multi_probe_end`.

#### `cal_bst_probe_z(add_pos=None, cal_pos=None)` (nested) - pw `0x1c440`, impl `0x1aba8`, lines 1759-1760

```
1760 return self.def_hmvz_quick
```

- **D** pw `@0001c440`: `local_20 = local_1c = &_Py_NoneStruct` before parsing (defaults
  `None`, `None`), keywords `add_pos`, `cal_pos`, max 2 positional; impl `@0001aba8` receives only
  the CyFunction (closure `self` at scope `+0x10`, `RaiseClosureNameError("self")` if unset);
  `GetAttrStr(self, n_def_hmvz_quick)` py 1760. Both parameters unused.
- **Branches:** none. **Calls out:** none. **MCU/WALL/G-code/Logs:** none.
- `def_hmvz_quick` = `[prtouch_v3] horizontal_move_z_quick`, default = `def_hmvz` (`init.txt`: 5).
- **S** through `cmd_BED_MESH_CALIBRATE/regional`: every lift after an agreeing probe goes to
  `def_hmvz_quick` (5).
- **Confidence:** high.

#### `probe_abnormal_retry(pos_x, pos_y)` (nested) - pw `0x50984`, impl `0x4e430`, lines 1762-1786

```
1763 prozs, self.pro_idxs = [], []
1764 for idx_tri, tri_pos in enumerate([[-0.25, 0.25], [0.25, 0.25], [0.25, -0.25], [-0.25, -0.25], [0, 0]]):
1765     gcode_cmd = self.gcode.create_gcode_command('PROBE', 'PROBE',
1766         {'PROBE_SPEED': '%.3f' % self.probe.speed,
1767          'LIFT_SPEED': '%.3f' % self.probe.lift_speed, 'SAMPLES': '1'})
1768     probe_z = self.probe.run_probe(gcode_cmd)[2]
1769     prozs.append(probe_z)
1771     can_brk = self.pro_idxs[-1][2] <= self.max_chps
1772     logging.info('probe_z is %f, can_brk is %s', probe_z, can_brk)
1773     up_pos = [pos_x + (0 if can_brk else tri_pos[0]),
1774               pos_y + (0 if can_brk else tri_pos[1])] + [cal_bst_probe_z() if can_brk else probe_z + self.g2x_ahig]
1775     self.gcode_move(up_pos, self.quick_lift_speed)
1776     if can_brk:
(1777)       break
1779 bst_z = prozs[min(range(len(self.pro_idxs)), key=lambda x: self.pro_idxs[x][2])]
1780 logging.info('pos_x = %f ,pos_y = %f, min_idx: %s bst_z(bst_z): %s', pos_x, pos_y,
1781              min(range(len(self.pro_idxs)), key=lambda x: self.pro_idxs[x][2]), bst_z)
1786 return round(bst_z, 3)
```

- **D** `@0004e430` py 1763: two `PyList_New(0)`; the first stays local (`prozs`), the second
  goes to `SetAttrStr(self, n_pro_idxs, ..)` (tuple-assignment spelling *inference*).
- **D** py 1764: `PyList_New(2)` x5 with `float__0_25`/`float_0_25`/`int_0` (read element by
  element), `PyList_New(5)`; counter `local_7c` from `int_0`; loop
  `while (local_50 != 5 && IsTrue(can_brk) == 0)` -> stops after the probe whose `can_brk` is true.
- **D** py 1766-1767: `PROBE_SPEED` from `probe.speed`, `LIFT_SPEED` from `probe.lift_speed`
  (unlike PLATFORM_DET), `SAMPLES` `'1'`.
- **D** py 1771: `RichCompare(self.pro_idxs[-1][2], self.max_chps, 1)` (`<=`).
- **D** py 1773-1774: three `IsTrue(can_brk)`; false arms `GetItemInt_Fast(tri_pos, 0|1)`, true
  arms `int_0`; third element: false -> `PyNumber_Add(probe_z, self.g2x_ahig)`, true ->
  `CallNoArg(scope+8)` (`cal_bst_probe_z()`, `RaiseClosureNameError("cal_bst_probe_z")` guard);
  `PyNumber_Add([x, y], [z])`.
- **D** py 1775: `gcode_move(up_pos, quick_lift_speed)` (2 args: `wait=True`).
- **D** py 1779: `range(len(self.pro_idxs))`, kwargs `{'key': CyFunction(lambda9)}`,
  `PyObject_Call(builtin_min, ..)`, `GetItem(prozs, ..)`. py 1780-1781: `logging.info` with 5
  args (logging form), `min(.., key=lambda10)` recomputed for the log.
- **D** py 1786: `PyObject_Call(builtin_round, (bst_z, int_3))`.
- **Branches:** 1771 `can_brk` (last probe's `pro_idxs[-1][2]` within `max_chps`) -> return to the
  point at `def_hmvz_quick` and stop; else move 0.25 mm diagonally (fifth try: back to the centre)
  at `probe_z + g2x_ahig` and probe again; at most 5 probes.
- **Edges:**
  - `max_chps` `None` (`init.txt` default, `prth_max_chps` unset) -> `int <= None` `TypeError` at
    1771 on the first probe (stock board sets `prth_max_chps: 8`).
  - `self.pro_idxs` empty after `run_probe` (`probe_finish` did not append) -> `IndexError` 1771.
  - `bst_z` index comes from `pro_idxs`, `prozs` has one entry per `run_probe`; if anything appends
    more than one `pro_idxs` entry per probe (nested re-probes in handlers), the index
    can point past `prozs` (`IndexError`) or at the wrong sample; nothing in this module appends
    twice per probe, so not driven.
  - Ties in `pro_idxs[i][2]`: stock `min` returns the first.
  - After 5 tries without `can_brk` the nozzle stays at `probe_z + g2x_ahig` (default 1 mm above
    the last contact) at the original XY; the next caller move may be XY-only (regional path).
- **Calls out:** `self.gcode.create_gcode_command('PROBE', 'PROBE', {..})`; `self.probe.run_probe(gcode_cmd)`; `self.gcode_move(up_pos, self.quick_lift_speed)`; `cal_bst_probe_z()`; `min(.., key=..)` x2; `round(bst_z, 3)`; `logging.info` x2.
- **MCU traffic:** none directly (each `run_probe` -> `probing_move`).
- **WALL:** (1) 1768, 1-5 times per call: `PROBE` (stock `probing_move` down to `stepper_z`
  `position_min`, `PROBE_SPEED` = `[prtouch_v3] speed`, stock board 5). (2) 1775 after each probe:
  `G1 X Y Z F<quick_lift_speed*60>` (stock board `quick_lift_speed: 100` -> F6000): to
  `def_hmvz_quick` when `can_brk`, else to `probe_z + g2x_ahig` offset by +-0.25 mm. Guard: none of
  its own; `run_probe` refuses with `Must home before probe` when `z` is unhomed.
- **G-code emitted:** the `G1` lifts via `gcode_move`.
- **Logs:** `logging.info('probe_z is %f, can_brk is %s', probe_z, can_brk)`; `logging.info('pos_x = %f ,pos_y = %f, min_idx: %s bst_z(bst_z): %s', pos_x, pos_y, <min idx>, bst_z)`.
- **S** through `cmd_BED_MESH_CALIBRATE/{regional, regional_out_of_range}`: per point the XY move,
  one probe that agrees (`bst_cnt` 1 with the board's `prth_max_chps` 8 and index 3), the lift to
  `def_hmvz_quick`.
- **Confidence:** high.

##### `lambda9` (in `probe_abnormal_retry`) - pw `0x1e680`, impl `0x1e590`, line 1779 / `lambda10` - pw `0x1e58c`, impl `0x1e49c`, line 1781

```
1779 lambda x: self.pro_idxs[x][2]
1781 lambda x: self.pro_idxs[x][2]
```

- **D** `@0001e590` / `@0001e49c`: closure `self` (`RaiseClosureNameError("self")`),
  `GetAttrStr(self, n_pro_idxs)`, `GetItem(.., param_2)`, `GetItemInt_Fast(.., 2)`. The parameter
  name is not in the binary (`x` is a placeholder). Used only as `min(..., key=...)`.
- **Branches/Calls/MCU/WALL/G-code/Logs:** none. **Confidence:** high.

#### `get_regional_cal_data(gcode_file)` (nested) - pw `0x4e42c`, impl `0x470c0`, lines 1787-1831

```
1788 vs = self.printer.lookup_object('virtual_sdcard', None)
1789 gcode_file = os.path.join(vs.sdcard_dirname, gcode_file)
(1790) try:
1791     with open(gcode_file, 'r') as f:
1792         min_range = list(self.bed_mesh.bmc.mesh_min)
1793         max_range = list(self.bed_mesh.bmc.mesh_max)
(1794)       while True:
1795             line = f.readline()
1796             if line == '' or line.startswith('G0') or line.startswith('G1'):
(1797)              break
1798             line = line.strip()
1799             min_range[0] = float(line.removeprefix('; MINX =').strip()) if line.startswith('; MINX =') else min_range[0]
1800             min_range[1] = float(line.removeprefix('; MINY =').strip()) if line.startswith('; MINY =') else min_range[1]
1801             max_range[0] = float(line.removeprefix('; MAXX =').strip()) if line.startswith('; MAXX =') else max_range[0]
1802             max_range[1] = float(line.removeprefix('; MAXY =').strip()) if line.startswith('; MAXY =') else max_range[1]
1805 except Exception as e:
1806     self.check_reise(True, 'BED_MESH_CALIBRATE', PR_ERR_CODE_REGION_G29, vals=[str(e)])
1810 check_min_range = list(self.bed_mesh.bmc.mesh_min)
1811 check_max_range = list(self.bed_mesh.bmc.mesh_max)
1812 if (min_range[0] < check_min_range[0] or max_range[0] > check_max_range[0] or min_range[0] >= max_range[0] or
1813         min_range[1] < check_min_range[1] or max_range[1] > check_max_range[1] or min_range[1] >= max_range[1]):
1814     self.gcode.respond_info('get the model XY maximum and minimum data exception')
(1815)   min_range = check_min_range
(1816)   max_range = check_max_range
1819 src_matx = list(self.bed_mesh.z_mesh.get_probed_matrix())
1820 pos_pots = list(phelper.probe_points)
1821 pos_matx = [pos_pots[i:i + len(src_matx[0])][::1 if math.floor(i / len(src_matx[0])) % 2 == 0 else -1] for i in range(0, len(pos_pots), len(src_matx[0]))]
1822 x_row, y_col = [<v>[0] for <v> in pos_matx[0]], [<v>[0][1] for <v> in pos_matx]
1823 start_x = max(0, [<i> for <i>, <v> in enumerate(x_row) if <v> >= min_range[0]][0] - 1)
1824 start_y = max(0, [<i> for <i>, <v> in enumerate(y_col) if <v> >= min_range[1]][0] - 1)
1825 end_x = ([<i> for <i>, <v> in enumerate(x_row) if <v> >= max_range[0]] + [len(pos_matx[0]) - 1])[0]
1826 end_y = ([<i> for <i>, <v> in enumerate(y_col) if <v> >= max_range[1]] + [len(pos_matx[0]) - 1])[0]
1827 re_cnt = (end_x - start_x + 1) * (end_y - start_y + 1)
1828 pb_cnt = 3 if re_cnt <= len(pos_pots) // 5 else (2 if re_cnt <= len(pos_pots) * 3 // 5 else 1)
1829 self.print_msg('GCODE_FILE', '[MINX, MINY, MAXX, MAXY] = [%.2f, %.2f, %.2f, %.2f], [START_X, START_Y, END_X, END_Y] = [%d, %d, %d, %d], RE_CNT=%d, PB_CNT=%d' % (
1830     min_range[0], min_range[1], max_range[0], max_range[1], start_x, start_y, end_x, end_y, re_cnt, pb_cnt))
1831 return start_x, start_y, end_x, end_y, re_cnt, pos_pots, pos_matx
```

- **D** `@000470c0` py 1788: `tuple_0014d08c = ('virtual_sdcard', None)`. py 1789:
  `os.path.join(vs.sdcard_dirname, param_2)` stored back over the argument.
- **D** py 1791: `ExceptionSave` before (outer `try`), `open(path, n_r)`, `LookupSpecial(__exit__,
  __enter__)`, second `ExceptionSave` (the `with`'s own). py 1792/1793 inside the `with`.
- **D** py 1795-1797: `while (true) { readline() }`; `PyUnicode_Equals(line, k_, 2)` (`== ''`)
  true -> `__exit__(None, None, None)` (`tuple_0014d1cc`); `startswith(n_G0)`, `startswith(n_G1)`
  true -> `LAB_0004e3cc` (leaves the loop and the `with`). Both run on the raw line (before 1798).
- **D** py 1799-1802: per prefix `startswith(k___MINX__ = '; MINX =')` etc.; true arm
  `removeprefix(..).strip()` then `float()` (`eq(type, &PyFloat_Type)` else `PyNumber_Float`);
  false arm `GetItemInt_List_Fast(min_range, 0)` (re-reads the old value); then
  `FUN_0001d850(min_range, 0, value, 1, 0)` (list `__Pyx_SetItemInt_Fast`). Hence the
  conditional-expression form, not an `if` statement.
- **D** py 1805: `ExceptionMatches(.., PyExc_Exception)`, `GetException`; py 1806:
  `check_reise(Py_True, n_BED_MESH_CALIBRATE, <global PR_ERR_CODE_REGION_G29>, vals=[str(e)])`
  (`PyTuple_New(3)`, kwargs `{n_vals: [str(value)]}`).
- **D** py 1812-1813: six `RichCompare`s in order `<`, `>`, `>=` on index 0, then `<`, `>`, `>=` on
  index 1, each true -> `LAB_00049938` (1814); unbound checks name `min_range` (`0x133045`) and
  `max_range` (`0x13304f`, `objdump -s`). After 1814 the locals are replaced (`local_8c = puVar10`,
  `local_84 = puVar9`, no line) then 1819; all-false also goes to 1819.
- **D** py 1821: slice via `FUN_00017788`/`FUN_00017cb4` with stride `len(src_matx[0])`, step from
  `math.floor(i / len(src_matx[0])) % 2 == 0`; range start `int_0` and stop `len(pos_pots)` by
  analogy with 1920 (*inference*, Unclear 2).
- **D** py 1822: first comprehension over `pos_matx[0]` taking `[0]`; second over `pos_matx` taking
  `[0][1]`.
- **D** py 1823-1824: enumerate counters, `RichCompare(v, min_range[0|1], 5)` (`>=`), `[0]`,
  `PyInt_SubtractObjC(.., 1)`, `RichCompare(x, PyLong_FromLong(0), 4)` -> `x` else `0` (inline
  `max(0, x)`).
- **D** py 1825-1826: `>=` against `max_range[0|1]`, `+ [len(pos_matx[0]) - 1]` (both use
  `pos_matx[0]`'s length, Unclear 3), `[0]`.
- **D** py 1828: `FUN_000162b4(len(pos_pots), 5)` and `FUN_000162b4(len(pos_pots) * 3, 5)` =
  C floor division (`sdiv`/`mls` with sign fix-up, objdump); `RichCompare(re_cnt, .., 1)` (`<=`);
  `uVar14` = 3 / 2 / 1 (C int, boxed at 1830).
- **D** py 1829: title `n_GCODE_FILE`, 10-tuple in the order shown.
- **D** py 1831: `PyTuple_New(7) = (start_x, start_y, end_x, end_y, re_cnt, pos_pots, pos_matx)`.
- **Branches:** 1796 EOF or first `G0`/`G1` line ends the header scan; 1799-1802 each prefix
  overrides one bound (last occurrence wins); 1805 any exception in 1791-1802 (missing file,
  non-float value, `vs is None` is outside: 1789 `AttributeError` propagates uncaught) ->
  `check_reise` raises `command_error` (`key763`, message gets `'Shutdown due to '` prefixed, once
  more per occurrence since the module dict is mutated); 1812 bounds outside the mesh area or
  inverted -> warn and use the whole mesh area; 1828 small/medium/large region.
- **What decides the probed region:** grid columns `start_x..end_x` and rows `start_y..end_y`
  (inclusive) of the configured probe grid (`pos_matx`, rebuilt from `phelper.probe_points` in
  zig-zag-corrected order). `start_*` = one column/row before the first grid line at or beyond the
  model's minimum (floored at 0); `end_*` = the first grid line at or beyond the model's maximum,
  else the last. Columns use `pos_matx[0]` X values, rows the first column's Y values.
- **Edges:** no column with X >= MINX (model beyond the grid) -> `IndexError` at 1823 (outside the
  `try`, propagates as a non-`CommandError` -> shutdown); same for 1824. `GCODE_FILE` is
  joined with `sdcard_dirname`; an absolute path replaces it (`os.path.join`). The header must
  precede the first `G0`/`G1`; slicers putting moves first lose the bounds (mesh bounds used).
  `removeprefix` needs Python 3.9 (stock interpreter 3.9.12).
- **Calls out:** `self.printer.lookup_object('virtual_sdcard', None)`; `os.path.join`; `open`; `f.readline()`; `str.startswith/strip/removeprefix`; `float`; `self.bed_mesh.bmc.mesh_min`/`.mesh_max` x2; `self.check_reise(True, 'BED_MESH_CALIBRATE', PR_ERR_CODE_REGION_G29, vals=[str(e)])`; `self.gcode.respond_info(..)`; `self.bed_mesh.z_mesh.get_probed_matrix()`; `phelper.probe_points`; `math.floor`; `self.print_msg('GCODE_FILE', ..)`.
- **MCU traffic:** none. **WALL:** (1) 1806 on a file/parse error: `check_reise` ->
  `disturb_ctl(False)` and abort of `BED_MESH_CALIBRATE` mid-way (limits not restored, see caller).
- **G-code emitted:** `respond_info('get the model XY maximum and minimum data exception')`.
- **Logs:** `print_msg('GCODE_FILE', '[MINX, MINY, MAXX, MAXY] = [%.2f, %.2f, %.2f, %.2f], [START_X, START_Y, END_X, END_Y] = [%d, %d, %d, %d], RE_CNT=%d, PB_CNT=%d' % ..)`; `check_reise`'s `print_msg('BED_MESH_CALIBRATE', str(err_code), True)` on error.
- **Unclear:** (1) placeholder comprehension targets (`i`, `v`, `idx` in V tail). (2) 1821 range
  start/stop by analogy. (3) 1826 uses `len(pos_matx[0])` (row length) for the Y fallback; reads
  as a stock quirk on non-square grids; D only: every scenario grid is square.
- objdump: `arm-none-eabi-objdump -d --start-address=0x162b4 --stop-address=0x16318 <so>`;
  `arm-none-eabi-objdump -s --start-address=0x133040 --stop-address=0x133060 <so>`.
- **S** through `cmd_BED_MESH_CALIBRATE/{regional, regional_out_of_range, regional_missing_file,
  gcode_file_no_mesh}`: X 150.5-200 and Y 120-220.25 on the 5/175/345 grid give
  `[0, 0, 2, 2]` (1823-1826: start one point before the first point inside, end at the first
  point at or past the maximum), `RE_CNT` 9, `PB_CNT` 1; a missing file raises key763.
- **Confidence:** high for the control flow and the index mapping on the driven headers (S);
  comprehension spellings are not observable.

### `cmd_BED_MESH_PROFILE(self, gcmd)` - pw `0x46f08`, impl `0x46a58`, lines 1990-1995

```
1991 self.bed_mesh.pmgr.cmd_BED_MESH_PROFILE(gcmd)
1992 if self.bed_mesh.get_mesh() is None:
(1993)   return
1995 self.bed_mesh.get_mesh().set_z_temp_compensation_callbak(self.get_z_now_comp)
```

- **D** `@00046a58` py 1991: `GetAttrStr(GetAttrStr(self.bed_mesh, n_pmgr), n_cmd_BED_MESH_PROFILE)` called with `gcmd`. py 1992: `get_mesh()` `== &_Py_NoneStruct` -> return. py 1995: `set_z_temp_compensation_callbak(GetAttrStr(self, n_get_z_now_comp))`. `if not None: <1995>` compiles alike (*inference* on form).
- **Branches:** stock `ProfileManager.cmd_BED_MESH_PROFILE` (`bed_mesh.py:1311-1331`): first of
  `LOAD`, `SAVE`, `REMOVE` present wins; empty value -> `gcmd.error`; `SAVE=default` refused with a
  message; none -> `Invalid syntax`. Then 1992 mesh present -> install the callback.
- **Calls out:** `self.bed_mesh.pmgr.cmd_BED_MESH_PROFILE(gcmd)`; `self.bed_mesh.get_mesh()` x2; `.set_z_temp_compensation_callbak(self.get_z_now_comp)`.
- **MCU traffic:** none.
- **WALL:** (1) 1991 `LOAD=<name>`: stock `load_profile` -> `ZMesh.build_mesh` + `bedmesh.set_mesh`
  (mesh change); unknown name -> respond only. (2) 1991 `SAVE`/`REMOVE`: configfile memory change.
  (3) 1995 mesh present (also after `SAVE`/`REMOVE`, any active mesh): temp-compensation callback.
- **G-code emitted:** stock responses (`Bed Mesh state has been saved to profile ..`, `Profile [..] removed ..`, `bed_mesh: Unknown profile [..]`, `Invalid syntax '%s'`).
- **Logs:** none of its own.
- **Edges:** `bed_mesh` attribute `None` before `_build_config` -> `AttributeError`.
- **S** `cmd_BED_MESH_PROFILE/{loaded, no_mesh}`: after stock `ProfileManager` handles the command,
  a loaded mesh gets the `get_z_now_comp` callback; with no mesh nothing more.
- **Confidence:** high.

### `cmd_TEST_PRTOUCH(self, gcmd)` - pw `0x468a4`, impl `0x45cd4`, lines 1998-2005

```
1999 start_time = time.time()
(2000) for i in range(20):
2001     pos = self.toolhead.get_position()
2002     pos[0] += 1
2003     self.gcode_move(pos, 100, i == 19)
2004 end_time = time.time()
2005 self.print_msg('G29_TIME', 'Execution time: %.3f seconds' % (end_time - start_time), True)
```

- **D** pw `@000468a4` passes only `self`: `gcmd` unused. `@00045cd4`: C loop `iVar2` 0..19
  (`while (iVar2 != 0x14)`, no `range` call, `i` C-typed); py 2002 `GetItemInt_Fast(pos, 0, 1)`,
  `PyInt_AddObjC(.., int_1, 1, 1)` (in-place), `FUN_0001d850(pos, 0, v, 0, 1)` (`pos[0] = v`);
  py 2003 third positional arg `*(GOT + (iVar2 == 0x13 ? 0x2a0 : 0x284))` = `True` on the last
  iteration else `False`, speed `int_100`.
- **Branches:** loop only; `wait` only on the 20th move.
- **Calls out:** `time.time` x2; `self.toolhead.get_position()` x20; `self.gcode_move(pos, 100, ..)` x20; `self.print_msg`.
- **MCU traffic:** none.
- **WALL:** (1) 2003, always, 20 times: `G1 X<x+1> Y Z E F6000.00` (X +1 mm cumulative, 20 mm in
  total; E = the toolhead's current E position); no homing or limit check of its own; moves
  queued without waiting except the last (`wait_moves` only at i == 19). Under `M83` (relative
  extrusion) the `E` word would extrude that many mm per move, and under `G91` every axis value
  is relative (stock `gcode_move.py:288-318`).
- **G-code emitted:** the 20 `G1` lines (each logged `PRTOUCH_MOVE` / `GCODE` by `gcode_move`).
- **Logs:** `print_msg('G29_TIME', 'Execution time: %.3f seconds' % .., True)` (forced).
- **Edges:** the X target is computed from `toolhead.get_position()` (commanded position incl.
  queued moves), not gcode coordinates; with a mesh/offset active the G1 is transformed again
  (stock `gcode_move.py:288-318`).
- **S** `cmd_TEST_PRTOUCH/moves`: 20 `gcode_move([x + 1, y, z, e], 100, i == 19)` from
  `toolhead.get_position()` (`G1 X176.00 Y175.00 Z5.00 E0.00 F6000.00` with the stubbed position),
  only the last waiting, then `G29_TIME` `Execution time: 2.500 seconds`.
- **Confidence:** high.

### `cmd_SET_CUMULATIVE_HEATING_TIME(self, gcmd)` - pw `0x218ac`, impl `0x206a4`, lines 2015-2041

```
2017 if self.cumulative_heating_time is None or self.temp_non_linaer_a_list is None or \
2018         self.temp_non_linaer_b_list is None or self.temp_non_linaer_c_list is None:
2019     self.gcode.respond_info('Configuration parameters are empty')
(2020)   return
2021 time_len = len(self.cumulative_heating_time)
2022 a_list_len = len(self.temp_non_linaer_a_list)
2023 b_list_len = len(self.temp_non_linaer_b_list)
2024 c_list_len = len(self.temp_non_linaer_c_list)
(2025) if not (time_len == a_list_len and time_len == b_list_len and time_len == c_list_len):
2026     self.gcode.respond_info('The number of configuration parameters is not equal')
(2027)   return
2029 get_time = gcmd.get_int('HEATING_TIME', default=None)
(2030) if get_time is None:
2031     self.gcode.respond_info('Missing HEATING_TIME parameter')
(2032)   return
2034 for i, val in enumerate(self.cumulative_heating_time):
2035     if val == get_time:
2036         self.temp_non_linaer_a = self.temp_non_linaer_a_list[i]
2037         self.temp_non_linaer_b = self.temp_non_linaer_b_list[i]
2038         self.temp_non_linaer_c = self.temp_non_linaer_c_list[i]
2039         self.gcode.respond_info('revise temp_non_linaer; a=%s, b=%s, c=%s' % (
2040             self.temp_non_linaer_a, self.temp_non_linaer_b, self.temp_non_linaer_c))
(2041)       break
```

- **D** `@000206a4` py 2017-2018: four `GetAttrStr` each compared `== &_Py_NoneStruct`, any ->
  2019 (`k_Configuration_parameters_are_empty`). py 2021-2024: `PyObject_Size` x4 into C ints;
  equality test in C (`iVar3 == iVar6 && iVar3 == iVar7 && iVar3 == iVar8`), reports no line.
  py 2029 `tuple_0014d2ec = ('HEATING_TIME',)`, `{'default': None}`; `== Py_None` -> 2031.
  py 2034: counter from `int_0` + `PyInt_AddObjC`; py 2035 `RichCompare(val, get_time, 2)`; the
  loop exits on the first match (`while (iVar6 == 0)`), after the 2039 call both the match path
  and exhaustion reach the same `return None` (`LAB_00020fe4`), so `break` (or `return`) at 2041.
  2039 `PyTuple_New(3)` + `PyUnicode_Format` (`'%s'` x3).
- **Branches:** any list `None` (stock config: all unset, `init.txt`) -> empty message; length
  mismatch -> message; no/invalid `HEATING_TIME` -> message; first matching entry -> set A/B/C and
  report; no match -> silent.
- **Calls out:** `self.gcode.respond_info` (1 call per path); `gcmd.get_int('HEATING_TIME', default=None)`.
- **MCU traffic:** none.
- **WALL:** (1) 2036-2038 on a match: changes the non-linear temperature compensation coefficients
  used by `get_temp_compensate` (later Z compensation; indirect). No guard.
- **G-code emitted:** `respond_info('Configuration parameters are empty')`, `'The number of configuration parameters is not equal'`, `'Missing HEATING_TIME parameter'`, `'revise temp_non_linaer; a=%s, b=%s, c=%s' % (a, b, c)`.
- **Logs:** none beyond `respond_info`.
- **Edges:** `cumulative_heating_time` is a `getintlist` (ints); the coefficient lists are
  `getfloatlist`; equal lengths guarantee the index exists. `HEATING_TIME` parse error -> Creality
  `get_int` returns `None` -> "Missing" message.
- **S** `cmd_SET_CUMULATIVE_HEATING_TIME/{unconfigured, unequal_lists, no_time, match, no_match}`:
  nothing without the config lists; unequal lists -> `The number of configuration parameters is
  not equal`; no `HEATING_TIME` -> nothing; a listed time (200) sets the three coefficients
  (`2e-06, 0.1, 0.02`); an unlisted time (150) changes nothing.
- **Confidence:** high.

### `bed_mesh_fall_comp_axis(self, matrix, comp_value)` - pw `0x45aa8`, impl `0x44250`, lines 2044-2064

```
2045 z_matrix = np.array(matrix, dtype=np.float64)
2047 logging.info('[BED_MESH_FALL_COMP] z_matrix = \n%s', z_matrix)
2050 logging.info('[BED_MESH_FALL_COMP] comp_value = %s', comp_value)
2051 rows, cols = z_matrix.shape
2053 if len(comp_value) < cols:
2054     comp_value = list(comp_value) + [0] * (cols - len(comp_value))
(2055) else:
2056     comp_value = comp_value[:cols]
2058 comp_value = [float(v) for v in comp_value]
2060 for j in range(cols):
2061     z_matrix[:, j] += comp_value[j]
2062 logging.info('[BED_MESH_FALL_COMP] comp_z_matrix = \n%s', z_matrix)
2064 return z_matrix.tolist()
```

- **D** pw `@00045aa8` passes `(matrix, comp_value)` only: `self` unused. impl `@00044250`
  py 2045 `np.array((matrix,), {'dtype': np.float64})`; py 2047/2050/2062 `logging.info` with two
  arguments (logging form). py 2051 2-unpack of `shape`. py 2053 `RichCompare(len, cols, 0)` (`<`);
  py 2054 `PySequence_List(comp_value) + ([int_0] * (cols - len))` (`PyNumber_InPlaceMultiply` on
  the fresh list), py 2056 `PyObject_GetSlice(comp_value, 0, cols)`; both reassign `comp_value`.
  py 2058 list comprehension `float(v)` (`v` in V). py 2061 `GetItem(z_matrix, (DAT_0014d2f0, j))`
  with `DAT_0014d2f0 = PySlice_New(None, None)` (`:`; third argument dropped by the decompiler),
  `PyNumber_InPlaceAdd`, `PyObject_SetItem`.
- **Arithmetic:** column `j` (X index; rows are Y in a bed_mesh probed matrix) gets
  `comp_value[j]` added; shorter lists are padded with 0, longer ones truncated. Stock board
  `bed_mesh_fall_comp_axis: -0.055, -0.055, -0.035, 0, 0, 0, -0.025, -0.025, -0.035` (9 values for a
  9-column grid, strings from `getlist`, converted at 2058).
- **Branches:** 2053 pad vs truncate. **Edges:** non-numeric entries -> `ValueError` at 2058;
  ragged `matrix` -> numpy object array / error at 2051 (not driven; no caller builds one).
- **Calls out:** `np.array`, `logging.info` x3, `z_matrix.tolist()`.
- **MCU/WALL/G-code:** none (data only; its result is built into the active mesh at 1895).
- **Logs:** the three `[BED_MESH_FALL_COMP]` lines above.
- **S** `bed_mesh_fall_comp_axis/{board, short_list}` (3 x 3): the board's nine strings truncated to
  three, column `j` + `comp_value[j]` (`[[-0.055, -0.045, -0.015], ...]`); one value -> only
  column 0 changes (padding with 0).
- **Confidence:** high.

### `bed_mesh_fall_comp_diagonal(self, matrix, comp_value)` - pw `0x44024`, impl `0x416f0`, lines 2066-2090

```
2067 z_matrix = np.array(matrix, dtype=np.float64)
2069 logging.info('[BED_MESH_FALL_COMP] z_matrix = \n%s', z_matrix)
2070 rotated_matrix = np.rot90(z_matrix, k=1).astype(np.float64)
2071 logging.info('[BED_MESH_FALL_COMP] rotated_matrix = \n%s', rotated_matrix)
2072 logging.info('[BED_MESH_FALL_COMP] comp_value = %s', comp_value)
2073 rows, cols = rotated_matrix.shape
2074 max_d = (rows - 1) + (cols - 1)
2075 needed_len = max_d + 1
2078 if len(comp_value) < needed_len:
2079     comp_value = list(comp_value) + [0] * (needed_len - len(comp_value))
(2080) else:
2081     comp_value = comp_value[:needed_len]
2082 for i in range(rows):
2083     for j in range(cols):
2084         d = i + j
2085         rotated_matrix[i, j] += float(comp_value[d])
2086 logging.info('[BED_MESH_FALL_COMP] after comp rotated_matrix = \n%s', rotated_matrix)
2087 z_matrix = np.rot90(rotated_matrix, k=-1)
2088 logging.info('[BED_MESH_FALL_COMP] after comp rotated_matrix 90 = \n%s', z_matrix)
2090 return z_matrix.tolist()
```

- **D** pw `@00044024`: `self` unused. impl `@000416f0` py 2070 `np.rot90((z_matrix,), {'k': int_1})` then `.astype(np.float64)`; py 2074 `PyInt_SubtractObjC(rows, 1) + PyInt_SubtractObjC(cols, 1)`; py 2075 `PyInt_AddObjC(max_d, 1)`; py 2078 `<`; 2079 pad with `int_0`, 2081 `GetSlice(comp_value, 0, needed_len)`; py 2084 `PyNumber_Add(i, j)`; py 2085 `GetItem(rotated, (i, j))`, `float(comp_value[d])`, in-place add, `SetItem`; py 2087 `np.rot90(rotated, k=int_m1)` (the result rebinds `z_matrix`: only candidate in V); logs in logging form.
- **Arithmetic** (S `board`): `rot90(k=1)` maps original row `y`, column
  `x` (C columns) to rotated `(C-1-x, y)`, so `d = (C-1-x) + y`: `comp_value[0]` applies to the
  cell with max X / min Y (first row, last column of the probed matrix), increasing toward min X /
  max Y. Stock board `-0.045, -0.045, -0.025, -0.025, -0.02` (5 values) padded with 0 to 17 for a
  9x9 grid: only the 5 anti-diagonals nearest that corner are changed.
- **Branches:** 2078 pad vs truncate. **Edges:** as for the axis variant.
- **Calls out:** `np.array`, `np.rot90` x2, `.astype`, `logging.info` x5, `.tolist()`.
- **MCU/WALL/G-code:** none (data only).
- **Logs:** five `[BED_MESH_FALL_COMP]` lines (text above; 2086 reads `after comp rotated_matrix`,
  2088 `after comp rotated_matrix 90`: S `bed_mesh_fall_comp_diagonal/board`).
- **S** `bed_mesh_fall_comp_diagonal/{board, long_list}` (3 x 3, five values): `comp_value[0]`
  lands on row 0, last column (0.02 -> -0.025), `comp_value[4]` on the last row, column 0
  (0.02 -> 0.0), as the arithmetic note reads; seven values are truncated to five, same result.
- **Confidence:** high.

### `cmd_BED_MESH_CAL_LOOP(self, gcmd)` - pw `0x41534`, impl `0x3aec4`, lines 2093-2173

```
2094 run = gcmd.get_int('RUN', default=1)
2095 ext_temp = gcmd.get_int('EXT_TEMP', default=140)
2096 bed_temp = gcmd.get_int('BED_TEMP', default=50)
2097 motor_enable = gcmd.get_int('MOTOR_ENABLE', default=1)
(2098) bed_mesh_loop_path = '/mnt/UDISK/creality/userdata/bed_mesh_cal_loop'
2099 all_mesh, now_mesh, before_mesh = [], [], []
2101 self.run_script_from_command('M104 S%f' % ext_temp)
2102 self.run_script_from_command('M140 S%f' % bed_temp)
2103 self.run_script_from_command('G28 Z')
2104 self.run_script_from_command('BED_MESH_CLEAR')
2105 self.run_script_from_command('M109 S%f' % ext_temp)
2106 self.run_script_from_command('M190 S%f' % bed_temp)
2107 self.run_script_from_command('NOZZLE_CLEAR')
2109 for i in range(run + 1):
2110     self.run_script_from_command('G28 Z')
2111     self.run_script_from_command('BED_MESH_CLEAR')
2112     self.run_script_from_command('NEXT_HOMEZ_NACCU')
2113     self.run_script_from_command('G28 Z')
2114     self.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000')
2115     self.run_script_from_command('BED_MESH_CALIBRATE')
2116     self.run_script_from_command('G1 Z5 F600')
2118     if i == 0:
2120         before_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
2121         with open(bed_mesh_loop_path, 'w') as f:
2122             f.write('')
(2123)   else:
2124         now_mesh = list(self.bed_mesh.get_mesh().probed_matrix)
(2125-2127)  mesh_bef, mesh_new, mesh_diff = '\nBefore Probed_matrix:\n', 'Now Probed_matrix:\n', 'Now - Before : \n'
2128         for line_lst, line_new in zip(before_mesh, now_mesh):
2129             for x_lst, x_new in zip(line_lst, line_new):
2130                 mesh_bef += f'\t{x_lst:+.3f}'
2131                 mesh_new += f'\t{x_new:+.3f}'
2132                 mesh_diff += f'\t{x_new - x_lst:+.3f}'
2133             mesh_bef, mesh_new, mesh_diff = mesh_bef + '\n', mesh_new + '\n', mesh_diff + '\n'
2135         self.print_msg('BED_MESH_VALS', mesh_bef + '\n' + mesh_new + '\n' + mesh_diff + '\n')
2137         with open(bed_mesh_loop_path, 'a') as f:
2138             f.write('******************* No.%s *******************\n' % i)
2139             f.write('%s\n%s\n%s\n' % (mesh_bef, mesh_new, mesh_diff))
2140             f.write('*******************  END  *******************\n\n\n')
2141             f.flush()
2144         all_mesh.append(np.array(now_mesh))
2145         datasets_array = np.stack(all_mesh)
2149         if len(all_mesh) > 1:
2150             error_values = np.max(datasets_array, axis=0) - np.min(datasets_array, axis=0)
(2151-2152)      mesh_error, error_sum, count = 'Mesh_diff Max - Min: \n', 0, 0
2153             for row in error_values:
2154                 for val in row:
2155                     mesh_error += f'\t{val:+.3f}'
2156                     error_sum += abs(val)
2157                     count += 1
2158                 mesh_error += '\n'
2159             avg_error = error_sum / count if count > 0 else 0.0
2161             with open(bed_mesh_loop_path, 'a') as f:
2162                 f.write('***************** Max - Min (Summary till %s) *****************\n\n' % i)
2163                 f.write('extrude_temp=%s, bed_temp=%s, motor_enable=%s\n\n' % (ext_temp, bed_temp, motor_enable))
2164                 f.write('%s\n' % mesh_error)
2165                 f.write('Average error: %.3f\n' % avg_error)
2166                 f.write('*******************  END  *******************\n\n\n')
2167                 f.flush()
2169     if motor_enable == 0:
2170         self.run_script_from_command('M84')
2172 self.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
2173 self.run_script_from_command('TURN_OFF_HEATERS')
```

- **D** `@0003aec4` py 2094-2097: kwargs defaults `int_1`, `int_140`, `int_50`, `int_1`;
  tuples `('RUN',)`, `('EXT_TEMP',)`, `('BED_TEMP',)`, `('MOTOR_ENABLE',)`. The path constant is
  assigned without a line (`a0 = k__mnt_UDISK_creality_userdata_bed_mesh_cal_loop`). py 2099 three
  `PyList_New(0)`; the first is later `all_mesh` (appended at 2144), the second `now_mesh` (2124,
  `np.array` arg at 2144), the third `before_mesh` (2120, first `zip` arg at 2128).
- **D** py 2101-2106: `PyUnicode_Format(k_M104_S_f = 'M104 S%f', ext_temp)` etc.
- **D** py 2109: `range(PyInt_AddObjC(run, 1))`, Python loop var `i`. py 2118
  `FUN_00019ee4(i, int_0)`; true -> 2120-2122 then `goto` 2169 (`LAB_0003ca38`); false -> 2124-2167
  then 2169. py 2121/2137/2161 `with open(.., 'w'|n_a)`; `__exit__(None, None, None)` on success.
- **D** py 2130-2132, 2155: `FUN_00017698(x, k___3f_2 = '+.3f')` = `__Pyx_PyObject_Format`
  (`_PyFloat_FormatAdvancedWriter` / `_PyLong_FormatAdvancedWriter` / `PyObject_Format`, objdump)
  then `PyUnicode_Concat(k__t, ..)` then `PyNumber_InPlaceAdd(acc, ..)`: an f-string
  `f'\t{x:+.3f}'` (*inference* on spelling). 2132 formats `PyNumber_Subtract(x_new, x_lst)`
  (the value from `now_mesh` minus `before_mesh`).
- **D** py 2133: three plain `PyNumber_Add(acc, k__n)` (tuple assignment *inference*); py 2135
  five `PyNumber_Add`, `print_msg('BED_MESH_VALS', ..)` (2 args).
- **D** py 2144: `CallOneArg(np.array, now_mesh)` then `Pyx_PyList_Append(all_mesh, ..)`; py 2145
  `np.stack(all_mesh)`; py 2149 `PyList_GET_SIZE(all_mesh) > 1` in C (`1 < a0_01[2]`).
- **D** py 2150: `np.max((d,), {'axis': int_0}) - np.min((d,), {'axis': int_0})`. py 2156:
  `abs` fast path for `int` (`FUN_00017a50`) else `PyNumber_Absolute`, `PyNumber_InPlaceAdd`.
  py 2157 `PyInt_AddObjC(count, int_1, .., 1)`. py 2159 `RichCompare(count, int_0, 4)` then
  `PyNumber_TrueDivide(error_sum, count)`; the else value is `float_0_0` (*inference*: the only
  float constant in the legend).
- **D** py 2162 `% i`; py 2163 `PyTuple_New(3) = (ext_temp, bed_temp, motor_enable)`.
- **D** py 2169: `FUN_00019ee4(motor_enable, int_0)` -> `M84` (`n_M84`).
- **Branches:** 2109 `run + 1` iterations (default 2); 2118 first iteration records the reference
  mesh and truncates the file; later iterations compare against it (`before_mesh` never updated);
  2149 statistics only with at least two compared meshes (i.e. from the third iteration,
  `RUN >= 2`); 2159 `count > 0`; 2169 `MOTOR_ENABLE=0` -> motors off after every iteration.
- **Edges:** any parse error -> Creality `get_int` returns `None` -> `'M104 S%f' % None` raises
  `TypeError` (non-`CommandError` -> klippy shutdown) before anything moves, or
  `range(None + 1)` `TypeError`. `get_mesh()` `None` after `BED_MESH_CALIBRATE` -> `AttributeError`.
  `zip` silently truncates mismatched rows. Each `BED_MESH_CALIBRATE` is the full path
  (no `GCODE_FILE`), see that method.
- **Calls out:** `gcmd.get_int` x4; `self.run_script_from_command` (7 + 7 per iteration + optional `M84` + 2); `self.bed_mesh.get_mesh().probed_matrix`; `open` / `f.write` / `f.flush`; `self.print_msg`; `np.array`, `np.stack`, `np.max`, `np.min`.
- **MCU traffic:** none directly.
- **WALL:**
  1. 2101 always: `M104 S<ext_temp>` (default 140).
  2. 2102 always: `M140 S<bed_temp>` (default 50).
  3. 2103 always: `G28 Z`.
  4. 2104 always: `BED_MESH_CLEAR`.
  5. 2105 always: `M109 S<ext_temp>` (blocking wait).
  6. 2106 always: `M190 S<bed_temp>` (blocking wait).
  7. 2107 always: `NOZZLE_CLEAR` (wipe moves).
  8. 2110 per iteration: `G28 Z`.
  9. 2111 per iteration: `BED_MESH_CLEAR`.
  10. 2112 per iteration: `NEXT_HOMEZ_NACCU` (arms accurate homing).
  11. 2113 per iteration: `G28 Z`.
  12. 2114 per iteration: `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000`.
  13. 2115 per iteration: `BED_MESH_CALIBRATE` (whole method above).
  14. 2116 per iteration: `G1 Z5 F600`.
  15. 2170 per iteration, `MOTOR_ENABLE=0`: `M84` (motors off; next iteration's `G28 Z` only
      homes Z).
  16. 2172 end: `BOX_MOVE_TO_SAFE_POS`.
  17. 2173 end: `TURN_OFF_HEATERS`.
  No `G28` of X/Y anywhere; the end commands are skipped on any raise (no `try`).
- **G-code emitted:** all the `run_script_from_command` strings above (`'M104 S%f'`, `'M140 S%f'`,
  `'G28 Z'`, `'BED_MESH_CLEAR'`, `'M109 S%f'`, `'M190 S%f'`, `'NOZZLE_CLEAR'`, `'NEXT_HOMEZ_NACCU'`,
  `'SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000'`, `'BED_MESH_CALIBRATE'`, `'G1 Z5 F600'`,
  `'M84'`, `'BOX_MOVE_TO_SAFE_POS'`, `'TURN_OFF_HEATERS'`), each logged `print_msg('GCODE', ..)`.
- **Logs:** `print_msg('BED_MESH_VALS', ..)` (2135); file text as above.
- **Unclear:** (1) f-string vs `'\t' + format(x, '+.3f')` spelling (same text). (2) 2133/2151-2152
  layout. (3) 2159 else constant (`0.0`, legend).
- objdump: `arm-none-eabi-objdump -d --start-address=0x17698 --stop-address=0x17788 <so>`,
  `--start-address=0x17a50 --stop-address=0x17a8c` (PLT callees).
- **S** `cmd_BED_MESH_CAL_LOOP/two_passes` (`MOTOR_ENABLE=0`, two mesh reads): `M104 S140.000000`,
  `M140 S50.000000`, `G28 Z`, `BED_MESH_CLEAR`, `M109`, `M190`, `NOZZLE_CLEAR`; per pass `G28 Z`,
  `BED_MESH_CLEAR`, `NEXT_HOMEZ_NACCU`, `G28 Z`, `SET_VELOCITY_LIMIT ACCEL=5000
  ACCEL_TO_DECEL=3000`, `BED_MESH_CALIBRATE`, `G1 Z5 F600`, `M84` (motors off between passes);
  the second pass logs `BED_MESH_VALS` (before, now, difference) and appends the same text to
  `/mnt/UDISK/creality/userdata/bed_mesh_cal_loop`; then `BOX_MOVE_TO_SAFE_POS`,
  `TURN_OFF_HEATERS`.
- **Confidence:** high for the command sequence and the file text (S `two_passes`); accumulator
  names and the exact statistics spelling are not observable.

---

## MCU probe protocol (for the offline probe model)

What the host sends to the two GD32 boards around every probe, and what it reads back. Formats are
the extracted data dictionaries' (`boot/dict/{mcu,nozzle_mcu}.dict`, message ids identical on both
boards); every value below is from the drive record on the stock board's `printer.cfg` unless
marked otherwise. How the firmware turns these parameters into a trigger is not visible from the
host; it is decoded from the firmware images (end of this section, "The firmware side").

### Topology

| Board | Object | oid source | What it is |
|-------|--------|------------|------------|
| `mcu` (gd32f303xe) | `PRTouchEndstopWrapper` (a stock `MCU_endstop`) | `mcu.create_oid()` in `__init__` 772 | the Z endstop on `PC7`, `step_swap_pin: !PC7`; `stepper_z`'s `probe:z_virtual_endstop` resolves to it |
| `mcu` | `PrtouchStep` | `mcu.create_oid()` 318 | step-position capture of the x/y/z steppers, same pin `PC7` |
| `nozzle_mcu` (gd32f303xb) | `PrtouchPres` | `nozzle_mcu.create_oid()` 57 | the strain gauge: CS1237 on clock `PB13`, data `PB14` (`pres_cs0_pin`), swap pin `PA15` (`pres_swap_pin`) |
| `nozzle_mcu` | `PrtouchApax` | none: `self.oid = prtouch.pres.oid` 372 | the same sensor read during extrusion (pressure advance), extruder stepper oid |

Wiring *inference*, consistent with every reading below: the nozzle board drives `PA15`, which
reaches the main board's `PC7`; the main board's endstop fires on `PC7` low (`home_start` sends
`pin_value = triggered ^ invert` = `0` for `!PC7`, stock `mcu.py:198-201`), so a probe trigger is
the nozzle board pulling the line low.

### Config commands (at connect, `_build_config` callbacks)

In the order the callbacks were registered (`__init__`: step 320, pres 72, apax 398; the endstop's
own `MCU_endstop._build_config` first in the wrapper's `_build_config` 886):

```
mcu:        config_endstop oid=<E> pin=PC7 pull_up=0
mcu:        endstop_home oid=<E> clock=0 sample_ticks=0 sample_count=0 rest_ticks=0 pin_value=0 trsync_oid=0 trigger_reason=0   (on_restart)
mcu:        config_prtouch_step oid=<S> oid_xstp=<stepper_y> oid_ystp=<stepper_y> oid_zstp=<stepper_z1> swp_pin=PC7
nozzle_mcu: config_prtouch_pres oid=<P> idx=0 swp_pin=PA15 clk_pin=PB13 sdo_pin=PB14
nozzle_mcu: config_prtouch_apax oid=<P> oid_estp=<extruder stepper>
```

- `swp_pin` carries the bare pin: the `!` of `!PC7` (and any `!`/`^` on `pres_swap_pin`) is parsed
  and not sent (`parse_pin(..)['pin']`).
- `oid_xstp`/`oid_ystp`/`oid_zstp`: for each kinematic stepper in `get_steppers()` order, the slot
  of every axis it is active on is overwritten (`build_config` 327-330). On the corexy board both
  `stepper_x` and `stepper_y` are active on x and y, so both slots end on `stepper_y`; `stepper_z1`
  ends in the z slot.
- With an ADC pin (`pres_adc<n>_pin`) instead of CS pins, the ADC pin is sent as both `clk_pin` and
  `sdo_pin`; with both kinds set, both loops send `idx=0`.

### One probing move (G28 Z, PROBE, mesh points, the re-check probes)

| # | When | Board | Message (record values on the board) |
|---|------|-------|---------------------------------------|
| 1 | `probe_prepare` 980, via `wait_moves` | mcu | `cont_prtouch_step oid=<S>` after a 0.1 s pause, repeated every 0.025 s until `resault_prtouch_step_cnt` has `cnt_x == cnt_y == cnt_z == 0` |
| 2 | `probe_prepare` 981 | nozzle | `start_prtouch_pres oid=<P> cfg_regs=60 acq_tick=93750 ned_tftr=5 ned_hftr=1000 ned_lftr=800 min_hold=4000 max_hold=10000 add_hold=500 lmt_dead=128` -> `ack_prtouch` (not read) |
| 3 | `probe_prepare` 985 | mcu | `start_prtouch_step oid=<S> aqc_tick=46875` -> `ack_prtouch` (not read) |
| 4 | stock `MCU_endstop.home_start` | mcu | `trsync_start`, `endstop_home oid=<E> ... pin_value=0 ...` on `PC7`; the probing move runs |
| 5 | trigger | nozzle -> mcu | firmware side (below); the main board stops the steppers through trsync |
| 6 | `probe_finish` 989 | mcu | `stop_prtouch_step oid=<S>` -> `ack_prtouch` (not read) |
| 7 | `probe_finish` 990 | nozzle | `stop_prtouch_pres oid=<P> sta_swap=1` -> `ack_prtouch` (not read) |
| 8 | `get_bst_time` 135 | nozzle | `read_prtouch_pres oid=<P> is_src=2 ch=0 idx=0 len=0` -> `resault_prtouch_pres`: `buf_len` (samples held per channel), `tri_chxs` (bit mask of triggered channels) |
| 9 | `get_bst_time` 143, only with `prth_msg_show` (set on the board) | nozzle | per channel, `is_src=0 ch=<i> idx=<idx> len=<buf_len - idx>` until `idx` reaches `buf_len` (each reply's `len` advances `idx`) |
| 10 | `get_bst_time` 156 | nozzle | the same with `is_src=1`; these samples are the ones used |
| 11 | `get_bst_zoft` 342 | mcu | `read_prtouch_step oid=<S> idx=0 len=0` -> `resault_prtouch_step`: `buf_len` |
| 12 | `get_bst_zoft` 345 | mcu | `idx=<idx> len=<buf_len - idx>` chunks until `buf_len` |

Value sources for 2 and 3 (keys, compiled defaults, board values):

| Field | Expression | Key and default | Board |
|-------|------------|-----------------|-------|
| `cfg_regs` | `pres.cfg_regs` | `pres_cfg_regs` 60 | 60 |
| `acq_tick` (pres) | `seconds_to_clock(pres.acq_tkms / 1000)` | `pres_acq_tkms`: 1.0 with an ADC pin, 12.0 with `pres_use_hx711`, else 0.78125 when `pres_cfg_regs & 48 == 48`, 1.5625 otherwise (`__init__` 61) | 0.78125 ms -> 93750 ticks |
| `ned_tftr` | `int(tri_fter[0])` | `pres_tri_fter` (5, 1, 0.8) | 5 |
| `ned_hftr` | `int(tri_fter[1] * 1000)` | same | 1000, into a `%c` field (`TEST_PRES` sends `int(tri_fter[1])` = 1 instead) |
| `ned_lftr` | `int(tri_fter[2] * 1000)` | same | 800 |
| `min_hold`, `max_hold`, `add_hold` | `pres.tri_hold[0..2]` | `pres_tri_hold` (2000, 20000, 1000); ADC (3, 3072, 0) | (4000, 10000, 500) |
| `lmt_dead` | `int(pres.ded_tkms)` | `pres_ded_tkms` 128.0; HX711 12.0 | 128 |
| `aqc_tick` (step) | `seconds_to_clock(step.acq_tkms / 1000)` | `step_acq_tkms`, default `pres.acq_tkms / 2` (`build_config` 324) | 0.390625 ms -> 46875 ticks |

`tri_hold` is scaled for some probes and restored afterwards: x `prth_clr_rhld` (2) for the three
`NOZZLE_CLEAR` pad probes; x `(prth_err_rhld + (prth_err_rhld - 1) * try / prth_err_trys)` (factor
1 with the default `err_rhld` 1) in the mesh outlier re-probes; x `RDO` in `SAFE_MOVE_Z`.

### The data the replies carry

- `ticks` and `datas` (and APAX's `espds`) are `unzip_data` streams: `data[0]` the count `n`; 2-bit
  length codes (value length - 1), four per byte, in the bytes counted back from `data[ceil(n/4)]`;
  then the values little-endian from `data[ceil(n/4) + 1]`, each the difference to the previous one
  (the first to 0). Times are decoded unsigned (masked to 32 bits) and are MCU clocks, turned into
  print time through `clock32_to_clock64` and `clock_to_print_time`; pressure `datas` are signed raw
  sensor values; step `datas` are z stepper positions in steps, turned into mm by
  `steppers[2].mcu_to_commanded_position` and rounded to 3 places.
- `get_bst_time` makes each channel's times relative to its last sample, sign-normalises the
  pressure curve, filters it (`pres_cal_fter`: median start, nearest-neighbour smoothing, a
  baseline from the middle third), normalises to 0..1, rotates by the end-to-end slope and takes
  the index of the minimum as the contact point; `bst_time` (seconds before the last sample) is the
  average over the triggered channels, `-1` with no channel triggered.
- `get_bst_zoft(bst_time)` makes the step times relative to their last sample, takes the step
  sample nearest that time and returns `abs(z_last - z_at_contact)`: how far the axis travelled
  past the contact point before stopping. `probe_finish` stores `g28_adjz = -bst_zoft` (applied to
  `stepper_z` by `_handle_home_rails_end` through `homing_state.adjust_pos`) and
  `g29_adjz = bst_zoft` (returned by `get_z_compensation_value`, which stock `probe.py` adds to
  every probe result).

### Other probe traffic

- Every Z home (`_handle_home_rails_begin`, through `cmd_TEST_SWAP`): `stop_prtouch_pres sta_swap=0`
  (reply `expar1` = pressure firmware version), `stop_prtouch_step` (reply `expar0` = swap-line
  level, must be 0; `expar1` = step firmware version), `stop_prtouch_pres sta_swap=1`,
  `stop_prtouch_step` (`expar0` must be 1). Anything else raises key761 before the Z home moves.
- `SAFE_MOVE_Z STA=0`: `stop_prtouch_pres sta_swap=0`, a 0.2 s reactor pause, `sta_swap=1`.
- APAX: `start_prtouch_apax oid=<P> cfg_regs=60 acq_tick=93750`, `stop_prtouch_apax oid=<P>`;
  `resault_prtouch_apax` arrives unsolicited (`ch len ticks datas espds`).
- `TEST_PRES`: `start_prtouch_pres` with `ned_hftr = int(tri_fter[1])`, then polls `is_src=2`
  every 0.1 s until `tri_chxs != 0`, no timeout.

### The firmware side

Not decidable from the host; decoded from the stock `nozzle_mcu` and `mcu` images in
`notes/prtouch_mcu_firmware.md` (its section names in parentheses):

- `ned_tftr` and `ned_hftr` are on/off switches (despike, baseline subtraction): `ned_hftr` 1000 is
  parsed into 32 bits and stored whole, so the probes' 1000 and `TEST_PRES`'s 1 act alike.
  `ned_lftr` is a low-pass weight in thousandths. `min_hold` and `add_hold` set three thresholds on
  three successive filtered values (`min`, `min + add`, `min + 2 * add`); `max_hold` plays no part
  in the CS1237 trigger. `lmt_dead` is the number of samples before the trigger is evaluated, at
  least 64 ("The trigger").
- Sampling runs at the CS1237's own rate, 1280 Hz with `cfg_regs` 0x3C; `acq_tick` is only an on/off
  flag in CS1237 mode ("Sampling: polled, not timed", "The CS1237 transactions").
- On a trigger the nozzle board stops sampling and drives `PA15` low; `stop_prtouch_pres` then sets
  `PA15` to `sta_swap` ("The trigger", "Stop and the acks"). The main board's capture stops at its
  first capture with `PC7` low, so its buffer ends where the trigger reached it ("The main board's
  step capture").
- `is_src`: 1 raw samples (the ones the host uses), 0 filtered, 2 or more the trigger mask and
  `buf_len` only. `buf_len` is 64 per channel; at a trigger the buffers hold the 63 samples before
  it and the trigger sample, none after ("Buffers and the read-back").
- `ack_prtouch` `err` is always 0; `expar1` of both stops is the constant 71, the version the host
  prints; `expar0` of `stop_prtouch_step` is the `PC7` level ("Stop and the acks").
- A read reply's `len` is one more than the items packed when the chunk reaches the end of the
  range, and 1 with nothing packed past it; the data stream's own count is right ("Buffers and the
  read-back"). The host unpacks the stream and uses `len` only to advance `idx`, so its read loops
  end one past `buf_len` with every sample read, and never see `len=0`.

What stays open is that file's "Uncertainties" and the behaviour on a real sensor (needs live).

## G28 and motion emitted by this module

Every site that moves the toolhead, homes or probes, starts or stops a probe front end, changes
the trigger thresholds, the mesh or the Z offset, or runs heater, fan or motion G-code, with its
guard. All are decoded and driven against stubs only; every row needs live confirmation. Lines
are `py` lines; `S` names the scenarios that show the row.

### Z homing (`G28` with `stepper_z`'s `probe:z_virtual_endstop`)

The stock callers decide the order. `extras/prtouch_v3.py:15-17` builds this object, whose
`__init__` registers its homing handlers (848-851), before `PrinterProbe`, which registers its own
(`probe.py:56-63`); `klippy.py:318-321` keeps and calls handlers in registration order, so on
every homing event this module's handler runs before PrinterProbe's:

| Step | Emission | Method, line | Guard | S |
|------|----------|--------------|-------|---|
| 0 | the board's `[homing_override]` (`config/F008_CR0CN240319C13/sensorless.cfg:138-212`, stock config) runs every `G28`: with Z not homed, `BOX_GO_TO_EXTRUDE_POS`, `PRES_CHECK RUN=1` (this module), `BOX_NOZZLE_CLEAN`, `PRES_CHECK RUN=0` (this module), `SET_PIN PIN=extruder_fan VALUE=0`, then `_HOME_Z` (`:99-136`): XY parked at the mesh centre (`G91`, `G1 x.. y.. F12000`, `G90`), the native `G28 Z` (steps 1-7 below), `G1 Z5 F600`. Afterwards the override runs `BED_MESH_PROFILE LOAD="default"` (this module's `cmd_BED_MESH_PROFILE`, taken over in `_build_config`) | stock config | `G28` with Z | - |
| 1 | `BED_MESH_CLEAR`; Z rail `homing_speed = max(probe.speed, homing_speed)`, `second_homing_speed = probe.speed`, `homing_retract_speed = probe.lift_speed`, `homing_retract_dist = prth_g28_ahig` (persistent rail changes); `M106 S0`, `M106 P2 S0`; heater fan to `prth_min_fans` and a 2 s pause (`disturb_ctl(True)`); the swap-line test (4 MCU queries), key761 on failure | `_handle_home_rails_begin` 946-954 | `stepper_z` among the homed rails | `_handle_home_rails_begin/{z, z_swap_fails, xy}` |
| 2 | probe start: `wait_moves`, `start_prtouch_pres`, `start_prtouch_step` | `probe_prepare` 980-985 (via `probe.py:79-81`) | every homing or probing move with this endstop | `probe_prepare/board` |
| 3 | the homing move itself (stock `HomingMove`, endstop on `mcu:PC7`) | stock | - | - |
| 4 | recovery when Z homing did not trigger normally (`z_full_movement_flag`, set by Creality's `homing.py` when the Z move ran its full travel without a trigger, `:129-138`, error key22 suppressed for `z` and `MOTOR_STALL_MODE DATA=2` run; or when the second Z move did not move, `:267-269`, which sends `homing:homing_move_end` once more): per try `set_position` Z = `position_max`, `PROBE` (`run_probe`: a probing move), `set_position` Z = 0, then `set_position` Z = the agreed offset, or `manual_move` Z = `prth_g28_ahig` at `lift_speed` and retry; key768 after `g28_retry_times` tries | `_handle_homing_move_end` 914-938 | `z_full_movement_flag` | `_handle_homing_move_end/{first_try_agrees, fourth_try_agrees, retries_exhausted, not_full_movement}` |
| 5 | probe stop and read: `stop_prtouch_step`, `stop_prtouch_pres sta_swap=1`, the pressure and step reads; `g28_adjz = -bst_zoft`, `g29_adjz = bst_zoft` | `probe_finish` 989-1000 (via `probe.py:82-84`) | every such move | `probe_finish/triggered` |
| 6 | `homing_state.adjust_pos['stepper_z'] = g28_adjz` (stock `homing.py` adds it to stepper_z's homed position; not to `stepper_z1`) | `_handle_home_rails_end` 963 | `stepper_z` among the rails | `_handle_home_rails_end/z` |
| 7 | with `NEXT_HOMEZ_NACCU` set: the precise re-check (`prec_get_zeor_z`: lifts, three probes per try at `pos_home`, `set_position` Z shifted by the result, `NOZZLE_CLEAR HOT_MIN_TEMP=<temp>` and a new round on failure, key768 after `accu_g28_retry_times` rounds); then the heater fan restored; `BED_MESH_PROFILE LOAD="default"` when no mesh is active and a `default` profile is stored | `multi_probe_end` 1138-1148 | `g28_stat` (set in step 1) | `multi_probe_end/{g28_*}`, `prec_get_zeor_z/*` |

### Probing outside G28

| Emission | Method, line | Guard | S |
|----------|--------------|-------|---|
| heater fan to `prth_min_fans`, 2 s pause | `multi_probe_begin` 975 | not in G28 or G29 | `multi_probe_begin/plain_probe` |
| G29 tail: outlier check (mesh off, per outlier lift, XY move, up to 5 probes with ±0.25 mm jitter, mesh value replaced, mesh restored; trigger holds scaled per pass), `build_mesh`, `set_mesh`, `save_profile('default')` | `multi_probe_end` 1151-1156, `probe_outlier_check` 1043-1133 | `g29_stat` and a mesh | `multi_probe_end/g29_checked_mesh`, `probe_outlier_check/*` |
| heater fan restored | `multi_probe_end` 1158 | not G28/G29, not calibrating | `multi_probe_end/plain_probe`, `/during_calibration` |
| `SET_GCODE_OFFSET Z_ADJUST=<chamber_comp_value> MOVE=1` each 1 s tick | `_handle_check_chamber_temp_comp` 1195 | `chamber_temp_comp_status` (off by default), chamber hot, printing | `_handle_check_chamber_temp_comp/*` |

### Commands

| Command | Emission (in order) | Method, lines | Guard | S |
|---------|---------------------|---------------|-------|---|
| `NOZZLE_CLEAR` | key766 abort when any axis is unhomed; `BED_MESH_CLEAR` (mesh active); `M106 S255`/`P2 S255` (nozzle at or above `HOT_MAX_TEMP`) or `S0`; `BOX_GO_TO_EXTRUDE_POS`; `M104 S<max>`; `TEMPERATURE_WAIT` max ±5; fans off; `BOX_NOZZLE_CLEAN`; `SET_LIMITS`; holds x `prth_clr_rhld`; XY to the pad (random ±10 mm in X) at `horizontal_move_z`; three probes with 3/6/9 mm X steps; fan restored; Z to the probed mean + `prth_clr_zpre` (-0.6 mm); `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=30000`; wipe passes at that Z; `M106 S127`, `M106 P2 S255`, `M109 S<max - 10>`; lift; `BOX_GO_TO_EXTRUDE_POS`; `SET_LIMITS`; brush zig-zag; third wipe pass entered diagonally from the brush down to the below-surface Z; `M109 S<min>`; fans off; lift; limits restored; `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN`, `RESTORE_LIMITS`; `BED_MESH_PROFILE LOAD="default"` (mesh was active) | `cmd_NOZZLE_CLEAR` 1570-1675 | the command (macros `gcode_macro.cfg`, `prec_get_zeor_z` 1349) | `cmd_NOZZLE_CLEAR/{unhomed, cold_mesh_active, hot_no_mesh}` |
| `SAFE_MOVE_Z STA=1` | fans off; on the reactor: `SET_KINEMATIC_POSITION Z=<position_max>` when Z is unhomed, holds x `RDO`, a probe-stopped Z move by `DIS` (default +10) at `SPD` clamped to the Z range, `virtual_sdcard.run_dis` = travel | `cmd_SAFE_MOVE_Z` 1686-1717, `syn_probe` 1691-1715 | X and Y homed | `cmd_SAFE_MOVE_Z/{probe_up, probe_down_clamped, z_unhomed, xy_unhomed}` |
| `SAFE_MOVE_Z` (STA 0) | swap line low 0.2 s, then high | `cmd_SAFE_MOVE_Z` 1720-1722 | - | `cmd_SAFE_MOVE_Z/swap_pulse` |
| `TEST_REPROBE` | `G28`, `BED_MESH_CLEAR`; `SET_VELOCITY_LIMIT` from `[printer]`; Z accel = `prth_tri_zacc`; Z velocity from `[printer]`; `G1` to the home XY at Z 5; per round `PROBE_ACCURACY` (10 samples), the four corner moves at F18000 (`XY=1`), `G1 Z200` (`Z=1`), back; limits restored from `bak_acc` | `cmd_TEST_REPROBE` 1405-1473 | the command | `cmd_TEST_REPROBE/{defaults, no_moves_two_rounds}` |
| `TEST_SWAP` | the swap-line test (4 queries) | `cmd_TEST_SWAP` 1476-1486 | - | `cmd_TEST_SWAP/*` |
| `NEXT_HOMEZ_NACCU` | arms step 7 of the next Z home | `cmd_NEXT_HOMEZ_NACCU` 2010 | - | `cmd_NEXT_HOMEZ_NACCU/set` |
| `TEST_PRES` | arm the pressure trigger, poll until triggered (no timeout), stop, read | `PrtouchPres.cmd_TEST_PRES` 293-300 | - | `PrtouchPres.cmd_TEST_PRES/*` |
| `READ_PRES` | pressure acquisition with zero filters, holds 128/128/0, until `C` samples (no timeout), stop | `PrtouchPres.cmd_READ_PRES` 208-224 | - | `PrtouchPres.cmd_READ_PRES/two_frames` |
| `TEST_PRES_AMPLITUDE` | `M104 S50`, heater fan down 2 s, 10 s wait, acquisition, rounds, stop, `M104 S0`, fan back; the same on the error path | `PrtouchPres.cmd_TEST_PRES_AMPLITUDE` 229-288 | - | `PrtouchPres.cmd_TEST_PRES_AMPLITUDE/{quiet, quiet_and_noisy, timeout}` |
| `PRES_CHECK RUN=1` / `RUN=0` (`sensorless.cfg:201/203`, inside `[homing_override]` around `BOX_NOZZLE_CLEAN`, so on every `G28` with Z unhomed) | APAX acquisition start / stop and the spread check (key762) | `PrtouchApax.cmd_PRES_CHECK` 466-479 | APAX commands registered (extruder on `nozzle_mcu`) | `PrtouchApax.cmd_PRES_CHECK/*` |
| `WAVE_APAX RUN=1/0` | APAX acquisition start / stop, debug files | `PrtouchApax.cmd_WAVE_APAX` 485-506 | same | `PrtouchApax.cmd_WAVE_APAX/*` |
| `AUTO_APAX` | per filament index: `SET_PRESSURE_ADVANCE`; `RUN_TYPE=0` stop; `RUN_TYPE=3` start only; else `M104 S<t>`, `TEMPERATURE_WAIT`, `SET_PRESSURE_ADVANCE ADVANCE=0.000`, `SET_VELOCITY_LIMIT` (`apax_run_limt`); `RUN_TYPE=1` extrude-only `G1 E` pairs; `RUN_TYPE=2` `gcode_move` to `apax_pos_star`, relative `G91` `G1 X`/`G1 Y E` printing moves; limits, PA and E restored; the analysis; `SET_PRESSURE_ADVANCE ADVANCE=<result>`; `IS_SAVE`: `configfile.set` and `SAVE_CONFIG` (restart) | `PrtouchApax.cmd_AUTO_APAX` 511-716 | same; extrusion only above `min_extrude_temp` | `PrtouchApax.cmd_AUTO_APAX/*` |
| `TEST_APAX` | `AUTO_APAX RUN_TYPE=<n> CUT_CONT=<m>` `RUN_CONT` times | `PrtouchApax.cmd_TEST_APAX` 722-733 | same | `PrtouchApax.cmd_TEST_APAX/*` |
| webhook `platform_board_state_get` | `PRTOUCH_PLATFORM_DET` (moves, probes) | `platform_board_state_get` 1490 | the webhook (`master-server`) | `platform_board_state_get/request` |

### Mesh and platform commands

| Command | Emission (in order) | Method, lines | Guard | S |
|---------|---------------------|---------------|-------|---|
| `BED_MESH_CALIBRATE` (full; taken over from `bed_mesh`) | `SET_VELOCITY_LIMIT` from `[printer]` (runtime reads), Z accel = `prth_tri_zacc`, Z velocity from `[printer]`; heater fan down (`disturb_ctl(True)`); mesh off (`set_mesh(None)`), stock `update_config`; key `probe_count` x != y or even -> command error; `probe.multi_probe_begin()`; per point in a spiral from the centre: `G1` to the point at Z `horizontal_move_z_quick` (5) at `[bed_mesh] speed`, up to 5 probes (`probe_abnormal_retry`); stock `probe_finalize` (mesh built and stored in the profile); `probe.multi_probe_end()` (this module's G29 tail: outlier re-probes, rebuild, `save_profile('default')`); with `enable_bedmesh_offset` the precise G28 re-check; fan restored; limits restored; the mesh's Z temperature-compensation callback; `BED_MESH_OUTPUT` (first run) or the before/after matrix print; Z to 10 at `[bed_mesh]` lift speed, XY to `pos_home`; `virtual_sdcard.bed_mesh_calibate_state = True`; `start_print_temp` from the chamber readings | `cmd_BED_MESH_CALIBRATE` 1728-1986 (1899-1943) | the command; all paths unguarded by `try` | `cmd_BED_MESH_CALIBRATE/{full_3x3, full_3x3_chamber, full_even_count, full_empty_profile, gcode_file_no_mesh}` |
| `BED_MESH_CALIBRATE GCODE_FILE=<file>` (regional; `virtual_sdcard.py:1344` -> `BED_MESH_CALIBRATE_START_PRINT`, `gcode_macro.cfg:1053`) | the same limits and fan; the print's `; MINX/MINY/MAXX/MAXY` header read up to the first `G0`/`G1`; mesh off; lift; the region's points (X outer when `high_low_temp_leveling` and the bed target is below 80, else Y outer, both zig-zag) with `G1` XY at `[bed_mesh] speed` and up to 5 probes each; lift; re-probe of row 0 at X <= 150 and column 0 at Y <= 150; outlier check; fall compensation with the bed target above 80 (`bed_mesh_fall_comp_diagonal`, then `_axis`); the old mesh object rebuilt in place and applied (no profile save); the common tail | 1836-1896 | a mesh loaded, the stored and configured point counts equal, `regional_prtouch_switch`, and not forced to the full mesh by `regional_prtouch_percentage` | `cmd_BED_MESH_CALIBRATE/{regional, regional_out_of_range, regional_missing_file}` (key763 on a missing file) |
| `PRTOUCH_PLATFORM_DET` (also the `platform_board_state_get` webhook) | `G28 Z`; `BED_MESH_CLEAR` (mesh active; not restored); `BOX_GO_TO_EXTRUDE_POS`; `M106 S0`, `M106 P2 S0`; `BOX_NOZZLE_CLEAN`; `G28 Z`; `SET_LIMITS`; per retry: XY to the left pad at `horizontal_move_z`, three bed probes (X steps 3/6/9, lift to probe + 5 x `prth_g28_ahig`), `suspended_det_status = True`, three slot probes with `ZMAX_DIST = horizontal_move_z + slot_depth - bed median`, status from the bed-slot difference against `slot_height_range`; fan restored; `SET_VELOCITY_LIMIT` restored; `M104 S0` | `cmd_PRTOUCH_PLATFORM_DET` 1500-1566 | the command | `cmd_PRTOUCH_PLATFORM_DET/{board_present, board_absent, undecided}` |
| `BED_MESH_CAL_LOOP` | `M104 S<EXT_TEMP>`, `M140 S<BED_TEMP>`, `G28 Z`, `BED_MESH_CLEAR`, `M109`, `M190`, `NOZZLE_CLEAR`; `RUN + 1` passes of `G28 Z`, `BED_MESH_CLEAR`, `NEXT_HOMEZ_NACCU`, `G28 Z`, `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000`, `BED_MESH_CALIBRATE`, `G1 Z5 F600` (and `M84` with `MOTOR_ENABLE=0`); `BOX_MOVE_TO_SAFE_POS`; `TURN_OFF_HEATERS`; a log file `/mnt/UDISK/creality/userdata/bed_mesh_cal_loop` | `cmd_BED_MESH_CAL_LOOP` 2094-2173 | the command | `cmd_BED_MESH_CAL_LOOP/two_passes` |
| `TEST_PRTOUCH` | 20 `G1` moves of +1 mm X from the current position, each with an `E` word, waiting only after the last | `cmd_TEST_PRTOUCH` 1999-2005 | the command | `cmd_TEST_PRTOUCH/moves` |
| `SET_TEMP_NOT_LINEAR`, `SET_CUMULATIVE_HEATING_TIME` | new temperature Z compensation (`now_comp`, the non-linear coefficients): shifts Z of every later meshed move through the mesh's callback | 1357-1373, 2017-2041 | the command | `cmd_SET_TEMP_NOT_LINEAR/*`, `cmd_SET_CUMULATIVE_HEATING_TIME/*` |
| `BED_MESH_PROFILE` (taken over) | stock `ProfileManager.cmd_BED_MESH_PROFILE`, then the Z temperature-compensation callback on the loaded mesh | `cmd_BED_MESH_PROFILE` 1991-1995 | the command; `[homing_override]` runs `LOAD="default"` after every G28 | `cmd_BED_MESH_PROFILE/{loaded, no_mesh}` |

## Cross-module contract

The probe and endstop interface (who calls what on this object) is the surface's table
(`prtouch_v3_wrapper.surface.md`, "The probe and endstop interface"); this page confirms each member
in the method sections above. What this page adds:

| Consumer | Access | Evidence |
|----------|--------|----------|
| `extras/probe.py:142-148` | adds `get_z_compensation_value(pos)` = `g29_adjz` (`bst_zoft` of the last `probe_finish`) to every probe result | source; S `probe_finish/triggered`, `get_z_compensation_value/init` |
| `stepper.py:315` | `get_position_endstop()` = `pos_zoft` (`[prtouch_v3] z_offset`) | source; S `get_position_endstop/init` |
| `extras/homing.py:289-299` | adds `adjust_pos['stepper_z']` (`g28_adjz`, written by `_handle_home_rails_end`) to the homed Z | source; S `_handle_home_rails_end/z` |
| `extras/bed_mesh.py:979-980` (`ZMesh`) | holds `get_z_now_comp` as its temperature callback, set by `cmd_BED_MESH_CALIBRATE` and `cmd_BED_MESH_PROFILE` | source; S `cmd_BED_MESH_PROFILE/loaded` |
| `extras/virtual_sdcard.py:446-447`, `:544` | status `run_dis` (written by `syn_probe`), `bed_mesh_calibate_state` (set `True` by `cmd_BED_MESH_CALIBRATE`; gates the forced mesh at print start) | source; S `cmd_SAFE_MOVE_Z/probe_up`, `cmd_BED_MESH_CALIBRATE/full_3x3` |
| `stock bed_mesh` | `BED_MESH_CALIBRATE` and `BED_MESH_PROFILE` taken over at connect; `bmc`, `phelper`, `pmgr`, `z_mesh` used from inside | S `_build_config/board`; "Takeover of stock bed_mesh commands" |
| `F008_CR0CN240319C13/sensorless.cfg:138-212` (`[homing_override]`) | `PRES_CHECK RUN=1` / `RUN=0` around `BOX_NOZZLE_CLEAN`, then `_HOME_Z` (`:99-136`, native `G28 Z`) | stock config; motion table |
| `master-server` | webhook `platform_board_state_get` (runs `PRTOUCH_PLATFORM_DET`, moves and probes); status keys `on_turb`, `pres_state`, `pres_data`, `g28_nacc` | surface string hits; S `platform_board_state_get/request`, `get_status/*` |

Attributes this module writes that other code reads are tabled per group ("Attributes these
methods write that other code reads", twice). The module sends no events.

## What the surface left open, answered

- `_build_config`, the takeover and the MCU command set: the wrapper's `_build_config` (S: the
  endstop's config commands, then `register_command(name, None)` and the new handler for both mesh
  commands) and "MCU probe protocol" (every config, start, stop and read command on both chips).
- The `resault_prtouch_pres` / `resault_prtouch_apax` / `resault_prtouch_step` formats: "The data
  the replies carry" and `unzip_data` (S).
- What the booleans gate:
  - `enable_accu_g28` (782, default `True`): `prec_get_zeor_z` 1321. The re-check itself runs from
    `multi_probe_end` 1141 only after `NEXT_HOMEZ_NACCU` set `g28_nacc` (S
    `multi_probe_end/g28_accuracy_check`).
  - `regional_prtouch_switch` (814, `True`): the regional path at 1834-1840.
  - `high_low_temp_leveling` (815, `False`; board `True`, `printer.cfg:350`): 1857, the regional
    path's column-major fall compensation with the bed below 80.
  - `enable_not_linear_comp` (821, `True`): the non-linear model at 1300/1311.
  - `chamber_temp_comp_status` (835, `False`): the chamber timer at 1187.
  - `prth_msg_show` (`msg_show`, `False`; board `True`): echo of every `print_msg`, the filtered
    pressure pass of `get_bst_time`, the APAX debug files and charts.
- The UDP debug output: `print_msg` 1254-1258 (S `print_msg/udp_*`): every message that is echoed
  (`msg_show` or `force`), `CHART` titles included, which are not echoed to the console;
  `prth_dbg_ippt` is the host, the port is the literal 21021.
- Motion: "G28 and motion emitted by this module".
- Why `nag_zend` builds three endstops: 871 builds one per character of the pin string, three for
  `'PA0'` (S `__init__/prth_nag_zend_PA10`: four); nothing reads them afterwards (D sweep).
- `chamber_temp_max` read twice (836, 838): D confirms the surface; the second read lands in
  `chamber_comp_inc`'s place with `chamber_temp_max`'s key (issues).

The surface's *inference* items are settled: the takeover of `BED_MESH_CALIBRATE` /
`BED_MESH_PROFILE` (S `_build_config/board`), an ADC pin and CS pins both configured (S
`PrtouchPres._build_config/adc_and_cs`: both lines are sent, both with `idx=0`), the lookups of
`_build_config` (S), and the UDP output (S).

## Concurrency and budget summary

| Path | Runs on | Rate | Blocking and cost |
|------|---------|------|-------------------|
| `PrtouchPres._handle_resault`, streamed frames | `nozzle_mcu`'s serial thread: stock `serialhdl.py:40-68` calls response handlers there, inside the reader's `lock`, at nice -20 | while `READ_PRES` or `TEST_PRES_AMPLITUDE` samples: one call per frame, 1280 samples/s at 5-9 per frame (below), about 140-260 frames/s | two `unzip_data`, a clock conversion per sample, two list extends; in `TEST_PRES_AMPLITUDE` a CSV round written when one fills. Waits for nothing |
| `PrtouchApax._handle_resault` | the same thread | while `AUTO_APAX` extrudes, between `PRES_CHECK RUN=1` and `RUN=0`, under `WAVE_APAX`: one call per frame, at most 1280 samples/s (`apax_acq_tkms` 0.78125 ms, `cfg_regs` 60) at 4-6 per frame, about 210-320 frames/s | three `unzip_data`, a clock conversion and a speed division per sample; under `PRES_CHECK` the 5-wide despike over the held samples; otherwise three ring extends, trimmed past 91 to 76 samples; with `prth_msg_show` and a `WAVE_APAX` file open, a file line per sample and two `print_msg` (with `respond_info`) per frame, from this thread |
| probe session (`probe_prepare`, `probe_finish`) | the homing move on the G-code greenlet (caller `probe.py:79-81`) | per probe: Z-home probes, each mesh point, the platform check, the precise Z checks | `probe_prepare`: `wait_moves` (0.1 s pause, then `cont_prtouch_step` every 0.025 s until the counts are 0) and two start queries. `probe_finish`: two stop queries; `get_bst_time`: a header query and 8-13 reads per pass on `nozzle_mcu` (64 samples, 5-9 per reply), two passes with the board's `prth_msg_show: True`; `get_bst_zoft`: a header query and the step chunks on `mcu`; then the fits. The next move waits for all of it |
| Z-home handlers (`_handle_home_rails_begin`, `_handle_homing_move_end`) | `homing:` events in the `G28` greenlet | per `G28` that homes Z | begin: `BED_MESH_CLEAR`, two fan commands, `disturb_ctl`, `TEST_SWAP` (four queries) before Z moves; end: the re-probes of its method section, each a probe session |
| `_handle_check_chamber_temp_comp` | a reactor timer, armed at `klippy:ready` | every 1.0 s | a temperature read; with chamber compensation on, while printing at or above `chamber_temp_max`, `SET_GCODE_OFFSET Z_ADJUST=... MOVE=1` from the timer each time the rise passes `chamber_comp_inc` |
| `get_status` | status queries | per query | `copy.deepcopy(prtouch_state)` |
| `platform_board_state_get` | webhooks | per request (`master-server`) | runs `PRTOUCH_PLATFORM_DET` to the end: probes and moves |
| `stepper_enable:motor_off` | event | per motors-off | one assignment |
| G-code commands | the G-code greenlet | per command | `READ_PRES` waits in 0.05 s steps for its `C` samples (C / 1280 s); `TEST_PRES` polls every 0.1 s with no timeout; `AUTO_APAX` extrusion runs; `BED_MESH_CALIBRATE` a probe session per point |

Samples per frame, from the firmware's packing (`notes/prtouch_mcu_firmware.md`,
"Buffers and the read-back", "The trigger" for streaming, "Pressure during extrusion (apax)"):
each frame or reply starts every stream afresh, a count byte, 2-bit length codes and an absolute
first value, then per-sample deltas of 1-4 bytes, until the streams pass 41 bytes. Tick deltas
take 3 bytes at 1280 Hz (93750 ticks at 120 MHz). Pressure, two streams: 9 samples per frame with
1-byte data deltas, counted in the decoded `nozzle_mcu` stream of one emulated run
(`tests/emulator/README.md`; `READ_PRES C=12800` against the genuine firmware with a
constant sample): 1425 frames, 12824 samples, all frames but one of 9. With 4-byte deltas 5.
Apax, three streams: 6 with 1-byte data and speed deltas, 4 with 4-byte ones (the same
arithmetic, not measured).

No lock or thread of its own. The two `_handle_resault` run on `nozzle_mcu`'s serial thread, not
the reactor, and share `pres_time`/`pres_data` and the apax lists with the G-code greenlet without
a lock; each list operation is atomic under the GIL. While one runs, that thread delivers no other
`nozzle_mcu` message (clock replies, acks, ADC reports) and completes no query; the C serial queue
keeps receiving. To keep up, a frame's work must stay well below the frame period, 3.1-7.0 ms, on
the T113's one klippy core, with the GIL shared with klippy's main thread. The probe session is
not periodic: its cost is time per probe between the trigger and the next move. Absolute timing
on the T113 is a live item; the ratios of ours to stock for these scenarios are in
"Gates", CPU (the handlers' scenarios 0.56-1.11 for the `.py` form in three interleaved runs).

## Interpreter audit

The port runs both under CPython and compiled at level 2 (`cython_build.md`, "Rules that
follow"), so every construct whose two columns differ in `cython_build.md`'s level-2 table was
looked for in the pseudo-Python above. The division, builtin, `except`, `print`, `max`/`min` and
generator rows were checked mechanically over all 1582 code lines; the `/` rows also against D
(every caller of the C division helper `FUN_000162b4`).

| Construct | Here | Port |
|-----------|------|------|
| `/` between integer constants | none | - |
| `/` on C integers (a `len()` result and a constant: floor division at level 2) | `get_bst_time` 179 (`int(len / 3)`, `int(len * 2 / 3)`), `cmd_AUTO_APAX` 631 (`int(len / 3)`), 669 (`len * 2 / 3`, no `int()`), `get_regional_cal_data` 1828 (`len // 5`, `len * 3 // 5`) | `//`, keeping the `int()` calls where D has them: equal in both forms for every length |
| Python 2 builtins, `iteritems`, `has_key` | none | - |
| constant comparisons of mixed types | none | - |
| an `except ... as` name used after its block | none (`cmd_TEST_PRES_AMPLITUDE` 279, `get_regional_cal_data` 1805 use it inside) | - |
| list comprehension variable after the comprehension | `__init__` 875: the kernel's entry reads the last value the total's comprehension left in the same variable (S `__init__/prth_gas_calr_1`); no other read after a comprehension before the name is bound again | 875 with the kernel's last value made explicit; the stock spelling is *inference* |
| `print` with several arguments | none | - |
| generator expression's outermost iterable | `probe_outlier_check` 1073, consumed at once by `sum()` | as decoded |
| `import x` inside package `extras` | the module-level `from mcu import *`, `gcode`, `toolhead`, `stepper`, `configfile`, `reactor` and `import numpy as np` | `klipper/deviations.md` 6 for the `.py` form |
| `max`, `min` inlined (later arguments evaluated first; ties to the first) | 947, 1074, 1222, 1231, 1304, 1315, 1369, 1705, 1823, 1824, 1911 and the two-argument min/max of `PrtouchApax._handle_resault` 440-441: every argument is free of side effects, so the evaluation order cannot show; the tie rule is CPython's | as decoded; `max(0, ..)` and `min(.., 0.181)` keep the int `0` and the constant on ties (S `get_temperature_compensate/room`, `get_temp_compensate/cooler`) |
| `Contains` | `PrtouchApax.cmd_AUTO_APAX` 518 `in` (a dict), `__init__.lambda6` 880 `in`, `print_msg` 1252 `not in`, `_handle_home_rails_begin` 944 `not in`, `_handle_home_rails_end` 960 `not in` | the operator as decoded ("The tools", the five calls) |

Runtime differences of the `.py` form beyond the table, each in `klipper/deviations.md`: `check_reise`'s
typed arguments (17), function objects (16: the three `__init__` lambdas and `syn_probe`), the
builtins cached at import (13), and the interpreter entries 1-7.

## Port notes

`klipper/modules/prtouch_v3_wrapper.py` is this decode statement by statement, in stock's method order
(the surface's), with stock's names for every method, attribute, nested function and lambda.
Choices where the decode left a form open:

- Constructors: the attribute order and every config call (positional or keyword default, kwarg
  order) are the `init*.txt` captures', so the six captures compare line for line.
- The level-2 constructs of the audit above: `//` for the four C-integer divisions, 875 with the
  kernel's last value read from the kernel itself, comprehension variables named so that none is
  read after its comprehension in either form.
- Placeholder names (`<v>`, `<line>`, the nested-function locals of `syn_probe` and `exten_matx`)
  are the message texts' or V's where they name them, otherwise short names; none is observable.
- 1926/1929: `cal_bst_probe_z(pro_pos[:2])` and `cal_bst_probe_z(None, src_matx[..][..])`, the
  argument lists GCC removed (Unclear 3 of `cmd_BED_MESH_CALIBRATE`); the function ignores both.

Corrections to this decode found by the differential while porting, each fixed above:

- `PrtouchPres.__init__` 38 and `PrtouchApax.__init__` 366 set `printer` only, no `config`
  (`init.txt` attribute listing).
- `PrtouchPres.__init__` 62 and the wrapper's 804-806 wrap the config list in `list()` (D
  `PySequence_List`; S `__init__/board`: `tri_hold` and `clr_probe_pos` are lists).
- The wrapper's 785 default is `[printer] max_z_accel / 2`, 789 reads the second section with
  `default=None`, 812 defaults to `def_hmvz` (D).
- 871 builds one endstop per character of the pin string (D; S `__init__/prth_nag_zend_PA10`).
- `bed_mesh_fall_comp_diagonal` 2086 logs `after comp rotated_matrix` (S).

### FP audit

Every double the module computes from its inputs, with the operation order D shows. Python's
float `repr` is the shortest string that round-trips, so an identical record line means an
identical double; the harness runs both forms against the stock rootfs's own libm and numpy, the
ones the printer uses (on host CPython the 0.5 kernel's last digit differs: `...075` against
stock's `...077`). Constant operands are the same literals; `PyNumber_*` and Cython's C-double
fast paths (`__Pyx_PyFloat_*ObjC`) are the same IEEE operations as CPython's float methods.

| Path | Expressions, as D orders them | S (raw doubles in the record) |
|------|-------------------------------|-------------------------------|
| `get_bst_time` 170-204 | sign flip; median start; nearest-neighbour smoothing; baseline `sum / len` of the middle third and `d - min_val`; `x * cal_fter[2] + prev * cal_fter[2]`; `(d - d_min) / (d_max - d_min)`; `atan((last - first) / 1.0) * 1.2`; `(j / len - 0) * sin + (p - 0) * cos + 0`; `sum(bst_times) / len` | `PrtouchPres.get_bst_time/*`, `/fp_irregular`, `/fp_two_channels` |
| `get_bst_zoft` 346-362 | `round(position, 3)`; `t - last`; `abs(t - bst_time)`; `last - z_contact` | `PrtouchStep.get_bst_zoft/*`, `/fp_irregular` |
| `PrtouchApax._handle_resault` 429 | `round(per_step_mm / (v / mcu_freq), 3)` | `PrtouchApax._handle_resault/buffers`, `/fp_speeds` |
| `cmd_AUTO_APAX` 614-703 | `int((max_pavl[1] + max_pavl[0]) * 1.1 / (acq_tkms / 1000))`; the smoothing of 649; the normalisations and rotations of 675-697; `(median + median) / 2 + oft_rest` | `PrtouchApax.cmd_AUTO_APAX/analysis_*`, `/analysis_fp`, `/analysis_fp_smoothed` |
| `__init__` 873-875 | `e ** (-(x ** 2 + y ** 2) / (2 * r ** 2)) / (2 * pi * r ** 2)`; `entry / sum(flattened)` | `__init__/prth_gas_calr_{1, 0.5, 2.0, 7.3}` |
| `probe_outlier_check` 1019-1127 | `round((y2 - y1) / (x2 - x1) * (x - x1) + y1, 2)`; `sum / len`; `(sum((g - mean) ** 2) / len) ** 0.5`; `mean ± vari * sigma`; the re-probe mean or median; `round(sum(w[m][n] * g[m][n], row-major), 3)`; `round(s - o, 2)` | `probe_outlier_check/*`, `/fp_outliers`, `/fp_gauss_{0.5, 2.0, 7.3}` |
| `_handle_homing_move_end` 922-933 | `z - (position_max - g2x_ahig)`; `abs(sum / len)` over the last three | `_handle_homing_move_end/*`, `/fp_window` |
| `prec_get_zeor_z` 1337-1341 | mean or median of the good probes, else of all; `z - bst_z` | `prec_get_zeor_z/*`, `/fp_mean_all` |
| temperature 1221-1231, 1299-1316 | `(t3 - t2) * (noz - t0) / (t1 - t0) + t2` and its clamp; `a * d ** 2 + b * d + c` and its clamp; the linear difference and the 0-0.2 clamp | `get_temperature_compensate/fp_custom`, `get_temp_compensate/fp_custom`, `get_z_now_comp/fp_linear` |
| `_handle_check_chamber_temp_comp` 1190-1194 | `now - start`; `max + inc`; `start + inc` | `_handle_check_chamber_temp_comp/*`, `/fp_above_max` |
| `cmd_PRTOUCH_PLATFORM_DET` 1532-1553 | medians; `def_hmvz + slot_depth - bed_z_mid` (logged raw); `bed - slot` | `cmd_PRTOUCH_PLATFORM_DET/*`, `/fp_irregular` |
| fall compensation 2045-2090 | numpy `+=` per column or anti-diagonal | `bed_mesh_fall_comp_*` |

Values that reach the record only through `%`-formatting were checked by reading D, with their
formatted text identical in every record: the `AUTO_APAX` run speeds and lengths (550-588), the
`NOZZLE_CLEAR` pad mean and wipe height (1620, 1626), the `TEST_PRES_AMPLITUDE` scale (264), the
`BED_MESH_CAL_LOOP` statistics (2150-2159), the `PRES_CHECK` average (475) and the calibration
timing (1971).

## Gates

`klipper/modules/prtouch_v3_wrapper.py`, both forms: the source run directly (`py`) and built with
`klipper/toolchain/cython_build.sh klipper/modules/prtouch_v3_wrapper.py` (`compiled`).

```bash
tests/klipper/prtouch_v3_wrapper_gates.sh py --perf
tests/klipper/prtouch_v3_wrapper_gates.sh compiled --perf
K2_BOOT_LIVE=1 tests/klipper/prtouch_v3_wrapper_gates.sh py
K2_BOOT_LIVE=1 tests/klipper/prtouch_v3_wrapper_gates.sh compiled
```

| Gate | py | compiled |
|------|----|----------|
| surface (`surface.txt`) | identical but the `__builtins__` line (`klipper/deviations.md` 4) | identical |
| init (`init.txt`, `init.pres_use_hx711-True.txt`, `init.pres_adc0_pin-set.txt`, `init.tmc2209_stepper_z-section.txt`, `init.tmc2209_extruder-section.txt`, `init.prth_nag_zend-set.txt`) | identical after `<cyfunction ` -> `<function ` and `cython_function_or_method` -> `function` (16) | identical |
| differential (`drive.txt`, 260 scenarios) | 253/253 compared; 4 differ only in a function's repr (16, `drive_diff --deviation 16`); 7 left out by name (17) | 260/260, no option |
| probe replay (`replay.txt`, 6 recorded G28 probe windows) | 6/6, no option | 6/6, no option |
| motion safety (`tests/klipper/prtouch_v3_wrapper_motion.py`, 40 table rows) | pass | pass |
| boot drop-in, batch, `tests/emulator/gcode/empty.gcode` | pass with `--mask-caller`, 0 caller-only lines | identical, no masking |
| boot drop-in, batch, `tests/klipper/prtouch_v3_wrapper_boot.gcode` | pass with `--mask-caller`, 0 caller-only lines | identical, no masking |
| boot drop-in, live with the five motor boards, `tests/klipper/prtouch_v3_wrapper_live.gcode` | pass with `--mask-caller`, 2 caller-only lines | `diff.py` exit 0, no masking |

- The seven left-out scenarios are `check_reise/title_int`, `title_int_not_raised`,
  `title_str_subclass`, `err_code_tuple`, `err_code_dict_subclass`, `vals_tuple` and
  `vals_list_subclass` (17). In the full `.py` record they are the only differing scenarios
  besides the four allowed reprs. No scenario needs the error-wording allowance (1).
- The four repr scenarios are `cmd_SAFE_MOVE_Z/probe_up`, `probe_down_clamped`, `z_unhomed` and
  `xy_unhomed` (the `syn_probe` closure handed to `register_callback`); the qualified names match
  exactly.
- Stock logs the `print_msg` lines of `NEXT_HOMEZ_NACCU` and `SET_TEMP_NOT_LINEAR` from
  `gcode:<lambda>:186`, the `.py` form from `prtouch_v3_wrapper:print_msg:1072`; in a boot
  `tests/emulator/launch.py` gives the second the first's caller (3).

### Probe replay

`tests/klipper/prtouch_v3_wrapper_replay.py` drives `probe_finish` once per probe window of a recorded live G28 Z
run: `gzpg_1` to `gzpg_3`, two windows each (provenance in the input's header), extracted by
`tests/klipper/prtouch_v3_wrapper_replay_extract.py` into `tests/klipper/prtouch_v3_wrapper_replay.json`. The two query
commands answer with the recorded replies in their recorded order, so `_handle_resault` and `unzip_data`
run on them unchanged. The record holds every `read_prtouch_pres.send` and `read_prtouch_step.send` with
its arguments, every `print_msg` (the filtered, source and calibrated pressure waves, the step times and
positions, `PROBE_PRES_INFO`, `PROBE_STEP_INFO`) and the state after (`g28_adjz`, `g29_adjz`,
`pro_idxs`). The config is the stock board's, as in the runs (`prth_msg_show: True`); clocks map at the
nominal 120 MHz, each MCU's 32-bit clock unwrapped nearest the one before; `stepper_z` maps steps by its
stock step distance, without the run's position offset, which the runs do not record. Two stock runs give
identical records (`replay.txt`), and ours matches them exactly in both forms. A one-bit change in one
source sample changes the source and calibrated waves, so the comparison reaches the derived values.

Against the emulated runs' `klippy.log`, all six windows:

- the requests: the same `is_src`, `ch`, `idx` and `len` sequence, 17 pressure and 8 or 9 step reads (the
  oid is the scenario's own);
- identical: `pres_bst_indx`, `pres_bst_time`, `step_bst_indx`, `step_bst_time`, `POS`, the filtered,
  source and calibrated pressure waves and `STEP_TIME`;
- `PRES_TIME_CH0_FTR` and `PRES_TIME_CH0_SRC` differ by 0.0001 s in the 4th decimal at up to 15 of 64
  entries: the nominal 120 MHz against klippy's estimate of `nozzle_mcu`'s clock;
- `STEP_DATA` and the poses in `PROBE_STEP_INFO` are the run's values less its stepper offset
  (-340.065 mm, -340.064 after rounding); `bst_zoft` matches in four windows and is 0.001 apart in two
  (0.067 against 0.068, 0.068 against 0.067), because `get_bst_zoft` rounds each position to 3 decimals
  after the offset (`round(mcu_to_commanded_position(d), 3)`) and the replay's positions round from a
  different place.

### Live boot drop-in

With `K2_BOOT_LIVE=1` the gate boots `tests/klipper/prtouch_v3_wrapper_live.gcode` stock, then ours, with
`K2_BOOT_RS485=1 K2_BOOT_IDLE=180` (`tests/emulator/run.sh`), and compares them with
`tests/emulator/diff.py`; the other gates run as in batch mode. Each form's run starts with the host
load checked and no other emulated run going. The gcode holds the commands of this module that reach
the genuine firmware without the probe model and move nothing ("G28 and motion emitted by this
module"): `TEST_SWAP` stops both probe front ends twice, `SAFE_MOVE_Z STA=0`, the default, pulses
the swap line, then `TEST_SWAP` again.

- stock, twice (`tests/emulator/run.sh` by hand, the same three commands): `diff.py` exit 0 between
  the two runs, so the pair is a gate, not an observation.
  Motor discovery and `verify_sys_param` succeed (`motor_ready` true at disconnect, no `key798`,
  `key799` or `key801`). The firmware acks each `stop_prtouch_pres` and `stop_prtouch_step` with
  `err=0` and `expar1=71` (`PRES_VER=71, STEP_VER=71`), as `notes/prtouch_mcu_firmware.md`
  ("Stop and the acks") decodes; `stop_prtouch_step` answers `expar0=0` both times, since `PC7`
  reads low (Renode's GPIO input default, `tests/emulator/models.md`) and nothing joins it to `PA15`,
  so each `TEST_SWAP` prints `!!!Swap Test ERROR!!!` (S `cmd_TEST_SWAP/stuck_low`).
- compiled against stock (the gate): exit 0, nothing masked. All six MCU streams (the
  `nozzle_mcu` stream carries the six `stop_prtouch_pres` in order `sta_swap` 0, 1, 0, 1, 0, 1);
  `klippy.log` 3974 of 3974/3974 lines up to the cut, its `auto_addr` part 249 lines; `rs485.bin`
  and `rs485.rx` 840 bytes and `extruder.rx` 63 bytes up to the cut; the filament rack's lines and
  bytes; both status snapshots.
- `.py` against stock (the gate, `--mask-caller`): exit 0. All six MCU streams; `klippy.log` 3974
  of 3974/3974 lines up to the cut, its `auto_addr` part 243 lines; `rs485.bin` and `rs485.rx` 840
  bytes and `extruder.rx` 63 bytes up to the cut; both status snapshots. Two caller-only lines, the
  two `[TEST_SWAP] PY_VER=78, PRES_VER=71, STEP_VER=71` (`gcode:<lambda>:186` in stock,
  `prtouch_v3_wrapper:print_msg:1072` here; `klipper/deviations.md` 3), none moved to the background
  set. A first run by hand counted one caller-only line and an early `stats` line from `rpi`
  during identify, reported and not compared (`tests/emulator/README.md`, "Reading a run").

### CPU

Ten interleaved stock/ours drive runs, median per scenario (qemu-user on the x86 host, so only
the ratio counts; the T113 itself was not measured), on a host with other work
(1-min load about 14):

| Scenarios | py | compiled |
|-----------|----|----------|
| all 260 | 0.87 (median 0.92, max 4.97) | 0.96 (median 1.03, max 1.52) |
| probe session (32) | 0.89 | 0.97 |
| homing (26) | 0.90 | 1.08 |
| mesh (27) | 0.75 | 0.85 |
| apax analysis (19) | 0.95 | 1.02 |

The run before the fixup gave 0.87, 0.89, 0.92, 0.74, 0.95 (py) and 0.93, 0.96, 1.00, 0.81, 1.00
(compiled). The fixup changed no method of the homing and apax groups (it added one dead store to
`__init__`), but their compiled ratios moved from 1.00 to 1.08 and 1.02: differences of that size
between runs are the host's, and the mesh group's 0.81 to 0.85, where 1127 sits, is within them.
The compiled form is above stock on homing and apax analysis in this run, within that spread.

The `.py` maximum comes from the seven scenarios of 17, at 3.3-4.6x of 0.2-0.3 ms in the run that
broke it down: stock rejects the argument type at the call, the `.py` form runs the method. Without
them the highest was `disturb_ctl/set`, 1.5x of 1.3 ms (three further interleaved runs, median).

## Branch coverage

`tests/klipper/prtouch_v3_wrapper_scenarios.py` drives every method and nested function, through the
methods that call it where it has no entry of its own: 260 scenarios, every branch of the D
listings above with the `None`, empty and raising edges of each input, recorded in
`prtouch_v3_wrapper.drive.txt`. Not driven, each named in its method section:

- the endless waits (`cmd_TEST_PRES`, `cmd_READ_PRES`, the read loops on a `len=0` reply, which
  the stock firmware never sends): a scenario would not end;
- the regional path's per-probe `multi_probe_begin`/`end` (the probe is stubbed; established from
  stock `probe.py` and the two handlers' S cases);
- `exten_matx` on unequal spacings and the regional Y fallback on a non-square grid (every mesh in
  the scenarios is square with equal spacings);
- `nag_zend` beyond construction (nothing reads it);
- allocation failures in C-API calls and attribute lookups on objects stock always has.

## `py_line` map

The lines each D function reports through `AddTraceback` (`cmd_AUTO_APAX`: its `local_12c`
stores), with V's `def` line. Lines missing from a range are statements that cannot fail (the
method sections give them in parentheses).

| Function (D file) | `def` (V) | Reported lines |
|-------------------|-----------|----------------|
| `module` | - | 1, 11-23, 25, 27-34, 36-37, 93, 110, 133, 206-207, 227-228, 291-292, 303-304, 323, 341, 364-365, 413, 425, 464-465, 483-484, 509-510, 720-721, 736-737, 885, 906, 910, 942, 958, 968, 972, 978, 988, 1010, 1136, 1163, 1180, 1186, 1200, 1205, 1220, 1225, 1234, 1240, 1248, 1261, 1272, 1283, 1295, 1307, 1320, 1355-1356, 1376-1377, 1403-1404, 1474-1475, 1489, 1494, 1497-1498, 1568-1569, 1680-1681, 1726-1727, 1989-1990, 1998, 2008-2009, 2015, 2044, 2066, 2092-2093 |
| `PrtouchPres.__init__` | 37 | 37-42, 44-52, 54-57, 59-70, 72-73, 75-78, 80-84, 88-89 |
| `PrtouchPres._build_config` | 93 | 94-98, 100-102, 104-106 |
| `PrtouchPres._handle_resault` | 110 | 110-113, 115-123, 125-126, 128, 130 |
| `PrtouchPres._handle_resault.lambda` | - | 118 |
| `PrtouchPres.get_bst_time` | 133 | 135-136, 138-140, 142-145, 147-150, 152-153, 155-158, 161-164, 167-168, 170, 172-176, 178-181, 183-185, 188-190, 192-202, 204 |
| `PrtouchPres.cmd_READ_PRES` | 207 | 207-224 |
| `PrtouchPres.cmd_READ_PRES.lambda1` | - | 216 |
| `PrtouchPres.cmd_TEST_PRES_AMPLITUDE` | 228 | 228-229, 231-233, 236-239, 241, 243-249, 252-255, 257-258, 260, 263-271, 273-277, 279-288 |
| `PrtouchPres.cmd_TEST_PRES` | 292 | 292-300 |
| `PrtouchStep.__init__` | 304 | 304-313, 315-318, 320 |
| `PrtouchStep.build_config` | 323 | 324-331, 333, 335-338 |
| `PrtouchStep.get_bst_zoft` | 341 | 341-348, 351-353, 355-357, 359-360, 362 |
| `PrtouchStep.get_bst_zoft.lambda2` | - | 355 |
| `PrtouchApax.__init__` | 365 | 365-374, 376-377, 379-383, 385-387, 389-392, 394-396, 398-399, 401-402, 404-405, 407-410 |
| `PrtouchApax._build_config` | 413 | 414-421 |
| `PrtouchApax._handle_resault` | 425 | 425-429, 431-442, 445, 448-454, 456-460 |
| `PrtouchApax.cmd_PRES_CHECK` | 465 | 465-470, 472-479 |
| `PrtouchApax.cmd_WAVE_APAX` | 484 | 484-491, 493-501, 503-506 |
| `PrtouchApax.cmd_AUTO_APAX` | 510 | 510-514, 516, 518-519, 522-523, 526-527, 529-530, 533-534, 537-541, 543-544, 547-552, 554-562, 565-568, 570, 572-573, 575-577, 579-580, 582-591, 594-596, 614-617, 620-623, 626-628, 631-632, 635-639, 641-645, 647-649, 651-653, 655-656, 658-660, 664-665, 669, 672-673, 675-677, 679-680, 684-690, 693-699, 702-703, 705-707, 709-710, 712-716 |
| `PrtouchApax.cmd_TEST_APAX` | 721 | 721-725, 727-730, 733 |
| `PRTouchEndstopWrapper.__init__` | 737 | 737-739, 741-748, 750-765, 767, 770-772, 774-802, 804-812, 814-816, 818-821, 823-826, 828-832, 834-838, 840-845, 848-853, 855, 857-865, 867-868, 870-875, 877-878, 880, 882 |
| `PRTouchEndstopWrapper.__init__.lambda3` | - | 873 |
| `PRTouchEndstopWrapper.__init__.lambda4` | - | 877 |
| `PRTouchEndstopWrapper.__init__.lambda5` | - | 878 |
| `PRTouchEndstopWrapper.__init__.lambda6` | - | 880 |
| `PRTouchEndstopWrapper._build_config` | 885 | 886-897, 899-900, 902-903 |
| `PRTouchEndstopWrapper._handle_homing_move_begin` | 906 | 906-907 |
| `PRTouchEndstopWrapper._handle_homing_move_end` | 910 | 910-911, 914-925, 927-929, 931-933, 937-938 |
| `PRTouchEndstopWrapper._handle_home_rails_begin` | 942 | 942-944, 946-955 |
| `PRTouchEndstopWrapper._handle_home_rails_end` | 958 | 958-960, 962-965 |
| `PRTouchEndstopWrapper._handle_motor_off` | 968 | 968 |
| `PRTouchEndstopWrapper.multi_probe_begin` | 972 | 973-975 |
| `PRTouchEndstopWrapper.probe_prepare` | 978 | 978-985 |
| `PRTouchEndstopWrapper.probe_finish` | 988 | 988-990, 992-994, 996-998, 1000 |
| `PRTouchEndstopWrapper.probe_outlier_check` | 1010 | 1010 |
| `PRTouchEndstopWrapper.probe_outlier_check.exten_matx` | - | 1011, 1013-1015, 1017, 1019, 1021-1026, 1028-1031 |
| `PRTouchEndstopWrapper.probe_outlier_check.exten_matx.lambda7` | - | 1019 |
| `PRTouchEndstopWrapper.probe_outlier_check.genexpr` | - | 1073 |
| `PRTouchEndstopWrapper.multi_probe_end` | 1136 | 1137-1148, 1151-1158, 1160 |
| `PRTouchEndstopWrapper.disturb_ctl` | 1163 | 1163-1171, 1173-1177 |
| `PRTouchEndstopWrapper.register_chamber_temp_comp` | 1180 | 1181-1183 |
| `PRTouchEndstopWrapper._handle_check_chamber_temp_comp` | 1186 | 1186-1192, 1194-1195, 1198 |
| `PRTouchEndstopWrapper.get_status` | 1200 | 1200, 1204 |
| `PRTouchEndstopWrapper.unzip_data` | 1205 | 1205-1207, 1209-1215, 1217-1218 |
| `PRTouchEndstopWrapper.get_temperature_compensate` | 1220 | 1220-1222 |
| `PRTouchEndstopWrapper.get_temp_compensate` | 1225 | 1225, 1227-1228, 1231 |
| `PRTouchEndstopWrapper.run_script_from_command` | 1234 | 1234-1237 |
| `PRTouchEndstopWrapper.delay_s` | 1240 | 1240-1245 |
| `PRTouchEndstopWrapper.print_msg` | 1248 | 1248-1250, 1252-1254, 1256-1258 |
| `PRTouchEndstopWrapper.check_reise` | 1261 | 1261-1262, 1265-1269 |
| `PRTouchEndstopWrapper.wait_moves` | 1272 | 1274, 1276-1277, 1279 |
| `PRTouchEndstopWrapper.gcode_move` | 1283 | 1283, 1285-1292 |
| `PRTouchEndstopWrapper.calc_z` | 1295 | 1295-1297, 1299-1301, 1303-1306 |
| `PRTouchEndstopWrapper.get_z_now_comp` | 1307 | 1308, 1310-1312, 1314-1317, 1319 |
| `PRTouchEndstopWrapper.prec_get_zeor_z` | 1320 | 1320 |
| `PRTouchEndstopWrapper.cmd_SET_TEMP_NOT_LINEAR` | 1356 | 1356-1359, 1361-1362, 1364-1369, 1371-1373 |
| `PRTouchEndstopWrapper.cmd_TEST_BED_MESH_CAL` | 1377 | 1377-1381, 1384-1386, 1389, 1391-1392, 1396-1399 |
| `PRTouchEndstopWrapper.cmd_TEST_REPROBE` | 1404 | 1404-1410, 1412-1413, 1415-1417, 1420-1424, 1426-1427, 1429, 1431-1434, 1436-1441, 1443, 1445-1448, 1450-1459, 1461-1462, 1464-1466, 1468-1471, 1473 |
| `PRTouchEndstopWrapper.cmd_TEST_SWAP` | 1475 | 1475-1479, 1481-1483, 1485-1486 |
| `PRTouchEndstopWrapper.platform_board_state_get` | 1489 | 1489-1492 |
| `PRTouchEndstopWrapper.get_suspended_det_status` | 1494 |  |
| `PRTouchEndstopWrapper.cmd_PRTOUCH_PLATFORM_DET` | 1498 | 1498 |
| `PRTouchEndstopWrapper.cmd_NOZZLE_CLEAR` | 1569 | 1569-1572, 1574-1575, 1577-1581, 1584, 1587, 1590-1592, 1594-1602, 1604-1607, 1609, 1611-1615, 1617-1618, 1620-1621, 1623, 1625-1626, 1628, 1630, 1632-1635, 1638-1643, 1645-1648, 1650, 1653-1659, 1661, 1664, 1666, 1669-1671, 1673, 1675 |
| `PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z` | 1681 | 1681-1689, 1717-1718, 1720-1722 |
| `PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z.syn_probe` | - | 1691-1698, 1700-1705, 1707-1715 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE` | 1727 | 1727-1737, 1739-1744, 1746-1747, 1752-1757, 1759, 1762, 1787, 1832-1838, 1840, 1843-1844, 1855, 1857-1861, 1864, 1866-1869, 1872, 1874-1878, 1881, 1883-1888, 1890-1891, 1893-1896, 1899-1908, 1910-1916, 1919-1921, 1923-1929, 1931, 1933-1943, 1945-1946, 1948-1951, 1953, 1956, 1958, 1960-1964, 1966, 1968-1971, 1974-1980, 1982-1986 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.cal_bst_probe_z` | - | 1759-1760 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry` | - | 1762-1769, 1771-1776, 1779-1781, 1786 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry.lambda9` | - | 1779 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry.lambda10` | - | 1781 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.get_regional_cal_data` | - | 1788-1789, 1791-1793, 1795-1796, 1798-1802, 1805-1806, 1810-1814, 1819-1831 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_PROFILE` | 1990 | 1990-1992, 1995 |
| `PRTouchEndstopWrapper.cmd_TEST_PRTOUCH` | 1998 | 1998-1999, 2001-2005 |
| `PRTouchEndstopWrapper.cmd_NEXT_HOMEZ_NACCU` | 2009 | 2009-2012 |
| `PRTouchEndstopWrapper.cmd_SET_CUMULATIVE_HEATING_TIME` | 2015 | 2015, 2017-2019, 2021-2024, 2026, 2029, 2031, 2034-2040 |
| `PRTouchEndstopWrapper.bed_mesh_fall_comp_axis` | 2044 | 2044-2045, 2047, 2050-2051, 2053-2054, 2056, 2058, 2060-2062, 2064 |
| `PRTouchEndstopWrapper.bed_mesh_fall_comp_diagonal` | 2066 | 2066-2067, 2069-2075, 2078-2079, 2081-2088, 2090 |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CAL_LOOP` | 2093 | 2093-2097, 2099, 2101-2107, 2109-2116, 2118, 2120-2122, 2124, 2128-2133, 2135, 2137-2141, 2144-2145, 2149-2150, 2153-2159, 2161-2167, 2169-2170, 2172-2173 |

## Confidence summary

| Entry | Grade | Basis |
|-------|-------|-------|
| module level, the four `__init__`s, the `_build_config`s | high | D + S + `init*.txt` |
| `PrtouchPres` reads and filters (`_handle_resault`, `get_bst_time`, the three commands) | high | D + S |
| `PrtouchStep` | high | D + S |
| `PrtouchApax` entry, runs, store and save | high | D + S |
| `PrtouchApax.cmd_AUTO_APAX` 614-699 | medium | D + S on synthetic buffers; U1-U6 not observable |
| homing handlers, probe session, `prec_get_zeor_z`, `probe_outlier_check` | high | D + S; nested probing not checked on a printer |
| helpers (`print_msg`, `unzip_data`, `wait_moves`, `gcode_move`, ...) | high | D + S |
| `cmd_NOZZLE_CLEAR`, `cmd_SAFE_MOVE_Z`, `cmd_TEST_*`, `cmd_NEXT_HOMEZ_NACCU` | high | D + S; physical effect not checked on a printer |
| `cmd_BED_MESH_CALIBRATE` and its nested functions | high | D + S on the driven paths; slot-tracked names not observable |
| `cmd_PRTOUCH_PLATFORM_DET`, the remaining mesh commands, fall compensation | high | D + S |
| MCU probe protocol (host side) | high | D + S + data dictionaries; firmware side from `notes/prtouch_mcu_firmware.md` |

## Needs live confirmation

1. Every row of the motion, heater and fan table ("G28 and motion emitted by this module"): the
   commands run and their effect on the printer, including the below-surface wipe moves of
   `NOZZLE_CLEAR` and `PRTOUCH_PLATFORM_DET`.
2. The firmware side of the probe protocol on real hardware: decoded offline in
   `notes/prtouch_mcu_firmware.md` ("The firmware side" above); open are that file's
   "Uncertainties" and the trigger on real CS1237 data.
3. The corexy step slots (`oid_xstp` = `oid_ystp` = `stepper_y`): what the main board counts and
   whether `wait_moves` returns while the A motor still moves.
4. The nested probing inside `_handle_homing_move_end`: the outer `probe_finish` after three or
   more nested start/stop cycles.
5. The regional path's per-probe `multi_probe_begin`/`end` and its fan changes.
6. The real CS1237 data: sample rate, noise, the shapes `get_bst_time` sees, and the APAX
   `fifo_cnt` against what the ring keeps.
7. The macros and commands this module runs but does not define: `SET_LIMITS`, `RESTORE_LIMITS`,
   `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN`, `BOX_MOVE_TO_SAFE_POS` (box's decode),
   `BED_MESH_CALIBRATE_START_PRINT`.
8. The files: `/mnt/UDISK/creality/userdata/pres_test/` and `bed_mesh_cal_loop` on the printer, and
   klippy's working directory for `apax_data/`, `home_probedata/` and `bed_mesh_data/`.
9. The UDP debug datagrams on the printer's network (`prth_dbg_ippt`).
10. `master-server`'s use of `platform_board_state_get` and the status keys.
11. Absolute timing on the T113: the two frame handlers against their 3.1-7.0 ms frame periods on
    `nozzle_mcu`'s serial thread, and the probe session's time per probe ("Concurrency and budget
    summary").
