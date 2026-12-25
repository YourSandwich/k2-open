# The Wi-Fi manager and the chip maker's libraries: known issues

Allwinner, the maker of the processor, wrote the libraries that join the Wi-Fi, play a sound and show a picture. This is what
goes wrong in the versions that Creality ships.

**Worth knowing first:**

<!-- first: libwifimg-v2.0.so-2 libwifimg-v2.0.so-1 -->
1. [A search for Wi-Fi networks can go on for ever](#libwifimg-v20so-2). Switch the printer off and on.
2. [Security: the Wi-Fi password is not guarded well](#libwifimg-v20so-1). Use a Wi-Fi of its own for the printer, with a
   password that you use nowhere else.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
<!-- end of the words -->

<!-- issues: libwifimg-v2.0.so libuapi.so libtinymp3.so -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="libwifimg-v20so-1"></a>**Security: the Wi-Fi password is not guarded well.** Use a Wi-Fi of its own for the
  printer, with a password that you use nowhere else.
- <a name="libwifimg-v20so-2"></a>**A search for Wi-Fi networks can go on for ever.** Switch the printer off and on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Security: the Wi-Fi password is not guarded well (libwifimg-v2.0.so-1)</summary>

- **What you see:** The password of your Wi-Fi is not guarded as well as it should be.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A password leaves the program only for the network it belongs to.

</details>

<details><summary>A search for Wi-Fi networks can go on for ever (libwifimg-v2.0.so-2)</summary>

- **What you see:** When the program behind the Wi-Fi ends in the middle of a search, the search never ends: it asks for the
  list once a second for ever, because its counter starts again at zero each time.
- **When:** After a fault: wpa_supplicant ends or no longer answers during a search.
- **Where:** [`libwifimg.parts:487`](../../programs/vendor-tools/libwifimg.parts#L487)
- **How to mend it:** Set the counter once, before the loop (1 line moved).
- **In a program of your own:** Every wait has an end and says how it ended.

</details>

</details>

## Annoying, but the print goes on

- <a name="libwifimg-v20so-3"></a>**Ten or more saved networks can overwrite each other.** Remove networks that you no longer
  use.
- <a name="libwifimg-v20so-5"></a>**Without wifimg.config there is no Wi-Fi.** Leave the file where it is.
- <a name="libwifimg-v20so-7"></a>**Under another Linux the Wi-Fi page finds nothing.** Use linux/wifimg/wifimg.c in its
  place. It asks the usual Wi-Fi program of Linux.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Ten or more saved networks can overwrite each other (libwifimg-v2.0.so-3)</summary>

- **What you see:** With ten or more saved networks, the password of one typed in again can overwrite another: the entry gets
  a new number, and the printer keeps only its first digit, 1 instead of 10. The network with the number 1 is then lost.
- **When:** At times: ten or more networks saved, and you type the password of a saved one again.
- **Where:** [`libwifimg.parts:354`](../../programs/vendor-tools/libwifimg.parts#L354),
  [`libwifimg.parts:394`](../../programs/vendor-tools/libwifimg.parts#L394)
- **How to mend it:** Keep the size of the buffer (1 line).
- **In a program of your own:** A saved network is changed only by its own name.

</details>

<details><summary>Without wifimg.config there is no Wi-Fi (libwifimg-v2.0.so-5)</summary>

- **What you see:** Without its settings file /etc/wifi/wifimg.config the program that uses it ends with a memory fault, and
  there is no Wi-Fi.
- **When:** By hand: only when the file was deleted.
- **Where:** [`libwifimg.parts:1127`](../../programs/vendor-tools/libwifimg.parts#L1127)
- **How to mend it:** Use the defaults when the file is not there (3 lines).
- **In a program of your own:** A missing settings file means the defaults.

</details>

<details><summary>Under another Linux the Wi-Fi page finds nothing (libwifimg-v2.0.so-7)</summary>

- **What you see:** The Wi-Fi page on the screen works only with this closed library of the chip maker. It is made for
  Creality's system, so under another Linux the page finds no network.
- **When:** By hand: a Linux of your own on the printer.
- **Where:** [`wifimg.c:1`](../../linux/wifimg/wifimg.c#L1), [servers.md](../../linux/servers.md#which-of-them-run)
- **How to mend it:** Use the open file (it is there).
- **In a program of your own:** The screen talks to the usual Wi-Fi program of Linux.

</details>

</details>

## Harmless

- <a name="libwifimg-v20so-4"></a>**A protected Wi-Fi is reported as open.**
- <a name="libwifimg-v20so-6"></a>**A failed connect is logged as a failed disconnect.**
- <a name="libuapiso-1"></a>**One way to show a picture shows nothing.**
- <a name="libtinymp3so-1"></a>**The player's loudness steps are no decibels.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A protected Wi-Fi is reported as open (libwifimg-v2.0.so-4)</summary>

- **What you see:** A connection with the first WPA or with WPA3 is reported as open: the answer is compared with a text that
  is always empty. The connection itself is protected, and none of the printer's programs passes the report on.
- **When:** Always, while the printer is in such a network.
- **Where:** [`libwifimg.parts:276`](../../programs/vendor-tools/libwifimg.parts#L276)
- **How to mend it:** Compare with the text of the answer (2 lines).
- **In a program of your own:** What is reported about a connection is what the connection says.

</details>

<details><summary>A failed connect is logged as a failed disconnect (libwifimg-v2.0.so-6)</summary>

- **What you see:** When joining a saved network fails, the log says that disconnecting failed.
- **When:** After a fault: the network does not answer.
- **Where:** [`libwifimg.parts:98`](../../programs/vendor-tools/libwifimg.parts#L98)
- **How to mend it:** Name the right order (1 line).
- **In a program of your own:** A message names what was tried.

</details>

<details><summary>One way to show a picture shows nothing (libuapi.so-1)</summary>

- **What you see:** One of the ways to put a picture on the display hands on neither its place nor its size: both are zero,
  so nothing can be seen. No program of the printer uses this way.
- **When:** Never in stock.
- **Where:** [`libuapi.parts:6`](../../programs/vendor-tools/libuapi.parts#L6)
- **How to mend it:** Hand on place and size (1 line).
- **In a program of your own:** A call that shows nothing says so.

</details>

<details><summary>The player's loudness steps are no decibels (libtinymp3.so-1)</summary>

- **What you see:** The steps of the player for louder and softer are said to be decibels and are not: 20 is twice as loud,
  and -20 is silence. No program of the printer asks for a step.
- **When:** Never in stock.
- **Where:** [`audio_gain.c:8`](../../programs/vendor-tools/audio_gain.c#L8)
- **How to mend it:** A table of real decibels (1 line).
- **In a program of your own:** A number has the unit it is said to have.

</details>

</details>
<!-- end of the issues -->

## For programmers

The sources are put together by [`programs/vendor-tools/`](../../programs/vendor-tools/README.md). A place in
`libwifimg.parts` is the line of the list that brings the line of code; `programs/vendor-tools/fetch.sh libwifimg DIR` writes
the whole files. What the printer's own `wifi-server` does wrong with this library is on [its page](services.md).
