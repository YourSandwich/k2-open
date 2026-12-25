# What a system update writes

You need this page when you change how the system is updated, or want to know what a power cut during an update leaves. In
plain words that is on [Updates](../docs/updates.md).

What each step of a stock system update writes to the printer's memory, what a power cut at each step leaves behind, and how
the printer comes back. What starts an update is in `notes/userland.md`, "Update paths"; the partitions are in
`notes/hardware.md`, section 2. The boards behind it are updated separately (`notes/protocol/flashing.md`).

Read from stock `1.1.7.0` and from one printer. *Inference* marks what was not shown. Nothing here was tried by cutting the power.

| Mark | Means |
|---|---|
| PKG | the update image: `sw-description`, `uboot`, `kernel`, `rootfs`, `cpio_item_md5` |
| RFS | its root filesystem, as `tools/stock_image.sh` unpacks it |
| LIVE | the start of the printer's eMMC, read on the printer. Of the U-Boot settings only the names and the update values were read |
| BOOT0 | the code of the first boot stage at eMMC sector 16; the copy at 256 has the same bytes |

Code addresses are offsets in the file: `lib/libota-burnboot.so` (ARM) and BOOT0 (Thumb).

## 1. What a system update writes, in order

Every trigger ends in `local_ota_update.sh <image>` (userland.md, "Rootfs/system OTA, common tail").

| # | Step | Writes | Evidence |
|---|---|---|---|
| 1 | `local_ota_update.sh` does nothing and exits 0 when the image does not exist (`[ -e $OTA_FILE ] && {`); otherwise it reads `boot_partition`: `bootA` -> `swupdate_cmd.sh -i <image> -e stable,now_A_next_B`, `bootB` -> `now_B_next_A`; `boot` -> copies the image to `/mnt/SDCARD/OTA` and asks for `stable,upgrade_recovery`; any other value exits 1 | nothing on the eMMC | RFS `etc/ota_bin/local_ota_update.sh:6-33` |
| 2 | `swupdate_cmd.sh` with arguments: deletes `/mnt/UDISK/swupdate.log` unless `boot_partition` is `recovery`, puts `swu_param`, `swu_software`, `swu_mode` in `/tmp/swupdate_param_file`, then one `fw_setenv -s` and `sync` | one U-Boot env copy (section 3) | RFS `sbin/swupdate_cmd.sh:110-138` |
| 3 | the loop reads `swu_param`, `swu_software`, `swu_mode`, `swu_version`; returns at once when `swu_mode` is empty; otherwise copies `version` to `old_version`, an env write on every pass of the loop (outside the recovery initramfs) | one env copy per pass | `swupdate_cmd.sh:28-52` |
| 4 | `swupdate -v [-N <swu_version>] <swu_param> -e "<software>,<mode>"`, output appended to `/mnt/UDISK/swupdate.log` | 4a-4d | `:57-58` |
| 4a | `kernel` to `/dev/by-name/bootB` (`bootA` for `now_B_next_A`), `installed-directly` | the inactive boot slot | PKG `sw-description:11-15`, `:57-61` |
| 4b | `rootfs` to `rootfsB` (`rootfsA`), `installed-directly` | the inactive root slot | `sw-description:16-20`, `:62-66` |
| 4c | `uboot`, type `awuboot`: swupdate's `install_awuboot` -> `OTA_burnuboot` -> `burnSdUboot`, which checks the image (`checkUbootSum`, no write on failure) and opens `/dev/mmcblk0`; on a non-secure SoC it first writes 1 MiB of zeros at byte 0x12a6000 (sector 38192), then the image at sector 32800, each with `lseek`, `write`, `fsync` (section 2) | eMMC raw, outside the GPT; the same place for both slots | `sw-description:21-24`, `:67-70`; RFS `sbin/swupdate` strings `install_awuboot`, `OTA_burnuboot fail, ret is %d`; `libota-burnboot.so` 0x26d4, 0x2368-0x25a8, helper 0x1c48 (`lseek`, `write`, `fsync`) |
| - | `boot0` (`awboot0`) is commented out in both sets: an update never writes boot0 | | `sw-description:24-28`, `:70-74` |
| 4d | `bootenv`: `swu_mode` = "", `boot_partition` = `bootB` (`bootA`), `root_partition` = `rootfsB` (`rootfsA`), `swu_next` = `reboot`, `version` = `1.1.7.0` | env | `sw-description:30-51`, `:76-97`. *Inference* (upstream swupdate, this build not decoded): applied only after every image succeeded, along with clearing the transaction marker `recovery_status` (strings `bootloader_transaction_marker`, `recovery_status` in `sbin/swupdate`; `swupdate_cmd.sh` does not pass `-M`) |
| 5 | non-zero exit: the loop runs `swupdate` again, at most 3 retries (4 runs), then stops with `swu_mode` still set | the log | `swupdate_cmd.sh:59-69` |
| 6 | success and `swu_next` = `reboot`: `fw_setenv swu_next` clears it, then prints `ota update ok` ("keep this string for upgrade-server to detect result"); the script reboots only when `boot_partition` is `recovery` | one env copy | `:71-94` |
| 7 | reboot | | not in the script. *Inference*: `upgrade-server` after `ota update ok`; not decoded |
| 8 | every boot: `S99swupdate_autorun` (`START=99`) runs `swupdate_cmd.sh` without arguments, so steps 3-7 repeat while `swu_mode` is set | | RFS `etc/init.d/S99swupdate_autorun:4-13` |

This narrows userland.md's common-tail row ("`boot_partition` flip and reboot via `swu_next`"): the slot flip is
`sw-description`'s `bootenv` (4d); `swu_next` only gates the script's success branch and is cleared there (6); the
script itself does not reboot on the A/B path.

`sw-description`'s top-level `bootenv` (`:103-121`, "when not call with -e xxx,xxx just clean") empties `swu_param`,
`swu_software`, `swu_mode`, `swu_version`. No `-e` set named `upgrade_recovery` exists in the package (`stable` holds
`now_A_next_B` and `now_B_next_A` only), and the GPT has no `boot` or `recovery` partition (14 names,
`notes/hardware.md` section 2): the `boot` and `recovery` branches of both scripts are Tina's recovery variant
and do not apply to the K2. The DSP image is not updated: the comments name `dspxB`, no item writes `dsp0`.

## 2. Where boot0 finds U-Boot, and why the two TOC1 copies differ

BOOT0 has two getters and one caller:

- 0x6908: returns the word at 0x20320 if it is non-zero; otherwise 128 for argument 0, 32800 for argument 1, 0
  for anything else.
- 0x692c: returns the word at 0x20324 if the word at 0x20320 is non-zero; otherwise 24576 for argument 1, 0 for
  anything else (`moveq.w r0, #24576` at 0x693e).
- 0x69e6-0x6a12: calls 0x6908 with argument 1 and stores the result at `[sp]`, calls 0x692c with argument 1 and
  stores it at `[sp, #4]`, then loads entry `r5` (set to 0 at 0x69ee), stops on a zero entry (0x6a08), and
  otherwise calls 0x4818 with that sector and 64 and branches on the result (0x6a16).

So boot0 tries U-Boot at sector 32800 first, then 24576. For each entry:

- 0x6a12: reads 64 sectors (`bl 0x4818`). A failed read ends the load at once (0x6a18-0x6a2e: a message, return
  -1); the next entry is not tried.
- 0x6a30: compares the word at buffer+16 with the TOC1 magic 0x89119800. A mismatch moves to the next entry
  (`adds r5, #1` at 0x6a38, back to 0x6a02 while fewer than 4 entries were tried).
- 0x6a64-0x6a8e: with the magic right, reads the rest when the length at buffer+36 is above 0x8000 (a failed read
  again ends the load), then runs a check, `bl 0x18f0` (0x6a72): zero is success (0x6a42), anything else moves to the
  next entry.
- A zero entry ends the list (0x6a08 -> 0x6aa0); entries 3 and 4 are zero (the 16-byte array is cleared
  at 0x69a4).

What 0x18f0 computes is not decoded (*inference*: a checksum over the length). LIVE agrees with the order: the live
bootargs' `uboot_message` names the build of Sep 19 2026 06:01:30, which is the banner of the copy at 32800 and of
PKG `uboot`, not that of the copy at 24576 (Nov 12 2024).

An update writes only sector 32800. `OTA_burnuboot` (`libota-burnboot.so` 0x26d4) loads the file
(`getBufferExtractCookieOfFile`) and jumps on the flash type plus one (`add r3, r3, #1` at 0x2724) through a table at
0x272c: type -1 to an error message, 0 and 5 to `burnNandUboot`, 3 to `burnSpinorUboot`, and 1, 2, 4 and any other
value to `burnSdUboot` (0x279c). `getFlashType` reads `boot_type` (string at 0x3be0, `atoi` at 0x2ba0)
from `/proc/cmdline`, and the live bootargs carry `boot_type=2` (`notes/hardware.md`, section 2), so the eMMC
takes `burnSdUboot`. `burnSdUboot` (0x2368) takes the sector from
`getUbootstartsector` (0x3420): on a secure SoC that returns -1; otherwise it returns the word at offset 0x4ec of
the image buffer, and 32800 (`movw r3, #32800` at 0x3490) when that word is 0. PKG `uboot` holds 0 at file offset
0x4ec (*inference*: the buffer starts at the file's byte 0). A result of 0 or less after the shift to bytes falls
back to the global at 0x14010, which the init at 0x1b1c sets to 0x1004000 on both branches (0x1b68-0x1b78,
0x1bb0-0x1bc0): byte 0x1004000 is sector 32800 again. The secure branch writes the image at that same global
(0x2438-0x2450). No path in `burnSdUboot` names 24576.

The non-secure branch also zeroes a region before the image: `malloc` and `memset` of the size at 0x1401c, written
at the offset at 0x14018 (0x245c-0x24e4); the init sets 0x14018 = 0x12a6000 and 0x1401c = 0x100000 (0x1bd4-0x1bf4,
literal at 0x1c40). That is 1 MiB at sectors 38192-40239, past both TOC1 copies (24576-27103 and 32800-35327 for
1294336 B) and before p1 (73728). Its result is not checked (the return of `0x1c48` at 0x24e4 is dropped), and the
image write follows regardless. Its purpose is open.

The copy at 24576 (`U-Boot 2018.07 (Nov 12 2024 ...)`) is therefore whatever wrote the eMMC before the first update
(*inference*: the factory image), and every update keeps it as boot0's second entry.

## 3. U-Boot environment: two copies

`etc/fw_env.config` names `env` and `env-redund`, 0x20000 B each, which are p2 (sector 90112) and p3 (sector 92160).
LIVE, both copies have a valid CRC:

| Copy | Flag byte | Keys | Values read |
|---|---|---|---|
| `env` | 33 | 33 | `boot_partition` = `bootA`, `root_partition` = `rootfsA`, `version` = `1.1.7.0`, `swu_software` = `stable`, `swu_param` = `-i /mnt/exUDISK/<image>.img` |
| `env-redund` | 32 | 34 | the same, plus `swu_next` = `reboot` |

Neither copy has a `swu_mode`, `swu_version` or `recovery_status` key. *Inference* (upstream U-Boot 2018.07 and
`fw_env`, this build not decoded): U-Boot takes the copy with a valid CRC and the higher flag (255 -> 0 wraps), and
each `fw_setenv` writes the other copy with the flag plus one. Read that way, the pair is the trace of the last
install: flag 32 is step 4d of `now_B_next_A` (slot A set, `swu_next` = `reboot`), flag 33 is step 6 (`swu_next`
cleared); so the printer was on slot B before it, and the image came from a USB stick (`/mnt/exUDISK`).

So a power cut during any env write can tear only the copy being written; the other copy keeps the state before
that write.

No key for an automatic fallback exists: `grep -a -c` over PKG `uboot` counts 0 lines for `bootcount`, `bootlimit`,
`altbootcmd`, `upgrade_available`, `recovery_status` and `ustate`, where it counts 3 for `bootdelay` and 1 each for
`first bootpackaeg` and `boot_fastboot`; none of these is among the live env's key names.
The values of `bootcmd`, `boot_normal` and `setargs_mmc` were not read, so a fallback written as an env
script is not excluded. OpenK2OS (`0a1832b9`, its page on the hardware) gives `boot_normal` as
`sunxi_flash read 43000000 ${boot_partition};bootm 43000000`, which has none.

Read in the U-Boot of `1.1.8.0` (loaded at 0x43000000), both at every normal start, before the boot command runs:

- 0x430034d4 looks for the partition that `root_partition` names and writes its device into `mmc_root`. So the system follows
  `root_partition`, also when `boot_normal` names a kernel slot of its own.
- 0x43005d04 splits `boot_normal` at its spaces (0x43002604), 16 bytes for each word, into 132 bytes of the stack without a
  bound, and takes the third word as an address. A `boot_normal` of more than eight words overwrites the saved registers and
  the return address. The splitter was run on a PC; what U-Boot does after that was not.

## 4. Power cut at each step

| Cut during | Left behind | Next boot | Evidence |
|---|---|---|---|
| 1 | nothing changed | old slot, nothing repeats | |
| 2, 3 (env writes) | one env copy torn, or the new copy complete | old slot. Once step 2's copy is complete, `swu_mode` is set, so `S99swupdate_autorun` runs the install again from `swu_param`. A stick image that is gone fails 4 runs per boot and touches no slot | section 3; `swupdate_cmd.sh:44-69` |
| 4a, 4b | the inactive slot torn | old slot (env unchanged); the install runs again at S99 | |
| 4c, the zero write | sectors 38192-40239 zeroed | no effect known (*inference*: boot0 does not read them; their use is open) | section 2 |
| 4c, the U-Boot write | the TOC1 at 32800 torn | boot0 reads 32800; a wrong magic or a failed check moves it to 24576 (section 2): the U-Boot of Nov 2024 starts with the unchanged env (old slot), and S99 runs the install again, which rewrites 32800. A read error at 32800 instead ends boot0's U-Boot load without trying 24576 (section 2; what boot0 does then is not decoded). *Inference*: a torn write reads back without a read error, and the 2024 U-Boot boots the 1.1.7.0 slot; neither is verified | the one write with no A/B and no second copy written by the update |
| 4d (slot switch) | one env copy torn, or the new copy complete | old slot and the install again, or the new slot, complete | section 3 |
| 5, all runs failed | slot unchanged, `swu_mode` set | old slot; 4 runs again at every boot, each with its `old_version` env write | `swupdate_cmd.sh:49-52`, `:59-69` |
| 6, 7 | env names the new slot | new slot | |
| the new slot does not come up | | the same slot again: no fallback key (section 3), failsafe preinit off (RFS `lib/preinit/30_failsafe_wait:84-87` returns at once) | |

## 5. How the printer comes back

| Way back | Automatic | Covers | Evidence |
|---|---|---|---|
| the second env copy | yes | a torn env write | section 3 (two valid copies); the selection rule is *inference* |
| boot0's second U-Boot sector, 24576 | yes, for a wrong magic or a failed check; not after a read error | a torn U-Boot at 32800 | BOOT0 0x6908, 0x692c, 0x69f4-0x6a8e (section 2) |
| the second boot0 at sector 256 | *inference*: the BROM tries it when sector 16 fails (Allwinner eMMC boot, not looked up, in no binary here) | a torn boot0, which no update writes | `notes/hardware.md` section 2 (identical copies) |
| `S99swupdate_autorun` | yes | an interrupted install | RFS `etc/init.d/S99swupdate_autorun` |
| the other A/B slot | no, by hand only | a new slot that does not come up | section 3 |
| failsafe preinit | no, disabled | | `30_failsafe_wait:84-87` |
| the U-Boot console (`console=ttyS0,115200`) | by hand | setting `boot_partition` and `root_partition` back. `setenv` and `saveenv` are in its table of 78 commands (0xc0af0 in the unpacked U-Boot of 1.1.8.0); the console itself was not tried | PKG `uboot` string `Hit any key to stop autoboot: %2d`; the live env has a `bootdelay` key, its value not read |
| U-Boot efex and fastboot (USB) | by hand | re-flashing from U-Boot | PKG `uboot` strings `[boot efex] set misc : boot efex`, `## jump to efex ...`, `ir-efex`, `fastboot - enter USB Fastboot protocol`; triggers not decoded; the GPT has no `misc` partition |
| BROM FEL (USB) | by hand | everything, boot0 and U-Boot included (*inference*: the T113 BROM's USB mode, not looked up) | Creality's wiki page "K2 Plus Firmware Flashing Procedure" (`wiki.creality.com`, read on 2026-11-17): "Press and hold the FEL button on the board, then press the RST button for 1 second and release, finally release the FEL button"; the host then lists `USB Device(VID_1f3a_PID_efe8)`; PhoenixSuit on Windows 10 writes an image whose board type must match "one-to-one" (the page's example `t113_i_linux_cr0cn240110c10_uart0_v1.1.2.6.img`), [YES] deleting user data, in under 30 s. *Inference*: the K2 Plus's board type is `CR0CN240110C10`, the prefix of the stock update images (`CR0CN240110C10_..._ota_img_V1.1.7.0.img`), which are swupdate cpio packages (PKG), not PhoenixSuit images; no `t113_i_linux_...` image was found for `1.1.7.0`. On Linux, `linux-sunxi/sunxi-tools` `34dfa20f`: `sunxi-fel` lists soc id `0x1859` as "Allwinner D1/D1s/R528/T113-S3" (`soc_info.c:611`); its commands load SPL or U-Boot into memory (`fel.c:1318`-`1326`), and none in its usage names the eMMC (`fel.c:1307`-`1358`, SPI-flash commands aside); `phoenix_info.c` is for `PHOENIX_CARD_IMG` images (`phoenix_info.c:27`). `sid`, `sid-registers` and `sid-dump` print the device's SID key and are never run |

## 6. Reading for a custom update flow (*inference* from sections 1-5)

- The U-Boot at sector 32800 is the only part an update rewrites in place. Its safety net is an older U-Boot at
  24576 that no update refreshes and that boot0 reaches for a wrong magic or check, not after a read error; a custom
  flow should leave 24576 alone, or refresh it on purpose with a build known to boot.
- Nothing returns to the old slot by itself once the env names the new one. A flow that must not brick needs its
  own boot counter or a "mark good" step: this U-Boot has no `bootcount` support strings.
- No signature or hash check: the package carries no signature item (PKG items: `cpio_item_md5`, `kernel`,
  `rootfs`, `sw-description`, `uboot`), and `sbin/swupdate` cannot check one. It links no crypto library (NEEDED
  `libdl`, `librt`, `libpthread`, `libconfig`, `libz`, `libota-burnboot`, `libc`; no `EVP_`, `PEM_`, `CMS_`, `X509`,
  `RSA` or `AES` import), its usage lists no `-k` or `-K` key option, and it carries `hash verification not enabled
  but hash supplied for %s`; `public-key-file`, `aes-key-file` and `forced-signer-name` appear as strings only, and
  RFS has no swupdate configuration file. Per file it checks the cpio checksum (`Checksum verification failed for
  %s: %x != %x`); `upgrade-server` checks size and CRC16 first (userland.md). *Inference*: an unsigned image in the
  package's layout installs through the stock path.

## Open

- boot0: what the check at 0x18f0 computes, and what boot0 does after a failed U-Boot load (it returns -1 at
  0x6a5e); the run-time words at 0x20320 and 0x20324 that replace both sectors when non-zero.
- What sectors 38192-40239 are for, which `burnSdUboot` zeroes before every U-Boot write.
- Whether the U-Boot of Nov 2024 at 24576 boots the 1.1.7.0 slot.
- The env scripts `bootcmd` and `setargs_mmc`: a fallback written there is not excluded.
- `check_soc_is_secure` on this printer (both branches write sector 32800).
- Who reboots after `ota update ok`.
- The item order inside an update `.img`, and so the order of 4a-4c.
- The BROM's boot media order; whether the printer's T113-i reports soc id `0x1859` (`sunxi-fel ver`); the PhoenixSuit
  image for board type `CR0CN240110C10`, and a Linux tool that writes that format.
