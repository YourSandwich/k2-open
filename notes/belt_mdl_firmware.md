# Belt tension boards - decode of the firmware

You need this page when you change the firmware of the belt boards or build something that talks to them. What the boards do
is on [Belt boards](../firmware/belt/README.md).

The two belt tension boards (`[belt_mdl mdlx]`, `[belt_mdl mdly]`) as their firmware runs them: the part and
core, the board's wiring, how a board gets its address, the RS485 protocol mapped to stock `belt_mdl.py`, the
strain sensor and the slider motor, and what emulating it would take. Firmware `1.1.7.0`, board config
`F008_CR0CN240319C13`. Nothing here was run: the evidence is the disassembly, WCH's SDK and manual, and the
stock host code. Claims marked *inference* are not established; *open* marks an unknown.

## Sources

- The image: `usr/share/klipper/fw/F008/belt/bet0_023_C03-bet0_000_001.bin` in the stock rootfs, 6560 bytes,
  sha256 `a4c03fe286f4da04e8fd31bf50c33717d7bcec6487bc17b050ee17e556075d40`, read in place, never committed.
- WCH's CH32V003 SDK, GitHub `openwch/ch32v003` at commit `42978b5f67a320a066bec86fb5f67b227ebaffaa`,
  `EVT/EXAM/SRC/`, cited as "SDK" with the file name. Copies pinned outside the repo (sha256):
  `Startup/startup_ch32v00x.S` `f8ed60bf...`, `Peripheral/inc/ch32v00x.h` `1d6a0945...`,
  `Peripheral/inc/ch32v00x_gpio.h` `bad5cacb...`, `Peripheral/src/ch32v00x_usart.c` `e2836431...`.
- The CH32V003 Reference Manual V1.9 (CH32V003RM-EN), cited as "RM V1.9": WCH's download
  `https://www.wch-ic.com/download/file?id=358`, sha256 `2758a463045dc6e9ec36600a76317d7c5e75ffd421b5a44d8f58a060e6f271ff`,
  byte-identical to the third-party mirror this file cited before. Pinned outside the repo with WCH's CH32V003 datasheet
  (id=359) and QingKe V2 manual (id=369). Where the SDK states the same fact, the SDK is cited first.
- Stock `usr/share/klipper/klippy/extras/belt_mdl.py`, cited by line.
- `notes/mcu_util_485.decode.md` (the flasher's belt class) and `notes/protocol/msgblock_485.md`.

Method: `llvm-objcopy -I binary -O elf32-littleriscv`, the section moved to `0x2000`, then `llvm-objdump -d --triple=riscv32
--mattr=+e,+c,+xwchc` (LLVM 22.1.8, which knows the WCH `Xwchc` encodings). Every code byte decodes. The 14 undecoded spans
are all data: the version string at `0x2200` and the strings and initialised data from `0x3960`. The jump table at `0x393c`
is data that happens to decode. Addresses below are run addresses, image offset + `0x2000`. No Ghidra run was needed.

## Part and core: CH32V003, QingKe V2A, RV32EC + Xwchc

- **Vector table.** The image starts with SDK `startup_ch32v00x.S`'s table entry for entry: `j handle_reset` assembled
  32-bit (`.option norvc`, word `0x01a0106f`, to `0x301a`), 0, NMI, HardFault, eight zeros, SysTick (12), 0, SW (14), 0,
  then WWDG (16) through TIM2 (38), 39 entries. Two handlers are real: USART1 (32) at `0x2fa4` and TIM2 (38) at `0x2d3c`.
  NMI (`0x2710`) is a bare `mret`; HardFault (`0x2714`) and the rest (`0x2fe8`-`0x3018`, 2 bytes apart) are `j .` loops.
- **ISA.** No instruction names a register above x15 (E); there is no `mul`/`div`/`rem` (no M; `__mulsi3`
  at `0x2234`, `__udivsi3` at `0x2254` with the signed and modulo entries around it). The WCH compressed
  byte and halfword loads and stores are used throughout: `qk.c.lbu`, `qk.c.lhu`, `qk.c.sb`, `qk.c.sh` and
  their SP-relative forms `qk.c.lbusp`, `qk.c.lhusp`, `qk.c.sbsp`, `qk.c.shsp`.
- **Peripherals** (the `lui` bases, SDK `ch32v00x.h`): RCC `0x40021000`, GPIOC `0x40011000`, GPIOD
  `0x40011400`, AFIO `0x40010000`, USART1 `0x40013800`, TIM2 `0x40000000`, FLASH `0x40022000`, PFIC
  `0xE000E000`, SysTick `0xE000F000`. No ADC, I2C, SPI or DMA use.
- **Core set-up** (`0x301a`-`0x309a`): `.data` copied, `.bss` cleared, `mstatus` `0x80`, `intsyscr` (CSR
  `0x804`) 3 (hardware stacking and nesting on), `mtvec` `0x2000 | 3` (the vector table at the image base,
  vectored mode), `SystemInit` (`0x2b94`), then `mret` to `main` (`0x2a86`).
- **Clock.** `SystemInit` turns on HSE, maps PA1/PA2 to the crystal (`AFIO_PCFR1_PA12_REMAP`, SDK
  `ch32v00x.h:1369`), runs the PLL from HSE and switches to it; `SystemCoreClock` is initialised to
  48000000 (`.data` word at `0x20000008`). *Inference*: a 24 MHz crystal, PLL x2. If HSE never becomes ready
  within `0x2000` polls the code skips the PLL and stays on HSI.
- The name's `C03` sits where the motor image (`mot0_023_C30`, CH32V30x) has `C30`.

**Memory.** Linked at `0x2000`, the alias of flash `0x08002000` (RM V1.9, memory map: 16 KB code
flash at `0x08000000`, aliased at 0; 2 KB SRAM at `0x20000000`). Proof: `main` loads `0x3960` (`lui 0x4`,
`addi -0x6a0`, `0x2ab0`), the address of `belt_mdl start!` at image offset `0x1960`. The first 8 KB of flash
are outside the image. *Inference*: Creality's bootloader, which `mcu_util_485` talks to with `F0` commands.
The string `bet0_000_001` at `0x2200` is not referenced by the application. *Inference*: read by that
bootloader as the application's version.

## Wiring, from the firmware's GPIO set-up

| Pin | Mode (SDK `ch32v00x_gpio.h:35-42`) | Role | Code |
|-----|------------------------------------|------|------|
| PC0 | `AF_PP` | USART1 TX, full remap (`GPIO_FullRemap_USART1` `0x80200004`, SDK `ch32v00x_gpio.h:82`; TX/PC0, RX/PC1, RM V1.9 7.2.11.2, 7.3.2.1) | `0x2df4`, `0x2e08` |
| PC1 | `IN_FLOATING` | USART1 RX | `0x2e18` |
| PC3 | `IPU`, output latch high | address strap | `0x23c6`-`0x23f6`, `0x241c`-`0x242e` |
| PC5 | `Out_PP` | CS1237 SCLK | `0x2930`-`0x296c` |
| PC6 | `Out_PP`, then input with pull-up | CS1237 DRDY/DOUT; driven only for the config command | `0x2930`, `0x2716`, `0x2734` |
| PC7 | `Out_PP` | slider motor DIR | `0x2b26`-`0x2b38`, `0x2b74`-`0x2b7c` |
| PD2 | `Out_PP` | slider motor STEP | `0x2af4`-`0x2b0a`, toggled at `0x2d92` |
| PD4 | `Out_PP`, high at boot | slider motor enable: driven low for a move, high when it ends | `0x2b0e`-`0x2b42`, `0x2b5a`-`0x2b6e`, `0x2dae`-`0x2db6` |
| PD1 | input with pull-up (`SystemInit`) | *inference*: the SWIO debug pin | `0x2bdc`-`0x2bfe` |

No pin drives an RS485 driver enable. *Inference*: the transceiver switches direction by itself.

## The address is a strap on PC3

At start-up `0x23fe` fills the reply header at `gp-0x7c8`: head `0xF7`, address `0x21 + (PC3 != 0)`
(`GPIO_ReadInputDataBit(GPIOC, 3)`, `snez`, `addi 0x21`, `0x241c`-`0x242e`), state 0. PC3 has its pull-up on,
so an open PC3 reads 1.

| PC3 | Address | `belt_mdl.py` name (`:541-542`) |
|-----|---------|----------------------------------|
| low | `0x21` | `mdlx` |
| high or open | `0x22` | `mdly` |

The application accepts nothing else. A received burst is kept only when its first byte is `0xF7` and its
second equals this address (`0x2ee4`-`0x2f08`); everything else is cleared. It has no broadcast address and
no discovery or addressing function: the dispatcher takes functions 0-8 and acts on 0, 2, 4, 6 and 8 only.
`mcu_util_485`'s belt discovery at class broadcast `FC` and its assignment from `23` therefore get no answer
from this application. *Inference*: they talk to the bootloader. For the harness, two boards on one bus are
the same image with PC3 held low and high.

## Frames and timing

- **UART** (`0x2dca`): USART1 at 230400 Bd (`0x38400`), 8 data bits, 1 stop, no parity, TX and RX, receive
  interrupt only. At 48 MHz the SDK's divisor (`ch32v00x_usart.c`, `USART_Init`, the same code at
  `0x35fa`-`0x36a4`) gives `BRR` `0x00D0`: 230769 Bd, +0.16 %.
- **Receive** (USART1 handler `0x2fa4`): each byte is appended to a 32-byte buffer at `gp-0x638`; its index
  byte is at `gp-0x618`; the idle counter `gp-0x73c` is set to 1.
- **TIM2** (`0x2cbe`, called with 49 and 47): prescaler 47 and period 49 from 48 MHz, so 1 MHz counting and an
  update interrupt every 50 us (20 kHz). The handler (`0x2d3c`) advances the idle counter while it is non-zero.
  Past 60 ticks, about 3 ms after the last byte, the burst is judged (`0x2ee4`).
- **Queue**: an accepted burst is copied into one of eight 32-byte slots (`gp-0x738`, lengths at `gp-0x744`,
  write index `gp-0x613`, read index `gp-0x614`). The main loop takes one slot per pass (`0x2f64`).
- **Check** (`0x26ae`): CRC-8 polynomial `0x07`, initial 0, unreflected (`0x2384`), over `len` bytes from the
  `len` byte, compared with the byte after them. This is msgblock_485's CRC-8/SMBUS over offsets 2 ..
  `len + 1` (`notes/protocol/msgblock_485.md`), the frame stock `serial_485` builds from `belt_mdl.py`'s bytes
  (`belt_mdl.py:547-562`, `:590-593`). Then the function byte (offset 4) indexes a nine-entry table at
  `0x393c`. A CRC mismatch or a function above 8 is dropped without a reply.
- **Reply** (`0x2432`): `F7`, this address, `len` = payload + 2, state 0, function, data, CRC-8 as above,
  sent byte by byte (`0x2e6e`), each after `TXE`. The wait is bounded by one 100-tick (5 ms) budget counted
  by TIM2 from the start of the reply, not per byte; past it, bytes are written without waiting. A payload
  over 32 bytes is not sent; the largest is 14.

## Functions

The function code is offset 4; "data" starts at offset 5. Multi-byte values are big-endian on the wire, as
`belt_mdl.py`'s `split_to_bytes` and `bytes_to_int` (`:36-50`) expect.

| Code | Request data | Board action | Reply data | Host (`belt_mdl.py`) |
|------|--------------|--------------|------------|----------------------|
| 0 | none | none | `01 02 03 04` (from the word `0x03040102` built at `0x240a`-`0x2412`) | `Get_version` `:312-331`: hardware version `01 02`, software `03 04` |
| 2 | count | reads count x 4 bytes of the flash page into the request slot | `03`, then the page's first three words | `Get_flash(3)` `:332-349`, `get_flash_data` `:350-375` |
| 4 | count, count words | count x 4 <= 64: unlocks, checks write protection, erases the 64-byte page, programs the words, locks; then reads back as code 2 | `03`, then the page's first three words | `write_flash_buf` `:376-395`, `write_flash` `:396-423` |
| 6 | none | none | the last CS1237 sample, sign-extended to 32 bits | `get_adc_buf` `:424-441`, `get_adc` `:442-453` |
| 8 | direction, distance (4 bytes) | replies first; then, for 1 <= distance <= `0xFFFE`, starts the move | the request's direction and distance | `set_move_buf` `:454-473`, `set_move` `:474-495` |
| 1, 3, 5, 7 | - | nothing | no reply | - |

- Codes 2 and 4 always report count 3, whatever was asked (the reply header `0x0302`/`0x0304` at `0x24ec` and
  `0x2586`). The words are the page's bytes as stored, which `write_flash` sent big-endian: `current_place`,
  `idl_adc`, `full_adc` (`belt_mdl.py:353-366`, `:396-408`).
- A code-4 count above 16 writes nothing (`0x29c4`), and the reply still carries the page as it is.
- The page is `0x08003C00` (`lui 0x8004`, `addi -0x400`, `0x2538`/`0x25ce`). Writing it (`0x29b4`), with the
  SDK's bit names (`ch32v00x.h:1146-1160`):
  1. fast-mode unlock, `FLASH_KEYR` and `FLASH_MODEKEYR` (`0x313a`);
  2. `FLASH_WPR` (`0x309e`): bit 15, the last 1 KB, must read 1, not protected (RM V1.9
     16.3.8), or nothing is written;
  3. status flags cleared, `0x31` into `FLASH_STATR` (`0x30a6`);
  4. fast erase of the 64-byte page (`0x3166`: `FLASH_CTLR_PAGE_ER`, `ADDR`, `STRT`, wait for `BSY`);
  5. each word programmed as two halfwords under `PG` (`0x30e6`);
  6. fast lock, `FLASH_CTLR_FLOCK` (`0x3158`).
- An erased page reads `0xFFFFFFFF`, which the host reports as key714/key715, "not calibrated"
  (`belt_mdl.py:368-373`, also `:177-181`, `:497-501`).
- The board keeps no slider position: code 8's reply echoes the request. The host keeps `current_place` and
  stores it with code 4 (`set_place` `:175-191`, `run_tension` `:193-230`, `set_tension` `:231-258`).

Host errors and their board-side cause:

| Key (mdlx/mdly) | Host condition | Board side |
|-----------------|----------------|------------|
| key712/key713 | no reply within 1 s (`:567-573`; `send_data` waits 1 s, `:590-593`) | wrong address, CRC mismatch, an odd or unknown code, or no board |
| key714/key715 | a stored word is `0xFFFFFFFF` (`:177-181`, `:368-373`, `:497-501`) | an erased page: a board never calibrated |
| key716/key717 | computed tension above 600 or below -300 N (`:527-539`) | the ADC sample against the stored calibration |
| key718/key719 | `run_tension` passed 200 rounds (`:198-199`, `:251-255`) | the sample never reached the target band |
| key720/key721 | a calibration word is 0 (`:503-506`) | the stored page |

## Strain sensor: CS1237 on PC5/PC6

- **Sample read** (`0x289c`): SCLK low; wait for DOUT low (data ready), up to 252 polls 1 ms apart
  (`Delay_Ms`, `0x379c`), then read anyway; 27 clocks, each bit sampled while SCLK is high, shifted in;
  the top 24 bits kept (`>> 3`) and sign-extended from bit 23.
- **When** (`0x297e`, every main-loop pass): DOUT is polled; a high level arms a flag, and the next low level
  reads a sample into `gp-0x7a0` (`0x29a4`-`0x29ae`), the value code 6 returns. So a sample is taken once per
  data-ready edge the configuration read below leaves.
- **Configuration** (`0x2758`): 29 clocks, the 7-bit command `0x56` driven MSB first on PC6, PC6 switched to an
  input with pull-up (`0x2716`) for clock 37, 8 bits read on clocks 38-45, clock 46. This is the CS1237
  configuration read (command `0x56`; `tests/emulator/renode/CS1237.cs` header cites the manual for
  the sequence). The value read is discarded. It runs at start-up, 2 ms after the pins are set up (`0x2930`),
  and every 100000 main-loop passes (`0x2abc`-`0x2adc`). Nothing writes the configuration, so the chip keeps
  its reset configuration (`0x0C`, 10 Hz conversions, per that header).
- **The sample the configuration read takes**: it first waits for DOUT low, `Delay_Ms(1)` per failed poll, up to
  `0xfc` polls (`0x2770`-`0x289a`), and its 29 clocks (`0x278a`-`0x27b2`) only toggle PC5, never reading PC6.
  So it consumes the conversion that just became ready and stores it nowhere. `gp-0x7a0` is written only at
  `0x29ae` and read only by code 6 (`addi a0, gp, -0x7a0`, `0x2636`), so until the next conversion is read code
  6 answers the sample before (`notes/issues/belt_mdl.md`).

## Slider motor: step and direction

- A code-8 move (`0x2680`, `0x2b5a`): PD4 low, PC7 = the direction byte (`run_tension` sends 1 to raise the tension,
  `belt_mdl.py:223-225`), then `(distance << 16) / 500` half-steps into `gp-0x74c`.
- The TIM2 handler toggles PD2 once per tick while half-steps remain: 10 kHz steps. At zero it sets PD4 high.
  A new move replaces a running one.
- Time per distance unit: `65536 / 500 x 50 us`, about 6.55 ms. The host waits `distance x 0.0132 s` after
  each move (`:479-482`), about twice the board's time. Its comments give the position unit as 1 um
  (`belt_mdl.py:61`, `:66`) and as 0.01 mm (`:363`, `:397`). *Open*: the unit, and the mechanics behind 131
  half-steps per unit.

## Stock defects a caller can hit

- **Receive buffer bound.** The 32-byte buffer's index is never bounded (`0x2fc2`-`0x2fd4`), and the index
  byte sits right after the buffer. A burst over 32 bytes, from any device on the shared bus, writes into the
  index and beyond. Frames less than 3 ms apart form one burst, judged by its first two bytes, so a frame for
  this board that follows another device's frame within 3 ms is lost. When the burst ends, the idle judge
  clears the buffer with `memset(buf, 0, index)` (`0x2f46`-`0x2f4e`); an index corrupted above 46 zeroes the
  variables after the buffer, `Delay_Ms`'s `p_ms` and `p_us` (`gp-0x60c`, `gp-0x60a`) included, and every
  delay returns at once until the next reset (`notes/issues/belt_mdl.md`).
- **Code-2 count.** A count above 6 reads more than the request slot holds (count x 4 bytes from offset 6 of
  a 32-byte slot, `0x252a`-`0x254a`), into the next slots. The host always sends 3.
- **Boot banner on the bus.** `printf("belt_mdl start!")` (`0x2ab8`) writes through USART1 (`0x3822`,
  `0x37d6`), so 16 bytes, the text and a newline, go out on the RS485 bus 100 ms into each start-up.

## Emulation route

The genuine image needs (the gaps as assessed before building; results in the next section):

| Piece | Exists | Gap |
|-------|--------|-----|
| RV32EC core | Renode's `RiscV32` | was open; the probe settled it: `rv32ec_zicsr` runs the image |
| Xwchc | `QingKeCore.cs:27-34` installs all eight forms the image uses | none seen |
| interrupt controller, V2A PFIC at `0xE000E000`, vectored `mtvec`, `intsyscr` stacking | `QingKePFIC.cs` (V4 PFIC on Renode's CLIC), `QingKeCore.cs` (`intsyscr`, HPE) | V2A register differences against the RM, to compare |
| SysTick (only `Delay_Ms` uses it) | `QingKeSysTick.cs`, V4's 64-bit counter | V2A's is 32-bit; the image writes only the low words, and `Delay_Ms` returns on the V4 model |
| USART1 | `CH32USART.cs` (the motor boards') | the same register map; needs the RXNE interrupt |
| TIM2 update interrupt at 20 kHz | Renode's `STM32_Timer` (`ch32v30x.repl` uses it for TIM1) | works unchanged; the 20 kHz interrupt is a small part of the cost |
| GPIO A/C/D, AFIO, RCC | `STM32F1GPIOPort`, `STM32F1AFIO`, the Python RCC of `ch32v30x.repl` | a CH32V003 `.repl`; RCC ready bits for HSE and PLL |
| flash controller, fast page erase and program, `WPR` | none (the CFS's model is GD32's FMC) | a small model: fast-mode keys, 64-byte page erase, halfword program, `WPR` reading writable |
| CS1237 | `CS1237.cs`, configuration read included | its analog input from the slider's steps instead of stepper_z's |
| strain against slider position | none | a scenario: counts as a function of PD2/PC7 steps, so `run_tension` converges |
| two boards on the bus | `rs485_bus.py` parties | PC3 held low on one, high on the other; the flash page as a scenario input (a calibrated page, or erased for key714) |

A protocol model on `rs485_bus.py` instead: the five codes, the CRC, a page per board kept in a file, the
sample from a scenario. It is small, but it would answer at once where the board waits 3 ms for the idle gap,
and it would skip the boot banner and the receive-buffer behaviour above.

Renode 1.17 runs the image with `cpuType`
`rv32ec_zicsr` and `QingKeCore.cs`, through start-up and peripheral set-up, with no trap, and the Xwchc
stores land right (the `F7 21` header, both GPIO CFGLR words as the SDK's `GPIO_Init` computes them). So the
genuine image is what runs.

## Emulation (tests/emulator)

**Files.**

- `renode/ch32v003.repl`, the chip. Reused: the CLIC, `QingKeCore`, `QingKePFIC` and `QingKeSysTick` (V2A's
  32-bit SysTick is the V4 model's low words) and `STM32F1GPIOPort`. New: the RCC (ready bits follow their
  enables, SWS follows SW) and the flash controller (fast-mode keys, the 64-byte fast page erase to 0xFF,
  `FLASH_WPR` reading writable), both Python peripherals as in `ch32v30x.repl`, and `renode/CH32Timer.cs` for
  TIM2: an up-counting timer with ATRLR + 1 counts per cycle (RM 10.3.5), where Renode's `STM32_Timer` counts
  ATRLR.
- `renode/belt.repl`, the board: the CS1237 on PC5/PC6, STEP (PD2) and DIR (PC7) feeding its step count.
  `CS1237.cs` is reused unchanged.
- `renode/belt.resc`, one board on a `BlockPtyTerminal` for `rs485_bus.py`.
- `scenarios/belt_21.resc` and `belt_22.resc`, harness inputs:
  - the strap: PC3 low or high;
  - a calibrated flash page: `current_place` 1000 or 1200, `idl_adc` 1000000, `full_adc` 1100000;
  - the strain law: `idl_adc` at the start position plus 1 count per DIR-high step, no noise.

**Deviations.**

- SRAM is mapped as 4 KB, since Renode maps in 4 KB pages. The image never reaches above `0x20000800`.
- The bootloader is not emulated: the image starts at `0x2000` through `qingke.resc`, and the 8 KB below stay
  erased.
- `PerformanceInMips 48` is an inference and an upper bound. The image runs from flash with one wait state
  (`FLASH_ACTLR` `LATENCY` 01, written by `SystemInit`).
- USART1's interrupt is CH32USART's RXNE IRQ (`(RXNE || ORE) && RXNEIE`, RM 12.9 table 12-1), wired to vector
  32. The board bench below passes with that model.

**Verification** (2026-10-03):

- Start-up:
  - RCC CTLR `0x03030083` and CFGR0 `0x0001000A` (HSE, PLL, SW = PLL), USART1 BRR `0xD0`;
  - `Delay_Ms` returns on the SysTick model;
  - the TIM2 handler runs 20 times per ms, 50 us apart (`CH32Timer.cs`; on `STM32_Timer` it was 49 us).
- One board on a plain PTY: every function as this decode says, byte for byte:
  - the boot banner, the version, an erased page (twelve `FF`);
  - a code-4 write read back through code 2;
  - the move echo;
  - code 1, a CRC error and the other address all silent.
- Both boards through `belt.resc` and their scenarios:
  - each answers only its strap address and reads back its page;
  - the ADC reads 1000000 at rest and 1006553 after a 100-unit move: `(100 << 16) / 500` half-steps, 6553
    rising STEP edges.

**Speed** (2026-10-03, one board as `belt.resc` builds it, no bus traffic):

- 4.90 host s per virtual s, the median of 29 windows of 1 virtual s (3.79-6.22), at host load 18-23: 0.20x
  real time. In a live gate run `belt21` took 344 host s for 64.5 virtual s.
- Where the virtual time goes (1 virtual s in steady state, `LogPeripheralAccess`):
  - 48M instructions, no `WFI`.
  - About 48% in `Delay_Ms`'s SysTick poll (`0x37c6`): 481 `Delay_Ms(1)` calls, about 7.6M `STK_SR` reads. The
    main loop runs the CS1237 configuration read every 100000 passes (`0x2abc`-`0x2adc`), and that read waits
    for data ready in 1 ms steps. The main loop has just read the last conversion, so each wait runs about
    96 ms, five times per second.
  - The main loop: about 0.5M passes of 49 instructions, each with one GPIOC `INDR` read and two Xwchc
    instructions, each a C# callback.
  - TIM2: 20409 interrupts on `STM32_Timer` (20000 on `CH32Timer.cs`), each with two `qk.c.lhu` and one
    `qk.c.sh` on TIM2.
- Warm cost per access: one access and a jump per loop
  (measured in Renode), first round discarded, host load 14-19:

  | Access | ns per loop |
  |--------|-------------|
  | SRAM load | 3.4 |
  | `afio` read (`ArrayMemory`: the floor of any peripheral access) | 282-285 |
  | `STK_SR` | 286-350 |
  | USART1 `STATR` | 305-373 |
  | GPIOC `INDR` | 428-433 |
  | TIM2 `SR`, `lw` / `qk.c.lhu` | 487-565 / 508-514 |
  | `qk.c.lbu` / `qk.c.sb` on SRAM | 336-343 / 549-575 |

- That accounts for about 3.0 s per virtual s: the SysTick polls 2.2 s, the main loop 0.67 s, TIM2 about
  0.04 s, the instructions about 0.08 s. The rest of the measured 3.8-6.2 s is not broken down; the speed runs
  saw a higher host load than the cost loops.
- Known limitation: the boards cannot keep real time. About half the measured cost is stock's own busy-wait,
  each poll at the peripheral floor, so a cheaper SysTick model gains nothing; a faster Xwchc path for SRAM
  would gain at most about 0.15 s per virtual s. Two stock runs therefore stay unequal through the two
  stock defects below.
- A way that was not built: fast-forwarding the SysTick poll. Read from the IL of Renode 1.17's
  `Infrastructure.dll` and `Renode.dll`:
  - The primitive: `BaseCPU.SkipTime` adds instructions to skip. The CPU loop (`BaseCPU.CpuThreadBodyInner`)
    skips them in chunks bounded by the nearest clock-source limit and executes nothing until the whole skip is
    spent, so an interrupt raised inside a skip is taken at its end. A C# PC hook (`ICPUWithHooks.AddHook`)
    runs on the CPU thread, where a skip may be set.
  - Renode's own wrapper, `EnableTimeSkip <symbol>` (U-Boot `udelay` mode), skips a whole delay function and
    returns. It needs a symbol (the image has none), leaves the SysTick registers and `a0`/`a4`/`a5` as if
    nothing ran, and defers about 20 TIM2 interrupts per ms to the skip's end. Not usable.
  - The route: a C# hook at `0x37c6` (the loop `lw STK_SR`, `andi 1`, `beqz`) skips k instructions. k is a
    multiple of 3, at most the instructions to the nearest clock limit, and covers only iterations whose `lw`
    would read `CNTIF` 0 by `QingKeSysTick`'s own time; the hook sets `a4` to 0 when k > 0. The exit read and
    every interrupt entry then happen on executed instructions. It installs only on Renode 1.17.0 with the
    expected `Infrastructure.dll` and the image's `Delay_Ms` bytes at `0x379c`-`0x37d2`.
    `InstructionsToNearestLimit` is private: a guarded reflection read, or TIM2's next update from its registers.
  - Identity criterion, as for `CYCCNT`:
    1. A diagnostic mode runs the stock loop. At every hook hit it checks that exactly k instructions later,
       with no interrupt taken, PC is `0x37c6`, `a4` is 0, `a5` is `0xE000F000`, every other register and all
       SRAM are unchanged, and no `STK_SR` read returned `CNTIF` set. Zero mismatches over long one-board
       benches and runs of the whole printer.
    2. On the one-board bench, fast mode and stock give identical peripheral accesses apart from the `0x37c6`
       reads (as executed plus skipped instruction count, PC, peripheral, offset, value), an identical CS1237
       transaction log, and identical registers and SRAM at the same virtual instants.
    3. In runs of the whole printer a USART byte arriving during a skip is taken at its end, at most one TIM2 period later;
       the diagnostic mode counts those separately.
  - Estimated gain, *inference*: it removes the SysTick term, 2.2 of the 3.0 accounted s per virtual s, for
    about 0.4-0.8x under load 18-23. Not real time, and the bus stays host-paced.

**What was compared.**

- In emulated runs with the board scenarios (`K2_BOOT_RS485`, `K2_BOOT_BELT`, script
  `tests/emulator_runs/gcode/belt.gcode`), every BELT_MDL_* request and reply on the bus is as decoded.
- Two runs of stock differ. The MCU host clock printed in G-code output is masked
  (`tests/emulator_runs/diff.py`). What remains are two emulation-speed effects on the stock receive defect above,
  recorded, not tuned away. The boards run at about 0.2x real time (Speed, above) against a bus paced in host
  time, so a board's 3 ms idle window spans about 15 ms of bus traffic and its bursts run long:
  - Lost frames: a request inside another device's burst is dropped, and serial_485 retries it. One lost belt
    request in 33 over three runs.
  - ADC 0: a burst over 32 bytes corrupts the index, and the idle judge's `memset` zeroes `p_ms` and `p_us`.
    The CS1237 ready waits (252 polls x `Delay_Ms(1)`) then time out at once, and the board clocks the chip
    between conversions. Both instrumented runs show five such transactions per board; a code-6 reply carries
    0 when one meets a host read, in five of seven emulated runs.
    - Confirmed from the boards' memory at each zero read: `p_ms` and `p_us` were 0 in all ten dumps, five per
      board, against 6000 and 6 on a one-board bench.
    - Ruled out on the way: a model power-down, a stale port level, an early return of `Delay_Ms` on the
      SysTick model.
    - `CS1237.cs` is unchanged: it follows the datasheet where the datasheet speaks.

## The gate this enables

`BELT_TENSION` (`gcode_macro.cfg:823-846`) through `tests/emulator_runs/gcode/`, stock against ours, in live mode
with the boards above. It also needs `G28 X Y` (sensorless homing) and
`BOX_MOVE_TO_SAFE_POS` (`box_wrapper`). `set_tension` also drives `MOTOR_CONTROL` and `FORCE_MOVE`
on the X and Y steppers between rounds (`belt_mdl.py:235-249`).

## Needs live confirmation

- The PC3 strap levels on the two boards of a unit, and which board sits on which belt.
- The crystal (24 MHz is an inference) and that HSE starts.
- The transceiver's direction switching, and whether the boot banner reaches the bus.
- The slider's mechanics: half-steps per micrometre and the tension against position.
- The bootloader in the first 8 KB, its discovery at `FC` and its addressing.
- What the CS1237 does with clocks while no conversion is ready; its manual (Rev 1.1, 2.6.4-2.6.7) starts every
  sequence at data ready and says nothing else.
- How often a unit's bus carries a burst over 32 bytes with no 3 ms gap, the trigger of the delay corruption.
