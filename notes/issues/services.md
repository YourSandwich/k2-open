# Wi-Fi, sounds, logs and other small services: known issues

Small programs join the Wi-Fi, play the sounds, start what has ended, announce the printer in the network, write the logs and
reset the printer. This is how Creality's behave.

**Worth knowing first:**

<!-- first: Monitor-1 mdns-1 wifi-server-4 wifi-server-3 wipe_data-1 -->
1. [A program that hangs is never started again](#monitor-1). Switch the printer off and on.
2. [Under its name the printer is found at an old address](#mdns-1). Switch the printer off and on, or let the router always
   give it the same address.
3. [A failed search can cut the Wi-Fi connection](#wifi-server-4). Wait half a minute, then search again.
4. [The printer calls Creality's server every five seconds](#wifi-server-3). Use the network cable, or do without the
   agreement.
5. [The factory reset reports success before it begins](#wipe_data-1). Look after a reset whether your files are gone, before
   you give the printer away.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
<!-- end of the words -->

<!-- issues: Monitor wifi-server audio-server mdns wipe_data boot-play burn-server device_query ubus_call libCrLog.so libfmtlog-wrapper.so gt9xxnew_ts.ko tlsc6x.ko -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="monitor-1"></a>**A program that hangs is never started again.** Switch the printer off and on.
- <a name="mdns-1"></a>**Under its name the printer is found at an old address.** Switch the printer off and on, or let the
  router always give it the same address.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A program that hangs is never started again (Monitor-1)</summary>

- **What you see:** A program of Creality's that has ended is started again within ten seconds. One that hangs is not
  noticed: the screen, the app or the Wi-Fi stop to react, and it stays like that.
- **When:** After a fault: one of the programs hangs.
- **Where:** [`monitor.c:46`](../../programs/services/Monitor/UserMain/monitor.c#L46)
- **How to mend it:** Let each program give a sign of life every few seconds, and restart one that is silent (40 lines).
- **In a program of your own:** A watcher asks each program whether it still works, not whether it still exists.

</details>

<details><summary>Under its name the printer is found at an old address (mdns-1)</summary>

- **What you see:** The printer tells the network its name and address, but it reads the address only once, at its start.
  When it changes, other devices go on looking for the printer under the old one.
- **When:** At times: the router gives another address, or you change between cable and Wi-Fi.
- **Where:** [`mdns.c:464`](../../programs/services/mdns/mdns.c#L464),
  [`mdns.c:758`](../../programs/services/mdns/mdns.c#L758)
- **How to mend it:** Listen for a new address and announce it (40 lines).
- **In a program of your own:** The name always leads to the address of this moment.

<!-- text: mdns-1 -->

The address is read at `0x10db4`.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="monitor-2"></a>**A broken program is started every ten seconds for ever.** Look over SSH into
  /mnt/UDISK/creality/userdata/log/Monitor.log for the name of the program, then switch the printer off and on.
- <a name="wifi-server-1"></a>**Looking for Wi-Fi fails where every network hides its name.** Type the name of your network
  in by hand, or use the network cable.
- <a name="wifi-server-3"></a>**The printer calls Creality's server every five seconds.** Use the network cable, or do
  without the agreement.
- <a name="wifi-server-4"></a>**A failed search can cut the Wi-Fi connection.** Wait half a minute, then search again.
- <a name="wifi-server-5"></a>**A Wi-Fi key of 64 characters is refused.** Enter the password of the network.
- <a name="audio-server-1"></a>**Every key sound takes memory that never comes back.** Switch the key sounds off, or the
  printer off and on now and then.
- <a name="audio-server-2"></a>**Key sounds lag behind when you tap fast.** Switch the key sounds off if that bothers you.
- <a name="mdns-2"></a>**A printer that is off stays in the lists of the network.**
- <a name="wipe_data-1"></a>**The factory reset reports success before it begins.** Look after a reset whether your files are
  gone, before you give the printer away.
- <a name="wipe_data-2"></a>**Hidden files of your own survive a factory reset.** Delete them yourself.
- <a name="libcrlogso-1"></a>**Files of your own in the log folder are deleted.** Do not keep files of your own in the folder
  of the logs.
- <a name="libcrlogso-2"></a>**A damaged settings file stops some logs.** Delete
  /mnt/UDISK/creality/userdata/log/log_config.json over SSH. It is made again at the next start.
- <a name="gt9xxnew_tsko-1"></a>**The touch panel can start with the wrong settings.** Switch the printer off and on.
- <a name="tlsc6xko-3"></a>**Another Linux does not know one of the two touch chips.** Build your kernel with
  linux/kernel/tlsc6x.patch. Only a made-up chip has tried it.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A broken program is started every ten seconds for ever (Monitor-2)</summary>

- **What you see:** A program that ends right after its start is started again every ten seconds, for ever. Nobody gets a
  message, only the log grows.
- **When:** After a fault.
- **Where:** [`monitor.c:76`](../../programs/services/Monitor/UserMain/monitor.c#L76)
- **How to mend it:** Count the starts, wait longer after each, and show an error after five (10 lines).
- **In a program of your own:** After a few failed starts there is a message instead of the next try.

<!-- text: Monitor-2 -->

The loop is at `0x120ac`.

<!-- end of the text -->

</details>

<details><summary>Looking for Wi-Fi fails where every network hides its name (wifi-server-1)</summary>

- **What you see:** When every network in reach hides its name, the Wi-Fi program crashes at each search. It is started again
  a few seconds later, and the screen gets no list.
- **When:** Rare: there are networks in reach, and all are hidden.
- **Where:** [`wifiServerWpa_T113.c:459`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L459)
- **How to mend it:** Do not sort an empty list (1 line).
- **In a program of your own:** An empty list is an answer like any other.

<!-- text: wifi-server-1 -->

At `0x13b34`: the sort takes one from the length of the list. With none that is the largest number there is.

<!-- end of the text -->

</details>

<details><summary>The printer calls Creality's server every five seconds (wifi-server-3)</summary>

- **What you see:** In the Wi-Fi the printer asks Creality's server every five seconds whether it answers, day and night. So
  Creality can see when your printer is on.
- **When:** Always, with the Wi-Fi and with the privacy agreement accepted.
- **Where:** [`ServerMessage.c:42`](../../programs/services/wifi-server/Message/ServerMessage.c#L42),
  [`wifiServerWpa_T113.c:784`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L784)
- **How to mend it:** Ask once after joining, and again when the cloud fails (5 lines).
- **In a program of your own:** The printer asks its own cloud connection whether it works, and nobody else.

</details>

<details><summary>A failed search can cut the Wi-Fi connection (wifi-server-4)</summary>

- **What you see:** When a search for networks fails three times, the printer drops its Wi-Fi, also a connection that works,
  and starts it anew. The screen gets no list.
- **When:** After a fault: a search fails, or your network is out of reach.
- **Where:** [`wifiServerWpa_T113.c:629`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L629),
  [`wifiServerWpa_T113.c:577`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L577)
- **How to mend it:** Tell the screen that the search failed, and leave the connection alone (5 lines).
- **In a program of your own:** A failed search is a message, not a reason to end the connection.

<!-- text: wifi-server-4 -->

At `0x145dc`: it kills `wpa_supplicant` and ends itself; `Monitor` starts it again.

<!-- end of the text -->

</details>

<details><summary>A Wi-Fi key of 64 characters is refused (wifi-server-5)</summary>

- **What you see:** A Wi-Fi key of 64 characters is refused. Some routers give the key in this long form, made of the digits
  0 to 9 and the letters a to f.
- **When:** By hand: you enter the long key and not the password.
- **Where:** [`wifiServerWpa_T113.c:164`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L164)
- **How to mend it:** Allow 64 characters of that kind (2 lines).

</details>

<details><summary>Every key sound takes memory that never comes back (audio-server-1)</summary>

- **What you see:** Every sound takes 5 KB of memory that never comes back, also the click of a key. Ten thousand taps are 50
  MB of the printer's 512.
- **When:** Always, with sounds switched on.
- **Where:** [`ServerMessage.c:103`](../../programs/services/audio-server/Message/ServerMessage.c#L103)
- **How to mend it:** Free the order after it was copied into the list (1 line).

<!-- text: audio-server-1 -->

At `0x12bf4`: the list keeps a copy of each order, the order itself is never freed.

<!-- end of the text -->

</details>

<details><summary>Key sounds lag behind when you tap fast (audio-server-2)</summary>

- **What you see:** Sounds are played one after the other, and up to 20 wait in a line. When you tap fast, the clicks go on
  after your last tap.
- **When:** Always, with key sounds and fast tapping.
- **Where:** [`ServerMessage.c:25`](../../programs/services/audio-server/Message/ServerMessage.c#L25)
- **How to mend it:** Drop a click when another one waits already (2 lines).
- **In a program of your own:** A click that comes late is no click: only the newest one is played.

</details>

<details><summary>A printer that is off stays in the lists of the network (mdns-2)</summary>

- **What you see:** After switching off, the printer stays in the lists of other devices until its entry runs out: it does
  not say goodbye.
- **When:** Always.
- **Where:** [`mdns.c:979`](../../programs/services/mdns/mdns.c#L979)
- **How to mend it:** Take the order of the system to end as well (1 line).

<!-- text: mdns-2 -->

At `0x12784`: only SIGINT ends the program cleanly, and the start system sends SIGTERM.

<!-- end of the text -->

</details>

<details><summary>The factory reset reports success before it begins (wipe_data-1)</summary>

- **What you see:** The reset to the factory state says that it is done before it has deleted the first file, and it checks
  nothing. If something stays, nobody tells you.
- **When:** Always; that files stay needs a fault.
- **Where:** [`wipe_data.c:90`](../../programs/services/wipe_data/wipe_data.c#L90),
  [`wipe_data.c:93`](../../programs/services/wipe_data/wipe_data.c#L93)
- **How to mend it:** Check each step and answer at the end (15 lines).
- **In a program of your own:** A reset says at the end what is gone and what is not.

<!-- text: wipe_data-1 -->

At `0x106a0`.

<!-- end of the text -->

</details>

<details><summary>Hidden files of your own survive a factory reset (wipe_data-2)</summary>

- **What you see:** After a reset, files that you put into the root folder of the system and whose names begin with a dot are
  still there.
- **When:** By hand: you have put such files there over SSH.
- **Where:** [`wipe_data.c:27`](../../programs/services/wipe_data/wipe_data.c#L27),
  [`wipe_data.c:46`](../../programs/services/wipe_data/wipe_data.c#L46)
- **How to mend it:** Empty the folder with its hidden files (2 lines).

<!-- text: wipe_data-2 -->

At `0x109ac` and `0x10a00`: `rm -rf /overlay/upper/*` leaves names that begin with a dot.

<!-- end of the text -->

</details>

<details><summary>Files of your own in the log folder are deleted (libCrLog.so-1)</summary>

- **What you see:** When one of the smaller logs is full, everything in the folder of the logs that ends in .tar.gz or
  _logfile.txt is deleted, whoever made it.
- **When:** Always, when a log of the cameras or of the USB watcher reaches 1 MB.
- **Where:** [`CrLog.c:294`](../../programs/services/libCrLog/CrLog.c#L294)
- **How to mend it:** Delete only its own files (4 lines).
- **In a program of your own:** A program deletes only what it made.

<!-- text: libCrLog.so-1 -->

At `0x16e8` and `0x14d8`. Packed files with a number of 3 and more go as well when their name only contains the log's.

<!-- end of the text -->

**Copies of logs in the log folder are deleted** (libfmtlog-wrapper.so-2)

- **What you see:** Of all files in the log folder with a program's name in theirs only the ten newest stay. A copy that you
  made of a log is counted and deleted, too.
- **When:** Always, when a log reaches 20 MB.
- **Where:** [`LogRoller.cpp:140`](../../programs/fmtlog/LogRoller.cpp#L140),
  [`LogRoller.cpp:156`](../../programs/fmtlog/LogRoller.cpp#L156)
- **How to mend it:** Count only the files it packed itself (3 lines).

</details>

<details><summary>A damaged settings file stops some logs (libCrLog.so-2)</summary>

- **What you see:** If the file with the settings of the logs is damaged, the cameras and the USB watcher write no log any
  more. Nothing says so.
- **When:** After a power cut during the very first start, or the first one after a factory reset.
- **Where:** [`CrLog.c:155`](../../programs/services/libCrLog/CrLog.c#L155)
- **How to mend it:** Write a new file when the old one cannot be read (3 lines).

<!-- text: libCrLog.so-2 -->

At `0x1aa0`: it opens no file, and the lines go to the terminal, where nobody reads them.

<!-- end of the text -->

</details>

<details><summary>The touch panel can start with the wrong settings (gt9xxnew_ts.ko-1)</summary>

- **What you see:** At its start the driver asks the touch panel which settings it needs, but does not look whether an answer
  came. Without one it sends the first set, and the touch can be wrong until the next start.
- **When:** After a fault: only printers with this kind of panel.
- **Where:** [`gt9xx.c:942`](../../programs/touch-drivers/drivers/input/touchscreen/gt9xxnew/gt9xx.c#L942)
- **How to mend it:** Look at the answer (1 line).

<!-- text: gt9xxnew_ts.ko-1 -->

At `0x3724`.

<!-- end of the text -->

</details>

<details><summary>Another Linux does not know one of the two touch chips (tlsc6x.ko-3)</summary>

- **What you see:** Some printers have a touch chip that no current Linux knows. With a Linux of your own their screen shows
  its picture and does not react to a finger.
- **When:** By hand: a Linux of your own on the printer, on a printer with this chip.
- **Where:** [`tlsc6x.patch:1`](../../linux/kernel/tlsc6x.patch#L1), [touch_screen.md](../../docs/touch_screen.md#touch)
- **How to mend it:** Send the patch to Linux.
- **In a program of your own:** Both touch chips work.

</details>

</details>

## Harmless

- <a name="monitor-3"></a>**Looking for ten programs starts fifty others.**
- <a name="wifi-server-6"></a>**Searching for Wi-Fi loses a little memory.**
- <a name="wifi-server-7"></a>**The mark for encrypted networks is never set.**
- <a name="wifi-server-8"></a>**The Wi-Fi program could run twice at the same time.**
- <a name="audio-server-3"></a>**Two rare orders can crash the sound program.**
- <a name="burn-server-1"></a>**The service for the laser cannot engrave.**
- <a name="burn-server-2"></a>**Without its queue the service for the laser runs on and hears nothing.**
- <a name="device_query-1"></a>**The test tool for USB does not notice when its source starts again.**
- <a name="device_query-2"></a>**The test tool for USB writes late into a file.**
- <a name="ubus_call-1"></a>**A tool for scripts fails without a word.**
- <a name="mdns-3"></a>**The announcement in the network has placeholders in it.**
- <a name="mdns-4"></a>**Without a network the log shows a made-up address.**
- <a name="wipe_data-3"></a>**A reset can do nothing until the next start.**
- <a name="boot-play-1"></a>**Start pictures of your own can fail.**
- <a name="libcrlogso-3"></a>**One mode of the older logger fills the log with nothing.**
- <a name="libfmtlog-wrapperso-1"></a>**A log line can hold the text of another one.**
- <a name="gt9xxnew_tsko-2"></a>**One touch driver leaves memory behind on printers without its panel.**
- <a name="tlsc6xko-1"></a>**A touch driver that fails gives its memory back twice.**
- <a name="tlsc6xko-2"></a>**A missing line about the touch panel is not noticed.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Looking for ten programs starts fifty others (Monitor-3)</summary>

- **What you see:** To look for ten names, about fifty small programs are started every ten seconds, also while Klipper
  prints. One of the ten searches is in vain as long as you did not accept the privacy agreement.
- **When:** Always.
- **Where:** [`monitor.c:46`](../../programs/services/Monitor/UserMain/monitor.c#L46),
  [`monitor.c:67`](../../programs/services/Monitor/UserMain/monitor.c#L67)
- **How to mend it:** Read the list of processes once (25 lines).
- **In a program of your own:** One look at the process list is enough.

<!-- text: Monitor-3 -->

The loop is at `0x120ac`. Without the consent `log_main` counts as gone in every round, and an empty command line is run for it.

<!-- end of the text -->

</details>

<details><summary>Searching for Wi-Fi loses a little memory (wifi-server-6)</summary>

- **What you see:** Small pieces of memory are lost when a network is removed, and each time the printer looks for a network
  that is out of reach.
- **When:** Always.
- **Where:** [`wifiServerWpa_T113.c:218`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L218),
  [`wifiServerWpa_T113.c:577`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L577)
- **How to mend it:** Free them (2 lines).

<!-- text: wifi-server-6 -->

The list of the search for a lost network is at `0x1506c`, the name of a removed network at `0x14784`.

<!-- end of the text -->

</details>

<details><summary>The mark for encrypted networks is never set (wifi-server-7)</summary>

- **What you see:** The answer to a search does not say whether a network is encrypted. The screen goes by the kind of
  encryption instead, so nobody notices.
- **When:** Always.
- **Where:** [`wifiServerWpa_T113.c:697`](../../programs/services/wifi-server/Message/wifiServerWpa_T113.c#L697)
- **How to mend it:** Fill in the mark (1 line).

<!-- text: wifi-server-7 -->

At `0x14d40`.

<!-- end of the text -->

</details>

<details><summary>The Wi-Fi program could run twice at the same time (wifi-server-8)</summary>

- **What you see:** Started without an input of its own, the Wi-Fi program would go on twice from its first call to the cloud
  on. The printer never starts it like that.
- **When:** Never.
- **Where:** [`ServerMessage.c:79`](../../programs/services/wifi-server/Message/ServerMessage.c#L79)
- **How to mend it:** Ask whether the number is below zero (1 line).

<!-- text: wifi-server-8 -->

At `0x12ba8`: the child asks whether `/dev/null` got the number 0, not whether it could be opened. The child is made with `vfork`, so it goes on in the memory of its parent.

<!-- end of the text -->

</details>

<details><summary>Two rare orders can crash the sound program (audio-server-3)</summary>

- **What you see:** An order without a sound, and a lock that cannot be had for a long time, can end the sound program with a
  crash. It is started again. Nothing on the printer sends such an order.
- **When:** Not known.
- **Where:** [`ServerMessage.c:93`](../../programs/services/audio-server/Message/ServerMessage.c#L93),
  [`qlist.h:94`](../../programs/services/audio-server/include/qlist.h#L94)
- **How to mend it:** Leave after an empty order (1 line).

<!-- text: audio-server-3 -->

An order with neither a beep nor a file (`0x12bf4`) is freed and then put into the list all the same. The lock is qLibc's: when it cannot be had for a long time, `Q_MUTEX_ENTER` (`0x15a30`) opens it by force, and the program ends with a memory fault.

<!-- end of the text -->

</details>

<details><summary>The service for the laser cannot engrave (burn-server-1)</summary>

- **What you see:** The service for a laser head knows no order to engrave. A laser on a K2 Plus gets nothing from it.
- **When:** Always.
- **Where:** [`ServerMessage.c:68`](../../programs/services/burn-server/Message/ServerMessage.c#L68)
- **How to mend it:** Nothing to mend: the rest of it is missing.

<!-- text: burn-server-1 -->

The orders are at `0x12858`.

<!-- end of the text -->

</details>

<details><summary>Without its queue the service for the laser runs on and hears nothing (burn-server-2)</summary>

- **What you see:** When the system gives the service for the laser no queue for its messages, it runs on without one, hears
  nothing and does not end. Only the log says so, once.
- **When:** After a fault.
- **Where:** [`ServerMessage.c:102`](../../programs/services/burn-server/Message/ServerMessage.c#L102)
- **How to mend it:** End the program there, so that it can be started again (2 lines).

</details>

<details><summary>The test tool for USB does not notice when its source starts again (device_query-1)</summary>

- **What you see:** This test tool shows only what was there when it was started. When the program that watches the USB ports
  starts later, or starts again, the tool runs on and shows no change any more. In the second case it does not say so.
- **When:** By hand: you use it over SSH.
- **Where:** [`device_query.c:50`](../../programs/services/device_query/device_query.c#L50)
- **How to mend it:** Wait for the object and listen to it anew when it comes back (15 lines).

</details>

<details><summary>The test tool for USB writes late into a file (device_query-2)</summary>

- **What you see:** When its output goes into a file or another program and not to the screen, nothing comes until the tool
  ends or has 4096 characters together.
- **When:** By hand: you use it over SSH, with its output in a file.
- **Where:** [`device_query.c:24`](../../programs/services/device_query/device_query.c#L24),
  [`device_query.c:38`](../../programs/services/device_query/device_query.c#L38)
- **How to mend it:** Send each line at once (1 line).

</details>

<details><summary>A tool for scripts fails without a word (ubus_call-1)</summary>

- **What you see:** Called with too few words, this small tool ends with an error and does not say what is missing.
- **When:** By hand: you use it over SSH.
- **Where:** [`ubus_call.c:47`](../../programs/services/ubus_call/ubus_call.c#L47)
- **How to mend it:** Print the help (1 line).

<!-- text: ubus_call-1 -->

At `0x10860`: it ends with status 255.

<!-- end of the text -->

</details>

<details><summary>The announcement in the network has placeholders in it (mdns-3)</summary>

- **What you see:** The announcement in the network carries the placeholders SN_XXX and MAC_XXX where a serial number and an
  address were meant.
- **When:** Always.
- **Where:** [`mdns.c:801`](../../programs/services/mdns/mdns.c#L801)
- **How to mend it:** Leave both out.

<!-- text: mdns-3 -->

At `0x10db4`: `SN=SN_XXX` and `MAC=MAC_XXX`.

<!-- end of the text -->

</details>

<details><summary>Without a network the log shows a made-up address (mdns-4)</summary>

- **What you see:** While there is no network, the program prints what lies in its memory as if it were an address.
- **When:** At a start without a network.
- **Where:** [`mdns.c:958`](../../programs/services/mdns/mdns.c#L958)
- **How to mend it:** Print it only when there is one (1 line).

<!-- text: mdns-4 -->

At `0x15120`.

<!-- end of the text -->

</details>

<details><summary>A reset can do nothing until the next start (wipe_data-3)</summary>

- **What you see:** If the program that asks for the reset goes away too early, the reset program ends as well. The next
  reset then does nothing until the printer has been restarted.
- **When:** Not known.
- **Where:** [`wipe_data.c:93`](../../programs/services/wipe_data/wipe_data.c#L93)
- **How to mend it:** Do not end when nobody listens (1 line).

<!-- text: wipe_data-3 -->

At `0x106a0`.

<!-- end of the text -->

</details>

<details><summary>Start pictures of your own can fail (boot-play-1)</summary>

- **What you see:** A start picture of your own can fail: PNG pictures get wrong colours, and an animation without its number
  of pictures per second is not shown. Creality's own ones are not affected.
- **When:** By hand: you replace the start picture.
- **Where:** [`fb_display.c:176`](../../programs/services/boot-play/fb_display.c#L176),
  [`bootanimation.c:217`](../../programs/services/boot-play/bootanimation.c#L217)
- **How to mend it:** Read the fourth colour value from the right place, and assume 25 pictures (3 lines).

<!-- text: boot-play-1 -->

With 32 bits per pixel, `0x13484` takes the red of the next pixel as this one's alpha and reads one byte past the picture. The bug is Allwinner's. A `desc.txt` without a frame rate makes `0x11fdc` divide by zero.

<!-- end of the text -->

</details>

<details><summary>One mode of the older logger fills the log with nothing (libCrLog.so-3)</summary>

- **What you see:** In a mode that no program of the printer uses, thousands of empty bytes follow each line in the log.
- **When:** Never.
- **Where:** [`CrLog.c:246`](../../programs/services/libCrLog/CrLog.c#L246)
- **How to mend it:** Write only as much as there is (1 line).

<!-- text: libCrLog.so-3 -->

At `0x22a0`.

<!-- end of the text -->

</details>

<details><summary>A log line can hold the text of another one (libfmtlog-wrapper.so-1)</summary>

- **What you see:** All parts of a program build their log lines in the same place in memory, without waiting for each other.
  When two write at the same moment, a line can show the text of the other one.
- **When:** At times: two parts of one program write at once.
- **Where:** [`logc.cpp:15`](../../programs/fmtlog/logc.cpp#L15), [`logc.cpp:62`](../../programs/fmtlog/logc.cpp#L62)
- **How to mend it:** A place in memory for each part (1 line).

</details>

<details><summary>One touch driver leaves memory behind on printers without its panel (gt9xxnew_ts.ko-2)</summary>

- **What you see:** On a printer with the other kind of touch panel this driver finds nothing and leaves a little memory
  behind.
- **When:** Always, on a printer with the other panel.
- **Where:** [`gt9xx.c:1249`](../../programs/touch-drivers/drivers/input/touchscreen/gt9xxnew/gt9xx.c#L1249)
- **How to mend it:** Free it (1 line).

<!-- text: gt9xxnew_ts.ko-2 -->

At `0x4a38`.

<!-- end of the text -->

</details>

<details><summary>A touch driver that fails gives its memory back twice (tlsc6x.ko-1)</summary>

- **What you see:** If the driver of the touch panel fails in the middle of its start, or is removed, it gives the same
  memory back twice.
- **When:** After a fault, or by hand.
- **Where:** [`tlsc6x_main.c:1566`](../../programs/touch-drivers/drivers/input/touchscreen/tlsc6x/tlsc6x_main.c#L1566),
  [`tlsc6x_main.c:1596`](../../programs/touch-drivers/drivers/input/touchscreen/tlsc6x/tlsc6x_main.c#L1596)
- **How to mend it:** Give it back once (2 lines).

<!-- text: tlsc6x.ko-1 -->

At `0x33ec` and `0x3328`. Besides, the mode of the driver's debug file is written as 0x0644 where 0644 was meant.

<!-- end of the text -->

</details>

<details><summary>A missing line about the touch panel is not noticed (tlsc6x.ko-2)</summary>

- **What you see:** A description of the hardware that lacks a line for the touch panel is not noticed. The printer's own one
  is complete.
- **When:** Never.
- **Where:** [`tlsc6x_main.c:556`](../../programs/touch-drivers/drivers/input/touchscreen/tlsc6x/tlsc6x_main.c#L556),
  [`tlsc6x_main.c:565`](../../programs/touch-drivers/drivers/input/touchscreen/tlsc6x/tlsc6x_main.c#L565)
- **How to mend it:** Compare the number with its sign (2 lines).

<!-- text: tlsc6x.ko-2 -->

At `0x33ec`: the number has no sign, and the check asks whether it is below zero.

<!-- end of the text -->

</details>

</details>

## Told on another page

- [Security: the logs hold your Wi-Fi password, and Creality gets them](app_server.md#log_main-1)

<!-- end of the issues -->

The USB watcher is on [start, clock and storage](system.md), the update service on [updates](flashing.md), and the program behind the
vibration measurement on [input shaper](input_shaper.md).
