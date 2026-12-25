# Phone app, cloud and what the printer sends: known issues

These programs connect the printer to Creality's phone app and servers. This is how they behave. How they work is on [the
page about the cloud](../../docs/cloud.md).

**Worth knowing first:**

<!-- first: log_main-1 app-server-5 app-server-6 app-server-3 libcrealitycloud.so-2 -->
1. [Security: the logs hold your Wi-Fi password, and Creality gets them](#log_main-1). Take the agreement back in the
   settings if you do not want that. Before you send a log to anybody, delete the lines with the password.
2. [Updates at night can delete your own changes](#app-server-5). Leave the switch for updates at night off when you changed
   something in the system.
3. [A broken download can wipe your filament list](#app-server-6). Update the list of filaments again, with a better
   connection.
4. [A factory reset connects to Creality without your agreement](#app-server-3). Take the network cable out and the Wi-Fi off
   before a factory reset. Switch the printer off and on before you connect it again.
5. [A damaged download takes the place of the good file](#a-damaged-download-takes-the-place-of-the-good-file). After a
   failed download delete the file from the list and load it again. Never print it.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
<!-- end of the words -->

<!-- issues: app-server libcrealitycloud.so log_main -->

## Dangerous

Somebody or the printer can come to harm.

### Security: whoever has your account controls the printer

- **What you see:** Whoever gets hold of the account can heat, move, print and delete from anywhere. The printer does not
  check who sends an order.
- **What to do:** Take a password of its own for the account. Without the account and the agreement the app has no way to the
  printer.

<details><summary>For programmers: app-server-1</summary>

- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Remote control is off until it is switched on at the printer, and starting heat needs a yes
  there.

</details>

## These can cost you a print

They happen without any fault.

### The CFS ignores the temperature of your own filament

- **What you see:** A filament of your own keeps the number of the one it was made from, and the CFS looks filaments up by
  number. So it loads and flushes with the temperature and speed of the old one: a slow filament is pushed too fast and can
  grind. The print itself uses your values.
- **When:** At a load on the screen, and at each change in files of OrcaSlicer or Creality Print 6. In files with several
  colours of Creality Print 7.3 the slicer's values count. The spool holder does the same.
- **What to do:** When you make a filament of your own, start from an entry of the list with nearly the same temperature and
  speed.

<details><summary>For programmers: app-server-32</summary>

- **Where:** [`reqMaterials.h:161`](../../programs/app_server/Function/multiColor/reqMaterials.h#L161),
  [`box_wrapper.py:2359`](../../klipper/modules/box_wrapper.py#L2359),
  [`filament_rack_wrapper.py:262`](../../klipper/modules/filament_rack_wrapper.py#L262)
- **How to mend it:** Give each own filament a number of its own (5 lines).
- **In a program of your own:** A filament of your own is one like the others: with its own number, temperature and speed,
  used at every step.

<!-- text: app-server-32 -->
`app-server` copies the entry that your filament was made from, writes your values into the copy and puts it at the end of the
list. The copy keeps the five digits of the first entry. Klipper reads the list from the top and takes the first entry with
the right number.

**Tried on a PC** with the list of 1.1.8.0: "My PETG", made from "Generic PETG", with 270 °C and at most 6 mm³/s. The list
came out of the source here, the answers out of Creality's own `box_wrapper`.

| | What you set | What the CFS takes |
|---|---|---|
| Temperature | 270 °C | 250 °C |
| Highest temperature | 290 °C | 270 °C |
| Speed of the flush | 2.5 mm/s | 6.7 mm/s, limited to 6 |

An owner tells of [PETG for 270 °C that is loaded colder](https://forum.creality.com/t/34019).
<!-- end of the text -->

</details>

### A damaged download takes the place of the good file

- **What you see:** A file from the cloud that arrives damaged is refused, but it stays in the list of print files under its
  right name, in place of the good one that was there before.
- **When:** At times: a damaged download, more often of a file that is sent again.
- **What to do:** After a failed download delete the file from the list and load it again. Never print it.

<details><summary>For programmers: libcrealitycloud.so-2</summary>

- **Where:** [`cloudDownload.cpp:160`](../../programs/cloud/src/cloudTools/cloudDownload.cpp#L160),
  [`cloudDownload.cpp:166`](../../programs/cloud/src/cloudTools/cloudDownload.cpp#L166)
- **How to mend it:** Check it before it gets its name (4 lines moved).
- **In a program of your own:** A new file replaces the old one in one step, when it is whole and checked.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="app-server-6"></a>**A broken download can wipe your filament list.** Update the list of filaments again, with a
  better connection.
- <a name="app-server-3"></a>**A factory reset connects to Creality without your agreement.** Take the network cable out and
  the Wi-Fi off before a factory reset. Switch the printer off and on before you connect it again.
- <a name="app-server-5"></a>**Updates at night can delete your own changes.** Leave the switch for updates at night off when
  you changed something in the system.
- <a name="app-server-2"></a>**Security: input from the cloud is not checked enough.** Give the printer no way to the
  internet, or do not use the cloud.
- <a name="app-server-33"></a>**A filament that you made in Creality Print may never reach the printer.** In Creality Print
  open a listed filament for the K2 Plus with the 0.4 mm nozzle, change it, and save it under a new name.
- <a name="libcrealitycloudso-5"></a>**The connection to the cloud can stay dead until a factory reset.** In the settings for
  the account choose the other region, switch off and on, choose yours, off and on again. Not tried. Else only a factory
  reset.
- <a name="libcrealitycloudso-1"></a>**Security: the connection to the cloud is weakly protected.** Give the printer no way
  to the internet, or do not use the cloud.
- <a name="log_main-1"></a>**Security: the logs hold your Wi-Fi password, and Creality gets them.** Take the agreement back
  in the settings if you do not want that. Before you send a log to anybody, delete the lines with the password.
- <a name="log_main-2"></a>**With the agreement Creality gets photos and the name of your Wi-Fi.** Take the agreement back in
  the settings if you do not want that.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A broken download can wipe your filament list (app-server-6)</summary>

- **What you see:** When the connection breaks while Creality's list of filaments comes in, the printer keeps only the part
  that has arrived. It then notices that the number is wrong and goes back to the list it was shipped with. Newer filaments
  and your own are gone.
- **When:** At times: a list of more than 100 filaments and a bad connection. It lasts until the whole list is sent again.
- **Where:** [`reqMaterials.h:330`](../../programs/app_server/Function/multiColor/reqMaterials.h#L330),
  [`reqMaterials.h:392`](../../programs/app_server/Function/multiColor/reqMaterials.h#L392),
  [`SaveFile.c:4167`](../../programs/master_server/Base/SaveFile/SaveFile.c#L4167)
- **How to mend it:** Save only when all pages are there (4 lines).
- **In a program of your own:** A list is swapped when it is complete, and the old one is kept.

</details>

<details><summary>A factory reset connects to Creality without your agreement (app-server-3)</summary>

- **What you see:** A factory reset registers the printer with Creality and opens the connection, also when you never
  accepted the privacy agreement.
- **When:** Always, at a factory reset with a network, until the printer restarts.
- **Where:** [`ServerMessage.cpp:53`](../../programs/app_server/Message/ServerMessage.cpp#L53),
  [`cloudManager.cpp:92`](../../programs/cloud/src/cloudManager/cloudManager.cpp#L92)
- **How to mend it:** Connect after a reset only if it was connected before (3 lines).
- **In a program of your own:** Nothing leaves the printer before a yes, and a reset takes the yes back.

</details>

<details><summary>Updates at night can delete your own changes (app-server-5)</summary>

- **What you see:** The app can switch on updates at night. The printer then installs a new version between two and four
  o'clock without a question, and your own changes to the system are gone.
- **When:** By hand: the switch is on, the printer is idle and connected to the cloud.
- **Where:** [`setmethod.cpp:993`](../../programs/app_server/Method/setmethod.cpp#L993),
  [`darkUpgrade.h:79`](../../programs/app_server/Function/darkUpgrade.h#L79)
- **How to mend it:** Let only the screen change the switch (3 lines).
- **In a program of your own:** No update without a yes at the printer, and always a way back.

<!-- text: app-server-5 -->

**The night-time update may ignore its switch (read, the effect is an inference)**

**How likely:** not known. **You notice:** an update although you had switched it off.

`app-server` has an update at night with a switch for the user. The cloud's update command also carries a `force`
field, and the function that decides logs both. Whether `force` overrides the switch was not shown.

<!-- end of the text -->

</details>

<details><summary>Security: input from the cloud is not checked enough (app-server-2)</summary>

- **What you see:** What comes from the cloud is not checked enough before it is used.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** What comes from outside is checked in one place before anything uses it.

</details>

<details><summary>A filament that you made in Creality Print may never reach the printer (app-server-33)</summary>

- **What you see:** The printer takes over only filaments that were made out of one of its own list. One that you made from
  scratch is left out without a word. So is one made for another nozzle than the list has: in the list of 1.1.8.0 that is 0.4
  mm alone.
- **When:** Always, with such a filament.
- **Where:** [`reqMaterials.h:206`](../../programs/app_server/Function/multiColor/reqMaterials.h#L206),
  [`reqMaterials.h:220`](../../programs/app_server/Function/multiColor/reqMaterials.h#L220)
- **How to mend it:** Take them over under their own brand, and say which ones were left out (15 lines).
- **In a program of your own:** Every filament of yours stands on the screen under its own brand, or a line says why not.

<!-- text: app-server-33 -->
`app-server` fetches all filaments of your account and looks for each in the printer's list under the name after which it was
made, for example `Generic PETG @Creality K2 Plus 0.4 nozzle`. Without such a name, or with one that is not in the list, a
line in the log is all that is left.

**Tried on a PC** with the list of 1.1.8.0 and the source here: a filament made from "Generic PETG" for 0.4 mm arrives. The
same for 0.6 mm does not, and neither does one without a base. One that arrives keeps the brand of its base.

Others wrote programs that put own filaments into the printer's list, with numbers and brands of their own:
[k2-custom-filament-brands](https://github.com/biycash/k2-custom-filament-brands) and
[Filament-Sync](https://github.com/HurricanePrint/Filament-Sync).
<!-- end of the text -->

</details>

<details><summary>The connection to the cloud can stay dead until a factory reset (libcrealitycloud.so-5)</summary>

- **What you see:** When Creality's server no longer takes the printer's key, the printer tries the same key every 30 seconds
  for ever, also after switching off and on, and never asks for a new one. No button renews the key, logging out neither. A
  factory reset does.
- **When:** Not known: it depends on the server.
- **Where:** [`cloudManager.cpp:121`](../../programs/cloud/src/cloudManager/cloudManager.cpp#L121),
  [`cloudMqttServer.cpp:318`](../../programs/cloud/src/cloudTools/cloudMqttServer.cpp#L318)
- **How to mend it:** Register again after a refused key (10 lines).
- **In a program of your own:** A refused login is told on the screen, with a button to register again.

</details>

<details><summary>Security: the connection to the cloud is weakly protected (libcrealitycloud.so-1)</summary>

- **What you see:** The connection to the cloud is weakly protected.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Every connection is encrypted and checks who answers.

</details>

<details><summary>Security: the logs hold your Wi-Fi password, and Creality gets them (log_main-1)</summary>

- **What you see:** Once you have accepted the privacy agreement, the printer sends the last 200 lines of four logs to
  Creality after an error. The password of your Wi-Fi goes along when it stands in them.
- **Where:** not said here, because somebody could use it against a printer.

**Security: the log holds your Wi-Fi password** (master-server-33)

- **What you see:** The log holds the password of your Wi-Fi, the serial number and the network address. Look through it
  before you give it to anybody.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** No secret is ever written into a log.

**Security: a log holds your Wi-Fi password** (wifi-server-2)

- **What you see:** Every Wi-Fi password that you enter goes into a log in clear.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** No secret is ever written into a log.

</details>

<details><summary>With the agreement Creality gets photos and the name of your Wi-Fi (log_main-2)</summary>

- **What you see:** With the privacy agreement Creality gets photos of the chamber from every print, each print with its file
  name, the name of your Wi-Fi, your address in the network and on the internet, your account's number and whether root is
  unlocked. For the internet address the printer asks another company.
- **When:** Always, once you have accepted the agreement.
- **Where:** [`monitor.c:16`](../../programs/services/Monitor/UserMain/monitor.c#L16),
  [files.md](../../notes/protocol/master_server/contracts/files.md#usage-records)
- **How to mend it:** Ask for each kind of data on its own (a page on the screen).
- **In a program of your own:** Nothing leaves the printer that you did not choose.

**The printer asks another company for your internet address** (log_main-3)

- **What you see:** To find out the address you have on the internet, the printer asks other companies' servers for it.
- **When:** Always, once you have accepted the agreement.
- **Where:** [`monitor.c:16`](../../programs/services/Monitor/UserMain/monitor.c#L16)
- **How to mend it:** Leave it out: nobody needs it.
- **In a program of your own:** The printer asks nobody who you are.

</details>

</details>

## Annoying, but the print goes on

- <a name="app-server-9"></a>**The app's choice to level the bed comes one print too late.** Start the print at the printer's
  screen when this choice matters.
- <a name="app-server-8"></a>**The app gives no warning about an empty spool before a print.** Look at the spool before a
  print when it is nearly empty.
- <a name="app-server-7"></a>**The app shows the filament left of a spool that is gone.** Do not go by the metres that the
  app shows for a spool without a tag.
- <a name="app-server-4"></a>**The printer asks Creality for updates without your agreement.** Give the printer no way to the
  internet: your router can block it.
- <a name="app-server-20"></a>**Without the agreement the log fills up with one line a second.** A yes to the agreement ends
  it, but then the printer talks with Creality's cloud.
- <a name="app-server-11"></a>**One of the app's clean-up orders deletes the print history.** Use the order for the logs
  alone when you want to keep the history.
- <a name="app-server-12"></a>**Renaming in the app can replace another file without a question.** Look at the list before
  and after you rename a file.
- <a name="app-server-21"></a>**A factory reset deletes your own filaments.** Note your own filaments first when they are not
  in the account.
- <a name="app-server-13"></a>**The app shows an old state after the network changed.** Switch the printer off and on when
  the app shows an old state.
- <a name="app-server-14"></a>**The app shows an old state at the start of a print.** The print itself is not held up.
- <a name="app-server-15"></a>**App and network contradict each other about two versions.** Look the versions up on the
  printer's screen.
- <a name="app-server-18"></a>**Reading the spool holder's tag reads the first CFS slot instead.** Set the filament of the
  spool holder on the printer's screen.
- <a name="app-server-16"></a>**The app shows a wrong setting for time-lapse pictures.**
- <a name="app-server-17"></a>**An empty CFS slot has the colour "NONE" in the app.**
- <a name="app-server-30"></a>**The app says "success" before the printer has agreed.** Look after an order whether the state
  in the app has changed, above all after stop and heaters off.
- <a name="app-server-31"></a>**The app counts 4 GB of an empty storage as used.** Go by the free space. That number is
  right.
- <a name="app-server-23"></a>**The number of a sent log can be wrong.**
- <a name="app-server-19"></a>**A print started by your own program carries the last one's number.** Send the number of the
  print before the file in your own program.
- <a name="libcrealitycloudso-8"></a>**The app's stop button can take 20 seconds.** Stop at the printer when it has to be
  quick.
- <a name="libcrealitycloudso-9"></a>**A large update never arrives over a slow line.** Load the update on a PC and install
  it from a USB stick.
- <a name="libcrealitycloudso-6"></a>**The app can show an old value.** Look at the printer's screen when a value in the app
  seems wrong.
- <a name="libcrealitycloudso-3"></a>**Your own filaments stand twice or three times in the list.** Equal ones are the same:
  take any. Of two that differ take the one with your new temperatures.
- <a name="libcrealitycloudso-10"></a>**The account is not shown when it has no profile picture.** Set a profile picture in
  the account.
- <a name="libcrealitycloudso-12"></a>**A time lapse sent too early waits for the next one.** Send the time lapse when the
  app shows the printer as connected.
- <a name="libcrealitycloudso-7"></a>**The connection to the app restarts now and then.** It helps itself.
- <a name="libcrealitycloudso-11"></a>**The account's picture stays on the printer.**
- <a name="libcrealitycloudso-13"></a>**Two printers push each other off a cloud of your own.** Use a server that does not
  tell its guests apart by this name.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The app's choice to level the bed comes one print too late (app-server-9)</summary>

- **What you see:** The app's choice whether to measure the bed before a print comes too late when the file is already on the
  printer: this print takes the old setting, the next one the new.
- **When:** Always, when a file on the printer is started from the app with another choice than before.
- **Where:** [`setmethod.cpp:276`](../../programs/app_server/Method/setmethod.cpp#L276),
  [`setmethod.cpp:258`](../../programs/app_server/Method/setmethod.cpp#L258),
  [`Controller.c:1081`](../../programs/master_server/Control/Controller.c#L1081)
- **How to mend it:** Send the setting before the start (1 line moved).
- **In a program of your own:** A print order carries all its choices.

</details>

<details><summary>The app gives no warning about an empty spool before a print (app-server-8)</summary>

- **What you see:** The app gives no warning before a print when a tagged spool counts as empty: zero metres are taken for
  "not known". The screen does warn, before a print that is started there.
- **When:** Always, with a spool at 0 %.
- **Where:** [`multiColor.cpp:246`](../../programs/app_server/Function/multiColor/multiColor.cpp#L246)
- **How to mend it:** Keep "empty" and "not known" apart (3 lines).
- **In a program of your own:** Not known is a state of its own, never a number.

</details>

<details><summary>The app shows the filament left of a spool that is gone (app-server-7)</summary>

- **What you see:** After a tagged spool has made room for one without a tag, the app still shows the metres left on the old
  one, and warns of too little filament by them.
- **When:** Always, after such a change, until a tagged spool comes there again or the program restarts.
- **Where:** [`materialInfo.h:318`](../../programs/app_server/Function/multiColor/materialInfo.h#L318),
  [`multiColor.cpp:246`](../../programs/app_server/Function/multiColor/multiColor.cpp#L246)
- **How to mend it:** Set the length to zero first (1 line).
- **In a program of your own:** What is not known is shown as not known.

</details>

<details><summary>The printer asks Creality for updates without your agreement (app-server-4)</summary>

- **What you see:** Once a day the printer asks Creality for an update and tells its model, serial name and versions, also
  without the privacy agreement.
- **When:** Always, with a network.
- **Where:** [`upgrade.cpp:58`](../../programs/app_server/Function/upgrade.cpp#L58)
- **How to mend it:** Ask only after the agreement (2 lines).
- **In a program of your own:** It looks for updates when you ask, or after a yes.

</details>

<details><summary>Without the agreement the log fills up with one line a second (app-server-20)</summary>

- **What you see:** Without the privacy agreement the program writes one line into its log every second, about 10 MB a day.
  The log then reaches back only some hours, and the storage is written all the time.
- **When:** Always, as long as the answer is no.
- **Where:** [`main.cpp:169`](../../programs/app_server/Main/main.cpp#L169)
- **How to mend it:** Say it once (2 lines).
- **In a program of your own:** A log line tells something new.

</details>

<details><summary>One of the app's clean-up orders deletes the print history (app-server-11)</summary>

- **What you see:** One of the app's two orders to clean up deletes the whole print history with its pictures.
- **When:** By hand.
- **Where:** [`setmethod.cpp:758`](../../programs/app_server/Method/setmethod.cpp#L758)
- **How to mend it:** Say so in the answer, or ask first (app).
- **In a program of your own:** What is deleted is named before.

</details>

<details><summary>Renaming in the app can replace another file without a question (app-server-12)</summary>

- **What you see:** A renamed file replaces another one of that name without a question. The app is also told that all went
  well when there was no such file.
- **When:** By hand.
- **Where:** [`setmethod.cpp:656`](../../programs/app_server/Method/setmethod.cpp#L656)
- **How to mend it:** Refuse a name that is taken, look at the result (4 lines).
- **In a program of your own:** Never replace a file nobody named.

</details>

<details><summary>A factory reset deletes your own filaments (app-server-21)</summary>

- **What you see:** A factory reset takes your own filaments out of the printer's list and deletes their files.
- **When:** Always, at a factory reset with own filaments. With the account they come back.
- **Where:** [`reqMaterials.h:254`](../../programs/app_server/Function/multiColor/reqMaterials.h#L254)
- **How to mend it:** Ask whether to keep them (screen).
- **In a program of your own:** Own filaments can be saved to a file and read back.

</details>

<details><summary>The app shows an old state after the network changed (app-server-13)</summary>

- **What you see:** When the network cable or the Wi-Fi drops out, the program stands still until the other network gives it
  an address. Without such a server it waits for ever, and the app shows the old state.
- **When:** After a fault: the network that is left hands out no address.
- **Where:** [`deviceinfo.cpp:263`](../../programs/app_server/Information/deviceinfo.cpp#L263),
  [`deviceinfo.cpp:268`](../../programs/app_server/Information/deviceinfo.cpp#L268)
- **How to mend it:** Start it in the background with a limit (2 lines).
- **In a program of your own:** The network belongs to the system, not to the app's program.

</details>

<details><summary>The app shows an old state at the start of a print (app-server-14)</summary>

- **What you see:** At the start of a print the program waits for Creality's server before it goes on. With a bad connection
  the app shows an old state meanwhile.
- **When:** With an account, at a start from the screen, the slicer or Fluidd, or of a file that lies on the printer; ten
  seconds when the server does not answer.
- **Where:** [`printinfo.cpp:117`](../../programs/app_server/Information/printinfo.cpp#L117),
  [`cloudCurl.cpp:179`](../../programs/cloud/src/cloudTools/cloudCurl.cpp#L179)
- **How to mend it:** Ask in a thread of its own (10 lines).
- **In a program of your own:** Nobody waits for the cloud.

</details>

<details><summary>App and network contradict each other about two versions (app-server-15)</summary>

- **What you see:** What the app gives as the version of the main board, the local network gives as that of the screen, and
  the other way round.
- **When:** Always.
- **Where:** [`systemconfig.cpp:103`](../../programs/app_server/Information/systemconfig.cpp#L103),
  [`AttributeProc.cpp:205`](../../programs/web_server/DataManager/AttributeProc.cpp#L205)
- **How to mend it:** Swap the two pairs in one of them (2 lines).
- **In a program of your own:** One place says what a version belongs to.

</details>

<details><summary>Reading the spool holder's tag reads the first CFS slot instead (app-server-18)</summary>

- **What you see:** Reading the tag at the spool holder again from the app reads the first slot of the first CFS box.
- **When:** Only if the app offers it there, which is not known.
- **Where:** [`multiColor.cpp:713`](../../programs/app_server/Function/multiColor/multiColor.cpp#L713)
- **How to mend it:** Look at the first letter of the place too (3 lines).
- **In a program of your own:** The spool holder and a slot are different kinds of place.

</details>

<details><summary>The app shows a wrong setting for time-lapse pictures (app-server-16)</summary>

- **What you see:** The app shows the setting where the nozzle stands for a time-lapse picture with the value of the
  time-lapse switch.
- **When:** Always.
- **Where:** [`printinfo.cpp:151`](../../programs/app_server/Information/printinfo.cpp#L151)
- **How to mend it:** Send the right value (1 word).

</details>

<details><summary>An empty CFS slot has the colour "NONE" in the app (app-server-17)</summary>

- **What you see:** An empty CFS slot has the colour "NONE" in the app instead of no colour.
- **When:** Always, with an empty slot.
- **Where:** [`materialInfo.h:331`](../../programs/app_server/Function/multiColor/materialInfo.h#L331)
- **How to mend it:** Compare before the text is put in capitals (1 line moved).

</details>

<details><summary>The app says "success" before the printer has agreed (app-server-30)</summary>

- **What you see:** The app is told "success" as soon as an order has arrived. When the printer then refuses it or it fails,
  the app does not hear of it.
- **When:** Always.
- **Where:** [`commondProc.cpp:26`](../../programs/cloud/src/cloudManager/commondProc.cpp#L26),
  [`ServerMessage.cpp:128`](../../programs/app_server/Message/ServerMessage.cpp#L128),
  [`AppManager.c:175`](../../programs/master_server/App/AppManager.c#L175)
- **How to mend it:** Answer when the main program has answered (30 lines).
- **In a program of your own:** Every order gets one answer: done, or why not.

</details>

<details><summary>The app counts 4 GB of an empty storage as used (app-server-31)</summary>

- **What you see:** The app shows about 4 GB of the storage as used by other things, also on an empty printer. It counts from
  the size that the storage is sold with, 32 GB, and not from the 28 GB that are there for files.
- **When:** Always. With another storage chip the whole size can be shown as 0.
- **Where:** [`getmethod.cpp:325`](../../programs/app_server/Method/getmethod.cpp#L325),
  [`DiskInfo.c:122`](../../programs/master_server/ConfigFile/DiskInfo.c#L122)
- **How to mend it:** Take the size of the partition (1 line).
- **In a program of your own:** Sizes are the ones that the file system names.

</details>

<details><summary>The number of a sent log can be wrong (app-server-23)</summary>

- **What you see:** The number of a log that was sent is read after its memory was given back, so a wrong number can stand on
  the screen.
- **When:** Always; in the test it still arrived whole.
- **Where:** [`log.cpp:101`](../../programs/app_server/Function/log.cpp#L101)
- **How to mend it:** Keep the text until the message is built (1 line).
- **In a program of your own:** The compiler refuses to use what is gone.

</details>

<details><summary>A print started by your own program carries the last one's number (app-server-19)</summary>

- **What you see:** An order to print a file that is already on the printer hands on the number of the print before it.
- **When:** By hand: Creality's app puts the number first, which works.
- **Where:** [`setmethod.cpp:432`](../../programs/app_server/Method/setmethod.cpp#L432)
- **How to mend it:** Hand on the number of the order (3 lines).

</details>

<details><summary>The app's stop button can take 20 seconds (libcrealitycloud.so-8)</summary>

- **What you see:** Orders from the app wait for each other, also stop: while the printer fetches the account's name and
  picture from a slow server, nothing else is taken, 20 seconds at worst.
- **When:** At times, with a bad connection.
- **Where:** [`commondProc.cpp:20`](../../programs/cloud/src/cloudManager/commondProc.cpp#L20),
  [`cloudCurl.cpp:179`](../../programs/cloud/src/cloudTools/cloudCurl.cpp#L179)
- **How to mend it:** Do slow work in a thread of its own (15 lines).
- **In a program of your own:** Stop never waits behind anything.

</details>

<details><summary>A large update never arrives over a slow line (libcrealitycloud.so-9)</summary>

- **What you see:** A download that breaks off starts from its beginning, and after one hour it is given up. With a slow line
  a large update never arrives.
- **When:** Below about 0.35 Mbit/s for an update of the printer.
- **Where:** [`cloudDownload.cpp:150`](../../programs/cloud/src/cloudTools/cloudDownload.cpp#L150)
- **How to mend it:** Go on where it stopped (20 lines).
- **In a program of your own:** Downloads go on after a break.

</details>

<details><summary>The app can show an old value (libcrealitycloud.so-6)</summary>

- **What you see:** The app shows an old value: it changed while the packet before it was still on its way, and it is sent
  again only when it changes again.
- **When:** At times, with a slow connection.
- **Where:** [`cloudMqttServer.cpp:366`](../../programs/cloud/src/cloudTools/cloudMqttServer.cpp#L366),
  [`attributeProc.hpp:39`](../../programs/cloud/include/internal/attributeProc.hpp#L39)
- **How to mend it:** Mark a value as sent only after it went out (5 lines).
- **In a program of your own:** A value counts as told when the other side has it.

</details>

<details><summary>Your own filaments stand twice or three times in the list (libcrealitycloud.so-3)</summary>

- **What you see:** After one failed question for your own filaments the printer loads all again, and each stands twice in
  the list, later three times. One that you changed in the account can also stand there once old and once new.
- **When:** At times: own filaments in the account, and the connection fails in that moment.
- **Where:** [`userMaterial.hpp:125`](../../programs/cloud/include/internal/userMaterial.hpp#L125),
  [`userMaterial.hpp:44`](../../programs/cloud/include/internal/userMaterial.hpp#L44),
  [`reqMaterials.h:216`](../../programs/app_server/Function/multiColor/reqMaterials.h#L216)
- **How to mend it:** Keep the old list when the question fails (3 lines).
- **In a program of your own:** A failed question changes nothing.

**A changed filament stands beside its old version** (libcrealitycloud.so-4)

- **What you see:** An own filament that was changed in the account can stand twice on the printer, once old and once new.
- **When:** At times: when the changed profile keeps its address.
- **Where:** [`userMaterial.hpp:85`](../../programs/cloud/include/internal/userMaterial.hpp#L85),
  [`reqMaterials.h:216`](../../programs/app_server/Function/multiColor/reqMaterials.h#L216)
- **How to mend it:** Take the old one out first (2 lines).
- **In a program of your own:** A profile has one number that never changes.

</details>

<details><summary>The account is not shown when it has no profile picture (libcrealitycloud.so-10)</summary>

- **What you see:** The printer does not show whose account it has when the account has no profile picture.
- **When:** Always, with such an account.
- **Where:** [`userInfo.cpp:108`](../../programs/cloud/src/cloudInfo/userInfo.cpp#L108)
- **How to mend it:** Take the name without the picture (4 lines).

</details>

<details><summary>A time lapse sent too early waits for the next one (libcrealitycloud.so-12)</summary>

- **What you see:** A time lapse that you send before the cloud is connected gets no answer. It stays in line and goes out
  together with the next one.
- **When:** By hand: before the agreement, if the screen offers it then.
- **Where:** [`uploadVideo.cpp:221`](../../programs/cloud/src/cloudTools/uploadVideo.cpp#L221),
  [`uploadVideo.cpp:241`](../../programs/cloud/src/cloudTools/uploadVideo.cpp#L241)
- **How to mend it:** Answer "not connected" (4 lines).
- **In a program of your own:** Every order gets one answer: done, or why not.

</details>

<details><summary>The connection to the app restarts now and then (libcrealitycloud.so-7)</summary>

- **What you see:** Every order and question from the app costs a little memory that is never given back. Above 150 MB the
  program ends itself and is started again.
- **When:** Always; how long it takes was not measured.
- **Where:** [`commondProc.cpp:68`](../../programs/cloud/src/cloudManager/commondProc.cpp#L68)
- **How to mend it:** Free the message on every way out (3 lines).
- **In a program of your own:** The compiler gives memory back.

</details>

<details><summary>The account's picture stays on the printer (libcrealitycloud.so-11)</summary>

- **What you see:** When the account is taken off the printer, its picture stays there: the file is deleted under a name it
  does not have.
- **When:** Always, with a picture in the account.
- **Where:** [`userInfo.cpp:34`](../../programs/cloud/src/cloudInfo/userInfo.cpp#L34),
  [`userInfo.cpp:113`](../../programs/cloud/src/cloudInfo/userInfo.cpp#L113)
- **How to mend it:** Use the same name in both places (1 line).
- **In a program of your own:** All data of an account lies in one folder, and that folder goes.

</details>

<details><summary>Two printers push each other off a cloud of your own (libcrealitycloud.so-13)</summary>

- **What you see:** With a server of your own two printers push each other off the connection, because both use the same name
  there.
- **When:** By hand: a server of your own that tells its guests apart by that name.
- **Where:** [`cloudMqttServer.cpp:40`](../../programs/cloud/src/cloudTools/cloudMqttServer.cpp#L40)
- **How to mend it:** Use the printer's serial name (1 line).
- **In a program of your own:** Every printer has a name of its own.

</details>

</details>

## Harmless

- <a name="app-server-22"></a>**The type of an update is guessed from its address.**
- <a name="app-server-24"></a>**An old order for the live picture leaves a process behind.**
- <a name="app-server-25"></a>**Six keys of an own filament are not skipped.**
- <a name="app-server-26"></a>**Two log lines end with leftovers of the memory.**
- <a name="app-server-27"></a>**The program ends with an error when it is stopped.**
- <a name="app-server-28"></a>**Small pieces of memory are lost.**
- <a name="app-server-29"></a>**A log line about the storage shows wrong numbers.**
- <a name="libcrealitycloudso-14"></a>**A file from a cloud of your own does not load.**
- <a name="libcrealitycloudso-15"></a>**An update's download works with what it has thrown away.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The type of an update is guessed from its address (app-server-22)</summary>

- **What you see:** An update that the app orders is sorted by its address: with "img" anywhere in it it goes to the printer,
  else to the CFS.
- **When:** Always; a wrong one is refused later by its form.
- **Where:** [`upgrade.cpp:415`](../../programs/app_server/Function/upgrade.cpp#L415)
- **How to mend it:** Send the kind with the order (5 lines).

</details>

<details><summary>An old order for the live picture leaves a process behind (app-server-24)</summary>

- **What you see:** An old order for the live picture leaves a waiting process behind each time when no camera program
  listens.
- **When:** By hand: the order of older apps.
- **Where:** [`setmethod.cpp:490`](../../programs/app_server/Method/setmethod.cpp#L490)
- **How to mend it:** Open the pipe without waiting (5 lines).

</details>

<details><summary>Six keys of an own filament are not skipped (app-server-25)</summary>

- **What you see:** Six keys of a user's own filament should be skipped, but addresses are compared and not texts, so none
  is.
- **When:** Always, without effect seen.
- **Where:** [`reqMaterials.h:172`](../../programs/app_server/Function/multiColor/reqMaterials.h#L172)
- **How to mend it:** Compare the texts (6 lines).

</details>

<details><summary>Two log lines end with leftovers of the memory (app-server-26)</summary>

- **What you see:** Two log lines about a new print end with whatever lies behind the text in memory.
- **When:** Always, in the log only.
- **Where:** [`printinfo.cpp:89`](../../programs/app_server/Information/printinfo.cpp#L89),
  [`printinfo.cpp:109`](../../programs/app_server/Information/printinfo.cpp#L109)
- **How to mend it:** Print with the length (2 lines).

</details>

<details><summary>The program ends with an error when it is stopped (app-server-27)</summary>

- **What you see:** When it is stopped, the program breaks off with an error of the C++ library, because its threads still
  work.
- **When:** At times, without effect seen.
- **Where:** [`main.cpp:61`](../../programs/app_server/Main/main.cpp#L61)
- **How to mend it:** End the threads first (10 lines).

</details>

<details><summary>Small pieces of memory are lost (app-server-28)</summary>

- **What you see:** Small pieces of memory are lost with a message about a restart, with a message that is no JSON, and with
  a print without the CFS.
- **When:** At times, a few bytes each.
- **Where:** [`upgrade.cpp:395`](../../programs/app_server/Function/upgrade.cpp#L395),
  [`multiColor.cpp:303`](../../programs/app_server/Function/multiColor/multiColor.cpp#L303)
- **How to mend it:** Free them on every way out (3 lines).

</details>

<details><summary>A log line about the storage shows wrong numbers (app-server-29)</summary>

- **What you see:** A log line about the space on the storage names three sizes and is given one, so its numbers are wrong.
- **When:** Always, in the log only.
- **Where:** [`DiskInfo.c:118`](../../programs/master_server/ConfigFile/DiskInfo.c#L118)
- **How to mend it:** Hand it all three (1 line).

</details>

<details><summary>A file from a cloud of your own does not load (libcrealitycloud.so-14)</summary>

- **What you see:** A file loads only from a server that writes its name and checksum exactly as Creality's does. From
  another one it fails, however good the file is.
- **When:** By hand: a server of your own.
- **Where:** [`cloudDownload.cpp:80`](../../programs/cloud/src/cloudTools/cloudDownload.cpp#L80),
  [`cloudDownload.cpp:162`](../../programs/cloud/src/cloudTools/cloudDownload.cpp#L162)
- **How to mend it:** Take the name from the address and check only a sum that is there (8 lines).

</details>

<details><summary>An update's download works with what it has thrown away (libcrealitycloud.so-15)</summary>

- **What you see:** At the end of a download for an update the program still works with what it has just thrown away.
- **When:** Always, without effect seen.
- **Where:** [`cloudUpgrade.cpp:85`](../../programs/cloud/src/cloudManager/cloudUpgrade.cpp#L85)
- **How to mend it:** Throw it away after the thread's end (5 lines).
- **In a program of your own:** The compiler refuses to use what is gone.

</details>

</details>
<!-- end of the issues -->

## For programmers

The source of `app-server` here is in `programs/app_server/` and keeps all of this. An address is the function's in
Creality's program. `log_main` is the program that sends the logs, in `programs/services/`. "Seen" means here that Creality's
program did it in a test with a made-up cloud. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's
version.

<details><summary>More that was found, without a line in the list</summary>

**`Message/ServerMessage.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `HandleCloudReset` `0x5d0b8` | A factory reset closes the printer's account and opens a new one at once. It does not ask whether the user has agreed to the privacy terms: a printer that never had the consent registers with Creality and connects to its message server, until it restarts | seen | always, at a factory reset with a network |

**`Method/setmethod.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `opGcodeFile_proc` `0x632c4` | An order to print a file that is already on the printer hands on the number of the print before it, not the one it carries | seen | by hand: Creality's app puts the number first, which takes another way |

**`Function/`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `log.cpp` `0x2df9c` | The number of an uploaded log is freed before the message with it is built | read; in the test it still arrived whole | always, without effect seen |
| `upgrade.cpp` `0x271e4` | The memory of a message about a restart is lost when there was no update | read | not known: a few bytes each time |

**`Function/multiColor/`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `materialInfo.h` | An empty slot has the colour `None`. It is turned into capitals before it is compared with `None`, so the app gets `NONE` as a colour | seen | always, with an empty slot |
| `reqMaterials.h`, `generateNewMaterial` | Six keys of a user's own filament are meant to be skipped (`name`, `version`, `inherits` and three more). It compares addresses and not texts, so none is skipped | read | always, without effect seen: the material has no such keys |
| `reqMaterials.h`, `updateUserMaterials` | A factory reset closes the account, and the list of the user's own filaments that comes back is then empty: they are taken out of the printer's database and their files deleted | seen | always, at a factory reset with own filaments |
| `multiColor.cpp` `0x30d80` | The memory of a message whose text is no JSON is lost | read | never seen: `master-server` sends JSON |
| `multiColor.cpp` `0x303b4` | The memory of the list of tools is lost when the list is empty | read | at times: a print without the CFS |

**`Information/printinfo.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `HandleDelayImage` `0x5448c` | The setting where the nozzle stands for a time-lapse picture reaches the cloud with the value of the time-lapse switch | seen | always |
| `HandlePrintWork` `0x53adc` | Two log lines about a new print, the ones with its picture and its number, end with whatever lies behind the text in memory | seen | always, in the log only |

**`Main/main.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `HandleSignal` `0x5c244` | It ends with threads still at work, and the C++ library breaks it off with "terminate called" | seen | at times, when it is stopped; without effect seen |

**`DiskInfo.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `DiskInfoGetUdiskSize` `0x7bb44` | A log line names three sizes of the disk and is given one, so the numbers in it are wrong | read | always, in the log only |

**Weak spots, by kind**

- What comes from the cloud is not checked enough, at more than one place.
- Texts and numbers in an order are not always checked: an unusual one can end the program.

</details>
