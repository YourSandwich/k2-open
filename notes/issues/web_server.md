# Control over the network: known issues

`web-server` lets slicers and other programs in your network control the printer. This is how Creality's version behaves.

**Worth knowing first:**

<!-- first: web-server-1 web-server-6 web-server-7 web-server-5 -->
1. [Security: everybody in your network can control the
   printer](#security-everybody-in-your-network-can-control-the-printer). Keep the printer in a network of its own, together
   with the PC that has the slicer, and never open its ports to the internet.
2. [Sending a file again deletes the old one first](#web-server-6). Keep the file on the PC until the printer shows the new
   one. Send it again when the upload broke off.
3. [A replaced print file can ruin the print after a power cut](#a-replaced-print-file-can-ruin-the-print-after-a-power-cut).
   Give a new version a new name, and leave the file of a running print alone.
4. [A forced update offer blocks every order, also pause and
   stop](#a-forced-update-offer-blocks-every-order-also-pause-and-stop). Give the printer no way to the internet, then no
   such offer arrives. Fluidd on port 4408 can still stop a print.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).
<!-- end of the words -->

<!-- issues: web-server -->

## Dangerous

Somebody or the printer can come to harm.

### Security: everybody in your network can control the printer

- **What you see:** Everybody in the same network can control the printer, heat and move it. Nobody is asked for a password.
- **What to do:** Keep the printer in a network of its own, together with the PC that has the slicer, and never open its
  ports to the internet.

<details><summary>For programmers: web-server-1</summary>

- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Every connection logs in, also at home, and a first start shows how.

<!-- text: web-server-1 -->

**Anyone on the same network can control the printer (security, seen in the configuration)**

**How likely:** always. **You notice:** nothing.

Moonraker is set up without a login and trusts every private address range. So any device on a private network the
printer can reach may control it, G-code included. This is publicly known. Keep the printer off networks you do not
control, and do not forward its ports.

<!-- end of the text -->

</details>

## These can cost you a print

They happen without any fault.

### A forced update offer blocks every order, also pause and stop

- **What you see:** While Creality's cloud offers an update that it marks as forced, the printer refuses every order from the
  app, the slicer and your own programs, also pause, stop and heaters off.
- **When:** Always, while the offer stands: until it is installed or has failed three times. The printer asks for one once a
  day, also without the privacy agreement.
- **What to do:** Give the printer no way to the internet, then no such offer arrives. Fluidd on port 4408 can still stop a
  print.

<details><summary>For programmers: web-server-5</summary>

- **Where:** [`CommondProc.cpp:157`](../../programs/web_server/DataManager/CommondProc.cpp#L157),
  [`DataManager.cpp:122`](../../programs/web_server/DataManager/DataManager.cpp#L122),
  [`commondProc.cpp:57`](../../programs/cloud/src/cloudManager/commondProc.cpp#L57)
- **How to mend it:** Let stop, pause and heaters off through (3 lines).
- **In a program of your own:** No update takes a control away. Stop works always and from everywhere.

</details>

### A temperature with a decimal point switches the heater off

- **What you see:** A temperature that is not a whole number switches the heater off instead of setting it: 200.5, or 200
  written as a text.
- **When:** Always, when your own program sends it that way.
- **What to do:** Send whole numbers without quotation marks.

<details><summary>For programmers: web-server-8</summary>

- **Where:** [`JsonUtil.hpp:131`](../../programs/web_server/include/JsonUtil.hpp#L131)
- **How to mend it:** Take every kind of number, refuse all else (6 lines).
- **In a program of your own:** A value that is not understood is refused with a reason and changes nothing.

</details>

### A replaced print file can ruin the print after a power cut

- **What you see:** The slicer can delete, rename or replace the file that is being printed. The print goes on, but after a
  power cut it cannot be continued, or it goes on in the middle of the other file.
- **When:** By hand: a new version is sent under the same name during the print, and then the power fails.
- **What to do:** Give a new version a new name, and leave the file of a running print alone.

<details><summary>For programmers: web-server-7</summary>

- **Where:** [`CommondProc.cpp:1145`](../../programs/web_server/DataManager/CommondProc.cpp#L1145),
  [`CommondProc.cpp:1136`](../../programs/web_server/DataManager/CommondProc.cpp#L1136),
  [`HttpdHandler.cpp:288`](../../programs/web_server/Server/HttpdHandler.cpp#L288), `virtual_sdcard.py:810` in Creality's
  image
- **How to mend it:** Refuse it as the phone app's side does (10 lines).
- **In a program of your own:** A running print keeps its own copy of the file, and a print is continued only when the file
  is still the same.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="web-server-6"></a>**Sending a file again deletes the old one first.** Keep the file on the PC until the printer
  shows the new one. Send it again when the upload broke off.
- <a name="web-server-14"></a>**An upload can leave foreign lines in the print file.** Send files through Fluidd. In your own
  program send the file as the only field, with its MD5 sum in the header.
- <a name="web-server-12"></a>**While the logs are packed, the slicer's stop button does nothing.** Send the logs only when
  nothing prints. Meanwhile stop at the printer's screen.
- <a name="web-server-17"></a>**A wrong setting from the network can keep Klipper from starting.** Change `printer.cfg` in
  Fluidd, and keep a copy of the file that works.
- <a name="web-server-21"></a>**The slicer shows the old filament after a change of spools.** Take the old spool out, wait
  until the slot shows empty, then put the new one in.
- <a name="web-server-11"></a>**Orders from the slicer get lost when the printer is busy.** Do not send an order again and
  again. When nothing happens, stop at the printer.
- <a name="web-server-2"></a>**Security: a page in your browser may talk to the printer.** Close pages you do not trust while
  the printer works, or keep the printer in a network that your browser does not reach.
- <a name="web-server-3"></a>**Security: files on the printer can be read and replaced.** Keep the printer in a network of
  its own.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Sending a file again deletes the old one first (web-server-6)</summary>

- **What you see:** When a print file is sent again, the printer deletes the old one before the first byte of the new one has
  arrived. If the connection breaks, both are gone.
- **When:** At times: an upload that breaks off, of a file that was there.
- **Where:** [`HttpdHandler.cpp:288`](../../programs/web_server/Server/HttpdHandler.cpp#L288)
- **How to mend it:** Let the new file take the old one's place at the end (6 lines moved).
- **In a program of your own:** A new file replaces the old one in one step, when it is whole and checked.

</details>

<details><summary>An upload can leave foreign lines in the print file (web-server-14)</summary>

- **What you see:** Parts of the web form can stay in the print file: at its start when the network cuts the head of the
  upload in two, at its end when it cuts the last line in two, and always when a program sends more fields than the file. The
  last command can lose letters.
- **When:** At times: it depends on how the network cuts the upload, and on programs that send more fields than the file.
- **Where:** [`HttpdHandler.cpp:321`](../../programs/web_server/Server/HttpdHandler.cpp#L321),
  [`HttpdHandler.cpp:328`](../../programs/web_server/Server/HttpdHandler.cpp#L328)
- **How to mend it:** Read the form piece by piece with a parser (80 lines).
- **In a program of your own:** Files are sent as they are, without a form around them.

</details>

<details><summary>While the logs are packed, the slicer's stop button does nothing (web-server-12)</summary>

- **What you see:** While the printer packs its logs, it takes no other order on the same port, from nobody, and that
  includes stop. With long logs this takes minutes.
- **When:** Always, at every export of the logs from the slicer.
- **Where:** [`CommondProc.cpp:1464`](../../programs/web_server/DataManager/CommondProc.cpp#L1464),
  [`CommondProc.cpp:207`](../../programs/web_server/DataManager/CommondProc.cpp#L207)
- **How to mend it:** Pack in a thread of its own (15 lines).
- **In a program of your own:** Nothing that takes longer than a moment runs where orders are taken.

</details>

<details><summary>A wrong setting from the network can keep Klipper from starting (web-server-17)</summary>

- **What you see:** A setting for the configuration of Klipper is written straight into the file, and no value is checked. A
  typing error, or a power cut in that moment, and Klipper does not start.
- **When:** By hand: a program in the network changes a setting.
- **Where:** [`CommondProc.cpp:518`](../../programs/web_server/DataManager/CommondProc.cpp#L518),
  [`CommondProc.cpp:393`](../../programs/web_server/DataManager/CommondProc.cpp#L393)
- **How to mend it:** Check each value, write a new file and swap it (25 lines).
- **In a program of your own:** Settings have limits and an undo, and are swapped as a whole file.

</details>

<details><summary>The slicer shows the old filament after a change of spools (web-server-21)</summary>

- **What you see:** When a tagged spool is exchanged for another tagged one and the printer never saw the slot empty, the
  slicer keeps showing the old material and colour.
- **When:** At times: until the slicer asks for the whole list again.
- **Where:** [`materialInfo.h:536`](../../programs/web_server/DataManager/multiColor/materialInfo.h#L536)
- **How to mend it:** Compare the filament too, not only the state of the tag (3 lines).
- **In a program of your own:** A slot is shown as what was read last, always whole.

</details>

<details><summary>Orders from the slicer get lost when the printer is busy (web-server-11)</summary>

- **What you see:** An order is lost when the main program is busy and its queue is full. Only the log says so. Orders that
  still fitted are all carried out later, one after the other.
- **When:** After a fault: the main program waits for Klipper and takes nothing.
- **Where:** [`ServerMessage.cpp:642`](../../programs/web_server/Message/ServerMessage.cpp#L642)
- **How to mend it:** Tell the sender that it was not taken (10 lines).
- **In a program of your own:** An order carries the time it was given, and an old one is dropped with a message.

</details>

<details><summary>Security: a page in your browser may talk to the printer (web-server-2)</summary>

- **What you see:** A page of any address that is open in your browser may talk to the printer.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Requests from foreign pages are refused by default.

</details>

<details><summary>Security: files on the printer can be read and replaced (web-server-3)</summary>

- **What you see:** Files on the printer that are not print files can be read and replaced.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A file service sees one folder and nothing else.

</details>

</details>

## Annoying, but the print goes on

- <a name="web-server-10"></a>**The slicer seldom learns whether an order was carried out.** Look at the printer's state
  after an order, or in your own program ask for it.
- <a name="web-server-22"></a>**With a slicer connected the log fills up.** Close the slicer's device page when you do not
  need it.
- <a name="web-server-13"></a>**Downloads wait for each other.** Load videos and large files one at a time, best when nobody
  waits for the printer.
- <a name="web-server-16"></a>**The slicer gets no answer while the printer stores a file.** Send, rename and delete files
  when nothing prints.
- <a name="web-server-18"></a>**Renaming a file replaces another one without a question.** Look at the list before you rename
  a file.
- <a name="web-server-27"></a>**A request for the live picture can wait for ever.** Ask again. Restart the printer when the
  picture stays away.
- <a name="web-server-9"></a>**Filament temperatures set from the network can be ignored.** Write 190.0 instead of 190 in
  your own program.
- <a name="web-server-15"></a>**A failed upload is reported as a success.** In your own program read the text of the answer,
  not only its status.
- <a name="web-server-24"></a>**The fans can only be switched on and off from the network.** Send a line of G-code: `M106`
  with the speed.
- <a name="web-server-25"></a>**The printer's own address in a browser shows nothing.** Open port 4408 of the printer in the
  browser: that is Fluidd.
- <a name="web-server-19"></a>**A file with a colon in its name cannot be renamed.** Send the file again under a name without
  a colon.
- <a name="web-server-20"></a>**A deleted record of the print history can stay.** Delete the records one at a time.
- <a name="web-server-4"></a>**Security: an unusual request can end the program.** Keep the printer in a network of its own.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The slicer seldom learns whether an order was carried out (web-server-10)</summary>

- **What you see:** Most orders get no answer: the program that sent one does not learn whether it was understood, refused or
  done. Only a few do, among them Klipper's settings, the export of the log and the reading of a tag.
- **When:** Always.
- **Where:** [`CommondProc.cpp:930`](../../programs/web_server/DataManager/CommondProc.cpp#L930),
  [`DataParser.cpp:24`](../../programs/web_server/DataManager/DataParser.cpp#L24)
- **How to mend it:** Answer every order with its result (about 60 lines).
- **In a program of your own:** Every order gets one answer: done, or why not.

</details>

<details><summary>With a slicer connected the log fills up (web-server-22)</summary>

- **What you see:** With a slicer connected the printer writes everything it sends into its log, every change of a
  temperature too. Real errors are pushed out sooner, and the storage is written all the time.
- **When:** Always, while something is connected.
- **Where:** [`WebSocket.cpp:87`](../../programs/web_server/Server/WebSocket.cpp#L87),
  [`Main.cpp:77`](../../programs/web_server/UserMain/Main.cpp#L77)
- **How to mend it:** Log errors and orders only (2 lines).
- **In a program of your own:** The log holds what went wrong and who ordered what.

</details>

<details><summary>Downloads wait for each other (web-server-13)</summary>

- **What you see:** Files leave the printer strictly one after the other. While a video or a print file is on its way, no
  preview picture arrives, and a PC that falls asleep in between holds up everybody.
- **When:** At times: two downloads at once.
- **Where:** [`sendFile.h:33`](../../programs/web_server/Server/sendFile.h#L33),
  [`HttpdHandler.cpp:472`](../../programs/web_server/Server/HttpdHandler.cpp#L472)
- **How to mend it:** A few threads and a time limit for a silent receiver (15 lines).
- **In a program of your own:** Every download has its own task and a limit.

</details>

<details><summary>The slicer gets no answer while the printer stores a file (web-server-16)</summary>

- **What you see:** After each upload, rename or delete the printer writes everything it holds in memory to its storage and
  answers nobody on that port until this is done, also during a print.
- **When:** Always; how long it takes depends on what else is written.
- **Where:** [`HttpdHandler.cpp:364`](../../programs/web_server/Server/HttpdHandler.cpp#L364),
  [`CommondProc.cpp:1137`](../../programs/web_server/DataManager/CommondProc.cpp#L1137)
- **How to mend it:** Write out this one file only (4 lines).
- **In a program of your own:** One file is made safe, never the whole system.

</details>

<details><summary>Renaming a file replaces another one without a question (web-server-18)</summary>

- **What you see:** A file that gets the name of another one replaces it without a question.
- **When:** By hand: renaming from the slicer or a program of your own.
- **Where:** [`CommondProc.cpp:1136`](../../programs/web_server/DataManager/CommondProc.cpp#L1136)
- **How to mend it:** Refuse a name that is taken (3 lines).
- **In a program of your own:** Never replace a file nobody named.

</details>

<details><summary>A request for the live picture can wait for ever (web-server-27)</summary>

- **What you see:** A request for the live picture that gets no answer waits for ever when no slicer is connected: the time
  limit is looked at only then.
- **When:** After a fault of the video program.
- **Where:** [`WebSocket.cpp:111`](../../programs/web_server/Server/WebSocket.cpp#L111),
  [`WebrtcMsg.h:122`](../../programs/web_server/Server/WebrtcMsg.h#L122)
- **How to mend it:** Look at it by a timer of its own (3 lines).

</details>

<details><summary>Filament temperatures set from the network can be ignored (web-server-9)</summary>

- **What you see:** When the filament of a CFS slot is set from the network, its lowest and highest temperature count only
  with a decimal point: 190.5 is taken, 190 is dropped without a word.
- **When:** Always, from a program that writes whole numbers. Whether Creality's slicer does is not known.
- **Where:** [`multiColor.cpp:207`](../../programs/web_server/DataManager/multiColor/multiColor.cpp#L207),
  [`JsonUtil.hpp:160`](../../programs/web_server/include/JsonUtil.hpp#L160)
- **How to mend it:** Take whole numbers too (2 lines).
- **In a program of your own:** One reader for numbers in the whole program.

</details>

<details><summary>A failed upload is reported as a success (web-server-15)</summary>

- **What you see:** An upload that failed is answered with the web status for success. The error stands only in the text, and
  a program that looks at the status says that the file was sent.
- **When:** After a fault: a wrong checksum.
- **Where:** [`HttpdHandler.cpp:366`](../../programs/web_server/Server/HttpdHandler.cpp#L366),
  [contract.md](../../notes/protocol/web_server/contract.md#http)
- **How to mend it:** Send the error as status (3 lines).
- **In a program of your own:** The status tells the truth.

</details>

<details><summary>The fans can only be switched on and off from the network (web-server-24)</summary>

- **What you see:** The orders for the fans know only on and off, although the printer tells their speed in percent. An order
  for 57 percent switches the fan to full speed.
- **When:** Always. A line of G-code does it.
- **Where:** [`CommondProc.cpp:874`](../../programs/web_server/DataManager/CommondProc.cpp#L874)
- **How to mend it:** Hand on the percent (3 lines).
- **In a program of your own:** What can be read can be set, in the same unit.

</details>

<details><summary>The printer's own address in a browser shows nothing (web-server-25)</summary>

- **What you see:** The printer's own address in a browser shows nothing: the program can serve a page, but the firmware has
  none.
- **When:** Always.
- **Where:** [`Httpd.cpp:191`](../../programs/web_server/Server/Httpd.cpp#L191),
  [contract.md](../../notes/protocol/web_server/contract.md#http)
- **How to mend it:** Let it lead to Fluidd (1 line).
- **In a program of your own:** The printer's address opens its page.

</details>

<details><summary>A file with a colon in its name cannot be renamed (web-server-19)</summary>

- **What you see:** A print file whose old name has a colon in it cannot be renamed.
- **When:** At times.
- **Where:** [`CommondProc.cpp:1130`](../../programs/web_server/DataManager/CommondProc.cpp#L1130)
- **How to mend it:** Send the two names as two values (10 lines).

</details>

<details><summary>A deleted record of the print history can stay (web-server-20)</summary>

- **What you see:** When you delete records from the print history, the one behind each deleted record is not looked at, so a
  second one with the same number stays.
- **When:** At times.
- **Where:** [`CommondProc.cpp:1644`](../../programs/web_server/DataManager/CommondProc.cpp#L1644)
- **How to mend it:** Look at the same place again after a deletion (1 line).

</details>

<details><summary>Security: an unusual request can end the program (web-server-4)</summary>

- **What you see:** An unusual request can end the program. It is started again by itself.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** What comes from outside is checked in one place before anything uses it.

</details>

</details>

## Harmless

- <a name="web-server-23"></a>**Each change of a print file sends the whole list again.**
- <a name="web-server-26"></a>**The key for the live picture is never renewed.**
- <a name="web-server-28"></a>**The encrypted connection on port 9998 does not work.**
- <a name="web-server-29"></a>**A header for the live picture gets lost.**
- <a name="web-server-30"></a>**An unplugged CFS box is read once more.**
- <a name="web-server-31"></a>**The slot's letter comes from a text that is already gone.**
- <a name="web-server-32"></a>**The presets for the PID test may be mixed up.**
- <a name="web-server-33"></a>**A little memory is lost with each question for a sum.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Each change of a print file sends the whole list again (web-server-23)</summary>

- **What you see:** When one print file changes in the list, everybody who is connected gets the whole list again, in the
  test 45 kB for 300 files.
- **When:** Always.
- **Where:** [`ServerMessage.cpp:584`](../../programs/web_server/Message/ServerMessage.cpp#L584)
- **How to mend it:** Send the changed entry (30 lines).
- **In a program of your own:** Lists are sent once and then as changes.

</details>

<details><summary>The key for the live picture is never renewed (web-server-26)</summary>

- **What you see:** The key for the live picture is made once after the start, for 100 hours, and never again. The printer
  goes on using it after that time.
- **When:** Always, without effect seen.
- **Where:** [`CommondProc.cpp:1922`](../../programs/web_server/DataManager/CommondProc.cpp#L1922)
- **How to mend it:** Make a new key when the old one ends (4 lines).
- **In a program of your own:** Keys are made for one use.

</details>

<details><summary>The encrypted connection on port 9998 does not work (web-server-28)</summary>

- **What you see:** The encrypted live connection on port 9998 has no certificate, so nobody can connect to it. On port 443
  the same works.
- **When:** Always.
- **Where:** [`WebSocket.cpp:34`](../../programs/web_server/Server/WebSocket.cpp#L34)
- **How to mend it:** Open the port after the paths are set (5 lines moved).

</details>

<details><summary>A header for the live picture gets lost (web-server-29)</summary>

- **What you see:** The headers of the answer for the live picture go into its text and are lost.
- **When:** Always, without effect seen.
- **Where:** [`WebrtcMsg.h:62`](../../programs/web_server/Server/WebrtcMsg.h#L62)
- **How to mend it:** Set them as headers (3 lines).

</details>

<details><summary>An unplugged CFS box is read once more (web-server-30)</summary>

- **What you see:** When a CFS box is unplugged, its entry is removed from the list and then read once more.
- **When:** Always, when a box is unplugged; without effect seen.
- **Where:** [`materialInfo.h:830`](../../programs/web_server/DataManager/multiColor/materialInfo.h#L830)
- **How to mend it:** Leave the round after the removal (1 line).
- **In a program of your own:** The compiler refuses to use what is gone.

</details>

<details><summary>The slot's letter comes from a text that is already gone (web-server-31)</summary>

- **What you see:** Reading the tag of one slot again takes the slot's letter from a text that is already gone.
- **When:** Never seen: in a run the slot was right.
- **Where:** [`multiColor.cpp:119`](../../programs/web_server/DataManager/multiColor/multiColor.cpp#L119)
- **How to mend it:** Keep the text until the message is built (1 line).
- **In a program of your own:** The compiler refuses to use what is gone.

</details>

<details><summary>The presets for the PID test may be mixed up (web-server-32)</summary>

- **What you see:** The presets for the PID test are looked up by their number, but always the first and the second one are
  sent.
- **When:** Only when they come in another order, which was never seen.
- **Where:** [`AttributeProc.cpp:531`](../../programs/web_server/DataManager/AttributeProc.cpp#L531)
- **How to mend it:** Send the one that was found (2 lines).

</details>

<details><summary>A little memory is lost with each question for a sum (web-server-33)</summary>

- **What you see:** A little memory is lost with each question for the sum of a list.
- **When:** Always, a few hundred bytes.
- **Where:** [`DataManager.cpp:79`](../../programs/web_server/DataManager/DataManager.cpp#L79)
- **How to mend it:** Free each line (1 line).

</details>

</details>

## Told on another page

- [An unanswered message of the CFS can leave the nozzle
  hot](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)

<!-- end of the issues -->

## For programmers

The source here is in `programs/web_server/` and keeps all of this. An address is the function's in Creality's program. The
interface is described in [the contract](../protocol/web_server/contract.md). [The marks](README.md#the-marks) of the folded
texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**`DataManager/CommondProc.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| numbers `0x47580` and most others | A number that is not a whole one counts as 0. `{"nozzleTempControl": 200.5}` or `"200"` switches the heater off instead of setting it | replayed | by hand |
| `deleteHistory` `0x4e980` | After it has deleted a record it skips the next one, so a second record with the same number right behind it stays | read | at times |
| `exportLog` `0x4d230` | Packing the logs keeps the connection waiting until it is done, minutes with a long log | read | always, at every export |
| `renameprt` `0x49380` | The old name may hold no colon: the text is cut at the first one | read | at times |

**`DataManager/multiColor/`**

| Where | What | How sure | How likely |
|---|---|---|---|
| a box is gone `0x98acc` | It removes the box from its list and then reads that entry once more | read | always, when a CFS is unplugged |
| a new box `0x98acc` | The log line about a new box shows a number from behind the end of the list | read | always, in the log only |
| `refreshBox` `0x8bd4c` | The letter of the slot is taken from a text that no longer exists when the message is built. The message could name a wrong slot or none | read | never seen: in a run of Creality's program the slot was right |

**`DataManager/AttributeProc.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `0x6e210` | The presets for the PID test: it looks for the entry of the nozzle and of the bed, but then always sends the first and the second one | read | never seen: only when they come in another order |
| `0x6ea5c` | The position that `master-server` sends with message 1811 is handed on as a plain text where a C++ string is expected. The program ends | replayed | never in stock: 1811 is an answer, and nothing asks for it |

**`Server/`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `WebSocket.cpp` `0xcf168` | The live connection is set up before `main` has set the paths, so port 9998 gets no certificate: every encrypted connection is refused. On port 443 it works | seen | always |
| upload `0xb1c64` | The old file of the same name is deleted before the first byte of the new one has arrived. If the connection breaks, both are gone | read | at times: an upload that breaks off, of a file that was there |
| upload, form | The end of the form is looked for in the last piece only. If it is cut in two, a rest of the form stays in the print file | read | at times: it depends on the sizes of the pieces |
| live picture `0xa4020` | The headers of the answer go into the body instead of the head and are lost when the text is filled in. `Access-Control-Allow-Origin` was set before and is not lost | read | always, without effect seen |
| `0xb3480`, `0xb4224` | Two functions end without giving back their result; libhv gets whatever is in the register | read | always, without effect seen |
| answers of all handlers | Every command gives back an empty text, so a wrong value is never reported | read | always |

**`DataManager/DataManager.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `0x73948` | It reads a list line by line and frees only the line it looked for: the memory of all others is lost | read | always, a little with each question for the sum of a list |

**`DataManager/token.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `0x50fa4` | The key for the live picture is made once, for 100 hours. A printer that has been on for longer still hands out the old one and goes on using it | tested | always, without effect seen |

**Weak spots, by kind**

- No password: everybody in the network can send every command.
- The example addresses of the open library answer in Creality's program too.
- A length from a message is used without a check.
- An unexpected request can end the program.
- A page of any address may read the answers.
- The factory report writes its access key into the log, only in the factory.

</details>
