# Errors on the screen

Tap the [number](#the-numbers), or search this page for the sentence on the screen. Many errors show nothing but a number and
"Unknown exception": they are here too. Everything is for firmware `1.1.8.0`.

## My print stopped

**Keep your hands out of a printer that prepares a print or has just failed to home,** also when nothing moves and when it says paused:
head and bed start again by themselves, after seconds or minutes. Hands in only when it is switched off, or when you have pressed Stop
and nothing has moved for a while.

**Look at the temperature of the nozzle.** In a pause it goes to 140 °C as a rule, but not always, and bed and
chamber stay hot for as long as nobody comes. If you give the print up, set all of them to 0.

| What you see | What to do |
|---|---|
| A number, or "Unknown exception" | tap the number [below](#the-numbers). [The buttons](#the-buttons) says which one to press |
| "Paused", and no message | the box may be loading the next spool of the same filament: that takes a minute or two, and the print goes on by itself, so keep your hands out until then. Otherwise perhaps you hid the message: a touch beside it does that. The reason stands at the end of [the log](#the-log) |
| 0 %, and nothing moves | did you start it in Fluidd? Then the homing or the measuring of the bed has failed, or the file has an apostrophe in its name or a [flush volume with a decimal point](../notes/issues/klipper.md#a-flush-volume-with-a-decimal-point-the-file-never-prints). Press the emergency stop in Fluidd, then switch the printer off and on |
| The head stands at the back in a change of filament, for more than five minutes | is a spool stuck? Free it. If nothing moves then either, switch the printer off and on |
| It goes on, but nothing comes out of the nozzle | press Pause and look at the spool and the tube. With the CFS the printer notices it by itself after about 40 seconds, but only once in a print. From the spool holder it notices only that the filament has run out, not that the nozzle is blocked |
| You pressed Retry, and nothing happens | free the filament first. Then type `BOX_TNN_RETRY_PROCESS` into the console of Fluidd (the head moves), or switch the printer off and on |
| Stop does nothing | press the emergency stop in Fluidd, or switch the printer off |
| The screen is dark or does not react | look in Fluidd whether it still prints. If not, switch the printer off and on |
| You have switched it off and on | press ["Resume printing"](#resume-printing) when the printer asks, but only when the cause is gone and filament reaches the head |

Fluidd is the printer's own web page: open `http://ADDRESS:4408`, with the address of your printer.

## The numbers

[XD0100](#100) · [AC0101](#101) · [AC0104](#104) · [CF0109](#109) · [BM0110](#110) · [BM0111](#111) · [XD0114](#114) · [CM0115](#115) · [TR0116](#116) · [AC0119](#119) · [FR0121](#121) · [FR0122](#122) · [AC0123](#123) · [AC0124](#124) · [FS0126](#126)

[AC0500](#500) · [AC0504](#504) · [BS0508](#508) · [AC0511](#511) · [AC0512](#512) · [AC0521](#521) · [0522](#522) · [TF0526](#526) · [FO0528](#528)

[XS2000](#2000) · [XS2001](#2001) · [2005](#2005) · [2007](#2007) · [2009](#2009) · [2015](#2015) · [2016](#2016) · [2021](#2021) · [2024](#2024) · [2031](#2031) · [2040](#2040) · [2043](#2043) · [2055](#2055) · [2056](#2056) · [2057](#2057) · [2059](#2059) · [XS2060](#2060) · [2064](#2064) · [2066](#2066) · [2067](#2067) · [2068](#2068) · [2069](#2069) · [2070](#2070) · [XS2092](#2092) · [XS2093](#2093) · [XS2094](#2094) · [2096](#2096) · [2098](#2098)

[TE2111](#2111) · [2113](#2113) · [2115](#2115) · [2116](#2116) · [2121](#2121) · [2122](#2122) · [2123](#2123) · [2124](#2124) · [2157](#2157) · [2158](#2158) · [2161](#2161) · [2165](#2165) · [2166](#2166) · [2167](#2167) · [2169](#2169) · [2170](#2170) · [2171](#2171) · [2172](#2172) · [2176](#2176) · [2177](#2177) · [2182](#2182) · [2188](#2188) · [2189](#2189) · [2198](#2198)

[2211](#2211) · [2231](#2231) · [2232](#2232) · [2243](#2243) · [2274](#2274) · [2282](#2282) · [2285](#2285) · [2286](#2286) · [2287](#2287) · [2289](#2289) · [2291](#2291) · [2292](#2292) · [XS2294](#2294) · [2297](#2297) · [2299](#2299)

[2300](#2300) · [2301](#2301) · [2302](#2302) · [2304](#2304) · [2305](#2305) · [2306](#2306) · [2309](#2309) · [2311](#2311) · [2312](#2312) · [2313](#2313) · [2314](#2314) · [2315](#2315) · [2335](#2335) · [2336](#2336) · [2339](#2339) · [2340](#2340) · [2341](#2341) · [2342](#2342) · [2346](#2346) · [2348](#2348) · [2350](#2350) · [CZ2351](#2351) · [CZ2352](#2352) · [BM2355](#2355) · [2356](#2356) · [CL2357](#2357)

[XD2455](#2455)

[2501](#2501) · [2502](#2502) · [2503](#2503) · [2504](#2504) · [2505](#2505) · [TE2509](#2509) · [CB2510](#2510) · [CT2511](#2511) · [BM2512](#2512) · [TE2515](#2515) · [CT2517](#2517) · [2518](#2518) · [CP2519](#2519) · [CL2536](#2536) · [CP2559](#2559) · [2563](#2563) · [TE2564](#2564) · [CB2565](#2565) · [2570](#2570) · [XD2571](#2571) · [2572](#2572) · [CX2573](#2573) · [CY2577](#2577) · [CZ2581](#2581) · [CX2585](#2585) · [CY2586](#2586) · [CZ2587](#2587)

[CA2712](#2712) · [CA2713](#2713) · [CA2714](#2714) · [CA2715](#2715) · [CA2716](#2716) · [CA2717](#2717) · [CA2718](#2718) · [CA2719](#2719) · [CA2720](#2720) · [CA2721](#2721) · [TE2761](#2761) · [TE2762](#2762) · [TE2766](#2766) · [CZ2768](#2768) · [CM2781](#2781) · [CM2784](#2784) · [CM2786](#2786) · [CM2788](#2788) · [CM2789](#2789) · [2796](#2796) · [BM2797](#2797) · [CM2798](#2798) · [CM2799](#2799)

[CM2800](#2800) · [CM2801](#2801) · [CM2802](#2802) · [FS2831](#2831) · [FS2834](#2834) · [FR2835](#2835) · [FR2836](#2836) · [FO2837](#2837) · [FO2838](#2838) · [FR2839](#2839) · [FS2840](#2840) · [TC2841](#2841) · [FS2843](#2843) · [FB2844](#2844) · [FO2845](#2845) · [FB2846](#2846) · [FB2847](#2847) · [FR2848](#2848) · [FR2849](#2849) · [FR2851](#2851) · [TR2852](#2852) · [FH2853](#2853) · [TC2854](#2854) · [TC2855](#2855) · [TC2856](#2856) · [FS2858](#2858) · [FO2859](#2859) · [FB2860](#2860) · [FS2861](#2861) · [FS2862](#2862) · [TR2863](#2863) · [FB2864](#2864) · [FR2865](#2865) · [TC2866](#2866) · [FT2870](#2870) · [FT2871](#2871) · [FP2872](#2872) · [FT2873](#2873) · [FF2874](#2874) · [FV2875](#2875) · [2890](#2890)

[XS3000](#3000) · [XS3001](#3001) · [XS3002](#3002)

The screen says nothing at these. They stand in `klippy.log`, in the console of a web page or in the answer to a program: [key3](#2003) · [key61](#2061) · [key72](#2072) · [key73](#2073) · [key112](#2112) · [key178](#2178) · [key179](#2179) · [key180](#2180) · [key183](#2183) · [key184](#2184) · [key185](#2185) · [key186](#2186) · [key187](#2187) · [key215](#2215) · [key251](#2251) · [key298](#2298) · [key343](#2343) · [key344](#2344)

## The buttons

- **Retry** does the step that failed once more and then goes on with the print by itself.
- **OK** closes the message. A touch beside it only hides it. A paused print stays paused. After a motor error OK also clears the
  error. After some numbers it also hides the next error: [which ones](#when-an-error-comes-back).
- **Resume** goes on with a paused print. After an error in a change of filament it loads the new filament only when the head is
  empty. If filament is still in the head, the printer leaves the change out and says nothing. Only when no filament comes, it pauses
  after about 40 seconds with [FO0528](#528), once in a print.
- <a name="resume-printing"></a>**Resume printing** is what the printer offers when you switch it on after a print was cut off. The
  print goes back to the start of the layer. Look first whether the part still sticks to the plate. Below 1 mm of height, or with the
  setting for power loss off, the printer does not offer it and the print is lost.

**After a message of the CFS,** once you have removed the cause:

| What happened | Press | The other way |
|---|---|---|
| You are printing, and a change of filament or the feed failed | Retry | OK and Resume can leave the change or the rest of the flush out |
| The same, but [2846](#2846) or [2847](#2847) came during a change of filament | OK, load the slot of the new colour on the screen, then Resume | Retry leaves out the rest of the flush |
| You paused, and a load by hand failed | OK, then load again | Retry [starts the print again](../notes/issues/box_wrapper.md#retry-after-a-failed-load-by-hand-starts-the-print-again) |
| The part is finished, only the filament could not be put away | OK, then Stop | Retry or Resume [leaves the nozzle at full heat](../notes/issues/box_wrapper.md#retry-at-the-end-of-a-print-leaves-the-nozzle-at-full-heat) |
| You have already stopped the print, or nothing prints | OK, and only then load or unload | Retry after a Stop, or a load before the OK, [leaves the nozzle hot](../notes/issues/box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot): set it to 0 °C. After a Retry on 2846 or 2847 also switch the printer off and on before the next print, once the nozzle is below 50 °C. Without that the next tangled spool can bring no message |

**Close these messages on the printer's screen,** not in the app or in Creality Print: the message goes away there too, but the box
can keep its error. If one is gone without an OK on the screen, also because a later message took its place, type `BOX_ERROR_CLEAR`
into the console of Fluidd before you load or print again. When nothing prints, switching the printer off and on does it too.

If the nozzle is hot and nothing prints, set it to 0 °C yourself. [2831](#2831), [2834](#2834), [2840](#2840) and [2852](#2852) have no
Retry: do what stands there.

<a name="after-retry"></a>**After Retry in a change of filament** the nozzle can still have the temperature of the old filament. Look at
it when the print goes on, and set the right one on the screen.

## The log

`klippy.log` has the details of an error: open `http://ADDRESS:4408` in a browser, with the address of your printer, or read
`/mnt/UDISK/printer_data/logs/klippy.log` on the printer. There an error has the number minus 2000: `FS2831` is `key831`. For a whole log use

```bash
python3 tools/explain_log.py klippy.log
```

It prints every error in the log with the same explanation.

## All errors by part

- [Filament box (CFS): load, cut, flush, unload](#filament-box-cfs-load-cut-flush-unload)
- [Filament box (CFS): parts of the box itself](#filament-box-cfs-parts-of-the-box-itself)
- [Filament dryer (CFS Pro)](#filament-dryer-cfs-pro)
- [Motors](#motors)
- [Cutter calibration](#cutter-calibration)
- [Levelling sensor in the nozzle](#levelling-sensor-in-the-nozzle)
- [Boards and their connection](#boards-and-their-connection)
- [Heaters, temperature sensors and fans](#heaters-temperature-sensors-and-fans)
- [Homing, moves and bed levelling](#homing-moves-and-bed-levelling)
- [Belt tension](#belt-tension)
- [Print files and G-code commands](#print-files-and-g-code-commands)
- [Vibration measurement](#vibration-measurement)
- [Configuration, read at start](#configuration-read-at-start)
- [Interface for other programs](#interface-for-other-programs)
- [Not used by the K2 Plus's own configuration](#not-used-by-the-k2-pluss-own-configuration)
- [From the printer's own programs](#from-the-printers-own-programs)
- [Messages without a number](#messages-without-a-number)
- [Self-check](#self-check)
- [Joining a Wi-Fi network](#joining-a-wi-fi-network)
- [Numbers this printer never shows](#numbers-this-printer-never-shows)

## Filament box (CFS): load, cut, flush, unload

These errors belong to the way of the filament between box and nozzle. In the log the first value is the box, the second the slot.

More about these, with causes and the bugs around Retry: [CFS](cfs/README.md).

### <a name="2831"></a>FS2831 "CFS communication issue"

- **What happened:** A box that was connected no longer answers: the cable is loose, or the box itself hangs.
- **Do:**
  - **The print needs this box:** wait until the head stands still, switch the printer off, check the cable to the box and switch it on. When the box shows its numbers and the screen its spools, press ["Resume printing"](#resume-printing).
  - **You have several boxes, and the print does not need the one whose number the message shows:** press OK, then Resume.
  - **You did not switch it off, because the box answered again, and went on with OK and Resume:** look at the nozzle. If the message came as a change of filament began, the printer takes the temperature of the old filament: set that of the new one. "Resume printing" after a switch-off takes the right one by itself.
- **Do not:** press Resume while a box is silent that the print still needs. The printer goes on without filament, pauses after about 40 seconds with [FO0528](#528), and after one more Resume says nothing at all. The same happens with "Resume printing" as long as the screen shows no spools. OK changes nothing.
- **What the printer does:** A running print pauses about 12 s later, in the middle of a change of filament up to 12.5 minutes later. The message comes once after each start of the printer. **If the box goes silent a second time, the printer says nothing at first.** It pauses about 40 seconds later with [FO0528](#528), but only once in a print.
- **Still hot:** the nozzle goes to 140 °C. **If the box falls silent just before or in a change of filament, the nozzle can stay at the heat of the flush: 270 °C with PLA and PETG, 280 °C with ABS and ASA, up to 350 °C with the hottest kinds** until you go on: set it to 140 °C before you switch the printer off. **Bed and chamber stay as hot as in the print** until you go on or stop.
  - **You had loaded or unloaded filament on the screen and pressed OK while the nozzle was heating:** it stays as hot as the filament needs, 250 °C with PETG. Set it to 0 °C.

### <a name="2834"></a>FS2834 "CFS system error"

- **What happened:** The box refused an order because it makes no sense to it. The message holds the bytes that were sent.
- **Do:**
  1. If the head is empty, press OK, then Resume (there is no Retry here): the printer loads the filament again.
  2. If filament is still in the head, switch the printer off and on and press ["Resume printing"](#resume-printing).
  3. If the number comes back every time, printer and box firmware may not fit together: update both.
- **Do not:** press OK and then Resume while there is filament in the head. The printer then leaves the change out, says nothing, and prints in the old colour or without filament. When no filament comes, it pauses after about 40 seconds with [FO0528](#528), but only once in a print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2835"></a>FR2835 "Feed issue, filament may be stuck from loader to CFS hub"

- **What happened:** Loading: the filament did not reach the hub of the box, where the four slots join, within 7 s. The printer tried it twice.
- **Do:**
  1. Look at the slot: is the spool blocked, the tip bent or the tube to the hub kinked?
  2. Cut the tip straight and push it in.
  3. Press Retry.
  4. Keep pushing the filament gently until the gear of the slot takes it, about a minute after Retry.
  5. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2836"></a>FR2836 "Feed issue, filament may be blocked between the CFS hub and extruder filament detector"

- **What happened:** Loading: the filament left the hub, but the sensor in the head never saw it. The printer has already tried three times by itself: shake, back to the hub, shake again.
  - **Or:** the box fed for 90 s, and neither the sensor nor an error ended it.
- **Do:**
  1. Look for a kink or a broken piece in the tube between box and head.
  2. Press Retry.
  3. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2837"></a>FO2837 "Feed issue, filament may be jammed between the extruder sensor and the extruder gear"

- **What happened:** Loading: the filament reached the head, but the gear of the extruder did not take it. Six pushes of 9 mm drew nothing out of the box. The printer has already cut, unloaded and loaded it once more by itself.
- **Do:**
  1. Look for a broken piece above the gear or a clogged nozzle.
  2. Press Retry.
  3. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **Do not:** press OK and then Resume while there is filament in the head. The printer then leaves the change out and prints without filament. It notices that after about 40 seconds and pauses with [FO0528](#528), but only once in a print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2838"></a>FO2838 "Feed issue, filament may be stuck between the CFS hub sensor and the gear"

- **What happened:** Loading: the filament passed the hub, but the measuring wheel behind it turned less than 20 mm in 2 s. The printer tried it twice.
  - **Or:** the wheel itself is broken. Then [2859](#2859) came when the printer was switched on, and Retry does not help.
- **Do:**
  1. Check that the spool turns freely and that the tube behind the box has no kink.
  2. Press Retry.
  3. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2839"></a>FR2839 "Filament runs out, please refill"

- **What happened:** The slot is empty: its filament ran out in the print, or the slot was empty when it was asked for.
  - **Or:** automatic refill is on, but no other slot holds the same material and colour. Or you pressed Resume while the refill was loading the next slot: then the new filament is in already.
- **Do:**
  1. Put filament into the slot that the message names, and push it in until the gear of the slot holds it.
  2. Press Retry.
  3. Keep pushing gently until the gear takes it, about a minute after Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
  5. If you pressed Resume during an automatic refill, only press OK, then Resume, and once more Pause and Resume.
- **What the printer does:** A running print pauses and the head parks. If the filament ran out in the print, the rest in the tube is pushed out first. Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C.
  - **If you pressed Resume while an automatic refill was loading, the nozzle stays at the heat of the flush:** 270 °C with PETG. Set it to 140 °C if you do not go on at once. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2840"></a>FS2840 "Command failed, current scenario does not support this command"

- **What happened:** The box got an order while it was busy with something else, or still in an error.
- **Do:**
  1. Wait until box and head stand still.
  2. Look at the colour in the tube at the head, not at the screen.
  3. If it is the right filament, press OK, then Resume (there is no Retry here).
  4. If not, switch the printer off and on and press ["Resume printing"](#resume-printing): it does the change once more.
  5. If you cannot look at once, set the nozzle to 140 °C on the screen: Resume heats it again by itself.
- **Do not:** go on with Resume alone. Without OK the printer keeps this error in its memory, and from then on every change of filament flushes only about a quarter of what it should and prints on at the heat of the flush, in the next prints too, without a message. Press OK first, then Resume. If it was only Resume: OK helps later too, or type `BOX_ERROR_CLEAR` in Fluidd's console, or switch the printer off and on. If a change has failed meanwhile: OK, load the slot of the new colour by hand, then Resume.
- **What the printer does:** A running print pauses. The printer can still finish the change of filament by itself after the message, but it does not do it again later.
- **Still hot:** **the nozzle can stay at the heat of the flush: 270 °C with PLA and PETG, 280 °C with ABS and ASA, up to 350 °C with the hottest kinds.** Bed and chamber stay as hot as in the print.

### <a name="2841"></a>TC2841 "Cutter issue, cutter might be jammed"

- **What happened:** Cutting: after three strokes the sensor of the cutter still did not see the blade come back.
  - **Or:** the filament is stuck in the head and holds the blade. Then [2784](#2784) and [2865](#2865) came before.
- **Do:**
  1. Free the cutter until its lever springs back by itself.
  2. **If the part is already finished,** press OK and then Stop: a Retry would leave the nozzle at full heat.
  3. Otherwise press Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
  5. You can also do it with the printer off: switch it on again and press ["Resume printing"](#resume-printing).
- **Do not:** press OK and then Resume while there is filament in the head. The change is then left out: the print goes on in the old colour. No message says so.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2843"></a>FS2843 "RFID cannot be read"

- **What happened:** The printer read the tag of a spool, but what stands in it is not valid. The material of the slot is then unknown.
- **Do:** Press OK and choose material and colour of the slot by hand. That is also the way for a spool of another maker.
- **What the printer does:** Only the message. A running print goes on.
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2844"></a>FB2844 "PTFE tube may have detached from the pneumatic fitting"

- **What happened:** Loading: the box pushed more than 3 m of filament, and it never arrived at the head.
- **Do:**
  1. Check that the tube sits firmly in its fittings, at the box and at the head.
  2. If it came off, put the filament back into it.
  3. Press Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2845"></a>FO2845 "Extruder may be clogged"

- **What happened:** Flushing: the extruder pushed the whole flush, but the measuring wheel in the box moved less than 10 mm. Nothing went through the nozzle.
  - **Or:** the gear of the extruder slips on filament that it has ground down. On one printer new clogs came [only after the nozzle had been hot for a quarter of an hour or longer](../notes/issues/box_wrapper.md#a-change-of-filament-can-get-stuck-after-a-long-hot-time), mostly from PLA to PETG. PLA that goes soft above the nozzle is the likely reason, not proven.
- **Do:**
  1. Heat the nozzle to the hotter of the two materials.
  2. On the page where the screen moves the axes, press the button that pushes filament, 5 mm each time, until it flows.
  3. Press Retry: the printer flushes again.
- **Do not:** press OK and then Resume. The rest of the flush is left out, and the old filament comes out in the print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2846"></a>FB2846 "The filament buffer signal is abnormal, the buffer may be stuck or the filament may be tangled"

- **What happened:** Printing: the box fed 40 mm or more in 10 s, or had to catch up three times, and its buffer still was not full. The extruder takes the filament faster than it comes.
- **Do:**
  - **In a layer:** first free the filament: is the slider of the buffer stuck, does the tube rub, does the spool hang? Only then press Retry.
  - **During a change of filament, with the head at the waste chute at the back:** free the spool until it really turns easily, press OK, load the slot of the new colour once more on the screen, then press Resume.
- **Do not:**
  - **Retry during a change of filament:** the rest of the flush is left out (82 mm instead of up to 370). The old colour can come out in the print, and the nozzle keeps the heat of the flush.
  - **Retry, Stop or a load while the cause is still there:** the printer waits for ever with the nozzle at 140 °C, and no button does anything. If it has happened, free the filament, switch the printer off and on and press ["Resume printing"](#resume-printing).
  - **Resume in Fluidd or in another program:** the print goes on, but the box no longer feeds.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **If the spool sticks in the first seconds of a change of filament, the nozzle stays at the heat of the flush: 270 °C with PLA and PETG, 280 °C with ABS and ASA, up to 350 °C with the hottest kinds** until you go on: set it to 140 °C if you cannot do that at once. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2847"></a>FB2847 "Filament may be tangled"

- **What happened:** Printing: the box tried to feed for 10 s and moved less than 5 mm. The spool is tangled or stuck.
  - **Or:** somebody sent the test command `BOX_MAKE_ERROR`.
- **Do:**
  - **In a layer:** free the spool so that it turns easily. Then press Retry.
  - **During a change of filament, with the head at the waste chute at the back:** free the spool until it really turns easily, press OK, load the slot of the new colour once more on the screen, then press Resume.
  - **You want to stop the print:** free the spool first, then press OK and Stop.
  - **No button does anything for five minutes and the nozzle stays at 140 °C:** the spool was still stuck when the printer heated. Free it, switch the printer off and on and press ["Resume printing"](#resume-printing).
- **Do not:**
  - **Retry during a change of filament:** the rest of the flush is left out (82 mm instead of up to 370). The old colour can come out in the print, and the nozzle keeps the heat of the flush.
  - **Resume in Fluidd or in another program:** the print goes on, but the box no longer feeds.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **If the spool sticks in the first seconds of a change of filament, the nozzle stays at the heat of the flush: 270 °C with PLA and PETG, 280 °C with ABS and ASA, up to 350 °C with the hottest kinds** until you go on: set it to 140 °C if you cannot do that at once. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2848"></a>FR2848 "Filament may be broken in CFS"

- **What happened:** Unloading: there is filament in the hub of the box, but the slot behind it is empty, and the printer does not know which slot it used last. A piece broke off inside the box.
- **Do:**
  1. Take the tube off where it leaves the box and pull the piece out of the hub.
  2. Press Retry.
  3. If you have to open the box for it, switch the printer off first, and afterwards press ["Resume printing"](#resume-printing).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2849"></a>FR2849 "Retract issue, filament cannot be returned to CFS hub"

- **What happened:** Unloading: the box could not pull the filament back behind its hub, although the head has let it go. Its motor was blocked, or it took over 40 s, or the hub stayed occupied.
  - **Or:** the measuring wheel in the box is broken. Then [2859](#2859) came when the printer was switched on, this number comes at every change, and Retry does not help.
- **Do:**
  1. The filament is free at the head, so look in the tube and at the hub for a thick or bent tip.
  2. **If the part is already finished,** press OK and then Stop: a Retry would leave the nozzle at full heat.
  3. Otherwise press Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2851"></a>FR2851 "Retract issue, Filament Buffer failure"

- **What happened:** Unloading: the box pulled for 5 s, but its buffer did not run empty and the sensor in the head still sees filament. The head does not let it go. Usually the cut did not go through, or the tip is stuck there.
- **Do:**
  1. Heat the nozzle and pull the filament out of the head by hand.
  2. **If the part is already finished,** press OK and then Stop: a Retry would leave the nozzle at full heat.
  3. Otherwise press Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **Do not:** press OK and then Resume while there is filament in the head. The change is then left out: the print goes on with the old filament, and the box no longer feeds it. No message says so.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2852"></a>TR2852 "Filament detector triggered abnormally, possibly due to an external spool holder being used with CFS"

- **What happened:** The sensor in the head sees filament, but no slot of any box is loaded. It comes from the spool holder, or it is a broken piece.
- **Do:** Heat the nozzle and take the filament or the piece out of the head. Press OK, then Resume (there is no Retry here): the printer loads the right slot and goes on.
- **Do not:** press OK and then Resume while there is filament in the head. The printer then leaves the change out and prints without filament. It notices that after about 40 seconds and pauses with [FO0528](#528), but only once in a print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2856"></a>TC2856 "Cutter issue, the cutter may be jammed or missing"

- **What happened:** Before the cut the sensor does not see the cutter in its place: it hangs, or it is not fitted.
  - **Or:** the blade is still stuck from the cut before. Then [2841](#2841) came first.
- **Do:** Check that the cutter is fitted, and free it until its lever springs back by itself.
  - **The part is already finished:** press OK and then Stop, a Retry would leave the nozzle at full heat.
  - **Otherwise:** press Retry. When the print goes on, look at the [temperature of the nozzle](#after-retry). You can also do it with the printer off: switch it on again and press ["Resume printing"](#resume-printing).
- **Do not:** press OK and then Resume while there is filament in the head. The change is then left out: the print goes on in the old colour. No message says so.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2863"></a>TR2863 "Retract issue, filament may have broken inside the extruder"

- **What happened:** Unloading: the box pulled its filament back completely, but the sensor in the head still sees some. A piece broke off in the head.
- **Do:**
  1. Heat the nozzle and take the piece out of the head.
  2. **If the part is already finished,** press OK and then Stop: a Retry would leave the nozzle at full heat.
  3. Otherwise press Retry.
  4. If it is still there, the printer says [2852](#2852).
  5. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **Do not:** press OK and then Resume while there is filament in the head. The printer then leaves the change out and prints without filament. It notices that after about 40 seconds and pauses with [FO0528](#528), but only once in a print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2864"></a>FB2864 "Feed issue, filament buffer failure"

- **What happened:** Loading: the filament arrived at the head, but the buffer of the box did not become full within 3 s.
- **Do:**
  1. Check the buffer for a stuck slider.
  2. Press Retry.
  3. When the print goes on, look at the [temperature of the nozzle](#after-retry).
- **Do not:** press OK and then Resume while there is filament in the head. The printer then leaves the change out and prints without filament. It notices that after about 40 seconds and pauses with [FO0528](#528), but only once in a print.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2865"></a>FR2865 "Feed issue, filament failed to exit extruder"

- **What happened:** Unloading: the box could not pull the filament back, and the sensor in the head still sees it. It is still held in the head. The screen says "feed issue", but it is the unload.
  - **Or:** the motor of the box is blocked by a tangled spool.
- **Do:**
  1. Heat the nozzle, check that the cut went through and pull the filament out of the head by hand.
  2. **If the part is already finished,** press OK and then Stop: a Retry would leave the nozzle at full heat.
  3. Otherwise press Retry.
  4. When the print goes on, look at the [temperature of the nozzle](#after-retry).
  5. If [2784](#2784) came just before, that Retry does nothing: switch the printer off and on and press ["Resume printing"](#resume-printing).
- **Do not:** press OK and then Resume while there is filament in the head. The change is then left out: the print goes on with the old filament, and the box no longer feeds it. No message says so.
- **What the printer does:** A running print pauses and the head parks. It waits there until you press [a button](#the-buttons). Without a print the command stops.
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

### <a name="2890"></a>2890

- **What happened:** The tag of this spool is used up. The box writes the used length onto Creality's own tags. Past 110 % of the spool's length it marks the tag as used up and never sets that back: this happens when a spool was refilled, or a tag was put onto another spool. In the log the values are the box, the slots asked for, the slots marked and their letters.
- **Do:**
  1. Choose material and colour of the slot by hand.
  2. If a print has paused, press Resume.
  3. To get rid of the message, take the tag off the spool or cover it.
- **What the printer does:** The screen names the slot for three seconds and then shows nothing more. If a print runs at that moment, it pauses. The printer looks for the mark 8 s after it has asked for the tags: when a spool is put in while nothing prints, after switching on, and after "read the tag again".
- **Still hot:** the nozzle goes to 140 °C. **Bed and chamber stay as hot as in the print** until you go on or stop.

## Filament box (CFS): parts of the box itself

The box checks its parts when it starts. The printer asks for the result once, when it finds the box: after switching on, or when a box is plugged in. A CFS Pro only checks its buffer and its tag reader.

### <a name="2853"></a>FH2853 "CFS temperature and humidity sensor abnormal"

- **What happened:** The sensor for temperature and humidity in the box does not answer.
  - **Or:** the box reports a humidity below 0 or above 100 %. The value in the log is then this humidity, not the number of the box.
- **Do:**
  1. Press OK.
  2. Switch the printer off and on once.
  3. If the number comes back, the named part or its cable inside the box is faulty.
- **What the printer does:** Only the message. A running print goes on. The humidity on the screen is wrong; printing does not depend on it.
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2858"></a>FS2858 "CFS EEPROM abnormal"

- **What happened:** The memory chip of the box does not answer.
- **Do:**
  1. Press OK, and choose the material of the slots by hand if the tags are not read.
  2. Switch the printer off and on once.
  3. If the number comes back, the chip or the board of the box is faulty.
- **What the printer does:** Only the message. A running print goes on, and so does every change of filament. The box may no longer be able to read the tags of spools.
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2859"></a>FO2859 "CFS filament odometry abnormal"

- **What happened:** The measuring wheel in the box does not answer. The box needs it to know whether the filament moves.
- **Do:**
  1. Press OK.
  2. Switch the printer off and on once.
  3. If the number comes back, the wheel or its cable inside the box is faulty.
  4. Until it is repaired, print from the spool holder.
- **Do not:** start a print with several colours over night. It stands still from the first change on, with a hot bed.
- **What the printer does:** Only a message at first. A running print goes on, but **the next change of filament stops with [2849](#2849)**, and so does every one after it. A load with an empty head stops with [2838](#2838).
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2860"></a>FB2860 "CFS filament buffer abnormal"

- **What happened:** The buffer of the box said full and empty at once, which cannot be. A switch or its cable is faulty.
- **Do:** Press OK. Check the slider and the cable of the buffer, and switch the printer off and on.
- **What the printer does:** Only a message at first. If it stays like this, the next change of filament stops with [2851](#2851) or [2864](#2864).
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2861"></a>FS2861 "CFS left RFID board abnormal"

- **What happened:** The left tag reader of the box does not answer. It reads the slots A and B. A CFS Pro has one reader for all four slots and sends this number and [2862](#2862) together.
- **Do:**
  1. Press OK, and choose the material of these slots by hand.
  2. Switch the printer off and on once.
  3. If the number comes back, the reader or its cable is faulty.
- **What the printer does:** Only the message. A running print goes on, and so does every change of filament. The tags of these slots are not read.
- **Still hot:** nothing changes, what was hot stays hot.

### <a name="2862"></a>FS2862 "CFS right RFID board abnormal"

- **What happened:** The right tag reader of the box does not answer. It reads the slots C and D. A CFS Pro has one reader for all four slots and sends this number and [2861](#2861) together.
- **Do:**
  1. Press OK, and choose the material of these slots by hand.
  2. Switch the printer off and on once.
  3. If the number comes back, the reader or its cable is faulty.
- **What the printer does:** Only the message. A running print goes on, and so does every change of filament. The tags of these slots are not read.
- **Still hot:** nothing changes, what was hot stays hot.

## Filament dryer (CFS Pro)

The screen names the side, L or R, and whether you started the drying or the printer did. In the log the values are the box, the side and `ACTIVE` or `AUTO`.

### <a name="2870"></a>FT2870 "Abnormal heating in the R Chamber. Active Drying stopped! Please check the device and retry"

- **What happened:** The side did not come near its temperature within 30 minutes.
- **Do:**
  1. Press OK and let the box cool down.
  2. Close the box well and start the drying again after a minute.
  3. If the number comes back, heater or fan of this side is too weak or faulty.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on.
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

### <a name="2871"></a>FT2871 "Heating temperature above the maximum in the R Chamber. Active Drying stopped! Please check the device and retry"

- **What happened:** The air behind the heater had 120 °C or more.
- **Do:**
  1. Press OK and let the box cool down.
  2. Look whether something blocks the fan or the way of the air.
  3. If the number comes back, do not dry any more: the box has to be repaired.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on.
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

### <a name="2872"></a>FP2872 "R Chamber fan fault. Active Drying stopped! Please check the device and retry"

- **What happened:** **The heater, not the fan.** The screen says "fan fault", but the box means its heater: two minutes after the start the air behind it was less than 3 °C warmer.
- **Do:**
  1. Press OK.
  2. After a minute start the drying again.
  3. If the number comes back, the heater of this side or its cable is faulty.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on.
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

### <a name="2873"></a>FT2873 "Temperature sensor fault in the R Chamber. Active Drying stopped! Please check the device and retry"

- **What happened:** One of the two temperature sensors of this side gives no usable value: the one behind the heater, or the one in the chamber four times in a row.
- **Do:**
  1. Press OK.
  2. After a minute start the drying again.
  3. If the number comes back, the sensor or its cable is faulty.
  4. To stop the other side at once, pull the mains plug of the box.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on. **As long as the sensor in the chamber is broken, the printer refuses to start and to stop drying, for the other side too.**
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

### <a name="2874"></a>FF2874 "R Chamber fan fault. Active Drying is stopped! Please check the device and retry"

- **What happened:** The fan of this side turned slower than 300 turns a minute for 12 s.
- **Do:**
  1. Press OK and let the box cool down.
  2. Look whether something blocks the fan.
  3. After a minute start the drying again.
  4. If the number comes back, the fan or its cable is faulty.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on.
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

### <a name="2875"></a>FV2875 "Independent drying power disconnected. Please check the power status and retry"

- **What happened:** The drying ended because the box has no mains power. The dryer has a mains plug of its own.
- **Do:** Plug the box into the mains and start the drying again.
- **What the printer does:** The box has already switched off the heater of this side, and the drying counts as failed. A running print goes on.
- **Still hot:** **this side can still have 85 °C inside**, even when the sign for hot on the box is dark. Its fan runs on for a minute.

## Motors

Each motor has a board of its own that watches it. The value names the motor: x, y, z1, z2 or e (extruder). `z1` is the motor that the configuration calls z, `z2` is z1. **2784 and 2789 have the same sentence:** 2784 is a motor that pushes in vain, 2789 one that was knocked back. What to do is the same.

More: [motors](motors.md).

### <a name="2781"></a>CM2781 "Motor speed limit exceeded"

- **What happened:** The measured angle of the shaft jumped by more than a tenth of a turn. The sensor or its magnet is at fault, not the speed, whatever the sentence says.
- **Do:**
  - **X, Y or Z:** the print is lost; if it still shows as paused, stop it. Switch the printer off and on before you home or start anything.
  - **Extruder:** press OK, then Resume. If the same motor comes back, it has to be replaced together with its board.
- **Do not:** press Resume after a fault of X, Y or Z: the print is lost.
- **What the printer does:**
  - **X, Y or Z:** all motors go off, a running print is cancelled, and the printer no longer knows where the head is. In a print Klipper itself can stop a second later. The screen does not say so: this number stays in front of 2060.
  - **Extruder (`e`):** the first fault in a print is mostly not shown: the printer takes it for a clog, pushes 70 mm of filament through and prints on. When you do see the number, its motor goes off and a running print pauses. The head parks, and its position is kept.
- **Still hot:**
  - **X, Y or Z:** nothing after a print.
  - **Extruder:** the nozzle goes to 140 °C, but **bed and chamber stay hot** until you resume or stop. Without a print nothing changes.

### <a name="2784"></a>CM2784 "Abnormal resistance in the movement direction"

- **What happened:** The motor pushed with full force and did not get on (4 A for 1 s, the extruder 2.5 A for 6 s). At the extruder that is a clog, or filament that is stuck or still held. In a print the printer mostly helps itself first, without a message: it heats up, pushes 70 mm through and prints on, with a gap where nothing came out. In an unload [2865](#2865) follows within a minute.
- **Do:**
  - **X, Y or Z:** the print is lost. Switch off and take away what is in the way. Switch it on again before you home or start anything.
  - **Extruder:** heat the nozzle, free the strand by hand and press Retry: it clears the fault and goes on with the print. If it came while the CFS changed the filament, read [Retry does nothing](cfs/README.md#retry-does-nothing) first.
- **Do not:** press Resume after a fault of X, Y or Z: the print is lost.
- **What the printer does:**
  - **X, Y or Z:** all motors go off, a running print is cancelled, and the printer no longer knows where the head is. In a print Klipper itself can stop a second later. The screen does not say so: this number stays in front of 2060.
  - **Extruder (`e`):** the first fault in a print is mostly not shown: the printer takes it for a clog, pushes 70 mm of filament through and prints on. When you do see the number, its motor goes off and a running print pauses. The head parks, and its position is kept.
- **Still hot:**
  - **X, Y or Z:** nothing after a print.
  - **Extruder:** the nozzle goes to 140 °C, but **bed and chamber stay hot** until you resume or stop. Without a print nothing changes.

### <a name="2786"></a>CM2786 "Motor speed limit exceeded"

- **What happened:** The shaft turned faster than 50 turns a second for 0.1 s, the extruder faster than 17. For X and Y that is 2000 mm a second: no print is that fast, so the board lost control of the motor. For the extruder it is 115 mm of filament a second.
- **Do:**
  - **X, Y or Z:** the print is lost; if it still shows as paused, stop it. Switch the printer off and on before you home or start anything. If it comes back, the motor and its board have to be replaced.
  - **Extruder:** press OK, then Resume, and lower the speed for retracting in the slicer.
- **Do not:** press Resume after a fault of X, Y or Z: the print is lost.
- **What the printer does:**
  - **X, Y or Z:** all motors go off, a running print is cancelled, and the printer no longer knows where the head is. In a print Klipper itself can stop a second later. The screen does not say so: this number stays in front of 2060.
  - **Extruder (`e`):** the first fault in a print is mostly not shown: the printer takes it for a clog, pushes 70 mm of filament through and prints on. When you do see the number, its motor goes off and a running print pauses. The head parks, and its position is kept.
- **Still hot:**
  - **X, Y or Z:** nothing after a print.
  - **Extruder:** the nozzle goes to 140 °C, but **bed and chamber stay hot** until you resume or stop. Without a print nothing changes.

### <a name="2788"></a>CM2788 "Step-servo hardware abnormal"

- **What happened:** More steps came at once than a tenth of a turn. The motor is fine: the order was wrong, or something disturbed its cable. Never from the extruder.
- **Do:**
  1. The print is lost; if it still shows as paused, stop it.
  2. Switch the printer off and on before you home or start anything.
  3. If it comes back, check the cable of the named motor.
- **Do not:** press Resume: the print is lost.
- **What the printer does:** All motors go off and a running print is cancelled. The printer no longer knows where the head is. In a print Klipper itself can stop a second later. The screen does not say so: this number stays in front of 2060.
- **Still hot:** nothing after a print. Without a print nothing changes: what was hot stays hot.

### <a name="2789"></a>CM2789 "Abnormal resistance in the movement direction"

- **What happened:** The shaft was more than a twentieth of a turn behind its order for 0.1 s: the head hit something, or the axis is stiff. Never from the extruder.
- **Do:**
  1. The print is lost; if it still shows as paused, stop it.
  2. If the nozzle is stuck in the print, heat it before you move the head; if nothing heats, switch the printer off and on first.
  3. Switch the printer off, move the named axis by hand and take away what is in the way.
  4. Switch it on again before you home or start anything.
- **Do not:** press Resume: the print is lost.
- **What the printer does:** All motors go off and a running print is cancelled. The printer no longer knows where the head is. In a print Klipper itself can stop a second later. The screen does not say so: this number stays in front of 2060.
- **Still hot:** nothing after a print. Without a print nothing changes: what was hot stays hot.

### <a name="2796"></a>2796

- **What happened:** The board has less than 20 V.
- **Do:**
  1. Press OK.
  2. If the print has paused, press Resume after it.
  3. If it comes back, the power supply is too weak or a plug is loose.
- **What the printer does:**
  - **X, Y or Z:** only the message, the print goes on.
  - **Extruder:** the printer first takes it for a clog and pushes 70 mm of filament through at the filament's highest temperature. If the supply is good again and stays so, it prints on. If not, the print pauses after that and the head parks. The print pauses at once when the printer does not know the filament in the head, or in the middle of a filament change.
- **Still hot:**
  - **X, Y or Z:** everything, nothing changes.
  - **Extruder:** everything while it prints on. In a pause bed and chamber stay hot until you resume or stop.

### <a name="2797"></a>BM2797 "Extruder MCU temperature is too high, possibly due to high chamber temperature or delayed cooling of the extruder motherboard"

- **What happened:** The processor on the motor board is above 115 °C. The sentence always says extruder, the value names the motor.
- **Do:**
  1. Open the door or the lid and check that the fans turn.
  2. If the print goes on, pause it.
  3. Let the printer cool down until the message stays away, then press OK and Resume.
- **What the printer does:**
  - **X, Y or Z:** only the message, the print goes on.
  - **Extruder:** the printer first takes it for a clog and pushes 70 mm of filament through at the filament's highest temperature. If the board is still too hot then, the print pauses and the head parks, and the message comes back again and again until the board is cooler. The print pauses at once when the printer does not know the filament in the head, or in the middle of a filament change.
- **Still hot:**
  - **X, Y or Z:** everything, nothing changes.
  - **Extruder:** everything while it prints on. In a pause bed and chamber stay hot until you resume or stop.

### <a name="2798"></a>CM2798 "Step-servo motor initialization error, motor communication cable may be connected incorrectly"

- **What happened:** At start one or more motor boards did not answer. The values name them.
- **Do:**
  1. Switch the printer off, OK does not help here.
  2. Check the cables of the named motors.
  3. If all of them are named, check the common cable.
- **What the printer does:** Klipper stops, up to 200 s after the start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2799"></a>CM2799 "Step-servo motor initialization error, motor communication cable may be connected incorrectly"

- **What happened:** At start a direction or step line of a motor did not take the level it was set to.
- **Do:** Switch the printer off and on, OK does not help here. If it stays, the main board or the motor's cable is at fault.
- **What the printer does:** Klipper stops, and 2001 follows. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2800"></a>CM2800 "Step-servo motor initialization error, motor communication cable may be connected incorrectly"

- **What happened:** At start a direction or step line of a motor did not go back to its normal level.
- **Do:**
  1. Switch the printer off and on, OK does not help here.
  2. The value names the pin, not the motor: `motor_control.cfg` says which motor it belongs to.
  3. If it stays, the main board or the cable of that motor is at fault.
- **What the printer does:** Klipper stops, and 2001 follows. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2801"></a>CM2801 "Step-servo motor initialization error, motor communication cable may be connected incorrectly"

- **What happened:** At start a Z motor board did not accept its mode for normal work, three times.
- **Do:** Switch the printer off and on. If it stays, check the cable of the Z motors.
- **Do not:** print before a start goes through without this number.
- **What the printer does:** The start goes on, but this board may not report its faults.
- **Still hot:** nothing, it comes at the start.

### <a name="2802"></a>CM2802 "Step-servo motor initialization error, motor communication cable may be connected incorrectly"

- **What happened:** At start the extruder's motor board did not accept its mode for normal work, three times.
- **Do:** Switch the printer off and on. If it stays, check the cable to the head.
- **Do not:** print before a start goes through without this number.
- **What the printer does:** The start goes on, but this board may not report its faults.
- **Still hot:** nothing, it comes at the start.

## Cutter calibration

### <a name="2854"></a>TC2854 "Filament detected in the extruder, affecting the cutter calibration"

- **What happened:** The cutter was to be calibrated, but there is filament in the extruder.
- **Do:** Press OK, unload the filament and calibrate again.
- **What the printer does:** The calibration stops where it is. The motors stay on.
- **Still hot:** what was hot before. The calibration heats nothing and switches nothing off.

### <a name="2855"></a>TC2855 "Cutter calibration failed"

- **What happened:** The calibration found the cutter outside its allowed range. The three values are the upper limit, the lower limit and what was measured.
  - **Or:** at start, with one value: the saved cutter position lies outside the range of the X axis.
- **Do:** Press OK, check that the cutter is fitted correctly, and calibrate again.
- **Do not:** switch the printer off before a calibration went through.
- **What the printer does:** The wrong place is saved all the same, and from the next start on the head may not go further than that.
- **Still hot:** what was hot before.

### <a name="2866"></a>TC2866 "Cutter not detected"

- **What happened:** The cutter was to be calibrated, but its sensor does not see it.
- **Do:** Press OK, check that the cutter is fitted and springs back, and calibrate again.
- **What the printer does:** The calibration stops where it is. The motors stay on.
- **Still hot:** what was hot before. The calibration heats nothing and switches nothing off.

## Levelling sensor in the nozzle

Klipper begins the text of these with "Shutdown due to", but it does not stop.

More: [nozzle probe](probe.md).

### <a name="2761"></a>TE2761 "Unable to read nozzle leveling sensor data"

- **What happened:** Before homing Z the head and the main board test the signal line between them. It did not work.
- **Do:** Switch the printer off and check the cable between head and main board.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused.
- **What the printer does:** Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **In the levelling after it** the print waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2762"></a>TE2762 "The extruder leveling sensor may be damaged or the wiping module may have fallen off. Please check or try restarting"

- **What happened:** The pressure sensor in the nozzle did not move while the nozzle was wiped. The value is its channel.
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look whether the wiper is in its place. Then check the cable of the head; the sensor may be broken.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused.
- **What the printer does:** Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **In the levelling after it** the print waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2763"></a>key763, on the screen 2571

- **What happened:** The printer was to measure only the area of the print, but could not read the print file.
- **Do:** Stop the print. Slice and upload the file again.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused.
- **What the printer does:** Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **In the levelling after it** the print waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2766"></a>TE2766 "XY axis homing failed, unable to perform precise nozzle wiping"

- **What happened:** The nozzle was to be wiped, but an axis is not homed. The value says which. In a print it takes the place of the number that tells why: that one stands on the screen only for a moment, `klippy.log` keeps it.
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Then look at the axis that the value names: does it move, is something in its way? The number in `klippy.log` just before this one says more.
  - **A print from the screen or the app:** stop it, clean the nozzle and start again.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused.
- **What the printer does:** The nozzle is not wiped. A levelling ends there. **At the start of a print from the screen or the app** the printer does not wait: it heats and homes once more by itself, after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused. **Even then the printer can home once again a moment later.** **A print from Fluidd** hangs at 0 %.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2768"></a>CZ2768 "Z-axis homing issue, may have an external disturbance"

- **What happened:** Homing Z: the nozzle touched the bed again and again and never found the same height. The usual reason is filament on the nozzle tip.
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Clean the nozzle while it is hot, clean the plate, and check that the plate lies flat.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused.
- **What the printer does:** Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **In the levelling after it** the print waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

## Boards and their connection

The boards are named mcu (main board), nozzle_mcu (head) and rpi (a small program on the printer's own computer).

### <a name="2000"></a>XS2000 "System error, try restarting"

- **What happened:** A board could not be set up at the start, or it stopped later. `klippy.log` has the reason, for a stopped board behind `shutdown:`.
- **Do:** Switch the printer off and on. If it comes back, look up the sentence from the log: [what it means when a board stops](#a-board-stops).
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2001"></a>XS2001 "System error, try restarting"

- **What happened:** Klipper stopped for a reason that has no number of its own. `klippy.log` has it behind `Transition to shutdown state:`. "spontaneous restart" there means that a board restarted by itself.
- **Do:**
  1. Switch the printer off and on.
  2. If it comes back, look up the sentence from the log: [what it means when Klipper stops](#klipper-stops).
  3. For a board that restarted by itself check its cable and plugs.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2003"></a>key3, only in the log

- **What happened:** Klipper is still starting. Every program that asks gets this answer.
- **Do:** Wait. If it stays for minutes, look for the number that stopped the start.

### <a name="2060"></a>XS2060 "System error, try restarting"

- **What happened:** A command failed in a way nobody planned for: a value that Klipper cannot handle, such as a number that cannot be read (`G1 E{length}` in a macro), or a bug in Klipper's own code. `klippy.log` names the command, and the lines below it say where. The screen shows it for [key20](#2020), [key272](#2272), [key273](#2273) too.
- **Do:**
  1. Switch the printer off and on.
  2. If it was a line of the print file or of a macro, correct it, or slice again.
  3. Otherwise keep `klippy.log`.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2070"></a>2070

- **What happened:** Emergency stop: the command M112 was sent, by a web page or another program.
- **Do:** When the danger is over, switch the printer off and on.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2092"></a>XS2092 "System error, try restarting"

- **What happened:** "ADC out of range": a temperature sensor gave a value that cannot be. Only the older main board (`mcu0_130`) and a board with the heater safeguard put back raise it. The others send another text and keep running.
- **Do:** Switch the printer off, let it cool and check the plugs of all temperature sensors. Switch it on again.
- **Do not:** say yes to the question whether to go on before the cause is gone.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2093"></a>XS2093 "System error, try restarting"

- **What happened:** "Rescheduled timer in the past": the board fell behind its own schedule.
- **Do:** Switch the printer off and on, and give it ten minutes. Stop extra programs on the printer.
- **Do not:** switch it off again in these ten minutes: it may be writing the board.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm. **In the first minute after switching on** the screen says nothing: the printer writes the firmware of that board again by itself.
- **Still hot:** nothing.

### <a name="2094"></a>XS2094 "System error, try restarting"

- **What happened:** "Command request": Klipper itself told the board to stop.
- **Do:** Switch the printer off and on. Another number just before this one, or an emergency stop, is the reason: look that one up.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2115"></a>2115

- **What happened:** Klipper used a name that the board's firmware does not know.
- **Do:** Switch the printer off and on. If it stays, the firmware of the printer and of its boards do not fit together: install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2116"></a>2116

- **What happened:** The firmware of a board holds a text in a form that Klipper does not know.
- **Do:** Switch the printer off and on. If it stays, the firmware of the printer and of its boards do not fit together: install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2294"></a>XS2294 "System error, try restarting"

- **What happened:** A board, or the motor of the extruder behind the board in the head, did not answer a question in time.
- **Do:** Switch the printer off and on. If it comes back, check the cable and the plugs of the board that the text names.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
  - **While a print from Fluidd homes at its start:** the print hangs at 0 %.
  - **When the printer is switched on:** Klipper does not start.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.
  - **While a print from Fluidd homes at its start:** nozzle and bed, without a limit.

### <a name="2298"></a>key298, only in the log

- **What happened:** A board had stopped before, and Klipper cannot set it up.
- **Do:** Wait two minutes. If the printer is not ready then, switch it off for a minute and on again.
- **What the printer does:** The printer restarts Klipper and the boards by itself and tries again. The screen says nothing.
- **Still hot:** nothing.

### <a name="2299"></a>2299

- **What happened:** A board did not take over its configuration.
- **Do:** Switch the printer off and on. If it comes back, check the cable and the plugs of the board that the text names.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2300"></a>2300

- **What happened:** A board stopped while it was being set up. The text says why.
- **Do:** Switch the printer off and on. If it comes back, look up the reason: [a board stops](#a-board-stops).
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2301"></a>2301

- **What happened:** A board was restarted and is still not usable.
- **Do:** Switch the printer off for a minute, then on.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2343"></a>key343, only in the log

- **What happened:** The main board did not answer for 50 s after a start.
- **Do:**
  1. Give it ten minutes.
  2. If the printer is not ready then, switch it off, check the cable and the plugs of the main board, and switch it on.
  3. If it was writing at that moment, it does so again at the start.
- **Do not:** switch the printer off in these ten minutes: it may be writing the board.
- **What the printer does:** If the main board had told its version when the printer was switched on, the printer helps itself without asking: it takes the power from all boards for 2 s, writes the firmware of the main board again and starts Klipper. If it does not answer after that either, all this begins again, without a limit. **If it had told no version, or tells none after the writing, the screen shows [110](#110) and it ends there.**
- **Still hot:** nothing.

### <a name="2344"></a>key344, only in the log

- **What happened:** The board in the head did not answer for 50 s after a start.
- **Do:**
  1. Give it ten minutes.
  2. If the printer is not ready then, switch it off, check the cable and the plugs of the board in the head, and switch it on.
  3. If it was writing at that moment, it does so again at the start.
- **Do not:** switch the printer off in these ten minutes: it may be writing the board.
- **What the printer does:** If the board in the head had told its version when the printer was switched on, the printer helps itself without asking: it takes the power from all boards for 2 s, writes the firmware of the board in the head again and starts Klipper. If it does not answer after that either, all this begins again, without a limit. **If it had told no version, or tells none after the writing, the screen shows [111](#111) and it ends there.**
- **Still hot:** nothing.

### <a name="2353"></a>key353, on the screen 2355

- **What happened:** "Stepper too far in past": a motor step was due before the board got it. With a 0.8 mm nozzle this comes at the start of a print with the CFS, in the third flush: the file of Creality Print 7 makes it run a hundred times too fast.
- **Do:**
  1. Switch the printer off and on.
  2. With a 0.8 mm nozzle and the CFS: in the slicer's start code move the line `M104` of the third `FLUSH_START` block above the line `G1 F60`, and slice again.
  3. Otherwise stop extra programs on the printer.
  4. If it comes back, check the cable to the head.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2354"></a>key354, on the screen 2355

- **What happened:** "Scheduled digital out event will exceed max_duration": the next order for a heater was meant for a time more than 5 s after the last one. The board does not leave a heater on that long.
- **Do:** Switch the printer off and on. Stop extra programs on the printer.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2355"></a>BM2355 "MCU task scheduling failed, possibly due to high load or communication issues"

- **What happened:** "Missed scheduling of next digital out event" or "Missed scheduling of next": Klipper did not renew the order for a heater within 5 s, so the board stopped. The printer's computer was too busy, or the connection failed for a moment. The screen shows it for [key353](#2353), [key354](#2354) too.
- **Do:**
  1. Switch the printer off and on.
  2. If it comes at the start of a print with the CFS and a 0.8 mm nozzle, look at [key353](#2353): the reason is the file.
  3. Stop extra programs on the printer.
  4. If it comes back, check the cable to the head.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2356"></a>2356

- **What happened:** "update_digital_out not valid with active queue": a pin got a direct order while planned ones were still waiting. No part is broken.
- **Do:** Switch the printer off and on. Take out the macro or the module that sets pins and that you added last.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2560"></a>key560, on the screen 110

- **What happened:** Klipper lost the contact with the main board.
- **Do:** Switch the printer off and check the cable and the plugs of the main board. Switch it on again.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing. A board that no longer hears anything switches its heaters off by itself after 5 s.

### <a name="2561"></a>key561, on the screen 111

- **What happened:** Klipper lost the contact with the board in the head.
- **Do:** Switch the printer off and check the cable to the head and its plugs: it bends with every move. Switch it on again.
- **Do not:** say yes to the question whether to go on before the cause is gone.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing. A board that no longer hears anything switches its heaters off by itself after 5 s.

### <a name="2563"></a>2563

- **What happened:** Klipper lost the contact with its helper, a program on the printer's own computer. No cable is involved.
- **Do:** Switch the printer off and on. If it comes back, install the full update again.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

## Heaters, temperature sensors and fans

**A short circuit in the cable of a sensor gives no message:** it reads as far too hot, so that heater goes off and the print goes on while it gets cold. At the nozzle a message comes only above 500 °C, at the bed never.

More: [why the boards do not switch off by themselves](bugs.md#an-overheated-sensor-does-not-stop-the-board).

### <a name="2007"></a>2007

- **What happened:** The heater tuning (PID) was interrupted before it was done.
- **Do:** Start the tuning again and leave the printer alone until it ends.
- **What the printer does:** The old tuning stays.
- **Still hot:** not this heater: its target is back at 0.

### <a name="2339"></a>2339

- **What happened:** A target was set for a temperature controlled fan that is outside its limits.
- **Do:** Correct the temperature in the file or macro.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2340"></a>2340

- **What happened:** A temperature below -30 °C was asked for. The values are the heater, the temperature and both limits.
  - **A temperature that is too high brings no message:** the printer takes its own limit, 350 °C for the nozzle, 120 °C for the bed and 60 °C for the chamber.
- **Do:** Correct the temperature in the file or the macro.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes, and the heater keeps its old target.

### <a name="2509"></a>TE2509 "Unable to obtain nozzle temperature, the thermistor may be disconnected"

- **What happened:** The nozzle's temperature sensor reads below 0 °C: broken wire or loose plug. In a print [2564](#2564) comes instead, after a second, and Klipper stops.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print.
  3. Let it cool, then check plug and cable of the named part.
- **Do not:** press Retry or Resume before the sensor is repaired. Neither can work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2510"></a>CB2510 "Hotbed thermistor open circuit"

- **What happened:** The bed's temperature sensor reads below 0 °C: broken wire or loose plug. It comes with the older main board (`mcu0_130`) alone. With the others nothing in 1.1.8.0 runs this check, and a bed that heats stops after about two minutes with CB2565.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print.
  3. Let it cool, then check plug and cable of the named part.
- **Do not:** press Retry or Resume before the sensor is repaired. Neither can work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2511"></a>CT2511 "The chamber thermistor may be open circuit"

- **What happened:** The chamber's temperature sensor reads below 0 °C: broken wire or loose plug.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print.
  3. Let it cool, then check plug and cable of the named part.
- **Do not:** press Resume before the sensor is repaired. It cannot work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2512"></a>BM2512 "The motherboard temperature is abnormal"

- **What happened:** The main board's own temperature sensor reads below 0 °C.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print, let the printer cool and look whether its fans turn.
  3. If it stays, the main board is broken.
- **Do not:** press Retry or Resume before the sensor is repaired. Neither can work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2515"></a>TE2515 "Nozzle temperature exceeds limit, thermistor may be short-circuited"

- **What happened:** The nozzle's temperature sensor reads above 500 °C: short circuit. Below 500 °C there is no message at all: the heater goes off and the print goes on while the nozzle gets cold.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print.
  3. Let it cool, then check plug and cable of the named part.
- **Do not:** press Retry or Resume before the sensor is repaired. Neither can work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2517"></a>CT2517 "The chamber thermistor may be short circuit"

- **What happened:** The chamber's temperature sensor reads above 500 °C: short circuit.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print.
  3. Let it cool, then check plug and cable of the named part.
- **Do not:** press Resume before the sensor is repaired. It cannot work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2518"></a>2518

- **What happened:** The main board's own temperature sensor reads above 500 °C.
- **Do:**
  1. If the printer was heating up when this came, switch it off at once.
  2. Otherwise stop the print and let the printer cool.
  3. If it stays, the main board is broken.
- **Do not:** press Resume before the sensor is repaired. It cannot work.
- **What the printer does:** **All** heaters go off, and again 3 seconds after you heat. A print is not stopped: it gets cold, and pauses when the nozzle is too cold to push filament.
- **Still hot:** nothing, with one exception. **If the sensor broke while the printer was heating up, the nozzle stays at full power for up to a minute and the bed for up to two.** The order to switch off waits behind the heating.

### <a name="2519"></a>CP2519 "Chamber heater fan abnormal, chamber heating closed"

- **What happened:** The chamber heater was on and its fan stood still for 15 s.
- **Do:** Check the fan of the chamber heater for dust and a loose plug.
- **What the printer does:** The chamber heater goes off. A print goes on without it.
- **Still hot:** nozzle and bed, as before.

### <a name="2559"></a>CP2559 "Chamber heating issue, please ensure the printer is sealed"

- **What happened:** The chamber was warm and fell more than 15 °C below its target, for example because the door was open. Or its heater did not gain a single degree in 96 hours.
- **Do:**
  1. Switch the printer off.
  2. Close door and lid.
  3. In a cold room choose a lower chamber temperature.
  4. Switch it on again.
- **Do not:** let the print go on when the printer asks after the start, before the cause is gone.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2564"></a>TE2564 "The nozzle is not heating as expected"

- **What happened:** The nozzle did not gain one degree in a minute, or cannot hold its temperature.
  - **Or:** a part cooling fan that blows on the hot end, a lost silicone cover, or a sensor that broke in the print.
- **Do:**
  1. Switch the printer off and let it cool.
  2. Check the silicone cover, then the plugs of heater and sensor in the head.
  3. Switch it on again.
- **Do not:** let the print go on when the printer asks after the start, before the cause is gone.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2565"></a>CB2565 "The heat bed is not heating as expected"

- **What happened:** The bed did not gain one degree in two minutes, or cannot hold its temperature.
  - **Or:** a broken wire or a loose plug of the bed's temperature sensor: it then reads far too cold.
- **Do:**
  1. Switch the printer off and let it cool.
  2. Check the plugs of the bed.
  3. Switch it on again.
- **Do not:** let the print go on when the printer asks after the start, before the cause is gone.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

## Homing, moves and bed levelling

### <a name="2005"></a>2005

- **What happened:** Klipper had stopped while the printer measured the bed. Another number just before this one has the reason.
- **Do:** Switch the printer off and on. For what to check, look up the number before.
- **What the printer does:** Klipper has stopped already.
- **Still hot:** nothing.

### <a name="2015"></a>2015

- **What happened:** The height for the way between two points of the measurement (`horizontal_move_z`) is lower than the offset of the probe.
- **Do:** Undo the last change in the configuration, sections `z_tilt` and `bed_mesh`. Then switch the printer off and on.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** Homing or levelling ends there. **A print from the screen or the app** waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2020"></a>key20, on the screen 2060

- **What happened:** A move failed inside the homing. Klipper cannot read its own message about it.
- **Do:**
  1. Switch the printer off and on.
  2. Home again.
  3. If it comes back, the lines above it in `klippy.log` have the reason.
- **What the printer does:** Klipper stops: heaters and motors off.
- **Still hot:** nothing.

### <a name="2021"></a>2021

- **What happened:** While homing, a board did not report in time whether the axis touched.
- **Do:** If it comes back, switch the printer off and check the cable to the head.
  - **A print that starts although X did not reach its end:** stop it and home X and Y on the screen.
  - **A print that waits:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The printer tries a second time by itself.
  - **X in the first homing of a print from the screen or the app:** the second try leaves X out, because Klipper counts it as homed, unless the AI checks of the camera are on. The print starts without a message and can lie in the wrong place.
  - **Any other homing:** a homing from the screen switches the motors off after the second try. Homing or levelling ends there.
  - **Y or Z in the first homing of a print from the screen or the app:** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **With the AI checks of the camera on** a failed homing of X or Y ends the print before anything heats. **A print from Fluidd** hangs at 0 %.
  - **Homing typed on a web page:** the screen says nothing and the printer does not try again. The message is in the console there, and the motors stay on.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2022"></a>key22, on the screen 2573, 2577 or 2581

- **What happened:** Homing or measuring: X, Y or the bed moved its full length and never touched. The value names the axis.
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look whether the axis really moves, for something that keeps it from its end, and for dirt there.
  - **A print that starts although X did not reach its end:** stop it and home X and Y on the screen.
  - **A print that waits:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The printer tries it a second time by itself.
  - **X in the first homing of a print from the screen or the app:** the second try leaves X out, because Klipper counts it as homed, unless the AI checks of the camera are on. The print starts without a message and can lie in the wrong place.
  - **Any other homing:** a homing from the screen switches the motors off after the second try. Homing or levelling ends there.
  - **Y in the first homing of a print from the screen or the app:** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **With the AI checks of the camera on** a failed homing of X or Y ends the print before anything heats. **A print from Fluidd** hangs at 0 %.
  - **Homing typed on a web page:** the screen says nothing and the printer does not try again. The message is in the console there, and the motors stay on.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2023"></a>key23, on the screen 2573 or 2577

- **What happened:** Homing: X or Y moved away from its end again, but the motor still reports a touch. The value names the axis.
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look for something that presses on the axis, or dirt at its end.
  - **A print that starts although X was not homed:** stop it and home X and Y on the screen.
  - **A print that waits:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:**
  - **X in the first homing of a print from the screen or the app:** the printer does not home X again, because Klipper counts it as homed. Nozzle and bed heat up, and the print starts 10 mm or more beside its place.
  - **Y in the first homing of a print from the screen or the app:** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **With the AI checks of the camera on** a failed homing of X or Y ends the print before anything heats. **A print from Fluidd** hangs at 0 %.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2031"></a>2031

- **What happened:** A command names a motor that does not exist.
- **Do:** Correct the motor's name in the command or macro.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2043"></a>2043

- **What happened:** The printer was about to measure the bed with too many points for the area: they would lie less than 1 mm apart.
- **Do:** Measure the whole bed, or with fewer points.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** Homing or levelling ends there. **A print from the screen or the app** waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2096"></a>2096

- **What happened:** The printer was about to measure the bed, but Z is not homed.
- **Do:** Home all axes first.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **What the printer does:** Homing or levelling ends there. **A print from the screen or the app** waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2098"></a>2098

- **What happened:** Too few points to work out the tilt of the bed.
- **Do:** Undo the last change in the configuration, sections `z_tilt` and `bed_mesh`. Then switch the printer off and on.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2111"></a>TE2111 "The nozzle temperature is below the minimum extrusion temperature"

- **What happened:** The extruder was to move while the nozzle was too cold for it.
  - **Or:** Resume was pressed twice, or once more after it had ended with a message. That switches the nozzle off. Or the box reported an error while Resume ran. Then the printer has noted 140 °C for the print.
- **Do:**
  1. Look for the reason why the nozzle is cold: another number just before, or a sensor that shows nonsense.
  2. If FB2846 or FB2847 came just before, free the spool and type `BOX_ERROR_CLEAR` into the console of Fluidd, `http://ADDRESS:4408`.
  3. In the pause, load the filament once more on the screen: that notes the right temperature for the print.
  4. Press Resume once, and look at the nozzle's target.
- **Do not:** press Resume again and again. It can bring back 0 °C or 140 °C, and then the print pauses again each time. And do not count on OK here: it does not clear the error of the box, and then loading only cuts the filament and leaves the rest out.
- **What the printer does:** The move is left out. A running print pauses.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2112"></a>key112, only in the log

- **What happened:** A line would be far too thick: more filament than the configuration allows for its length.
- **Do:** Check line width, layer height and filament diameter in the slicer, and slice again.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is. The console shows letters like %.3f where the numbers should be.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2243"></a>2243

- **What happened:** A move was refused as out of range although every axis is inside its limits.
- **Do:** Stop the print, home all axes and start it again.
- **Do not:** press Resume: the part gets gaps, and the print pauses again at the next such move.
- **What the printer does:** The move and the line after it are left out. A print pauses, now and after Resume again at the next such move.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2346"></a>2346

- **What happened:** The configuration names another number of positions than there are Z motors.
- **Do:** Undo the last change in the configuration, section `z_tilt`. Then switch the printer off and on.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2348"></a>2348

- **What happened:** Klipper could not work out the move of one side of the bed that corrects the tilt. The text says why. A bed that something blocks does not bring this number.
- **Do:**
  1. Set nozzle and bed to 0.
  2. Keep `klippy.log`: the lines above the message have the reason.
  3. Home all axes and level again.
  4. If it comes back, switch the printer off and on first.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The levelling or the Z calibration ends there. In a print this number comes only when the file itself levels the bed (`G29`). When the message holds the text of another error, it cannot be read: the screen then shows no number, and it stands only in `klippy.log`.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2349"></a>key349, on the screen 2536

- **What happened:** The tilt grows with every correction instead of getting smaller. It comes from a levelling that you start. In a print it comes only when the file itself levels the bed (`G29`).
- **Do:** Look at the first layer: it can be thicker on one side. Then stop the print, clean the nozzle and the plate, check that both sides of the bed move, and level again.
- **What the printer does:** The levelling and a print go on with the position of the last try.
- **Still hot:** what was hot before.

### <a name="2350"></a>2350

- **What happened:** The tilt was still too large after all tries. It comes from a levelling that you start. In a print it comes only when the file itself levels the bed (`G29`).
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Clean the nozzle and the plate, and check that both sides of the bed move.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** Homing or levelling ends there. **A print from the screen or the app** waits, as if paused. **A print from Fluidd** hangs at 0 %.
  - **A levelling without a print:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2351"></a>CZ2351 "Z-axis homing timeout, possible obstruction at the machine's base"

- **What happened:** Before the first homing the bed drives down to its two light barriers. It did not get there in time.
- **Do:**
  1. Stop the print, set nozzle and bed to 0 and switch the printer off.
  2. Look under the bed for something in the way, and at the two light barriers at the bottom.
  3. Switch it on and home again.
- **What the printer does:** Homing goes on, but the bed is not level, and X and Y count as not homed. The nozzle then cannot be wiped, and [2766](#2766) follows. A levelling ends with it. A print from the screen goes on.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2352"></a>CZ2352 "Hotbed failed to return to the maximum Z-axis position or tilt calibration at this position failed,please try again after resolving"

- **What happened:** Before the first homing the bed drives down to its two light barriers. Its two sides did not get level there, however often it was tried.
- **Do:**
  1. Stop the print and switch the printer off.
  2. Look under the bed for something in the way, and at both spindles for dirt.
  3. Switch it on and home again.
- **What the printer does:** Homing goes on, a print too. The bed counts as level until the next start, and it is not.
- **Still hot:** what was hot before.

### <a name="2357"></a>CL2357 "Hotbed failed to reach the maximum position. Check for sensor issues or bed tilt.Please check and retry"

- **What happened:** Before the first homing the bed drives down to its two light barriers. One of them gives a wrong state, or the bed is tilted too far.
- **Do:**
  1. Switch the printer off.
  2. Look under the bed: is a light barrier dirty or covered, does one side hang?
  3. Switch it on and home again.
- **What the printer does:** 5 s later Klipper stops: heaters and motors off. The screen does not say so: this message stays in front of 2060.
- **Still hot:** nothing.

### <a name="2536"></a>CL2536 "The leveling sensor may encounter hardware failure"

- **What happened:** The bed could not be brought level, whatever the sentence says about the sensor. In `klippy.log` it can be [key349](#2349).
- **Do:** Look at the first layer: it can be thicker on one side. Then stop the print, clean the nozzle and the plate, check that both sides of the bed move, and level again.
- **What the printer does:** The levelling and a print go on with the position of the last try.
- **Still hot:** what was hot before.

### <a name="2573"></a>CX2573 "X-axis homing abnormality"

- **What happened:** Homing X: the head moved its full length and never touched the end, or it moved away again and the motor still reports a touch. In `klippy.log` it can be [key22](#2022), [key23](#2023).
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look whether the axis really moves, for something that keeps it from its end, and for dirt there.
  - **A print that starts although X was not homed:** stop it and home X and Y on the screen.
  - **A print that waits:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The printer tries it a second time by itself. A homing from the screen then switches the motors off. Homing or levelling ends there. **In the first homing of a print from the screen or the app** the printer does not home X again, because Klipper counts it as homed. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. Nozzle and bed heat up, and the print starts 10 mm or more beside its place. **With the AI checks of the camera on** a failed homing of X or Y ends the print before anything heats. **A print from Fluidd** hangs at 0 %.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2577"></a>CY2577 "Y-axis homing abnormality"

- **What happened:** Homing Y: the head moved its full length and never touched the end, or it moved away again and the motor still reports a touch. In `klippy.log` it can be [key22](#2022), [key23](#2023).
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look whether the axis really moves, for something that keeps it from its end, and for dirt there.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The printer tries it a second time by itself. A homing from the screen then switches the motors off. Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **With the AI checks of the camera on** a failed homing of X or Y ends the print before anything heats. **A print from Fluidd** hangs at 0 %.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2581"></a>CZ2581 "Z-axis homing abnormality"

- **What happened:** The printer was about to measure the bed, and it came up its full way without touching the nozzle. In `klippy.log` it can be [key22](#2022).
- **Do:** **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Head and bed start again by themselves, even after the screen says paused. Look whether the plate lies on the bed and whether the bed really moves. Then check the cable to the head.
  - **A print from the screen or the app:** press OK, then Resume: the printer homes and measures again. Or stop it.
  - **A print from Fluidd:** press its emergency stop, Stop does not work.
  - **No print:** set nozzle and bed to 0. Before the next print switch the printer off and on: until then the levelling sensor can need more force than it should.
- **Do not:** reach into the printer until it is switched off, or until you have pressed Stop and nothing has moved for a while. Head and bed start again by themselves, even after the screen says paused. And do not move an axis by hand before you homed again: the printer believes it knows the place of the axis, and it does not.
- **What the printer does:** The printer tries it a second time by itself. A homing from the screen then switches the motors off. Homing or levelling ends there. **In the first homing of a print from the screen or the app** the start of the print does not wait. This number stands on the screen only for a moment, then [TE2766](#2766) takes its place and stays. The printer heats and homes once more by itself: after seconds when the bed is still hot, after minutes when it is cold. When that fails too, the print waits, as if paused, or ends. **Even then the printer can home once again a moment later.** **In the levelling after it** the print waits, as if paused. **A print from Fluidd** hangs at 0 %.
- **Still hot:** **nozzle and bed, without a limit.** Nothing switches them off by itself.

### <a name="2585"></a>CX2585 "X-axis print coordinates out of range"

- **What happened:** A move goes outside the printer in X. The values are the target X, Y, Z and E.
- **Do:** Stop the print, choose the right printer in the slicer, move the model inwards and slice again.
- **Do not:** press Resume: the part gets gaps, and the print pauses again at the next such move.
- **What the printer does:** The move and the line after it are left out. A print pauses, now and after Resume again at the next such move.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2586"></a>CY2586 "Y-axis print coordinates out of range"

- **What happened:** A move goes outside the printer in Y. The values are the target X, Y, Z and E.
- **Do:** Stop the print, choose the right printer in the slicer, move the model inwards and slice again.
- **Do not:** press Resume: the part gets gaps, and the print pauses again at the next such move.
- **What the printer does:** The move and the line after it are left out. A print pauses, now and after Resume again at the next such move.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2587"></a>CZ2587 "Z-axis print coordinates out of range"

- **What happened:** A move goes outside the printer in Z. The values are the target X, Y, Z and E.
- **Do:** Stop the print. The model is too high for the printer, or Z was not homed.
- **Do not:** press Resume: the part gets gaps, and the print pauses again at the next such move.
- **What the printer does:** The move and the line after it are left out. A print pauses, now and after Resume again at the next such move.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

## Belt tension

Each belt has a module of its own: `mdlx` on the right, `mdly` on the left. Every fault has a number for each. **Stay beside the printer while it tightens a belt, and keep your hands out:** the head moves in between. With a broken sensor it [tightens on and on](../notes/issues/belt_mdl.md#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on). Switch it off when the spindle of the belt turns for more than half a minute without a break.

### <a name="2712"></a>CA2712 "Belt tension module error, right side belt communication line may be connected improperly"

- **What happened:** The module of the right belt (`mdlx`) did not answer.
- **Do:**
  1. Switch the printer off and check the cable of the module on the right side.
  2. Switch it on and start the belt tensioning again.
  3. Switch the printer off when the spindle of the belt turns for more than half a minute without a break.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2713"></a>CA2713 "Belt tension module error, left side belt communication line may be connected improperly"

- **What happened:** The module of the left belt (`mdly`) did not answer.
- **Do:**
  1. Switch the printer off and check the cable of the module on the left side.
  2. Switch it on and start the belt tensioning again.
  3. Switch the printer off when the spindle of the belt turns for more than half a minute without a break.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2714"></a>CA2714 "Belt tension module error, right side belt tension module not calibrated, please recalibrate the module"

- **What happened:** The module of the right belt (`mdlx`) holds no calibration of its force sensor, or no known position.
- **Do:** Switch the printer off and on and start the belt tensioning again. If it comes back, the module needs its calibration from the factory: ask the support of Creality.
- **Do not:** type `BELT_MDL_CALI`: it overwrites the calibration of the module.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2715"></a>CA2715 "Belt tension module error, left side belt tension module not calibrated, please recalibrate the module"

- **What happened:** The module of the left belt (`mdly`) holds no calibration of its force sensor, or no known position.
- **Do:** Switch the printer off and on and start the belt tensioning again. If it comes back, the module needs its calibration from the factory: ask the support of Creality.
- **Do not:** type `BELT_MDL_CALI`: it overwrites the calibration of the module.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2716"></a>CA2716 "Belt tension module error, please troubleshoot and try recalibrating"

- **What happened:** The measured tension of the right belt (`mdlx`) cannot be right: over 600 or under -300. A slack belt can give such a number too.
- **Do:**
  1. Check whether the belt sits on its pulleys.
  2. If it is slack, tighten it a little by hand.
  3. Start the belt tensioning again.
  4. Switch the printer off when the spindle of the belt turns for more than half a minute without a break.
  5. If it comes back, the sensor of the module is probably broken.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2717"></a>CA2717 "Belt tension module error, please troubleshoot and try recalibrating"

- **What happened:** The measured tension of the left belt (`mdly`) cannot be right: over 600 or under -300. A slack belt can give such a number too.
- **Do:**
  1. Check whether the belt sits on its pulleys.
  2. If it is slack, tighten it a little by hand.
  3. Start the belt tensioning again.
  4. Switch the printer off when the spindle of the belt turns for more than half a minute without a break.
  5. If it comes back, the sensor of the module is probably broken.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2718"></a>CA2718 "Belt tension timeout failure, please try retightening or restarting"

- **What happened:** The right belt (`mdlx`) did not reach its tension in 200 steps.
- **Do:** Do not start it again before you know that the sensor works. Type `BELT_MDL_TEST MDL_NAME=mdlx` into the console of Fluidd, it only measures. Then press on the belt, keep it pressed and send it once more. A second person helps.
  - **`current_tension` has clearly changed:** tighten the belt a little by hand and start again. Switch the printer off when the spindle of the belt turns for more than half a minute without a break. If the module does not turn its spindle, it is broken.
  - **It has not changed, the console shows an error, or the belt is hard already:** the sensor or its cable is broken. Leave the belt tensioning alone until it is replaced, the printer would [tighten on and on](../notes/issues/belt_mdl.md#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on).
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2719"></a>CA2719 "Belt tension timeout failure, please try retightening or restarting"

- **What happened:** The left belt (`mdly`) did not reach its tension in 200 steps.
- **Do:** Do not start it again before you know that the sensor works. Type `BELT_MDL_TEST MDL_NAME=mdly` into the console of Fluidd, it only measures. Then press on the belt, keep it pressed and send it once more. A second person helps.
  - **`current_tension` has clearly changed:** tighten the belt a little by hand and start again. Switch the printer off when the spindle of the belt turns for more than half a minute without a break. If the module does not turn its spindle, it is broken.
  - **It has not changed, the console shows an error, or the belt is hard already:** the sensor or its cable is broken. Leave the belt tensioning alone until it is replaced, the printer would [tighten on and on](../notes/issues/belt_mdl.md#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on).
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2720"></a>CA2720 "Right belt tensioning module calibration value abnormal"

- **What happened:** The calibration of the force sensor of the right belt (`mdlx`) is zero.
- **Do:** Switch the printer off and on and start the belt tensioning again. If it comes back, the module needs its calibration from the factory: ask the support of Creality.
- **Do not:** type `BELT_MDL_CALI`: it overwrites the calibration of the module.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

### <a name="2721"></a>CA2721 "Left belt tensioning module calibration value abnormal"

- **What happened:** The calibration of the force sensor of the left belt (`mdly`) is zero.
- **Do:** Switch the printer off and on and start the belt tensioning again. If it comes back, the module needs its calibration from the factory: ask the support of Creality.
- **Do not:** type `BELT_MDL_CALI`: it overwrites the calibration of the module.
- **What the printer does:** The belt tensioning ends there. The motors are off, and the belt keeps the tension it has.
- **Still hot:** what was hot before. The tensioning heats nothing.

## Print files and G-code commands

Most of these come from a command in the print file, a macro or a console.

### <a name="2016"></a>2016

- **What happened:** Resume was asked for, but no print is paused. During a print it was mostly pressed a second time in Fluidd while the first Resume was still heating. On the screen a second press does nothing.
- **Do:**
  - **In a print:** set the nozzle's temperature by hand at once, to the one of the print.
  - **No print:** nothing. If a print is still shown as paused, stop it.
- **Do not:** type `RESUME` when no print is paused.
- **What the printer does:**
  - **Resume on the screen with nothing paused:** only the message.
  - **A second Resume in Fluidd, or `RESUME` in a running print:** the printer works first and looks afterwards. The nozzle's heat goes off, 82 mm of filament are pushed out, and the print goes on with a nozzle that gets cold.
  - **`RESUME` without a print:** the printer homes X and Y if they are not homed, drives to the waste chute and pushes 82 mm of filament out of a hot nozzle.
- **Still hot:** what was hot before. Only when a print runs the nozzle gets cold.

### <a name="2061"></a>key61, only in the log

- **What happened:** A command is not known.
- **Do:** Usually nothing: the file was sliced for another printer. Choose the K2 Plus in the slicer.
- **What the printer does:** The command is left out, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2069"></a>2069

- **What happened:** A command names a part that does not exist, such as an unknown sensor or fan.
- **Do:** Correct the name in the command or macro.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2072"></a>key72, only in the log

- **What happened:** HELP was asked for before Klipper was ready.
- **Do:** Wait until the printer is ready.
- **What the printer does:** Only the message. A print goes on.
- **Still hot:** what was hot before.

### <a name="2073"></a>key73, only in the log

- **What happened:** M204 (acceleration) came without a value that can be used.
- **Do:** Slice the file again. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** The acceleration stays as it was, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2113"></a>2113

- **What happened:** A temperature was set for a second extruder. The K2 Plus has one.
- **Do:** Choose the K2 Plus in the slicer and slice again.
- **What the printer does:** The command is left out, and a print goes on.
- **Still hot:** the nozzle keeps the temperature it had.

### <a name="2121"></a>2121

- **What happened:** The print file cannot be opened.
- **Do:** Switch the printer off and on. Check that the file is still there, or that the USB stick is in, and start the print again.
- **What the printer does:** The print does not start. Klipper goes on without the file and stops with [2060](#2060): heaters and motors off.
- **Still hot:** nothing.

### <a name="2165"></a>2165

- **What happened:** A macro failed while it was worked out, or it stopped on purpose with a sentence of its own. The text names the macro and the reason.
- **Do:** If the text ends with a sentence of the macro, do what it says. Otherwise correct the macro that the text names.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2170"></a>2170

- **What happened:** A macro stopped the printer on purpose. The text says why.
- **Do:** Read the text: who wrote the macro put the reason there. Then switch the printer off and on.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2171"></a>2171

- **What happened:** A parameter of a command is no number.
- **Do:** Correct the command or macro.
- **What the printer does:** The command goes on without the value. Many commands then break, and the printer stops with [2060](#2060): heaters and motors off.
- **Still hot:** nothing, once the printer has stopped.

### <a name="2172"></a>2172

- **What happened:** A macro calls itself.
- **Do:** Correct the macro that the text names.
- **What the printer does:** The inner call is left out, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2211"></a>2211 "Print task paused"

- **What happened:** Pause was asked for twice, with the command `PAUSE_BASE`. The screen, the web pages and the command `PAUSE` look first, so they never bring this.
- **Do:** Nothing. Press Resume when you want to go on.
- **What the printer does:** Only the message. The first pause stays.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2251"></a>key251, only in the log

- **What happened:** A command lacks a parameter it needs. The text names both.
- **Do:** Slice the file again. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2252"></a>key252, on the screen 2455

- **What happened:** A parameter is smaller than allowed.
  - **Or:** an option of the configuration is smaller than allowed. Then Klipper does not start.
- **Do:**
  1. Slice the file again.
  2. If you typed the command, or if it stands in a macro, correct it there.
  3. If it is an option of the configuration, correct it there and switch the printer off and on.
- **What the printer does:** The command goes on without the value. Many commands then break, and the printer stops with [2060](#2060): heaters and motors off.
- **Still hot:** nothing, once the printer has stopped.

### <a name="2253"></a>key253, on the screen 2455

- **What happened:** A parameter is larger than allowed.
  - **Or:** an option of the configuration is larger than allowed. Then Klipper does not start.
- **Do:**
  1. Slice the file again.
  2. If you typed the command, or if it stands in a macro, correct it there.
  3. If it is an option of the configuration, correct it there and switch the printer off and on.
- **What the printer does:** The command goes on without the value. Many commands then break, and the printer stops with [2060](#2060): heaters and motors off.
- **Still hot:** nothing, once the printer has stopped.

### <a name="2254"></a>key254, on the screen 2455

- **What happened:** A parameter must be above a limit and is not.
  - **Or:** an option of the configuration breaks its limit. Then Klipper does not start.
- **Do:**
  1. Slice the file again.
  2. If you typed the command, or if it stands in a macro, correct it there.
  3. If it is an option of the configuration, correct it there and switch the printer off and on.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2272"></a>key272, on the screen 2060

- **What happened:** A move has a speed of zero or less.
- **Do:**
  1. Switch the printer off and on.
  2. Slice the file again.
  3. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it.
- **Still hot:** nothing.

### <a name="2273"></a>key273, on the screen 2060

- **What happened:** A move cannot be read.
- **Do:**
  1. Switch the printer off and on.
  2. Slice the file again.
  3. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it.
- **Still hot:** nothing.

### <a name="2274"></a>2274

- **What happened:** A macro asked for a saved position (`RESTORE_GCODE_STATE`) that nobody had saved.
- **Do:** Correct the macro.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2358"></a>key358, on the screen 116

- **What happened:** The filament on the spool holder ran out. With a filament box in use the box reports it instead (2839).
- **Do:** Load new filament, then press Resume.
- **Do not:** press Resume before new filament is in the head: the print goes on without filament, and the printer says nothing more.
- **What the printer does:** The print pauses.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="2455"></a>XD2455 "Print file command parameters are abnormal."

- **What happened:** A command in the print file, a macro or the console has a value that cannot be used, or the configuration has one. In `klippy.log` it can be [key252](#2252), [key253](#2253), [key254](#2254), [key513](#2513), [key514](#2514), [key245](#2245).
- **Do:**
  1. Look into `klippy.log` for the command.
  2. If it stands in the print file, slice the file again.
  3. If it stands in a macro or in the configuration, correct it there.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is. When the value is in the configuration, Klipper does not start.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2513"></a>key513, on the screen 2455

- **What happened:** A command is written in a way that cannot be read.
- **Do:** Slice the file again. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2514"></a>key514, on the screen 2455

- **What happened:** The parameters of a command cannot be read, mostly because a quotation mark is missing. When it is a `"`, the screen says nothing: only the log and the console of a web page have the message.
- **Do:** Slice the file again. If you typed the command, or if it stands in a macro, correct it there.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2571"></a>XD2571 "Print file is corrupted"

- **What happened:** The print file holds bytes that are no text. It is damaged. The screen shows it for [key763](#2763) too.
- **Do:**
  1. Switch the printer off and on.
  2. If it asks whether to go on, say no.
  3. Slice and upload the file again.
- **Do not:** wait for the printer: no button works any more.
- **What the printer does:** The heaters go off, but the print does not really end: the cancel waits for itself, and the printer takes no more commands.
- **Still hot:** nothing.

### <a name="2572"></a>2572

- **What happened:** You let the printer go on with a print after a power cut, and the print file cannot be read as text. It is damaged.
- **Do:**
  1. If it stands still, press Stop: that switches the heaters off.
  2. Switch the printer off and on: without that the next print stands still in the same way.
  3. Slice and upload the file again.
- **What the printer does:**
  - **Damage in the first 512 KB of the file:** the printer heats up and then stands still. Nothing moves, the screen shows the print as running and **no number**.
  - **Damage further back, close to the place of the power cut:** the printer goes to the place of an earlier line, and [2571](#2571) follows.
- **Still hot:** **nozzle and bed, without a limit**, while it stands still.

## Vibration measurement

### <a name="2009"></a>2009

- **What happened:** The axis order of the sensor in the configuration is not valid.
- **Do:**
  1. Correct `axes_map` in the section of the sensor in the configuration.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2024"></a>2024

- **What happened:** The configuration or a command names a kind of input shaper that Klipper does not know.
- **Do:** Correct `shaper_type` in the section `input_shaper`, or the command.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats. In a command only the command fails.
- **Still hot:** nothing at the start. After a command nothing changes.

### <a name="2055"></a>2055

- **What happened:** The name given for the result is not valid.
- **Do:** Type the command again with a name of letters, digits, - and _.
- **What the printer does:** The measurement does not begin.
- **Still hot:** what was hot before.

### <a name="2056"></a>2056

- **What happened:** The sensor measured nothing during the test.
- **Do:**
  1. Switch the printer off and check the plugs of the sensor in the head.
  2. Switch it on and measure again.
  3. If it comes back, the sensor is broken.
- **What the printer does:** The measurement ends there. The old values stay.
  - **Started on the screen:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** what was hot before. The measurement heats nothing.

### <a name="2064"></a>2064

- **What happened:** The name given for a measurement by hand is not valid.
- **Do:** Type the command again with a name of letters, digits, - and _.
- **What the printer does:** The measurement does not end.
- **Still hot:** what was hot before.

### <a name="2232"></a>2232

- **What happened:** A command asked for the values of the sensor, and none came.
- **Do:**
  1. Switch the printer off and check the plugs of the sensor in the head.
  2. Switch it on and measure again.
  3. If it comes back, the sensor is broken.
- **What the printer does:** The measurement ends there. The old values stay.
  - **Started on the screen:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** what was hot before. The measurement heats nothing.

### <a name="2245"></a>key245, on the screen 2455

- **What happened:** The sampling rate in the configuration is not valid.
- **Do:**
  1. Correct `rate` in the section of the sensor in the configuration.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2304"></a>2304

- **What happened:** The direction to test is written wrongly.
- **Do:** Correct `AXIS` in the command: x, y, or a direction such as 1,1.
- **What the printer does:** The measurement does not begin.
- **Still hot:** what was hot before.

### <a name="2305"></a>2305

- **What happened:** The direction to test cannot be read.
- **Do:** Correct `AXIS` in the command: x, y, or a direction such as 1,1.
- **What the printer does:** The measurement does not begin.
- **Still hot:** what was hot before.

### <a name="2306"></a>2306

- **What happened:** The kind of output is not known.
- **Do:** Correct `OUTPUT` in the command: resonances or raw_data.
- **What the printer does:** The measurement does not begin.
- **Still hot:** what was hot before.

### <a name="2312"></a>2312

- **What happened:** The calculation failed. The text says why.
- **Do:** Switch the printer off and on and measure again.
- **What the printer does:** The measurement ends there. The old values stay.
  - **Started on the screen:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** what was hot before. The measurement heats nothing.

### <a name="2313"></a>2313

- **What happened:** The measured values could not be used.
- **Do:** Switch the printer off and on and measure again.
- **What the printer does:** The measurement ends there. The old values stay.
  - **Started on the screen:** the printer's own filament sensor stays off until you switch the printer off and on. A print from the spool holder that you then start in Fluidd goes on when the filament runs out. A print from the screen or the app switches the sensor on again.
- **Still hot:** what was hot before. The measurement heats nothing.

### <a name="2314"></a>2314

- **What happened:** The result could not be written to a file in `/tmp`, which is in the memory of the printer.
- **Do:** Switch the printer off and on: that empties `/tmp`. Measure again.
- **What the printer does:** The measurement ends there. The new value of this axis is already in use, but not saved: after switching off and on the old one is back.
- **Still hot:** what was hot before. The measurement heats nothing.

## Configuration, read at start

These appear after an edit of `printer.cfg` or one of its files, or after a half-finished update. The text names the section.

### <a name="2026"></a>key26, on the screen 3002

- **What happened:** The table of a temperature sensor names a value twice.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2027"></a>key27, on the screen 3002

- **What happened:** The table of a temperature sensor needs at least two values.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2028"></a>key28, on the screen 3002

- **What happened:** The table of a temperature sensor cannot be used.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2040"></a>2040

- **What happened:** A group of pins is used that is not defined.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2057"></a>2057

- **What happened:** Two modules want the same command. Mostly a macro that replaces a command and lacks `rename_existing`.
- **Do:**
  1. Add `rename_existing` to the macro that the text names, or take it out.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2059"></a>2059

- **What happened:** Two parts of the same kind have the same name, for example two filament sensors.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2075"></a>key75, on the screen 3002

- **What happened:** The direction for homing an axis cannot be worked out.
- **Do:**
  1. Correct `homing_positive_dir` or `position_endstop` of the axis in the configuration.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2076"></a>key76, on the screen 3002

- **What happened:** Two motors share an end switch, but one of them has `^` or `!` in front of the pin and the other not. In `klippy.log` this number stands above `Error loading kinematics`.
- **Do:** Give both motors the same `endstop_pin`. Then switch the printer off and on.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2122"></a>2122

- **What happened:** A part is used that the configuration does not define.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2123"></a>2123

- **What happened:** A module gives a part a name that is taken. Only a module that you added gets there.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2124"></a>2124

- **What happened:** A section needs a module that is not on the printer. `[neopixel]` and `[dotstar]` end like this: both need `led`, which this firmware lacks.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2164"></a>key164, on the screen 3002

- **What happened:** A macro cannot be read. Its name and the place stand in `klippy.log`.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2166"></a>2166

- **What happened:** The name of a macro holds a space.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2167"></a>2167

- **What happened:** A macro renames a command into another kind (G1 against a word).
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2169"></a>2169

- **What happened:** A macro renames a command that does not exist.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2231"></a>2231

- **What happened:** The pins of one SPI bus sit on different boards.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2282"></a>2282

- **What happened:** An option holds something that cannot be read, such as text for a number.
  - **Or:** an update replaced `printer.cfg`, and [half of a macro of your own is left behind Creality's settings](../notes/issues/system.md#these-cost-you-time). The log then names `shaper_freq_y`.
- **Do:**
  - **After an edit:** undo the last change in the configuration files, then switch the printer off and on.
  - **After an update, and the log names `shaper_freq_y`:** open `printer.cfg` in Fluidd. Delete what stands below `shaper_freq_y`, down to the first line that begins with `#*#`, or to the end if there is none. The lines with `#*#` stay, they are what Klipper has saved. Then switch the printer off and on. Your old file is `printer.cfg.1`: copy your own parts back from it, but no macro with `SAVE_CONFIG`.
  - **Neither of them:** install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2287"></a>2287

- **What happened:** The motors of one axis are on different boards, and homing cannot do that.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2289"></a>2289

- **What happened:** A pin that must be refreshed needs the same value at start and stop.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2291"></a>2291

- **What happened:** The value for the stop of a slow PWM pin must be 0 or 1.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2292"></a>2292

- **What happened:** The cycle time of a PWM pin is too long.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2297"></a>2297

- **What happened:** A pin does not exist on its board.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2302"></a>2302

- **What happened:** A board has too little memory for the moves it must hold.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2311"></a>2311

- **What happened:** A bus name is not known on the board.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2335"></a>2335

- **What happened:** A required option is missing. The text names option and section.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2336"></a>2336

- **What happened:** The file does not begin with a section.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2341"></a>2341

- **What happened:** A section is not known.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2342"></a>2342

- **What happened:** An option is not known in its section.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

## Interface for other programs

Web pages and other programs talk to Klipper through this interface.

### <a name="2178"></a>key178, only in the log

- **What happened:** A request is not of the expected form.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets no answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2179"></a>key179, only in the answer to a program

- **What happened:** The request lacks an argument.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets the message as an answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2180"></a>key180, only in the answer to a program

- **What happened:** An argument is of the wrong type.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets the message as an answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2182"></a>2182

- **What happened:** Two modules want the same address of the interface.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2183"></a>key183, only in the answer to a program

- **What happened:** The request names a part that does not exist.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets the message as an answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2184"></a>key184, only in the answer to a program

- **What happened:** A request is for an address that does not exist.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets the message as an answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

### <a name="2185"></a>key185, only in the log

- **What happened:** A macro wanted to call a function of another program, and no program offers it.
- **Do:** Check that the program that offers it is running.
- **What the printer does:** The call is left out, and a print goes on. The screen says nothing.
- **Still hot:** nothing changes.

### <a name="2186"></a>key186, only in the log

- **What happened:** A macro wanted to call a function of another program, and that program is gone.
- **Do:** Start that program again.
- **What the printer does:** The call is left out, and a print goes on. The screen says nothing.
- **Still hot:** nothing changes.

### <a name="2187"></a>key187, only in the answer to a program

- **What happened:** The list of values asked for is not valid.
- **Do:** Correct the request in the program that sent it.
- **What the printer does:** The program gets the message as an answer. The screen says nothing, and a print goes on.
- **Still hot:** nothing changes.

## Not used by the K2 Plus's own configuration

The code is on the printer, but its configuration does not load these modules. The numbers only come after you changed the configuration.

### <a name="2066"></a>2066

- **What happened:** A fan is tied to a motor that does not exist.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2067"></a>2067

- **What happened:** Pausing heaters while homing names an unknown motor.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2068"></a>2068

- **What happened:** Pausing heaters while homing names an unknown heater.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2157"></a>2157

- **What happened:** The phase set for an end switch is not valid.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2158"></a>2158

- **What happened:** The end switch is not exact enough for its phase.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2161"></a>2161

- **What happened:** The end switch triggered at the wrong phase of the motor.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2176"></a>2176

- **What happened:** A loop command works only inside a file.
- **Do:** Correct the command, the macro or the file it stands in.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2177"></a>2177

- **What happened:** A loop command works only outside a file.
- **Do:** Correct the command, the macro or the file it stands in.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2188"></a>2188

- **What happened:** The reference pins of a scaled input sit on different boards.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2189"></a>2189

- **What happened:** A scaled input is used for something else than measuring.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2198"></a>2198

- **What happened:** A hand-driven motor has no end switch.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2213"></a>key213, on the screen 3002

- **What happened:** Levelling a four-motor frame needs exactly 4 points.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2214"></a>key214, on the screen 3002

- **What happened:** Levelling a four-motor frame needs its corners.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2215"></a>key215, only in the log

- **What happened:** The frame is too far out of level.
- **Do:** Level the frame by hand first.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2216"></a>key216, on the screen 3002

- **What happened:** Replicape board: the pin cannot do hardware PWM.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2276"></a>key276, on the screen 3002

- **What happened:** Replicape board: the kind of pin is not supported.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2277"></a>key277, on the screen 3002

- **What happened:** Replicape board: a fixed pin must not have a value for the stop.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2278"></a>key278, on the screen 3002

- **What happened:** Replicape board: the enable pin cannot be inverted.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2279"></a>key279, on the screen 3002

- **What happened:** Replicape board: its PWM chip was not found.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2284"></a>key284, on the screen 3002

- **What happened:** The file of saved variables cannot be read.
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. If you changed nothing, install the full update again.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

### <a name="2285"></a>2285

- **What happened:** A variable to save has no valid value.
- **Do:** Correct the command, the macro or the file it stands in.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2286"></a>2286

- **What happened:** The file of saved variables cannot be written.
- **Do:** Make room on the printer, and check that the folder of the file exists.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2309"></a>2309

- **What happened:** RESPOND was given an unknown kind.
- **Do:** Correct the command, the macro or the file it stands in.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2315"></a>2315

- **What happened:** A value of the skew correction is written wrongly.
- **Do:** Correct the command, the macro or the file it stands in.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2501"></a>2501

- **What happened:** Older levelling module: the bed changed too much since it was levelled.
- **Do:** Level the bed again.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2502"></a>2502

- **What happened:** Older levelling module: no answer from the Z motors.
- **Do:** Switch the printer off and check the cables of the Z motors.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2503"></a>2503

- **What happened:** Older levelling module: Z lost steps while levelling.
  - **Or:** the pressure sensor delivered no values.
- **Do:** The log tells which: `run_G29_Z` is the lost steps, `read_base` the sensor.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2504"></a>2504

- **What happened:** Older levelling module: homing Z gave heights that differ too much.
  - **Or:** there is no levelling of the bed to check against.
- **Do:** The log tells which: `run_G28_Z` is the homing, `bed_mesh data` the missing levelling.
- **What the printer does:** The command fails. A running print ends, and the head stays where it is.
- **Still hot:** nothing after a print, all heaters go off. Without a print nothing changes.

### <a name="2505"></a>2505 "Motor drive exception"

- **What happened:** A motor driver of the TMC kind reports a fault. The text says which.
- **Do:** Switch the printer off, check the cable of the named motor, and switch it on.
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="2570"></a>2570

- **What happened:** A motor driver of the TMC kind did not take a setting.
- **Do:** Switch the printer off, check the plugs of the motor driver, and switch it on.
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats. Later only the command fails.
- **Still hot:** nothing at the start. Later nothing changes.

## From the printer's own programs

These do not come from Klipper but from `master-server`, the program behind the screen. They are not in `klippy.log`, but in
`master-server`'s own log in `/mnt/UDISK/creality/userdata/log/`.

### <a name="100"></a>XD0100 "File exception, please retry"

- **What happened:** A print file could not be copied from the USB stick to the printer.
- **Do:** Copy the file to the stick again, make room on the printer, and start it again.
- **What the printer does:** The print does not start.
- **Still hot:** what was hot before.

### <a name="101"></a>AC0101 "A print quality issue has been detected and printing has been paused"

- **What happened:** The camera saw spaghetti in three pictures in a row. More: [AI checks](ai_checks.md).
- **Do:** Look at the print. Press Retry to go on, or stop the print.
- **What the printer does:** The print pauses. The head parks, and its position is kept.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="104"></a>AC0104 "Foreign object detected on the printing plate, printing paused"

- **What happened:** The camera saw something on the plate before the print. More: [AI checks](ai_checks.md).
- **Do:** Clear the plate. Press Retry to go on, or stop the print.
- **Do not:** press Retry before the plate is clear: the printer does not look a second time.
- **What the printer does:** The print waits, as if paused. It has heated nothing so far.
- **Still hot:** what was hot before.

### <a name="109"></a>CF0109 "Abnormal heat break fan!"

- **What happened:** The fan of the heat break has stood still for 10 s while the nozzle is hot.
- **Do:** Check the small fan at the head for filament and a loose plug, and make it turn first. Then press Retry on the message.
- **Do not:** press Resume in the app, in Creality Print or on the screen before the message is closed. With a fan that stands still the filament softens too far up and blocks.
- **What the printer does:** The print pauses. The head parks, and its position is kept.
  - **Retry, or OK and then Resume:** if the fan still stands, the print pauses again within 2 s.
  - **Resume before the message is closed:** nobody watches this fan any more until the printer is idle again.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="110"></a>BM0110 "Motherboard Connection Failure"

- **What happened:** Klipper lost the contact with the main board, or the board gave no version when its firmware was checked. In `klippy.log` it can be [key560](#2560).
- **Do:** Switch the printer off and check the cable and the plugs of the main board. Switch it on: it checks the boards again at the start.
- **What the printer does:** Klipper stops or does not start: heaters and motors off, and the print with it.
- **Still hot:** nothing. A board that no longer hears anything switches its heaters off by itself after 5 s.

### <a name="111"></a>BM0111 "Nozzle connection abnormal"

- **What happened:** Klipper lost the contact with the board in the head, or the board gave no version when its firmware was checked. In `klippy.log` it can be [key561](#2561).
- **Do:** Switch the printer off and check the cable to the head and its plugs: it bends with every move. Switch it on: it checks the boards again at the start.
- **What the printer does:** Klipper stops or does not start: heaters and motors off, and the print with it.
- **Still hot:** nothing. A board that no longer hears anything switches its heaters off by itself after 5 s.

### <a name="114"></a>XD0114 "CrealityCloud G-code download exception."

- **What happened:** The print file could not be downloaded from the cloud.
- **Do:** Check the network, and whether the printer has room for the file. Then send the file again.
- **What the printer does:** The print does not start.
- **Still hot:** what was hot before.

### <a name="115"></a>CM0115 "Detected unfinished task, do you wish to continue printing"

- **What happened:** A print was cut off: the power failed, the printer was switched off, or an error stopped Klipper.
- **Do:** Look whether the part still sticks to the plate and nothing is in the way of the head. Then press "Resume printing" or "Stop printing".
- **Do not:** let it go on when the part has come loose, or before the cause of an error is gone.
- **What the printer does:** The printer asks, and waits for your answer.
- **Still hot:** nothing.

### <a name="116"></a>TR0116 "Out of filaments, printing paused. Need a refill."

- **What happened:** The filament on the spool holder ran out.
  - **Or:** after a power cut you pressed "Resume printing" with no filament in the head, and then Resume. In `klippy.log` it can be [key358](#2358).
- **Do:** Press Refill, load new filament, then press Resume.
  - **After a power cut:** push filament in as far as the head before you press Resume. If you pressed Resume without filament, Stop does nothing: press the emergency stop in Fluidd, `http://ADDRESS:4408`, or switch the printer off. After the emergency stop switch the printer off and on: a restart of Klipper does not work.
- **Do not:** press Resume before new filament is in the head: the print goes on without filament, and the printer says nothing more.
- **What the printer does:** The print pauses. The head parks, and its position is kept.
  - **After a power cut:** the printer waits after "Resume printing", cold and without a message about the filament. Resume without filament makes it heat up and home, and this number comes. From then on Klipper takes no command any more, neither Stop nor a restart.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.
  - **After a power cut:** nozzle and bed, without a limit.

### <a name="119"></a>AC0119 "Detected waste chute is block. Please clean it up and try again."

- **What happened:** The nozzle camera saw filament waste under the nozzle twice in a row. More: [AI checks](ai_checks.md).
- **Do:** Clear the waste chute, then press Retry.
- **What the printer does:** The print pauses. The head parks, and its position is kept.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="121"></a>FR0121 "CFS filament in use. If a spool holder filament is required, retract the CFS filament first, then feed the spool holder filament and restart."

- **What happened:** You started a print from the spool holder while filament of the CFS is in the head.
- **Do:** Retract the filament of the CFS, load the spool from the holder, and start again.
- **What the printer does:** The print does not start.
- **Still hot:** what was hot before.

### <a name="122"></a>FR0122 "Spool holder filament in use. If CFS filaments are required, retract the spool holder filament and restart."

- **What happened:** You started a print from the CFS while filament of the spool holder is in the head.
- **Do:** Retract the filament of the spool holder, then start again.
- **What the printer does:** The print does not start.
- **Still hot:** what was hot before.

### <a name="123"></a>AC0123 "Detected printing plate is missing, printing paused"

- **What happened:** The camera saw no plate on the bed before the print. More: [AI checks](ai_checks.md).
- **Do:** Put the plate on. Press Retry to go on, or stop the print.
- **Do not:** press Retry before the plate is on: the printer does not look a second time.
- **What the printer does:** The print waits, as if paused. It has heated nothing so far.
- **Still hot:** what was hot before.

### <a name="124"></a>AC0124 "Detected printing plate is missing and foreign object on the printing plate, printing paused"

- **What happened:** The camera saw no plate, and something on the bed. More: [AI checks](ai_checks.md).
- **Do:** Clear the bed and put the plate on. Press Retry to go on, or stop the print.
- **Do not:** press Retry before the bed is clear and the plate is on: the printer does not look a second time.
- **What the printer does:** The print waits, as if paused. It has heated nothing so far.
- **Still hot:** what was hot before.

### <a name="126"></a>FS0126 "CFS not detected."

- **What happened:** You go on with a print after a power cut, and the CFS box that it needs is not connected.
- **Do:** Connect the box and wait until the screen shows its slots, then press Retry. OK only closes the message.
- **Do not:** press Retry before the slots are there: the printer does not look again and prints without filament.
- **What the printer does:** The print waits, as if paused. It has heated nothing so far.
- **Still hot:** what was hot before.

### <a name="500"></a>AC0500 "Printing quality issues detected by AI"

- **What happened:** The camera saw spaghetti in three pictures in a row. Pausing is turned off in the settings. More: [AI checks](ai_checks.md).
- **Do:** Look at the print, and stop it if it is lost.
- **What the printer does:** Only the message. The print goes on.
- **Still hot:** everything, as the print needs it.

### <a name="504"></a>AC0504 "Current file does not support Auto PA calibration, printing with default values."

- **What happened:** The test of the pressure advance could not run. Mostly the comments of the file do not name its speeds, as those of Creality Print, OrcaSlicer and PrusaSlicer do. More: [AI checks](ai_checks.md).
- **Do:** Turn the test off for such files.
- **What the printer does:** The print goes on. With such a file the pressure advance is not the default, but a number that nobody has set. It can be 0, and then the print has none.
- **Still hot:** everything, as the print needs it.

### <a name="508"></a>BS0508 "Current storage space usage has reached &lt;used>G/&lt;all>G(&lt;percent>%), please clean up in time"

- **What happened:** The printer has less than 1 GB free.
- **Do:** Delete print files, time lapses and logs.
- **What the printer does:** Only the message. Below 500 MB it comes every hour.
- **Still hot:** nothing changes.

### <a name="511"></a>AC0511 "Current file does not support flow ratio calibration, printing with default values"

- **What happened:** The test of the flow could not run. More: [AI checks](ai_checks.md).
- **Do:** Nothing for this print.
- **What the printer does:** The print goes on with the default.
- **Still hot:** everything, as the print needs it.

### <a name="512"></a>AC0512 "Current filament does not support flow ratio calibration, printing with default values."

- **What happened:** The test of the flow only knows PLA. More: [AI checks](ai_checks.md).
- **Do:** Nothing: the test only makes sense with PLA.
- **What the printer does:** The print goes on with the default.
- **Still hot:** everything, as the print needs it.

### <a name="521"></a>AC0521 "Camera detected as dirty or obstructed"

- **What happened:** The camera sees almost nothing: a dirty lens or something in front of it. More: [AI checks](ai_checks.md).
- **Do:** Clean the lens and take away what is in front of it. Close the message, then press Resume.
- **What the printer does:** The print waits, as if paused. It has heated nothing so far.
- **Still hot:** what was hot before.

### <a name="522"></a>0522

- **What happened:** You wanted to leave out the last object of the print.
- **Do:** Stop the print instead.
- **What the printer does:** The object is not left out, and the print goes on.
- **Still hot:** everything, as the print needs it.

### <a name="526"></a>TF0526 "Model fan speed detected to be too low"

- **What happened:** The fan that cools the part should run and has stood still for 10 s.
- **Do:** Check the fan at the head for filament and a loose plug. Without it bridges and overhangs get worse.
- **What the printer does:** Only the message. The print goes on.
- **Still hot:** everything, as the print needs it.

### <a name="528"></a>FO0528 "Printer seems to be printing without extruding"

- **What happened:** The extruder has turned for about 40 seconds, and the measuring wheel of the CFS did not move. A box that no longer answers counts too. In the first layer: the file never ordered the filament.
- **Do:**
  1. Look whether filament comes out of the nozzle.
  2. Check the tube and the filament in the CFS, and whether the screen still shows the box.
  3. Press Resume.
  4. If the head was empty from the start, cancel the print, load the filament on the screen and start again.
- **Do not:** press Resume before you know why no filament came.
- **What the printer does:** The print pauses. The head parks, and its position is kept.
  - **This comes only once in a print:** after Resume the printer does not look again.
- **Still hot:** bed and chamber, until you resume or stop. The nozzle goes to 140 °C.

### <a name="3000"></a>XS3000 "System error, try restarting"

- **What happened:** Klipper ended or restarted while the printer was running.
- **Do:**
  1. Wait until the printer is ready again.
  2. If it does not get ready, switch it off and on.
  3. The end of `klippy.log` has the reason.
- **What the printer does:** Heaters and motors go off, and the print is lost.
- **Still hot:** nothing.

### <a name="3001"></a>XS3001 "System error, try restarting"

- **What happened:** Klipper stopped, and its message cannot be read. `klippy.log` has it behind `Transition to shutdown state:`.
- **Do:** Switch the printer off and on. If it comes back, look up the sentence from the log: [what it means when Klipper stops](#klipper-stops).
- **What the printer does:** Klipper stops: heaters and motors off, and the print with it. After switching off and on the printer asks whether to go on, if the print was higher than 1 mm.
- **Still hot:** nothing.

### <a name="3002"></a>XS3002 "System error, try restarting"

- **What happened:** Klipper does not start, for a reason that has no number. Mostly it is a mistake in the configuration. In `klippy.log` it can be [key26](#2026), [key27](#2027), [key28](#2028), [key75](#2075), [key76](#2076), [key164](#2164), [key213](#2213), [key214](#2214), [key216](#2216), [key276](#2276), [key277](#2277), [key278](#2278), [key279](#2279), [key284](#2284).
- **Do:**
  1. Undo the last change in the configuration files.
  2. Switch the printer off and on.
  3. Look up the sentence at the end of `klippy.log`: [what it means when Klipper does not start](#klipper-does-not-start).
- **What the printer does:** Klipper does not start. Nothing moves and nothing heats.
- **Still hot:** nothing.

## Messages without a number

Klipper has messages without a number. They stand in `klippy.log` and in the console of a web page. Here `..` is a name or a
value. A message that has no number and is not here comes from a module that the configuration of the K2 Plus does not load.

### Klipper does not start

The screen shows 3002 for each of them. Nearly all come from an edit of the configuration files. **Unless the table says otherwise:** Undo the last change in the configuration files. Then switch the printer off and on.

| Message | What happened | What to do |
|---|---|---|
| `Unable to open config file ..`<br>`Include file '..' does not exist` | A configuration file is missing, or an `[include]` names one that is not there. | Put the file back, or take the `[include]` out. |
| `Recursive include of config file '..'` | A file includes itself, directly or through another one. |  |
| `Choice '..' for option '..' in section '..' is not a valid choice`<br>`Option '..' in section '..' must have .. elements`<br>`Option '..' in section '..' is not a valid literal` | A value cannot be used there. The third one is a `variable_` of a macro: a text needs quotes, `'"text"'`. | Correct the value that the message names. |
| `Invalid literal for int with base 10 or 16: '..'` | A number in `[auto_addr]` cannot be read. The screen shows 2282, this line is only in the log. | Correct the number. |
| `Unable to load module '..'` | The module exists, but not in this form: a section has a name behind the module, as in `[fan_generic NAME]`, or lacks one. | Correct the head of the section. |
| `Source contains parsing errors: '..'` | A line of the file cannot be read. The message names the file and the line. | Correct the line. Each has the form `option: value`. |
| `Error loading kinematics '..'` | `kinematics` in `[printer]` names something that is not there. Or a motor section has an error: the lines above it name it, for example [key76](#2076). | It is `corexy` on this printer. |
| `Cannot load config '..'` | Klipper's own list of temperature sensors is missing or damaged. | Put `temperature_sensors.cfg` back from the firmware. |
| `Unknown heater '..'`<br>`Unknown temperature sensor '..'` | A section names a heater that is not configured, or a `sensor_type` that does not exist. | Correct the name. |
| `Heater .. already registered`<br>`G-Code sensor id .. already registered`<br>`Duplicate chip name '..'`<br>`Can't setup multi_pin .. twice`<br>`G-Code move transform already specified` | Two sections claim the same name. The last one: two modules want to change the moves, as `[bed_mesh]` does. | Take one of the two out. |
| `Unknown pin chip name '..'`<br>`Unknown chip name '..'`<br>`Invalid pin description '..'`<br>`Invalid pin alias '..'` | A pin is written wrongly, or names a board that is not configured. | Write `board:PA1`, with `!` in front if it is inverted and `^` for a pull-up. |
| `pin .. used multiple times in config`<br>`Shared pin .. must have same polarity`<br>`pin .. is an alias for ..`<br>`pin .. is reserved for ..`<br>`Pin .. reserved for .. - can't reserve for ..`<br>`Alias .. mapped to .. - can't alias to ..` | Two sections use the same pin, or a pin that the board needs itself. | Take one of the two out. |
| `Stepper dir pin must be on same mcu as step pin`<br>`button pins must be on same mcu`<br>`Pin .. must be on mcu ..` | Pins that belong together are on different boards. | Take them from the same board. |
| `Probe virtual endstop only useful as endstop pin`<br>`Can not pullup/invert probe virtual endstop` | `probe:z_virtual_endstop` stands somewhere else than in `endstop_pin`, or has `^` or `!` in front. |  |
| `full_steps_per_rotation invalid in section '..'`<br>`position_endstop in section '..' must be between position_min and position_max`<br>`Invalid homing_positive_dir / position_endstop in '..'` | Values of a motor section do not go together: the steps of a rotation are a multiple of 4, and the end stop lies inside the range, on the side to which the axis homes. |  |
| `bed_mesh: malformed '..' value: ..`<br>`Option '..' in section bed_mesh must have a minimum of ..`<br>`Option '..' in section bed_mesh must have a maximum of ..`<br>`bed_mesh: probe_count must be odd for round beds`<br>`bed_mesh: invalid min/max points` | A value in `[bed_mesh]` cannot be used. The last one: `mesh_max` is not larger than `mesh_min`. |  |
| `bed_mesh: Unknown algorithm <..>`<br>`bed_mesh: cannot exceed a probe_count of 6 when using lagrange interpolation. Configured Probe Count: .., ..`<br>`bed_mesh: invalid probe_count option when using bicubic interpolation.  Combination of 3 points on one axis with more than 6 on another is not permitted. Configured Probe Count: .., ..` | `algorithm` and `probe_count` do not go together. With `BED_MESH_CALIBRATE` only that command fails. | Use `bicubic` with at least 4 points in each direction. |
| `bed_mesh: Existing faulty_region_.. .. overlaps added faulty_region_.. ..`<br>`bed_mesh: Added faulty_region_.. .. overlaps existing faulty_region_.. ..`<br>`bed_mesh: Unable to generate coordinates for faulty region at index: ..` | Two `faulty_region` areas overlap, or one leaves no place beside it to measure. | Make the areas smaller. |
| `.. steps per detent not supported` | A turning knob has 2 or 4 steps for each click, nothing else. |  |
| `Invalid lis2dw axes_map parameter` | `axes_map` of the vibration sensor needs three of `x`, `y`, `z`, each with or without `-`. |  |
| `the bus of box is not configured, it is the name of serial_485, such as [serial_485 serial485] and bus: serial485` | `bus` is missing in `[box]`. | Set `bus: serial485`. |
| `Tn_extrude_percent[..] and Tn_extrude_velocity[..] mismatch.` | The two lists in `[box]` have different lengths. |  |
| `Unable to connect serial_485` | The port of the RS485 bus could not be opened for 50 seconds: another program holds it, or it is not there. | Switch the printer off and on. If it stays, stop the other program. |
| `MCU Protocol error` | A board has firmware that does not fit this Klipper. The message lists the versions. | Install Creality's firmware again: it writes the boards at the next start. |
| `Internal error during connect: ..` | An error in the code of a module, mostly of one you added. The lines above it in the log name file and line. | Take the module out. |

### Klipper stops

The screen shows 2001. Heaters and motors are off, and the print stops. After switching off and on the printer offers to go on with it, if it was higher than 1 mm. **Unless the table says otherwise:** Switch the printer off and on. If it comes back, keep `klippy.log`: the lines above the message have the details.

| Message | What happened | What to do |
|---|---|---|
| `Shutdown due to webhooks request` | Another program asked for an emergency stop, for example the stop button of a web page. | Switch the printer off and on. |
| `MCU '..' spontaneous restart` | The board restarted by itself: its power failed for a moment, or its program hung. | Switch the printer off and on. If it comes back, check the board's cable. |
| `Exception in flush_handler`<br>`Internal error in stepcompress`<br>`Internal error in MCU '..' stepcompress` | Klipper worked out steps that it cannot send. While a command runs, the screen shows 2060 instead. |  |
| `Internal error during ready callback: ..`<br>`Unhandled exception during run` | An error in the code of a module, mostly of one you added. | Take the module out. |
| `Internal Error on WebRequest: ..`<br>`数据长度 .. 字节不足，结构体需要 .. 字节`<br>`union 数据不足: .. < ..` | A question of another program ran into an error in Klipper's code. The message names the question. The two Chinese lines, "data too short", come from `[motor_control]`: a motor answered with fewer bytes than its fault report has. |  |

### A board stops

The main board (`MCU 'mcu'`), the board in the head (`MCU 'nozzle_mcu'`) or a small program on the printer's own computer (`MCU 'rpi'`) has stopped and says why. The screen shows XS2000 for each of these sentences, `klippy.log` has the sentence behind `shutdown:`. The board switches its heaters and motors off, Klipper does the same with the other boards, and nothing starts again by itself: OK and Retry change nothing. All of this is read in the programs of board, Klipper and screen. None was seen on a printer. **Unless the table says otherwise:** Switch the printer off and on. If it was printing, it asks whether to go on.

| Message | What happened | What to do |
|---|---|---|
| `Not a valid ADC pin` | At the start: a temperature sensor in the configuration is on a pin that cannot measure a voltage. | Correct `sensor_pin` in the section you changed last. |
| `The stepper number is more than USR_EXTRAS_Z_ALIGN_STEPPER_NUM`<br>`The fan number is more than USR_EXTRAS_FAN_MAX` | At the start: `endstop_pin_z` in `[z_align]` has more than four pins, or `fan0_pin` in `[fan_feedback]` more than five. | Take the surplus ones out. |
| `query_z_align speed and distance are invalid`<br>`query_finetuning speed and distance are invalid` | The bed was to be levelled at its lower stop with a speed, a distance or a filter of 0. | Put Creality's values back into `[z_align]`. |
| `alloc_chunk failed`<br>`alloc_chunks failed` | At the start: the configuration gives this board more parts than fit into its memory. | Take out the sections you added, or put their pins on the other board. |
| `Can not set soft pwm cycle ticks while updates pending` | A macro changed the `CYCLE_TIME` of a pin while an earlier value for this pin was still waiting. | Leave `CYCLE_TIME` out of `SET_PIN`. |
| `Command parser error`<br>`Invalid command`<br>`Invalid oid type` | The board got a command it cannot use. Either it had restarted by itself a moment before and forgotten its settings, or a message was damaged on the cable and its check sum did not show it. | Switch the printer off and on. If it comes back, check the cable and the plugs of that board. The one of the head bends with every move. |
| `sentinel timer called` | The program of the board hung for about 18 s, or the list of its timed work is damaged. | Switch the printer off and on. If it comes back, the board is faulty. |
| `Can't reset time when stepper active`<br>`Can't add signal that is already active`<br>`Move queue overflow` | Klipper gave a motor a new start or a new end stop before its last move was over, or sent more moves than the board can hold. That is an error in Klipper or in a module you added. No part is broken. | Switch the printer off and on. Take out the module that you added last. |
| `Can't assign oid`<br>`oids already allocated`<br>`Already finalized`<br>`Invalid move request size`<br>`config_reset only available when shutdown`<br>`Shutdown cleared when not shutdown` | The board was to be set up a second time without a restart in between. This Klipper never asks for that, so another program talks to the board, or a message was damaged. | Stop the other program, for example `console.py`. Then switch the printer off and on. |
| `Invalid count parameter`<br>`Message encode error`<br>`Invalid spi config`<br>`Invalid thermocouple chip type`<br>`Max of 8 buttons`<br>`Set button past maximum button count`<br>`Invalid buttons retransmit count`<br>`args[1] is invalid`<br>`data is too long`<br>`tmcuart data too large`<br>`not an output pin`<br>`Not an input pin`<br>`gpio initialize fail` | The board refuses a value that this Klipper never sends. Only a module that you added, a changed firmware of the board or a damaged message can bring it. | Take out the module that you added last. Without one, switch the printer off and on and check the board's cable. |
| `Thermocouple reader fault` | A thermocouple reads outside its limits, or its chip reports a fault. The K2 Plus has none, so it is one you added. | Check its plug, its cable and `min_temp` and `max_temp` in its section. |
| `Unable to open i2c device`<br>`Unable to read i2c device`<br>`Unable write i2c device`<br>`Too many i2c devices`<br>`I2C NACK`<br>`I2C START NACK`<br>`I2C START READ NACK`<br>`I2C Timeout` | Only behind `MCU 'rpi'`: the memory chip in which the printer notes its place for a power cut does not answer. One such moment stops the whole print. | Switch the printer off and on. If it comes back, switch "resume after a power cut" off: a print then does not use the chip. |
| `watchdog initialize fail` | The part of the chip that restarts a hanging board does not start. The board stops before it can send this sentence, so what you see is a board that does not answer: `key343` or `key344`. | The board needs a repair. |

### A command fails

The screen shows nothing. The console gets a line with `!!`, and a print ends. **Unless the table says otherwise:** Correct the command, the macro or the file.

| Message | What happened | What to do |
|---|---|---|
| `Must home axis first` | An axis was to move before it was homed. | Home first: `G28`. |
| `Homing failed due to printer shutdown`<br>`Command failed due to shutdown` | Klipper stopped while the command ran. | Look at the error before it. |
| `Command failed due to gcode cancel request` | The print was cancelled. | Nothing. |
| `Extrude only move too long`<br>`Extrude only move too long (..mm vs ..mm)` | The extruder was to push or pull more than `max_extrude_only_distance` in one move. | Split it into shorter moves. |
| `Extrude when no extruder present`<br>`Extruder not configured`<br>`'..' is not a valid extruder.`<br>`Active extruder does not have a stepper`<br>`Unable to infer active extruder stepper` | The configuration has no `[extruder]`, or the command names one that does not exist. |  |
| `Rotation distance can not be zero` | `SET_EXTRUDER_ROTATION_DISTANCE` was called with 0. |  |
| `G2/G3 does not support relative move mode`<br>`G2/G3 does not support R moves`<br>`G2/G3 requires IJ, IK or JK parameters` | The file has an arc in a form that Klipper does not know: after `G91`, with a radius, or without a centre. | Switch arcs off in the slicer. |
| `Machine does not support G20 (inches) command` | The file is in inches. | Slice it in millimetres. |
| `Unknown gcode_macro variable '..'`<br>`Unable to parse '..' as a literal` | `SET_GCODE_VARIABLE` names a variable that the macro does not have, or a text without quotes. | Write a text as `VALUE='"text"'`. |
| `Unknown sensor '..'`<br>`Error on 'TEMPERATURE_WAIT': missing MINIMUM or MAXIMUM.` | `TEMPERATURE_WAIT` names no sensor of this printer, or has no limit. |  |
| `Requested min speed (..) is greater than max speed (..)`<br>`Requested min speed (..) out of range (0.0 : 1.0)`<br>`Requested max speed (..) out of range (0.0 : 1.0)` | The speeds in `SET_TEMPERATURE_FAN_TARGET` go from 0 to 1, the smaller one first. |  |
| `Invalid pin value` | `SET_PIN` for a pin that is only on or off needs 0 or the pin's `scale`, normally 1. |  |
| `SD busy`<br>`SDCARD_RESET_FILE cannot be run from the sdcard` | A print is running, and the command would change its file. If nothing prints: the print before stood at 0 %, because its name has an apostrophe in it, or one of its flush volumes a decimal point. | Wait, or cancel the print. If nothing prints, switch the printer off and on. |
| `SD write not supported` | `M28`, `M29` and `M30` write or delete files and are switched off. | Use the web page. |
| `Unable to get file list` | The folder with the print files cannot be read. | Check the storage: `df -h /mnt/UDISK`. |
| `Already in a manual Z probe. Use ABORT to abort it.` | A measurement by hand was started and not ended. | `ABORT` or `ACCEPT`. |
| `Probe samples exceed samples_tolerance` | Measurements at one place differ by more than `samples_tolerance`. | Clean nozzle and plate, then measure again. |
| `Toolhead moved during probe activate_gcode script`<br>`Toolhead moved during probe deactivate_gcode script` | The G-code in `activate_gcode` or `deactivate_gcode` moves the head. | Take the move out. |
| `bed_mesh: invalid position list size, generated count: .., probed count: ..`<br>`bed_mesh: point mismatch, orig = (.., ..), probed = (.., ..)`<br>`bed_mesh: Invalid y-axis table length`<br>`bed_mesh: incorrect number of points sampled on X`<br>`bed_mesh: invalid x-axis table length`<br>`bed_mesh: Error finding x control points`<br>`bed_mesh: Error finding y control points` | The measured points are not the grid that was asked for. This is no fault of the bed. | Restart and level again. |
| `bed_mesh: ERROR, fade_target lies outside of mesh z range`<br>`bed_mesh:  Mesh extends outside of the fade range, please see the fade_start and fade_end options inexample-extras.cfg. fade distance: .. mesh min: ..mesh max: ..` | The bed is more uneven than `fade_end` allows, or `fade_target` is no height of the mesh. | Level again. If it comes back, correct the values in `[bed_mesh]`. |
| `bed_mesh: Slice distance is negative or greater than entire move length`<br>`Mesh Leveling: Error splitting move` | An error in Klipper's code while it bends a move to the mesh. | Switch the printer off and on. Keep `klippy.log`. |
| `Parameter '..' must have a minimum of ..`<br>`Parameter '..' must have a maximum of ..`<br>`Unable to parse parameter '..'`<br>`Value for parameter '..' must be specified`<br>`Value for parameter 'PROFILE' must be specified` | A value of a `BED_MESH_` command is missing or cannot be used. |  |
| `错误: 由于已修改调平路径方式由S型, 改为螺旋线型, 故[bed_mesh] probe_count: x, y中, 必须x=y, x与y必须是奇数。` | "The levelling path is a spiral now, so x and y of `probe_count` have to be equal and odd." | Set `probe_count` to `9, 9`, for example. |
| `TEST_PRES_AMPLITUDE TIMEOUT` | The test of the sensors in the nozzle got no values. The message is only in the log, and the test counts as failed. | Check the cable of the head. |
| `Unsupported axis '..'`<br>`Invalid NAME parameter`<br>`Invalid POINT parameter, must be 'x,y,z'`<br>`Invalid POINT parameter, must be 'x,y,z' where x, y and z are valid floating point numbers` | A value of a vibration test cannot be used. |  |
| `..-axis accelerometer measured no data`<br>`Failed to set LIS2DW register [..] to ..: got ... This is generally indicative of connection problems (e.g. faulty wiring) or a faulty lis2dw chip.`<br>`Invalid lis2dw id (got .. vs ..).`<br>`Unable to query lis2dw fifo` | The vibration sensor in the head does not answer, or answers nonsense. | Check the cable of the head. If it stays, the sensor is broken. |
| `Failed to import numpy module, make sure it was installed via ~/klippy-env/bin/pip install (refer to https://github.com/Klipper3d/klipper/blob/master/docs/Measuring_Resonances.md for more details).` | The Python library for the vibration test is missing in the system. | Creality's firmware has it: install it again. |
| `Error in coordinate descent: ..` | The calibration of a delta printer failed. The K2 Plus never gets there. |  |
| `Unable to obtain '..' response` | A board did not answer a question, also not when it was repeated. | Try again. If it stays, check the board's cable. |
| `There is no current object to cancel` | `EXCLUDE_OBJECT CURRENT=1` came while no object was being printed. | Name the object. |
| `SAVE_CONFIG section '..' option '..' conflicts with included value`<br>`Unable to parse existing config on SAVE_CONFIG`<br>`Unable to write config file during SAVE_CONFIG` | `SAVE_CONFIG` could not store its values: the option stands in an included file too, or a file cannot be read or written. | Take the option out of the included file. Check that storage is left. |
| `.. motor ID:.. setting failed, target value:.. and read return result value:.. are not equal`<br>`.. motor ID:.. setting failed, Read null value, resending parameters for re verification`<br>`e motor ID:.. setting failed, target value:.. and read return result value:.. are not equal`<br>`e motor ID:.. setting failed, Read null value, resending parameters for re verification` | A motor did not take a value at start, or did not answer. Klipper tries three times. The letter is the axis. | Nothing, if no number follows. |

### Another program gets the answer

Only a program that talks to Klipper over its socket meets these. **Unless the table says otherwise:** Correct that program.

| Message | What happened | What to do |
|---|---|---|
| `Not a top-level dictionary` | A request is not a JSON object. It gets no answer, the line is only in the log. |  |
| `Multiple calls to send not allowed` | A module answers the same request twice. |  |
| `Path already registered to an endpoint` | Two modules register the same request. |  |

## Self-check

The first start and the page for calibration run these checks one after the other. A check that failed gets a red cross. The page
names no reason: **look for a number on the screen or in `klippy.log` first.** The log of `display-server` has `start singlecheck` and the
number of the check.

| Number | Check | A cross means |
|---|---|---|
| 0 | Nozzle heating | there is no cross: the check waits until the nozzle is 10 °C warmer, without a limit. Mostly [2564](#2564) comes before. After five minutes switch the printer off and check the cables of the nozzle |
| 1 | Heated-bed heating | there is no cross: the check waits until the bed is 5 °C warmer, without a limit. Mostly [2565](#2565) comes before. After five minutes switch the printer off and check the cables of the bed |
| 2 | Hotend cooling fan | the fan did not turn 5 s after the start. Look for something in the fan, then check its cable |
| 3 | Model fan | the same for the fan that cools the print |
| 4 | Cutter calibration | the command failed, with a number of its own: [cutter calibration](#cutter-calibration) |
| 5 | Input shaping | the command failed: [vibration measurement](#vibration-measurement) |
| 6 | Auto leveling, in the first start Z offset calibration | the command failed: [homing and levelling](#homing-moves-and-bed-levelling) |
| 7 | Belt tension | the command failed: [belt tension](#belt-tension) |

## Joining a Wi-Fi network

`wifi-server` writes the result into its log as `wifi connect response;  cur =` and a number.

| Number | On the screen | Meaning |
|---|---|---|
| 0 | "Connection failed" | the network could not be joined. A password has 8 to 63 characters, a name at most 32 |
| 1 | | joined, and the printer has an address |
| 2 | | it tries |
| 3 | "Incorrect password" | |
| 4 | "Connection timeout" | no program sends it |
| 5 | "Can't find the hotspot" | the network is not in range, or hides its name |
| 6 | nothing | the network refused the printer. Look into the router: a list of allowed devices, or too many of them |

## Numbers this printer never shows

Creality's files name these numbers too, but a K2 Plus with firmware `1.1.8.0` does not send them.

Klipper knows these numbers, but the firmware of the motor boards never sends them:

| Number | On the screen |
|---|---|
| 2782, 2787 | "Step-servo hardware abnormal" |
| 2783, 2785 | "Abnormal resistance in the movement direction" |
| 2790, 2791, 2792, 2793, 2794 | "Motor identification error detected. The motor wire may be connected improperly or damaged" |

2795: no sentence.

Klipper has a message for these, but nothing in `1.1.8.0` with the configuration of the K2 Plus gets there:

| Number | On the screen |
|---|---|
| 2516 | "Hotbed thermistor short circuit" |

2004, 2025, 2058, 2255, 2281, 2283, 2288, 2290, 2293, 2303, 2307, 2310, 2347, 2558, 2764, 2765, 2769, 2803: no sentence.

Klipper looks for a sentence that the printer's Python words in another way. The screen shows 3002 instead, and `klippy.log` says `Source contains parsing errors`: 2337.

The boards of a K2 Plus carry a late command out and go on, where others stop. They only write "Timer too close" into `klippy.log`: look for it when a print has shifted layers. Then stop extra programs on the printer, and print from its own storage: 2090.

For "Missed scheduling of next" the screen shows 2355 instead: 2091.

A message from a board was longer than it said. The part of Klipper that reads from this board then ends without a word, and the screen shows 110 or 111 for a lost board: 2117.

They belong to a board of its own for bed or levelling, which the K2 Plus does not have:

| Number | On the screen |
|---|---|
| 112, 2562 | "Hotbed Connection Abnormal" |

2345: no sentence.

When a board holds another configuration than the one just read, Klipper resets that board by itself and is ready about 20 seconds later. When that does not help, 2301 comes. The program never gets to these two: 2295, 2296.

The printer refuses a print file whose path is far too long. Linux itself opens no path of that length, so no file on the printer or on a stick gets there:

| Number | On the screen |
|---|---|
| 102 | "File exception, please retry" |

They come from Klipper's part for another vibration sensor. The faults of the sensor in a K2 Plus have no number: the measurement fails, and the sentence is in the console and in `klippy.log`: 2065, 2118, 2119.

Klipper knows these answers of a CFS, but no box with the firmware of `1.1.8.0` gives them:

| Number | On the screen |
|---|---|
| 2850 | "Retract issue, other filaments may be inserted into the CFS hub" |
| 2857 | "CFS feeding motor overload" |

The printer looks at the fan of the main board on other models only, not on a K2 Plus:

| Number | On the screen |
|---|---|
| 502 | "Mainboard fan exception" |

The program can switch the chamber camera off when the chamber gets too hot, but the configuration of the K2 Plus does not say at what temperature, so the camera stays on. The message for a camera that does not start comes only after such a switch-off. So a camera that is missing or broken brings no message at all:

| Number | On the screen |
|---|---|
| 509 | "Chamber temp too high, camera off. It'll auto-on when temp normalizes." |
| 510 | "Cavity camera failed to start, try restarting." |

The printer looks for its nozzle camera on other models only, not on a K2 Plus:

| Number | On the screen |
|---|---|
| 529 | "Nozzle camera failed to start, try restarting." |

They need a laser, which the K2 Plus does not have:

| Number | On the screen |
|---|---|
| 103 | "Detected a issue with the print quality of the first layer,printing has been paused" |
| 503 | "Detected a issue with the print quality of the first layer" |
| 507 | "AI LiDAR alignment failure" |

525: no sentence.

The programs could check for these with camera or levelling sensor, but on a K2 Plus nothing starts the checks:

| Number | On the screen |
|---|---|
| 117 | "A model warping issue has been detected, printing has been paused" |
| 523 | "A model warping issue has been detected" |
| 530 | "The leveling sensor data abnormal, printing plate detection failed." |

118, 524: no sentence.

The screen has a sentence for them:

| Number | On the screen |
|---|---|
| 113 | **BS0113** "Current storage space usage has reached &lt;used>G/&lt;all>G(&lt;percent>%), please clean up in time" |
| 120 | **CA0120** "Belt tension abnormal. Please rerun the Input Shaping before using the printer" |
| 125 | **XD0125** "The current version doesn't support T command desassembled G-code files. Please upgrade the firmware." |
| 501 | **TF0501** "Heat break fan speed detected to be too low" |
| 505 | **AL0505** "AI LiDAR anomaly" |
| 506 | **AL0506** "AI LiDAR calibration failure" |
| 513 | **AC0513** "Auto PA calibration image anomaly, printing with default values" |
| 514 | **AC0514** "Auto PA calibration failed, printing with default values" |
| 515 | **AC0515** "Flow ratio calibration image anomaly, printing with default values" |
| 516 | **AC0516** "Flow ratio calibration failed, printing with default values" |
| 517 | **AC0517** "Auto PA calibration failed, printing with default values." |
| 527 | **AC0527** "Detected waste chute is block." |
| 2095 | **CX2095** "Please home in before moving the axes" |
| 2566 | **CX2566** "X-axis motor drive abnormality" |
| 2567 | **CY2567** "Y-axis motor drive abnormality" |
| 2568 | **CZ2568** "Z-axis motor drive abnormality" |
| 2588 | **CZ2588** "Z Offset Exceeds Limit" |
| 2710 | **CA2710** "Belt tension module abnormal" |
| 2711 | **CA2711** "Auto belt tension failure" |
| 2832 | **FR2832** "Retract issue, check for filament or spool jams. Click "Retry" after resolving." |
| 2833 | **FR2833** "Feed issue, check for filament or spool jams. Click "Retry" after resolving" |

Klipper modules for other levelling sensors raise them (`prtouch_v1`, `prtouch_v2`). The K2 Plus uses `prtouch_v3`:

| Number | On the screen |
|---|---|
| 2520, 2523, 2524, 2526, 2527, 2529, 2533, 2537 | **CL2537** "The leveling sensor may have an external disturbance, please try again after resolving" |
| 2521, 2522, 2532 | **CL2536** "The leveling sensor may encounter hardware failure" |

2555: no sentence.

They stand in Creality's list of error classes, `/etc/sysConfig/defData/error_code_map.json`: 2242, 2506, 2507, 2525, 2528, 2530, 2531, 2534, 2535.

## When an error comes back

Some errors stay away after you close them until the printer has something to do:

| On the screen | Comes back when |
|---|---|
| 109 | the nozzle heats or the print resumes |
| 2509, 2515 | the nozzle heats |
| 2511 | the chamber heats |
| 110, 111, 2000, 2001, 2060, 2092 to 2094, 2294, 2353 to 2355, 2564, 2571, 2798, 3000 to 3002 | anything is started |

**After OK on one of these the printer does not show the next error, whichever it is.** Only 110, 111, 2353 and 2354 do not do this. A
print can then stand still without a message: the end of `klippy.log` has the error. Switch the printer off and on before the next print.

**The same CFS error twice** is shown once. The log then has a line `the same err, last_err`.

## For your own tools

[`error_keys.json`](error_keys.json) has all of this as data, and for each error the lines that raise it and a recorded run where there is one.
`python3 tools/error_keys_page.py` compares it with the source and with your copy of the firmware. `--write` makes this page from it.
The screen's own texts are in
[dialogs.md](../notes/protocol/display_server/dialogs.md).
