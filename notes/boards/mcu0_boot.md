# mcu0 bootloader: the 12 KB below the app (map)

You need this page when you want to know, address by address, what the main board does before its program starts. In plain
words it is on [the bootloaders](../protocol/boards_bootloader.md).

What the main MCU's bootloader does, read from one printer's flash: how it starts, when it starts the app, and the commands it answers. Nothing here ran
on a board. The emulation and the answers to the way-back questions are in `notes/protocol/boards_bootloader.md`; the app above it is `mcu0_140.md`.

## Evidence and conventions

- **image**: the unit's flash `0x08000000`-`0x08002FFF`, 12288 B, read with `debug_read` through the running app
  (the dump's steps "read mcu0 d" and "read mcu0 g", and the first 12288 B of "read mcu0 w", all identical: `cmp`
  rc 0). The dump tool named the chip `gd32f303xe`. The dump holds unit data and stays outside the repo: this map
  cites addresses, offsets, lengths, constants that a reached instruction uses for control (an immediate or a
  loaded literal), and the vector words the core loads at reset. It never cites a byte run, or a value the code reads from a data area.
- **static**: a recursive-descent walk from the vector table with `arm-none-eabi-objdump` (Thumb), one window per
  block, following branches, calls, `ldr pc` and `tbb` tables and `bx`/`blx` through literal-loaded registers;
  functions that never return are found as a fixpoint. Reached code holds no undecodable word. Pc-relative literals
  are resolved to their values.
- **labels**: F an instruction or a literal in the dump; I inference; M GD32F30x User Manual Rev 3.0; P
  `notes/protocol/flashing.md`. "The same on every unit" is I: one unit was read.

## Layout

| offset | length | what |
|---|---|---|
| `0x0000` | 64 | vector table, 16 words: SP `0x20010000`, reset `0x080004b9`, the other 14 to `0x080004cd` (`b .`) |
| `0x0040` | 5416 | code (4872 B reached), its literal pools (408 B) and two branch tables (84 B) |
| `0x1568` | 6808 | data no instruction executes: the CRC table (`0x1568`, 512 B), the pin list (`0x1768`), the USART and pin tables (`0x1798`, `0x17a0`, `0x17bc`, `0x17d8`), the hardware tag (`0x2f80`, 12 B), the `.data` image (`0x2fa0`, 8 B); the rest is not read |

## Reset and start-up

- `0x080004b8`: `cpsid i`, MSP = `0x20010000`, `bx` to `0x080004d1` (F).
- `0x080004d0`: all NVIC interrupts disabled and unpended (ICER and ICPR words all ones), priorities zeroed, SysTick
  CTRL = 4, ICSR = `0x0A000000` (PendSV and SysTick pending cleared), system priorities zeroed, `cpsie i`; `.data` 8 B
  from `0x08002fa0` to `0x20000000`; `.bss` `0x20000008`-`0x2000100F` zeroed; then `0x08000040`, which never returns
  (F).
- `0x08000040` calls the init and decision `0x08000050`, then the command loop `0x080000a0` (F).

## Init (`0x08000050`)

- VTOR = `0x08000000` (`0x08000058`); FMC wait states 2 (`0x08000654`, F).
- Clocks: `0x080007bc` calls `0x08000c38` (RCU and PMU, not read here; I: 120 MHz from the crystal, as the app sets
  it up, `tests/emulator/renode/gd32f303.repl`) and enables peripheral clocks (F).
- USART0 on PA9/PA10 (`0x08000894`) and USART1 on PA2/PA3 (`0x0800090c`), both 115200 Bd (F: `0x080008e0`,
  `0x08000954`).
- The pin list at `0x08001768` is parsed (`0x08000308`) and each pin set up as an output at its level
  (`0x080007dc`, F; the list itself is data and not cited).
- SysTick (`0x08000570`): clock HCLK/8 (CTRL bit 2 cleared), LOAD `0xFFFFFF`, the count words `0x20001008` and
  `0x2000100c` zeroed, counter stopped (F).

## The start decision (`0x08000072`-`0x08000098`)

1. `0x0800099c` with timeout 15000: SysTick restarted; USART0's STAT RBNE, then USART1's, polled in turn. A byte
   `0x75` on one of them selects it (`0x20000000` = 0 or 1), clears the other's enable bit (CTL0 bit 13), waits for
   TBE and sends `0x75`; it returns 0. Any other byte is dropped. With a timeout other than `0xFFFFFFFF` it returns
   -1 once the elapsed value exceeds the timeout (F).
2. Elapsed (`0x080005b4`): SysTick ticks (24 bits, with a wrap count in the top byte of `0x2000100c`) divided by the
   word at `0x20000004` shifted right by 3, times 1000: whole seconds, so the window ends after the 16th second
   (F). I: the word is the core clock, so a tick is 1/15 us and the window lasts 16 s.
3. `0x75` in time: back to `0x08000040` and the command loop (F).
4. No `0x75`: `0x08000980` checks the app (next section). Valid: `0x08000784` disables and unpends every NVIC
   interrupt, loads MSP from `0x08003000` and `bx` to the word at `0x08003004`, with no test of either word (F).
   Not valid: `0x0800099c` with timeout `0xFFFFFFFF`, the same wait with no end, then the command loop (F).
5. Not on this path: the reset-cause register (`RCU_RSTSCK`, `0x40021024`), the backup registers (`0x40006C00` on),
   any GPIO input register, any RAM word an app could leave. No reached literal, `movw`/`movt` pair or tracked
   access names them (F). The 8 bytes 9 below the reset handler (offset `0x04b0`, 8 B: 9 below the vector's odd value) are not `CanBoot!`
   (compared, rc), so the app's `reset` command writes no bypass word and resets plainly (`mcu0_140.md`).

## The app check (`0x08000980`, `0x080003e8`)

- size = the word at `0x0800320e`. Sizes 0 and `0xFFFFFFFF` fail before any sum (`0x0800040e`-`0x08000422`), and so
  does a size below `0x212` (`0x0800046e`-`0x08000478`) (F).
- sum: CRC-16, MSB first, initial value 0, through the 256-entry table at `0x08001568`, over `0x08003000`-`0x0800320B`,
  then six zero bytes in place of `0x0800320c`-`0x08003211`, then `0x08003212` up to the image's size (F). The table
  equals the table of polynomial `0x1021` and of no other (compared, rc 0). The app is valid when the sum equals the
  halfword at `0x0800320c` (F).
- This reproduces the stored word of the package image `mcu0_140_G32-mcu0_022_000.bin` (offline, rc 0).
- The check covers the vector table and every byte up to the size word's end; bytes after it are not read (I: an old
  app's tail beyond a shorter new image does not matter).

## Command loop (`0x080000a0`)

- Frames: `0x08000ae8` takes bytes until 500 ms of silence after the first; the last byte must be the inverted 8-bit
  sum of the others. `0x08000a6c` sends a frame the same way (F). The command is one byte (`0x08000c0c`).
- Dispatch through the table at `0x08000138` (8 words, after `cmp r3, #7`, F):

| cmd | handler | does |
|---|---|---|
| 0 | `0x080001f2` | version: 25 B, the 12 B at `0x08002f80` (P: `mcu0_140_G32`), `-`, the app's 12 B at `0x08003200` when the app check passes, else 12 zero bytes |
| 1 | `0x080001ac` | update: `0x75`, then the 4-byte length (5 tries, `0x1F` after each failure; 0 is taken), then blocks of up to 2048 B into `0x20000008`, each written by `0x0800065c` at the session's write address, 3 tries; `0x75` per block, `0x20` at the length, `0x21` after the third failed write, `0x1F` and back to the loop on a frame error |
| 2 | `0x0800018a` | start app: check passes, `0x75`, 1000 ms, jump; fails, `0x1F` |
| 3 | `0x08000176` | sector size 2 (2 KB blocks) |
| 4, 5, 6 | `0x0800011a` | none: back to the loop, no reply |
| 7 | `0x08000158` | the chip's 96-bit unique ID, `0x1FFFF7E8`-`0x1FFFF7F3`, 12 B |

## Flash writes

- **Write address and retries**: the write address (`r7`) is `0x08003000` from the loop's start (`0x08000112`) and
  grows by each written block (`0x08000260`). The retry counter (`r6`) is 3 from the loop's start (`0x08000118`) and
  after each written block (`0x08000258`). Neither is reset by a new update command, and the counter is left at 0
  after a `0x21` (`0x080002e2`), so the next failing block takes the path at `0x0800027e` that counts it as written.
- **`0x0800065c(address, buffer, length)`**: unlocks (`0x08000dac`: FMC keys when CTL0's LK bit is set; bank 1 too
  when the density word `0x1FFFF7E0` is above 512). For each 2 KB page it touches, it copies the page into RAM at
  `0x20000808`. When any halfword it will write is not `0xFFFF`, it erases the page (`0x08000e70`) and programs the
  whole merged page by halfwords (`0x08000f9c`); otherwise it programs only the new halfwords.
  - It writes length/2 halfwords, so an odd length drops its last byte.
  - It returns 1 after locking (`0x08000df8`), or 0 at the first failed erase or program, leaving the FMC unlocked.
- **Page erase `0x08000e70`, halfword program `0x08000f9c`**: with the density word at 512 or below they use bank
  0's registers for every address; above it, addresses from `0x0807FFFF` on use bank 1's. Each polls STAT up to
  `0x0FFF0000` times and returns 4 then. Otherwise `0x08000e20` gives 2 for STAT bit 2, 3 for bit 4, and 0 when done
  (R: PGERR and WPERR). No function compares an address with the end of the flash.

## Functions

| address | role |
|---|---|
| `0x08000308` | pin-list parser (`tbb` over the characters) |
| `0x080003e8` | app CRC |
| `0x08000570`, `0x080005b4`, `0x0800060c` | SysTick set-up, elapsed time, delay |
| `0x08000654` | FMC wait states (to `0x08000d98`) |
| `0x0800065c` | flash write of one block (calls `0x08000dac`, `0x08000df8`, `0x08000e70`, `0x08000f9c`; I: unlock, lock, page erase, halfword program; Q3) |
| `0x08000784` | jump to the app |
| `0x080007bc`, `0x08000c38`, `0x080011a8`, `0x080011c4` | clocks, peripheral clock enable, clock query (I by use) |
| `0x080007dc` | apply the pin list |
| `0x08000894`, `0x0800090c` | USART0, USART1 set-up |
| `0x08000980` | app valid |
| `0x0800099c` | wait for `0x75` |
| `0x08000a6c`, `0x08000ae8`, `0x08000c0c` | send a frame, receive a frame, receive the command byte |
| `0x08000e20`, `0x08000e48` | FMC busy waits, bank 0 and bank 1 (I by use) |
| `0x08001090`, `0x08001130`, `0x08001134` | GPIO set-up, set, reset (I by use) |
| `0x080012cc`-`0x08001384` | USART library: baud, word, parity, stop, enables, flag (I by use) |
| `0x08001394`, `0x080014c8` | `memcpy`, `memset` |
