# Motor-board outputs, the enable input and the get handler

You need this page when you want to know what a motor board drives, and what switches its motor on and off. What the boards
do is on [Motor boards](../firmware/motor/README.md).

What the stock motor-board image drives, what switches its drive on and off, and what command `08` (`get`) does. It serves the
board-output check of the eight `MOTOR_GET` reads (`tests/emulator/board_output_check.py`). It adds to `sensorless_homing.md`
(Pins, Motor control) and `motor_sensorless_model.md`, which decode the stall output, the step input and the encoder.

Evidence:

- **image**: `fw/F008/motor/mot0_023_C30-mot2_002_081.bin` (sha256 `92ff3130...5826`), linked at `0x3000`; addresses are run addresses. The x, y,
  z and z1 boards (`0x81`-`0x84`) all run it: `mot0_023`, `mot1_023` and `mot2_023` are byte-identical (`notes/issues/motor_control_wrapper.md`).
- **static**: LLVM 23.1.4 `llvm-objdump -D --adjust-vma=0x3000 --triple=riscv32 --mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc` of the
  image as `llvm-objcopy -I binary -O elf32-littleriscv`. Every address below was read in that listing. Peripheral addresses follow
  `tests/emulator/renode/ch32v30x.repl` (TIM1 `0x40012C00`, TIM3 `0x40000400`, GPIOA/B/C `0x40010800`/`0x40010C00`/`0x40011000`).
  Objects as in `sensorless_homing.md`: `sys` `0x20001e98`, `ctrl` `0x20000000`, `drv` `0x20000968`, HAL `mcu` `0x20001ccc`.
- **runs**: the check's bench and runs (README, Board output check). Claims marked *inference* are not established.

## Pins

The HAL keeps one descriptor pointer per pin, indexed by the pin code `port << 4 | pin` (array filled at
`0x73ea`-`0x754e`); the `drv` constructor `0x66fe` sets each descriptor's mode (`0x67aa`-`0x6802`; mode 1 analog in,
4 input pull-up, 6 push-pull out, 8 alternate push-pull, as `sensorless_homing.md`'s source notes map them). The index
agrees with every pin decoded before (PA4-PA7, PB3, PB4, PB8) and with USART3 on PB10/PB11.

| Pin | Mode | Role |
|-----|------|------|
| PA0 | out | not decoded: low at init (`0xf584`) and at the encoder check's start (`0xe308`); high and low only inside `0xc63c` (*inference*: the electrical-offset routine) |
| PA1, PA2, PA3 | analog | ADC inputs; `scenarios/motor_81.resc` reads ADC2 ch1 as the bus voltage and ADC1 ch3, ADC2 ch2 as phase currents (*inference* there) |
| PA4 | out | SPI1 chip select |
| PA5, PA7 | alternate | SPI1 SCK, MOSI |
| PA6 | input | SPI1 MISO |
| PA8, PA9, PA10, PA11 | alternate | TIM1 CH1-CH4, the drive outputs (below) |
| PA12, PA15, PB12, PB13 | out | no code found that drives them |
| PB3 | out | stall and protection output (`sensorless_homing.md`) |
| PB4 | input | STEP, TIM3 CH1 |
| PB5 | input | EN (below) |
| PB8 | input | DIR, EXTI8 |
| PB9 | out | not decoded: methods `0x5f42` (high) and `0x5f56` (low); low at init (`0xf55a`) |
| PB10, PB11 | alternate, input | USART3 TX, RX: the RS485 port |
| PC13 | out | toggled by `0x5e80` once every n calls (n at offset `0x14` of its object), low at init (`0xf524`); *inference*: an LED |

## The drive outputs: TIM1

- The four compare registers `CH1CVR`-`CH4CVR` (`+0x34`-`+0x40`) set the drive. The one-channel setter `0x42bc`
  (stores at `0x4310`, `0x4350`, `0x4332`, `0x42ec` for channels 1-4) and the four-channel setter `0x4356` (stores at
  `0x439a`-`0x43a6`) scale a duty by the period and keep a copy in `mcu+0x3a`-`+0x40`. They sit in HAL slots
  `mcu+0xe0` and `mcu+0xe4` (set at `0x58be`, `0x58ca`).
- `BDTR`'s `MOE` is set once: `TIM_CtrlPWMOutputs` (`0x12206`) has one call, at init (`0x4e1e`). `TIM_Cmd` (`0x121ec`)
  stops TIM1 at `0x4e28` (init) and `0x4ca4`, and starts it at `0x4c80`.
- The `drv` duty method `0x5fec` writes the four duties `drv+0x50`-`+0x5c` when the PWM state `drv+4` is 1, and 0 to
  all four otherwise (`0x5ffc`-`0x6010`). The fault path `0xba72` writes 0 to all four and clears `drv+4` (`0xba98`).
  So a board at rest rewrites zeros, and the outputs carry no drive while `drv+4` is 0.

## The enable input and the control switch

- **PB5 is the enable, an input.** The handler `0xb758` (installed at `0xf1ae` in `sys+0x9e0`) reads it through the
  HAL (`0xb766`-`0xb770`) and keeps the level at `sys+0x7a6`, which stock's `MOTOR_CONTROL DATA=4` and `get` DATA 13
  report as the EN pin. On a change 1 -> 0 with the error word `sys+0x42c` at 0 it switches the control on; on
  0 -> 1 it switches it off (`0xb7c8`-`0xb7f2`).
- It runs in every main-loop task: the TIM1 handler `0xe1b8` flags a task once every `sys+0x52` control steps
  (`0xe1d6`-`0xe1ee`), main (`0x10d2e`) then calls the task `0xbdba` (`sys+0x9d8`), and the task, when `sys+0x42` is 1
  (`0xbdc6`), runs the chain at `0xbe38`, whose `0xbe76` calls the handler.
- **The control switch** `0xd75c` is `sys+0xa10`, the routine `05 01` and `05 02` call (`sensorless_homing.md`,
  Motor control). Off (`0xd824`): TIM3 stopped (HAL slot `0x134`, `0x4cd0`), `drv+4` and `ctrl+4` cleared (`0xd82e`,
  `0xd832`). On: `drv+4` and `ctrl+4` set to 1 (`0xd7e2`, `0xd808`), TIM3's count cleared and TIM3 started
  (`0xd804`-`0xd816`).
- So no output pin enables the drive: the image gates it through `drv+4` and the duties it writes.

## `get`, command `08`

- Registered at `0x6202`-`0x6210` with handler `0x102a4`, name `get` (`0x19ba4`). Its binary path (`0x1036a`) takes
  DATA[0] up to `0x12` through the table at `0x1bcc8`, loads one value into the word `gp-0x7b8` and replies with its
  four bytes (`0x1038c`-`0x103ca`).
- DATA 7 (`0x10450`) loads `ctrl+0x2b4`; DATA 8 (`0x1045c`) loads `ctrl+0x380`; stock names them `id_fdb` and
  `iq_fdb`. The path stores nothing else: no peripheral write, no control or drive state.

## What counts as the board's output state

TIM1 `CTLR1`, `CHCTLR1`, `CHCTLR2`, `CCER`, `CH1CVR`-`CH4CVR` and `BDTR`; the level and mode of the output pins (PA0,
PA8-PA11, PA12, PA15, PB3, PB12 and PB13; PB9 and PC13 apart); TIM3 `CTLR1`; and `drv+4` (`0x2000096c`), `ctrl+4`
(`0x20000004`) and `sys+0x7a6` (`0x2000263e`).

## Needs live confirmation

- What drives the motor from PA8-PA11, and what PA0, PB9, PA12, PA15, PB12 and PB13 connect to.
- PB5's wiring. The harness joins it to `mcu`'s `PA9` (stepper enable `!PA9`) only under `K2_BOOT_SENSORLESS`
  (`tests/emulator/options.md`).
