# noz0 bootloader: the 12 KB below the app (map)

You need this page when you want to know, address by address, what the nozzle board does before its program starts. In plain
words it is on [the bootloaders](../protocol/boards_bootloader.md).

What the nozzle MCU's bootloader does, read from one printer's flash: how it starts, when it starts the app, and the commands it answers. Nothing
here ran on a board. The emulation and the answers to the way-back questions are in `notes/protocol/boards_bootloader.md`; the app above it is
`noz0_130.md`. It is another build than `mcu0_boot.md` (12045 of 12288 bytes differ) with the same protocol; this map names the differences.

## Evidence and conventions

- **image**: the unit's flash `0x08000000`-`0x08002FFF`, 12288 B, read with `debug_read` through the running app
  (the dump's steps "read noz0 d" and "read noz0 g", and the first 12288 B of "read noz0 w", all identical: `cmp`
  rc 0). The dump tool named the chip `gd32f303xb`. Citing rules, walk and labels as in `mcu0_boot.md`.

## Layout

| offset | length | what |
|---|---|---|
| `0x0000` | 304 | vector table, 76 words: SP `0x20008000`, reset `0x080003a9`, 13 entries to `0x080003a7` (`b .`); no other entry is a Thumb address in the image |
| `0x0130` | 4596 | code (4150 B reached), its literal pools (380 B) and the command table (32 B) |
| `0x1324` | 220 | data no instruction executes: the pin list (`0x1324`), clock tables (`0x1339`), the transparent-mode message (`0x1351`, 7 B), the USART table (`0x1358`), pin tables (`0x1360`, `0x137c`), the hardware tag (`0x1398`, 12 B), the `.data` image (`0x13b8`, 4 B) |
| `0x1400` | 7168 | erased (every byte `0xFF`) |

## Reset and start-up

- `0x080003a8`: `cpsid i`, MSP = `0x20008000`, `bx` to `0x080010b5` (F).
- `0x080010b4`: interrupts disabled, unpended and zeroed in priority, SysTick and ICSR as in `mcu0`; `.data` 4 B from
  `0x080013b8` to `0x20000000`; `.bss` `0x20000004`-`0x2000180B` zeroed; then the main function `0x080006c4`, which
  never returns (F).

## Init (`0x080006c4`)

- VTOR = `0x08000000` (`0x080006ce`); FMC wait states 2; the internal 8 MHz oscillator on and waited for (F).
- The crystal on, polled at most 65535 times (`0x0800074c`-`0x08000758`); never ready, the bootloader stops in
  `b .` at `0x08000760` (F). Then the PLL from the crystal, the PMU's high-driver mode, the PLL as system clock (F;
  I: 120 MHz, crystal / 2 x 30).
- SWJ: AFIO PCF0 bits 24-26 set to `010` (`0x08000808`-`0x08000820`; M: JTAG off, SW-DP on).
- SysTick: clock HCLK/8, LOAD `0xFFFFFF`, the count words `0x20000804` and `0x20000808` zeroed, stopped (F).
- The pin list at `0x08001324` parsed and applied as outputs at their levels, inline (`0x0800085a`-`0x08000be6`, F).
- USART2 on PB10/PB11 and USART1 on PA2/PA3, both 115200 Bd (F: `0x0800099e`, `0x08000a32`).

## The start decision (`0x08000a62`-`0x08000a7e`)

1. `0x08000578` with timeout 15000: SysTick restarted; USART1's STAT RBNE, then USART2's, polled in turn. A byte
   `0x75` on one of them selects it (`0x20000000` = 0 or 1); `0x75` goes back through the USART table on that port.
   The other USART stays enabled (unlike `mcu0`). Other bytes are dropped (F).
2. Elapsed (`0x0800043c`): SysTick ticks with a wrap count in the top byte of `0x20000808`, divided by 15000
   (`movw r3, #15000`, F): milliseconds at a 15 MHz SysTick (I: HCLK 120 MHz), so the window ends after 15.001 s.
3. `0x75` in time: on to the command loop `0x08000a82` (F).
4. No `0x75`: the app check `0x08000650`. Valid: `0x08000404`, the same jump as `mcu0`'s (every NVIC interrupt
   disabled and unpended, MSP from `0x08003000`, `bx` to the word at `0x08003004`, neither word tested). Not valid:
   `0x08000578` with timeout `0xFFFFFFFF`, then the command loop (F).
5. Not on this path, as for `mcu0`: the reset-cause register, the backup registers, GPIO inputs, an app's RAM word
   (F). The 8 bytes 9 below the reset handler (offset `0x03a0`, 8 B: 9 below the vector's odd value) are not `CanBoot!` (compared, rc).
6. USART2 faces the device behind `noz0` (P, transparent mode): a `0x75` from that side inside the window also
   keeps `noz0` in its bootloader (F for the code; I for what that device sends after a reset).

## The app check (`0x08000650`, `0x08000620`)

- size = the word at `0x0800320e`. Sizes 0 and `0xFFFFFFFF` fail first (`0x0800067c`-`0x08000680`), then any size up
  to 529 (`0x0800069c`-`0x080006a4`) (F).
- sum: CRC-16 computed bit by bit, polynomial `0x8005` (`movw r5, #32773`), MSB first, initial value 0
  (`0x08000656`), over `0x08003000`-`0x0800320B`, six zero bytes in place of `0x0800320c`-`0x08003211`, then
  `0x08003212` up to the image's size; valid when equal to the halfword at `0x0800320c` (F).
- This reproduces the stored word of the package image `noz0_130_G30-noz0_021_000.bin` (offline, rc 0).
- So the two bootloaders guard the same header word with different polynomials: `0x1021` on `mcu0`, `0x8005` here.

## Command loop (`0x08000a82`)

- Frames: `0x080004b4` takes bytes, the last the inverted 8-bit sum, and checks the frame as soon as it holds the
  caller's data length plus one (`0x080004fe`); the command loop asks for one data byte (`0x08000b02`), so a command
  is taken on its second byte. A shorter frame ends after 500 ms with no further byte, the timer restarted at each
  byte (`0x080004fa`, `0x0800050a`-`0x0800051a`). `0x080001a4` sends a frame (I by use). The version reply is built
  once at entry: the 12 B at `0x08001398` (P: `noz0_130_G30`), `-`, the app's 12 B at `0x08003200` (F).
- Dispatch through the table at `0x08000b2c` (8 words, after `cmp r3, #7`, F):

| cmd | handler | does |
|---|---|---|
| 0 | `0x08000e00` | version: 25 B; the app part zeroed when the app check fails |
| 1 | `0x08000e54` | update: `0x75`, the 4-byte length (5 tries, `0x1F` each; length 0 is `0x1F`), then blocks of up to 2048 B into `0x20000004`, each written at the session's write address (next section), 3 tries; `0x75` per block, `0x20` at the length, `0x21` after the third failed write, `0x1F` and back to the loop on a frame error |
| 2 | `0x08000e32` | start app: check passes, `0x75`, 3000 ms, jump; fails, `0x1F` |
| 3 | `0x08000e50` | sector size 2 (2 KB blocks) |
| 4 | `0x08000c48` | transparent mode (next section) |
| 5 | `0x08000dda` | check passes: `0x05`, 500 ms, jump; fails, `0x1F` |
| 6 | `0x08000afa` | none: back to the loop, no reply |
| 7 | `0x08000be8` | the chip's 96-bit unique ID, `0x1FFFF7E8`-`0x1FFFF7F3`, 12 B |

## Transparent mode (command 4, `0x08000c48`)

1. The other USART (`r6`, the one the window did not select) is set to 230400 Bd and sends the 7 B at
   `0x08001351`, then 100 ms, then back to 115200 Bd (F; I: a request to the device's app to enter its bootloader).
2. A handshake with the device (`0x08000cb4`-`0x08000d5e`), each wait 100 ms at most: a `0x01` from it (waited for,
   not required), `0x75` to it, its answer, `03 FC` to it, then two bytes that must sum to `0xFF` ([s, ~s]).
   Otherwise `0x1F` goes to the host and the loop resumes (F).
3. `0x75` (`75 8A`) to the host, then the relay (`0x08000d6c`-`0x08000dd8`, F): every byte from the host goes to the
   device unchanged; every byte from the device goes to the host, except `0x05`, which ends the relay with `75 8A` to
   the host and returns to the command loop.
4. So P's exit frame `05 FA` passes to the device, and the relay ends on the device's own `0x05`. *(I)* The device's
   bootloader answers its start command with `05 FA`, as `noz0`'s own command 5 does, and with `1F` when its app
   check fails; then the relay goes on, as in P's "Ways stock leaves a board stranded" (`noz0` refuses
   exit-transparent). *(I)* A `0x05` inside any longer device reply, such as a checksum byte, ends the relay early.

## Flash writes

- **Write address and retries**: the write address (`r8`) is `0x08003000` from the loop's start (`0x08000af2`) and
  grows by each written block (`0x0800104e`). The retry counter (`r9`) is 3 from the loop's start (`0x08000af6`) and
  after each written block (`0x08001028`). Neither is reset by a new update command. After a `0x21` the counter is 0,
  and the next failing block takes `0x08001046`, which counts it as written.
- **Per block**, inline (`0x08000e9e`-`0x080010a0`):
  1. Unlock when CTL0's LK bit is set (keys `0x45670123`, `0xCDEF89AB`).
  2. With the density word `0x1FFFF7E0` at 512 or below, erase the 2 KB page at the write address unconditionally
     (`0x08001074`-`0x0800109e`); above it, addresses from `0x0807FFFF` on use bank 1 (`0x08000efc`-`0x08000f34`).
  3. Program length/4 words from the buffer, clearing each buffer word after it (`0x08000f74`-`0x08000fea`). A length
     that is not a multiple of 4 drops its last 1-3 bytes.
  4. Lock.
- **Busy waits** `0x08000130` (bank 0) and `0x08000164` (bank 1) poll STAT up to `0x0FFF0000` times (4 then), and
  return 2 for STAT bit 2, 3 for bit 4, 0 when done. No address is compared with the end of the flash.

## Functions

| address | role |
|---|---|
| `0x08000130`, `0x08000164` | FMC busy waits, bank 0 and bank 1 (I by use) |
| `0x08000198` | USART flag |
| `0x080001a4`, `0x080003bc`, `0x080003e4` | send a frame, receive a byte, send a byte (I by use) |
| `0x080001fc`, `0x080002dc` | clock query, baud |
| `0x0800032c`, `0x08000348` | peripheral clock enable, GPIO set-up |
| `0x08000404` | jump to the app |
| `0x0800043c`, `0x08000484`, `0x080005fc` | elapsed time, SysTick restart, delay (I by use) |
| `0x080004b4` | receive a frame |
| `0x08000578` | wait for `0x75` |
| `0x08000620`, `0x08000650` | CRC-16, app valid |
| `0x080006c4` | init, decision and command loop |
| `0x08001150`, `0x080011f0` | `memset`, `memcpy` |
