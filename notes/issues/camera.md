# Cameras: known issues

These programs read the cameras and pass the pictures on. How they work is on [the page about the
cameras](../../docs/cameras.md).

**Worth knowing first:**

<!-- first: master-server-50 webrtc-3 webrtc_local-4 auto_uvc.sh-1 master-server-7 -->
1. [A short print gets no time-lapse film](master_server.md#master-server-50). Set a shorter film, and leave the printer on
   for some minutes after the print.
2. [The live picture breaks up when the network is bad](#webrtc-3). Wait a moment, or use the network cable.
3. [Security: everybody in your network can watch the camera](#webrtc_local-4). Keep the printer in a network of its own,
   together with the PC that has the slicer.
4. [Nothing starts the camera's program again when it has ended](#auto_uvcsh-1). Switch the printer off and on.
5. [The camera checks say all is clear when they could not
   look](master_server.md#the-camera-checks-say-all-is-clear-when-they-could-not-look). Look at the plate yourself before a
   print. A clean start is no proof that the check ran.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
<!-- end of the words -->

<!-- issues: auto_uvc.sh cam_app cam_sub_app capture ai_capture libshm.so libdelivery.so webrtc webrtc_local cam_util -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="auto_uvcsh-1"></a>**Nothing starts the camera's program again when it has ended.** Switch the printer off and on.
- <a name="webrtc_local-1"></a>**Security: the live picture does not check what the network sends.** Keep the printer in a
  network of its own or a guest network, and never open its ports to the internet.
- <a name="webrtc_local-4"></a>**Security: everybody in your network can watch the camera.** Keep the printer in a network of
  its own, together with the PC that has the slicer.
- <a name="webrtc-1"></a>**Security: the live picture for the app does not check who asks.** Take the printer off your
  account, or keep it off the internet, when you do not need the picture in the app.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Nothing starts the camera's program again when it has ended (auto_uvc.sh-1)</summary>

- **What you see:** When the program of a camera ends by itself, nothing starts it again. There is no live picture, no time
  lapse and no check by the camera until the next start.
- **When:** After a fault: the program of the camera crashes, or the camera sends nothing for half a minute.
- **Where:** `auto_uvc.sh:139` in Creality's image, [`monitor.c:18`](../../programs/services/Monitor/UserMain/monitor.c#L18),
  [`allwinner_video.cpp:516`](../../programs/camera/cam_app/allwinner_video.cpp#L516)
- **How to mend it:** Put the camera's programs on the list of the watcher (10 lines).
- **In a program of your own:** The camera comes back by itself, and the screen says when it does not.

<!-- text: auto_uvc.sh-1 -->

`cam_app` ends after 31 waits of a second without a picture, `cam_sub_app` after 121. Shown on a PC with a made-up
camera that fell silent. `Monitor` watches `webrtc` and `webrtc_local`, but not the two camera programs.

<!-- end of the text -->

</details>

<details><summary>Security: the live picture does not check what the network sends (webrtc_local-1)</summary>

- **What you see:** An input from the local network is not checked for its size.
- **Where:** not said here, because somebody could use it against a printer.

</details>

<details><summary>Security: everybody in your network can watch the camera (webrtc_local-4)</summary>

- **What you see:** Everybody in the same network can watch the picture of the camera. Nobody is asked for a password.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Only who may control the printer sees its picture.

</details>

<details><summary>Security: the live picture for the app does not check who asks (webrtc-1)</summary>

- **What you see:** For the live picture in the phone app the printer does not check whom it is talking to. No video leaves
  the printer before the app asks for it.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** The printer talks only to a server that has shown who it is.

</details>

</details>

## Annoying, but the print goes on

- <a name="auto_uvcsh-2"></a>**The size of the live picture cannot be changed.**
- <a name="webrtc_local-2"></a>**Home automation and other programs cannot show the camera.** The free program go2rtc reads
  it from version 1.9.10 on and passes it on in other forms.
- <a name="webrtc-3"></a>**The live picture breaks up when the network is bad.** Wait a moment, or use the network cable.
- <a name="webrtc-4"></a>**Outside your network the live picture may stay black.** Look at the picture in your own network.
- <a name="webrtc-2"></a>**Security: keys of the live picture stand in a log.** Look through the logs before you give them to
  anybody.
- <a name="cam_app-1"></a>**A camera of your own does not work.** Use a camera that was made for this printer.
- <a name="cam_app-2"></a>**A sixth viewer gets no live picture.** Close the live picture where you do not need it.
- <a name="libshmso-1"></a>**A program killed at the wrong moment stops the camera.** Switch the printer off and on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The size of the live picture cannot be changed (auto_uvc.sh-2)</summary>

- **What you see:** The chamber camera always sends 1920 x 1080 points and 15 pictures per second. There is no setting for a
  smaller or a smoother picture.
- **When:** Always.
- **Where:** `auto_uvc.sh:15` in Creality's image, `auto_uvc.sh:17` in Creality's image
- **How to mend it:** Read the values from a file (6 lines).
- **In a program of your own:** Size and rate are settings, among those that the camera offers.

</details>

<details><summary>Home automation and other programs cannot show the camera (webrtc_local-2)</summary>

- **What you see:** The live picture comes only as WebRTC, and it has to be asked for in Creality's own way. Most programs
  for home automation and simple web pages cannot show it by themselves.
- **When:** Always.
- **Where:** [`webrtc_video_local.cpp:34`](../../programs/camera/webrtc/webrtc_video_local.cpp#L34)
- **How to mend it:** Offer single pictures and a plain stream as well (200 lines).
- **In a program of your own:** A plain stream and single pictures at an address that every program understands.

<!-- text: webrtc_local-2 -->

What go2rtc needs is on [the page about the cameras](../../docs/cameras.md#read-the-live-picture).

<!-- end of the text -->

</details>

<details><summary>The live picture breaks up when the network is bad (webrtc-3)</summary>

- **What you see:** When pieces of the video get lost on the way, the live picture breaks up or stands still until the camera
  sends its next full picture. The app and the browser ask for one, but the printer does not listen.
- **When:** At times: a bad Wi-Fi, or a slow phone or PC.
- **Where:** [`libpeer_creality.patch:516`](../../tests/camera/libpeer_creality.patch#L516),
  [`localSocket.cpp:105`](../../programs/camera/libdelivery/localSocket/localSocket.cpp#L105)
- **How to mend it:** Pass the question on to the camera (30 lines).
- **In a program of your own:** A viewer that has lost something gets a full picture at once.

<!-- text: webrtc-3 -->

Creality took libpeer's call for these messages out. Besides, `cam_app` keeps 16 messages for a slow receiver and throws
the next ones away (`localSocket::check_pending`, `0x12600`). Each is one H.264 picture and the later ones build on it.
On a PC a viewer that read nothing for five seconds lost 51 pictures, and the other viewers none.

<!-- end of the text -->

</details>

<details><summary>Outside your network the live picture may stay black (webrtc-4)</summary>

- **What you see:** To show the live picture outside your network the app may need a relay of Creality's. The printer cuts
  its address, name and password off after 31 characters. With a longer one it gets no connection there.
- **When:** Not known: only with such a long name.
- **Where:** [`libpeer_creality.patch:376`](../../tests/camera/libpeer_creality.patch#L376)
- **How to mend it:** Give them more room (3 lines).

<!-- text: webrtc-4 -->

The three texts have 32 bytes each. `strncpy` leaves out the end mark of a longer one, so the texts run together.

<!-- end of the text -->

</details>

<details><summary>Security: keys of the live picture stand in a log (webrtc-2)</summary>

- **What you see:** The keys for the live picture in the phone app go into a log in clear.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A key never goes into a log.

</details>

<details><summary>A camera of your own does not work (cam_app-1)</summary>

- **What you see:** The printer takes only the 20 kinds of camera that it knows by name. With another USB camera there is no
  live picture, no time lapse and no check, and nothing on the screen says why.
- **When:** By hand: you connect a camera of your own.
- **Where:** [`cam_support.c:5`](../../programs/camera/common/cam_support.c#L5),
  [`allwinner_video.cpp:116`](../../programs/camera/cam_app/allwinner_video.cpp#L116), `auto_uvc.sh:142` in Creality's image
- **How to mend it:** Leave the check out at the start (1 line); the camera must still send H.264.
- **In a program of your own:** Any USB camera works. The screen says what is wrong with one that does not.

<!-- text: cam_app-1 -->

The names are in the camera's own firmware. `cam_util` reads them, `auto_uvc.sh` writes them into `/tmp/.cam_version`,
and with `-c` `cam_app` compares them with its table. `cam_util` crashes on a camera that is not in its own table, and
then there is no name at all. With another name `cam_app` writes `Camera ... not supported!` into its log. Then it does
not end but crashes: `main` (`0x13da8`) uses the station for the live picture before it was made. The same happens with
a bad `-i` and with the help `-H`. The chamber camera also has to be in its own USB port, and it has to send H.264
itself.

<!-- end of the text -->

</details>

<details><summary>A sixth viewer gets no live picture (cam_app-2)</summary>

- **What you see:** Only five can watch the live picture at once. A sixth sees nothing, and nobody says why.
- **When:** By hand: more than five pages, slicers and phones are open.
- **Where:** [`allwinner_video.cpp:505`](../../programs/camera/cam_app/allwinner_video.cpp#L505),
  [`localServer.cpp:84`](../../programs/camera/libdelivery/localSocket/localServer.cpp#L84)
- **How to mend it:** Allow more, and say that all places are taken (5 lines).
- **In a program of your own:** Who gets no picture is told the reason.

<!-- text: cam_app-2 -->

Each viewer is one connection of `webrtc` or `webrtc_local` to `cam_app`, which takes five.

<!-- end of the text -->

</details>

<details><summary>A program killed at the wrong moment stops the camera (libshm.so-1)</summary>

- **What you see:** When a program is killed in the moment it asks the camera for a picture, the live picture stands still
  and the time lapse ends. Every program that asks after it waits for ever.
- **When:** After a fault, and very rare: the moment is far shorter than a thousandth of a second.
- **Where:** [`shm.c:136`](../../programs/camera/libshm/shm.c#L136), [`shm.c:155`](../../programs/camera/libshm/shm.c#L155)
- **How to mend it:** Wait for a second at most (4 lines).
- **In a program of your own:** Nobody waits for another program without an end.

<!-- text: libshm.so-1 -->

The functions at `0xfbc` and `0x10c4` wait for the semaphore without a limit. On a PC it was taken by hand and not given
back.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="auto_uvcsh-3"></a>**The camera itself never gets an update.**
- <a name="webrtc_local-3"></a>**The clock in the live video runs too fast.**
- <a name="webrtc-5"></a>**The live picture for the app crashes when memory is short.**
- <a name="webrtc-6"></a>**The connection for the live picture stays open after the last viewer.**
- <a name="cam_app-3"></a>**A very long time-lapse film ends before the print does.**
- <a name="cam_app-4"></a>**Some cameras would make the camera program hang.**
- <a name="capture-1"></a>**A camera program that has ended can count as running.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The camera itself never gets an update (auto_uvc.sh-3)</summary>

- **What you see:** When a camera is found, the printer looks for a newer program for it. There is none in Creality's image,
  and nothing reads the answer, so a camera is never updated.
- **When:** Always.
- **Where:** `auto_uvc.sh:90` in Creality's image
- **How to mend it:** Put the programs into the image, and start the update from the screen (100 lines).
- **In a program of your own:** The screen offers the update of the camera with the others.

<!-- text: auto_uvc.sh-3 -->

It compares only cameras of `STsmart`, with a file in `/usr/share/uvc/fw`, a folder that the image does not have. The
answer stands in `/tmp/.cam_version`.

<!-- end of the text -->

</details>

<details><summary>The clock in the live video runs too fast (webrtc_local-3)</summary>

- **What you see:** Each picture of the live video carries a time that runs eleven times too fast, and faster still with a
  second viewer. What a viewer makes of it was not tried.
- **When:** Always.
- **Where:** [`webrtc_video_local.cpp:100`](../../programs/camera/webrtc/webrtc_video_local.cpp#L100),
  [`webrtc_video.cpp:106`](../../programs/camera/webrtc/webrtc_video.cpp#L106)
- **How to mend it:** Count in the unit that the video needs (1 line).

<!-- text: webrtc_local-3 -->

It counts in microseconds, the video needs a clock of 90,000 per second. libpeer's example does the same. All viewers of
one program share the count.

<!-- end of the text -->

</details>

<details><summary>The live picture for the app crashes when memory is short (webrtc-5)</summary>

- **What you see:** When a connection for a viewer cannot be made, the program of the live picture for the app crashes. It is
  started again within ten seconds.
- **When:** After a fault: no memory left.
- **Where:** [`libpeer_creality.patch:793`](../../tests/camera/libpeer_creality.patch#L793)
- **How to mend it:** Say that it failed (1 line).

<!-- text: webrtc-5 -->

At `0x1c4d8`: the caller is told that all is well and gets no connection.

<!-- end of the text -->

</details>

<details><summary>The connection for the live picture stays open after the last viewer (webrtc-6)</summary>

- **What you see:** After the last look through the phone app the printer means to close its connection to Creality's server
  for the live picture, but the function for it is empty. It stays open until the server closes it.
- **When:** Always, after a look at the picture through the app.
- **Where:** [`webrtc_video.cpp:417`](../../programs/camera/webrtc/webrtc_video.cpp#L417),
  [`signaling_websockets.c:698`](../../programs/camera/webrtc/signaling_websockets.c#L698)
- **How to mend it:** Close it (5 lines).

</details>

<details><summary>A very long time-lapse film ends before the print does (cam_app-3)</summary>

- **What you see:** The raw film of a time lapse may have 300 MB. After that no picture is added, and nobody says so: the
  film ends before the print does.
- **When:** Rare: a long print whose file does not say how high it is, so that a picture is taken at each layer.
- **Where:** [`timelapse.c:108`](../../programs/camera/cam_app/timelapse.c#L108),
  [`Controller.c:403`](../../programs/master_server/Control/Controller.c#L403)
- **How to mend it:** Say it, or leave out every second picture from then on (20 lines).
- **In a program of your own:** The film has room for the whole print, or the printer says at the start that it has not.

<!-- text: cam_app-3 -->

`capture 0` still answers 0, which means done.

<!-- end of the text -->

</details>

<details><summary>Some cameras would make the camera program hang (cam_app-4)</summary>

- **What you see:** A camera that sends extra information in front of its full pictures makes the program hang as soon as
  somebody asks for a picture. The live picture stands still, and a time lapse gets nothing.
- **When:** Not known: it depends on what the camera sends.
- **Where:** [`allwinner_video.cpp:283`](../../programs/camera/cam_app/allwinner_video.cpp#L283)
- **How to mend it:** Go on to the next part of the picture (1 line).

<!-- text: cam_app-4 -->

`check_picture` (`0x139a0`) looks for a full or a difference picture. At a part of another type, such as extra
information (type 6), it does not move on and never ends. Shown on a PC: after the first `capture 0` no picture came any
more, and the program kept a core busy.

<!-- end of the text -->

</details>

<details><summary>A camera program that has ended can count as running (capture-1)</summary>

- **What you see:** Whether the program of the camera still runs is asked with a search for its number in the list of all
  programs. The number is also found in other lines, and then the question for a picture waits three seconds in vain.
- **When:** After a fault: the program of the camera has ended.
- **Where:** [`capture.c:25`](../../programs/camera/capture/capture.c#L25),
  [`ai_snapshot.c:53`](../../programs/camera/ai_capture/ai_snapshot.c#L53)
- **How to mend it:** Ask for the number itself (2 lines).

<!-- text: capture-1 -->

`capture` at `0x1092c`, `ai_capture` at `0x11a78`: `ps | grep NUMBER`.

<!-- end of the text -->

</details>

</details>

## Told on another page

- [The camera checks say all is clear when they could not
  look](master_server.md#the-camera-checks-say-all-is-clear-when-they-could-not-look)

<!-- end of the issues -->

## For programmers

What follows was read in the code. An address is the function's in Creality's program. [The marks](README.md#the-marks) of the
folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**Asking for a picture: `capture`, `ai_capture`, `libai_capture.so`, `libshm.so`**

| Where | What | How sure | How likely |
|---|---|---|---|
| one shared byte, `libshm.so` `0xfbc`, `0x10c4` | The byte is the whole request, so a second program that asks at the same time overwrites the first one's. `ai_capture` takes a lock file against that, `capture` does not | read | at times: a time lapse and a request by hand at once |
| `ai_capture` `0x124f8` | The result of the decoder is overwritten by that of the next step | read | after a fault, without effect: the next step fails too |
| `ai_capture` `0x14b68` | A decoder that cannot be set up counts as ready, and the threads go on with address 0 | read | after a fault of the video chip |
| `ai_capture` `0x170f0` | It goes on after a failed read, without memory for the result and without an open file for it | read | after a fault: no memory, a full partition |
| `ai_capture` `0x170f0` | A picture that is not 1280 x 720 is taken for one of 1920 x 1088, whatever its size | read | not known: with a chamber camera of another size |
| `ai_capture` `0x15a1c` | The file with the picture is never closed | read | always, without effect: the program ends after one picture |
| `ai_capture` `0x14b68`, `0x14404` | AV1 is set up as H.264. The reader for AV1 looks at the same byte again and again, and keeps the memory of every try | read | never in stock: the camera sends H.264 |
| `libshm.so` `0xd38` | When the semaphore cannot be made, it removes the shared memory by its name, also when other programs use it. The record itself is not freed | read | after a fault: no memory |
| `libshm.so` `0xef0`, `0xf5c` | The two names in a record are never freed | read | always, without effect: once per program |

**`cam_app`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `check_picture` `0x139a0` | It compares single bits of the type instead of the type | read | always, without effect for the types that these cameras send |
| `main` `0x13da8` | A request for a second of pictures that is given up after 3 s leaves its count behind. The next request goes on from there, without waiting for a full picture | read | after a fault: the camera is slow |
| `init_timelapse_file` `0x172a0` | Two defaults, for the film's name and for the number file, are never taken: the test asks whether the array is there instead of whether it is empty | read | never in stock: `main` sets both |
| with `-t 1` | H.264 goes into a file with the name `sub_capture.bmp` | read | never in stock: the nozzle camera has `cam_sub_app` |
| `local_socket.c` | Linked and never called | read | never in stock |

**`cam_sub_app`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `main` `0x13454` | When its folder or the shared memory cannot be made, the clean-up uses the missing record and crashes | read | after a fault |
| `main` `0x13454` | The log line for a picture that is too large has places for two numbers and gets one. The size it shows is the limit, and the limit is a random number | read | after a fault: a damaged picture |

**`libdelivery.so`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `~deliveryManager` `0xf910` | The loop over the waiting ones never moves on. A program that ends while one of its threads waits for an answer hangs | read | never in stock: `cam_app`, `webrtc` and `webrtc_local` use the library, and none of them calls `ask` |
| `deliveryManager::ask` `0x102bc` | An answer is found by its topic alone. A second question on the same topic takes the place of the first, which then waits until its time is over. A message from any other station on that topic counts as the answer too | read | never in stock, as above |
| `localServer::start` `0x1393c` | It says yes when it runs already. After a failure to join the event loop it stays marked as running, so it cannot be started again | read | after a fault |
| `localSocket::process_pending_messages` `0x12a64` | It uses the first waiting message after giving the lock back. A connection that is closed at that moment takes it away | read | after a fault: a receiver goes away |
| `localSocket::reset_buffer` `0x12040` | Its two log lines name `getsockopt` where `setsockopt` failed | read | after a fault, only in the log |
| `localSocket::check_pending` `0x12600` | It ignores the limit it is given and takes its own, which is the same number | read | always, without effect |
| `testnow` `0x143bc` | A test function with an endless loop is still in the library | read | never in stock |
| the sockets between the programs | Nobody checks who connects | read | by hand: a program on the printer itself |

**`webrtc`, and `webrtc_local` where it says so**

| Where | What | How sure | How likely |
|---|---|---|---|
| - | The length of a message from another program is not always checked | read | not known |
| `h264_packetizer_alloc` `0x197a8` | After asking for more memory it tests the old buffer instead of the new one | read | after a fault: no memory |
| the MQTT side `0x1f5ac` | Every 30 s it makes the message about the clients' state and sends it nowhere | read | always |
| the websocket `0x23428` | A message that was taken only in part is sent again from its start, without end | read | after a fault: a bad connection |
| the websocket `0x236c0` | When writing fails, the message about the clients' state is not freed | read | after a fault |
| the websocket `0x2362c` | The state message has no end mark in the log line, which can show what lay behind it | read | always, only in the log |
| `0x217a0` | The clock for the wait for the token is set on attributes that were never made ready | read | not known |
| `0x1b1dc` | The log line about its own address shows the transport of the other side | read | always, only in the log |
| `webrtc_local`, `0x15910` | A viewer that cannot be served gets no error: the answer is `{}` | read | after a fault |

</details>
