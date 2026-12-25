# The touch panel drivers

`gt9xxnew_ts.ko` and `tlsc6x.ko` drive the two kinds of touch panel that the K2 Plus is built with: one with a Goodix GT9xx
chip at I2C address 0x14, one with a Chipsemi chip at 0x2e. Both are loaded at every start, and the one whose chip answers
makes the input device that `display-server` reads.

- **Goodix:** the driver V2.2 of 2014 as Allwinner's kernel has it. Creality's settings make it send a configuration for a
  screen of 480 by 800 at start, and try a failed read three times instead of five.
- **Chipsemi:** the driver that Creality published for the Sonic Pad, with small changes for the newer kernel. It carries the
  chip's program and its settings and writes them into the chip's flash when they are newer than what is there.

```sh
programs/touch-drivers/build.sh ~/.cache/k2-open/touch-drivers      # fetches the kernel and the compiler, 3 GB
```

It builds both modules and compares them with Creality's: code, data, texts and relocations are the same. The one difference
is `srcversion` of `gt9xxnew_ts.ko`, a checksum over the text of the source files. The programs for the touch chip come from
the firmware image you downloaded.

**On your own Linux** the kernel's own driver `goodix` does it for the first panel: its list has the GT911, the GT9271 and
others. For the second one Linux 6.18 has no driver. [`tlsc6x.patch`](../../linux/kernel/README.md) adds one.
