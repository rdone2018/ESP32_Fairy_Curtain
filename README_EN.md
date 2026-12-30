# ESP32 Fairy Curtain

[Česky](README.md) | **English**

Clock, nearby aircraft, weather forecast and precipitation radar on a **"Hello Fairy" Christmas LED curtain**
(20 strings × 20 RGB LEDs, 2 × 2 m, e.g. *Smart LED curtain lights* from Action).
The ESP32-S3 is **not wired** to the curtain: it talks to the original controller over Bluetooth LE,
just like the Hello Fairy app, and sends it complete 20 × 20 pictures.
Data sources (adsb.fi, ČHMÚ, RainViewer, Open-Meteo), WiFi setup and the web interface come from
the [LED_Matrix_Panel](https://github.com/petus/LED_Matrix_Panel) project.

## Changes from the original

This version ([rdone2018/ESP32_Fairy_Curtain](https://github.com/rdone2018/ESP32_Fairy_Curtain)) is based on
[petus/ESP32_Fairy_Curtain](https://github.com/petus/ESP32_Fairy_Curtain). It adds:

| Change | What it does |
|--------|--------------|
| **Switching curtains** | With more curtains in range, the **Curtain → Curtains found** card lists them all with signal strength; **Search for curtains** scans without dropping the link, **Switch** moves the control to another curtain. Serial Monitor keys `s` (scan) and `n` (next curtain). API `POST /api/curtain/scan` and `/api/curtain/select`. |
| **Deleting Christmas motifs** | Motifs from the Christmas library can be deleted (they are hidden, the pixel art stays in the firmware). **Restore deleted motifs** brings them back. The last remaining motif cannot be deleted. |
| **Editing Christmas motifs directly** | "Edit" opens a Christmas motif in the editor and "Save" overwrites it (no copy in My motifs). Edited motifs show ✎, the **Original** button puts the original picture back. "PF <year>" is drawn live, so only a copy of it can be edited. |
| **Lite build for the classic ESP32** | On a classic ESP32 (e.g. ESP32-WROOM-32, 4 MB) the firmware builds itself as lite: motifs, editor and clock (NTP), no aircraft, weather or radar – nothing over HTTPS, so the RAM is enough. The web page hides those parts. Board settings are in [Building it yourself](#building-it-yourself-arduino-ide). |
| **Custom NTP server** | *System → Device → NTP server*: name or IP address of your own time server (e.g. the router, on a network that blocks public NTP). Used right after saving; pool.ntp.org and time.google.com stay as fall-back. Empty = public servers only. |
| **Date format** | *Clock & weather → Clock → Date format*: the date under the time as 8.12, 8.12., 08.12, 08:12, 08/12, 12/08 (MM/DD) or 08-12. A year does not fit into 20 points. |
| **Curtain on / off** | *Status → On the curtain → Turn off curtain*: switches the curtain off in every mode; the same button switches it on again (*Turn on curtain*) and resends the picture. The test picture and the editor preview still show while it is off. Not saved: after a restart the curtain is on. API: `POST /api/power` `{"on": true\|false}`, state in `/api/status` as `off`. |
| **Music mode** | *Status → On the curtain → Music 1 / 2 / 3 / 4* (beside *Turn off curtain*): the curtain switches to its own music mode 1–4 (the four microphone modes of the official app) and reacts to sound through its microphone; automatic colours, microphone gain 1–100 with the slider *System → Music mode → Microphone gain* (default 80, applied after saving, `musicGain` in `/api/config`), brightness as set. The chosen button is highlighted; another button switches the mode, clicking the chosen one again turns music mode off and sends the picture again. No pictures are sent meanwhile. Works with parallel control too. Not saved: off after a restart. Command `AA 03 09 03 …` after [hello_fairy_ble](https://github.com/nzrutman/hello_fairy_ble) (PROTOCOL_CURTAIN.md). API: `POST /api/music` `{"mode": 0..4}` (0 = off; `{"on": true}` = mode `FAIRY_MUSIC_MODE`), state in `/api/status` as `music` (mode number, 0 = off). |
| **Parallel control of several curtains** | *Curtain → Curtains found → + Group* adds a curtain to the group (6 at most); *− Group*, or *Remove* in the **Parallel control** card, takes it out. While at least one curtain is in the group the ESP32 keeps no permanent link but goes round the curtains: it connects to the first one, sends power on/off, the picture or the brightness (only what changed), disconnects and goes on with the next one. So all of them show the same picture, about 5–8 s apart per curtain. Adding the first curtain to the group also puts the curtain controlled so far into it. Curtains not found are looked for again every 30 s; unreachable ones wait 2, 4 … 60 s. The card shows the state of each one (up to date / waiting / error). An empty group = the original behaviour with one curtain. API: `POST /api/curtain/group` `{"addr": "…", "add": true\|false}`, the list in the settings as `fairyGroup`, state in `/api/status` → `curtain.group`. |
| **Motif movement** (from petus 0.1.5) | *Motifs*: under every motif (custom ones too) choose a movement – scrolling left / right / up / down, blinking, twinkle, snowfall, drawing line by line – and a speed. Scrolling and blinking are done by the curtain itself (one short command, no new upload), the rest is sent step by step by the ESP32. Works with parallel control too, but the drawn effects are slow there (every step = a connection to every curtain). |
| **Motif selection** (from petus 0.1.5) | *Motifs → Playback*: a tick box for every Christmas and custom motif, whether it is shown. The Motif mode and the screen rotation go through the ticked ones only; *Select all* / *Select none*. Ticking switches the rotation on, *Show* switches it off and keeps one motif. A new custom motif is ticked at once. |
| **Faster redrawing** (from petus 0.1.5) | *Curtain → Redrawing*: **fastest** sends only the points that changed (no clearing; a whole picture after connecting, power on, the regular refresh and use of the IR remote), **fast** clears and sends only the lit points, going on as soon as the curtain answers, **slow** is the original way of the official app (about 3.2 s). If wrong points appear, choose a slower mode. If the link is lost right after a fast upload, the ESP32 switches to the slow one by itself. |
| **MQTT and Home Assistant** | *System → MQTT server*: connects to an MQTT server; switching on / off, music modes, screen modes, curtains, motifs and the settings can be controlled and read from home automation, in Home Assistant they appear by themselves. Topics in [MQTT](#mqtt). |

The ready-made files in [Releases](https://github.com/petus/ESP32_Fairy_Curtain/releases) are from the original and do not
include these changes: build the firmware yourself (see [Building it yourself](#building-it-yourself-arduino-ide)).

![Screen preview](docs/preview.png)

## What it shows

| Screen | On the curtain |
|--------|----------------|
| Clock | HH:MM in large digits, date below (optional, selectable format), selectable colours |
| Aircraft | plane icon rotated to its heading (north up), colour by altitude: red < 1 km, orange, yellow, green, cyan > 9 km |
| Weather | icon (sun, moon, clouds, rain, snow, thunderstorm, fog) and temperature coloured by value |
| Radar | 20 × 20 crop around your location (about 120 × 120 km) in ČHMÚ colours, white dot = you, pink = Czech border. ČHMÚ for the Czech Republic, RainViewer for the rest of the world. **Boards with PSRAM only.** |
| Motif | Christmas motif from the library (tree, star, comet, snowflake, snowman, bell, advent wreath, gift, candy cane, bauble, gingerbread man, holly, Santa hat, carp, PF with year) or your own from the editor; one fixed, or the ticked ones in turn, with or without movement |
| Setup | blue WiFi + "AP" (setup network), yellow (connecting), green + "OK" (connected) |

![Christmas library](docs/motifs.png)

**Motif editor** (Motifs tab): draw with finger or mouse on a 20 × 20 grid, 9 colours + off + custom hue,
flood fill, colour picker, "Show on the curtain" (60 s) and live preview. Up to 16 custom motifs can be saved
(flash, NVS), edited or deleted. Christmas motifs can be edited directly ("Edit", then "Save"): the edited
picture is stored in flash, the original stays in the firmware and the "Original" button puts it back
("Save as new" keeps the original and adds a copy to My motifs). "PF <year>" is drawn live, so only a copy can be edited.
Christmas motifs can be deleted from the library too: they are only hidden (the pixel art stays in the firmware)
and "Restore deleted motifs" brings them back. The last remaining motif cannot be deleted.

Screen modes (automatic / rotation / fixed screen), night mode, viewing direction for aircraft
and the remaining settings work the same as in LED_Matrix_Panel.

**Curtain limitations:** each point can only show a colour (hue), white or off; brightness applies to the whole picture.
Pictures are uploaded over Bluetooth, that's why there are no seconds or smooth custom animations,
and the radar shows only the latest frame.

## Board and firmware upload

| Board | What works |
|---|---|
| [Seeed XIAO ESP32-S3](https://botland.cz/xiao/22878-seeed-xiao-esp32-s3-wifi-bluetooth-seeedstudio-113991114.html) (8 MB flash, 8 MB PSRAM), **recommended** | everything including the radar |
| Seeed XIAO ESP32-S3 Plus (16 MB flash, 8 MB PSRAM) | everything including the radar |
| LaskaKit ESP32-S3-DEVKit (has no PSRAM) | everything except the radar (the Radar option is greyed out on the web page) |
| classic ESP32, e.g. ESP32-WROOM-32 (4 MB flash) | **lite build**: motifs, editor and clock; no aircraft, weather or radar |

Bluetooth takes part of the internal RAM, so the radar needs PSRAM. The classic ESP32 does not have the RAM for Bluetooth,
WiFi and HTTPS at once, so it runs the lite build only (there is no Releases file for it, build it yourself). The ESP32-C3 is not enough.

1. From [Releases](https://github.com/petus/ESP32_Fairy_Curtain/releases) download the `.merged.bin` **for your board**
   (`ESP32_Fairy_Curtain_XIAO-ESP32-S3.merged.bin`, `…_XIAO-ESP32-S3-Plus…`, `…_LaskaKit-ESP32-S3-DEVKit…`).
   A file built for a different flash size will not start.
2. Connect the board: the XIAO through its USB-C, the LaskaKit DEVKit through the USB-C marked **UART**.
3. Flash the file from address 0x0 at [esp32flasher.chiptron.cz](https://esp32flasher.chiptron.cz/), then press RESET.
   If the board does not connect or the upload does not start (more common on the XIAO): hold **BOOT** ("B" on the XIAO),
   briefly press **RESET** ("R") and release BOOT.

## First start

1. The ESP32 creates an open WiFi network **`ESP32-Fairy-Curtain-XXXX`**, the curtain shows a blue WiFi icon and "AP"
   (the curtain must be plugged in and switched on, a phone with the Hello Fairy app must be **disconnected**).
2. Connect with your phone, the page opens by itself (or go to `http://192.168.4.1`), choose your home network on the **WiFi** tab.
3. The curtain shows a green WiFi icon, the page is then at `http://esp32-fairy-curtain.local/`.
4. On the **Curtain** tab run the **Test picture**: a white row at the top and bottom, colours from left
   red → violet. If the picture is rotated or mirrored, fix it in the **Mounting** section.

The first curtain found with the name "Hello Fairy-…" is remembered (the address can be changed or forgotten).
With more curtains in range, the **Curtain → Curtains found** card lists them all (**Search for curtains** scans again without dropping the link) and **Switch** moves the control to another curtain with one click. In the Serial Monitor: `s` scans, `n` switches to the next curtain.
The curtain accepts only one Bluetooth connection: to use the app, turn off
**Control the curtain** and the ESP32 releases the connection.

## Bluetooth and error handling

The connection runs in its own task (`fairy_ble.cpp`); the web server and data downloads never wait for the curtain.

| Situation | What the firmware does |
|-----------|------------------------|
| curtain not found (switched off, phone connected) | new scan after 2, 4, 8 … 60 s |
| connection lost (disconnect, power cut, interference) | detected by disconnect, write error or 3 unanswered status requests (every 20 s); reconnects and resends the **whole** picture |
| picture interrupted halfway | not treated as shown, sent again in full after reconnect |
| small MTU (picture does not fit into packets) | "MTU" error, nothing is sent, retry |
| different model (not 400 LEDs / 20 × 20) | warning on the web page, keeps sending |
| curtain switched to another effect with the remote | picture is resent after a set time (default 15 min, 0 = never) |
| night "off" | power-off command, in the morning power on and send the picture |
| brightness change | only a short command, the picture is not resent |

The **Curtain** tab shows state, address, signal strength, curtain firmware, picture counters and the last error.
Detailed log on the Serial Monitor (115200 Bd, keys `h` help, `t` test, `c` reconnect, `i` info).

WiFi must have power saving (modem sleep) enabled: WiFi and Bluetooth share one radio and ESP-IDF
crashes with sleep disabled and Bluetooth on. That's why `wifi_setup.cpp` calls `WiFi.setSleep(true)`.

## Building it yourself (Arduino IDE)

Tested with these versions:

| What | Version |
|---|---|
| Arduino IDE | 2.x |
| [esp32 by Espressif Systems](https://github.com/espressif/arduino-esp32) (Boards Manager) | **3.3.10** |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) (h2zero) | **2.6.0** (must be 2.x) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) (Benoit Blanchon) | **7.4.3** |
| [PNGdec](https://github.com/bitbank2/PNGdec) (Larry Bank) | **1.1.6** |

**`build_opt.h` must stay in the sketch folder.** The Arduino IDE passes it to the sketch and the libraries. It sets
the PNGdec line buffer for the 680 px wide ČHMÚ image (without it the radar reports `PNG open error 7`) and a smaller Bluetooth stack.
After changing `build_opt.h` delete the build cache, otherwise the libraries are not rebuilt.

Arduino IDE settings in the *Tools* menu (select the board first, then the parameters below it):

| *Tools* item | Seeed XIAO ESP32-S3 | Seeed XIAO ESP32-S3 Plus | LaskaKit ESP32-S3-DEVKit | Classic ESP32 4 MB (lite), e.g. DOIT ESP32 DEVKIT V1 |
|---|---|---|---|---|
| Board | **ESP32S3 Dev Module** | **ESP32S3 Dev Module** | **ESP32S3 Dev Module** | **ESP32 Dev Module** |
| USB CDC On Boot | Disabled | Disabled | Disabled | – |
| CPU Frequency | 240MHz (WiFi) | 240MHz (WiFi) | 240MHz (WiFi) | 240MHz (WiFi/BT) |
| Flash Mode | QIO 80MHz | QIO 80MHz | QIO 80MHz | QIO, Flash Frequency 80MHz |
| Flash Size | **8MB (64Mb)** | **16MB (128Mb)** | **16MB (128Mb)** | **4MB (32Mb)** |
| Partition Scheme | **8M with spiffs (3MB APP/1.5MB SPIFFS)** | **16M Flash (3MB APP/9.9MB FATFS)** | **16M Flash (3MB APP/9.9MB FATFS)** | **Minimal SPIFFS (1.9MB APP with OTA/…)** |
| PSRAM | **OPI PSRAM** | **OPI PSRAM** | **Disabled** (the board has no PSRAM) | Disabled |
| USB Mode | Hardware CDC and JTAG | Hardware CDC and JTAG | Hardware CDC and JTAG | – |
| Upload Mode | UART0 / Hardware CDC | UART0 / Hardware CDC | UART0 / Hardware CDC | – |
| Upload Speed | 921600 | 921600 | 921600 | 921600 |
| Arduino Runs On / Events Run On | Core 1 / Core 1 | Core 1 / Core 1 | Core 1 / Core 1 | Core 1 / Core 1 |
| Core Debug Level | None | None | None | None |
| Erase All Flash Before Sketch Upload | Disabled | Disabled | Disabled | Disabled |

Values in bold must be set; the rest are the defaults. Leave *USB CDC On Boot* **Disabled**; the log goes to both UART and native USB.
Without *OPI PSRAM* the radar on the XIAO reports that the board has no PSRAM. The flash size must match the board:
firmware built for 16 MB does not start on an 8 MB board and keeps restarting (`Detected size(8192k) smaller than the size in the binary image header`).

**Classic ESP32 (lite build):** the **DOIT ESP32 DEVKIT V1** board entry has no *Partition Scheme* menu (fixed 1.2 MB for the program, the firmware
does not fit: `Sketch too big`), so select **ESP32 Dev Module**: same chip, same upload. *Minimal SPIFFS* has two slots, so the update over the web works
(core 3.x names it "…/190KB SPIFFS", core 4.x "…/128KB SPIFFS"). The first time after changing the partition scheme, flash over USB. The lite build switches
on by itself (`FAIRY_LITE` in `config.h`) and does not need the PNGdec library. The web page drops the Aircraft and Radar tabs,
the weather forecast and the Aircraft, Radar and Forecast screens; the page header shows "lite" after the build date.
The time comes from NTP only (UDP port 123); your own server can be set in *System → Device*. To try the lite build on an ESP32-S3 add `-DFAIRY_LITE=1` to `build_opt.h`.

Update over the web: *Sketch → Export Compiled Binary*, then upload the `.bin` on the web page under *System → Firmware update*.

## Custom motifs

Saved motifs live in NVS (namespace `fcmotifs`, keys `m0` to `m15`), each as a blob
with a name (max. 23 bytes UTF-8) and 400 colour bytes row by row. They take about 7 kB.
They survive a restart and a firmware update over the web (`.bin`). Flashing `.merged.bin` from address 0x0 or erasing flash deletes them together with the settings.

Web API (picture = 800 hex characters, 400 colour bytes row by row):

| Method | Path | What it does |
|--------|------|--------------|
| GET  | `/api/motifs` | list: `builtin` (without deleted ones), `user` (`on` = selected for playback, `fx`, `speed` = movement), `userMax`, `hidden`, `chosen`, `cycle` |
| GET  | `/api/motif?id=N` | one motif: `id`, `name`, `user`, `px` |
| POST | `/api/motif/save` | `{id?, name, px}`; without `id` creates a new motif, with a Christmas motif's `id` edits it in place; returns `id` |
| POST | `/api/motif/reset` | `{id}`, edited Christmas motif back to the original |
| POST | `/api/motif/delete` | `{id}`; a custom motif is erased, a Christmas one hidden; not the last motif |
| POST | `/api/motif/restore` | brings back all deleted Christmas motifs, returns `restored` |
| POST | `/api/motif/show` | `{id}`, switches to the Motif screen |
| POST | `/api/motif/select` | `{id, on}` or `{all}`, motifs selected for playback (switches the rotation on) |
| POST | `/api/motif/fx` | `{id, fx, speed}`, movement of a motif: `fx` 0 none, 1 left, 2 right, 3 up, 4 down, 5 blinking, 6 twinkle, 7 snowfall, 8 line by line; `speed` 0 to 2 |
| POST | `/api/motif/preview` | `{px}`, shows the picture for 60 s (editor preview) |

Ids 0 to 14 are Christmas motifs (14 = PF with year), ids 100 to 115 are custom.
Deleted Christmas motifs are a bit mask under the key `hidden` in the same namespace, edited ones blobs `b0` to `b13`.

## Protocol

Packet `AA cmd length data… checksum`. Picture = `D0(03) D0(00)`, 6× `DA` (79 points of
`indexH indexL colour`, index = x · 20 + y), 1.2 s pause, `D0(04) D0(01)`. Colour 0–180 = hue / 2,
254 off, 255 white. The protocol was reverse-engineered by
[nzrutman/hello_fairy_ble](https://github.com/nzrutman/hello_fairy_ble) (PROTOCOL_CURTAIN.md).

Movement: the first byte of `D0(01)` is the direction: 0 still, 5 blinking, 7 to 10 looped scrolling up / down / left / right,
the third byte is the speed 0 to 100. The picture is not uploaded again for that.

Redrawing speed (Curtain tab): **fastest** only the changed points, no clearing; **fast** clear and send only the lit points;
**slow** all 400 points with the pauses of the official app (about 3.2 s). The first two go on as soon as the curtain answers,
the app's pause is only the time-out. A packet never has more than 79 points (242 B).

## MQTT

*System → MQTT server*: host, port, client name, MQTT user, password, topic and full topic. Without a host MQTT is off.
The names follow Tasmota: `%prefix%` in the full topic is replaced by `cmnd`, `stat` or `tele`, `%topic%` by the topic.

| Topic (full topic `%prefix%/%topic%/`) | Content |
|---|---|
| `cmnd/<topic>/<command>` | commands, upper / lower case does not matter |
| `stat/<topic>/STATE` | switches, modes and settings as JSON, retained, sent after every change (from the web page too) |
| `stat/<topic>/RESULT` | answer to a command: `{"command": "brightDay", "result": "ok"}` or the reason why not |
| `tele/<topic>/SENSOR` | screen now, curtain connection, curtains found, aircraft, rain and forecast as JSON, after a change and every minute |
| `tele/<topic>/LWT` | `Online` / `Offline`, retained |

| Tab | Commands |
|---|---|
| Status | `power` ON / OFF / TOGGLE, `music` 0–4 (0 = off), `mode` Automatic / Rotation / Clock / Aircraft / Radar / Forecast / Motif |
| Curtain | `curtainScan`, `curtainConnect` [address], `curtainRemove` [address], `curtainAdd` address (parallel control), `fairyRot` 0 / 90 / 180 / 270, `fairyFlipH`, `fairyFlipV` |
| Motifs | `motifCycle` (Go through the selected motifs / One motif), `motifCycleS`, `motif` number |
| Location | `place`, `lat`, `lon` |
| Aircraft | `planeOn`, `planeRadius`, `planeMinAlt`, `planeCallsign`, `planePeriod`, `planeMinShow`, `planeColAlt`, `planeCol`, `viewOn`, `viewDir`, `viewHalf`, `viewRange` |
| Radar | `radarOn`, `radarSrc` (CHMI / RainViewer), `rainRadius`, `rainDbz`, `radarBorder` |
| Clock & weather | `clockCol`, `clockDate`, `dateFmt`, `dateCol`, `fcOn`, `fcEvery`, `fcShow` |
| Display | `autoPlane`, `autoPlaneShow`, `autoPlaneEvery`, `rotClock`, `rotForecast`, `rotRadar`, `rotRadarDry`, `rotPlane`, `rotMotif`, `rotS`, `brightDay`, `brightNight`, `nightMode` (Off / Time range / Sunset to sunrise), `nightStart`, `nightEnd`, `nightAction`, `nightClockOnly` |
| System | `musicGain` 1–100 |

Example: `cmnd/fairy_curtain_1A2B/brightDay` with the message `40`. Switches take ON / OFF / TOGGLE, choices the text or
the number used in `/api/config`. Commands sent with the retain flag are ignored (they would run again after every reconnect).

`curtainConnect` with an address switches to that curtain, without one it connects to the remembered curtain again.
`curtainRemove` forgets the curtain and takes it out of parallel control; the next scan then connects to the first
curtain found, so with only one curtain in range it is the same one again.

**Home Assistant**: with the *Home Assistant* box ticked, the device and all of the above appear by themselves
(MQTT discovery, prefix `homeassistant`): switches, buttons, selects, numbers and sensors. Unticking removes them.

The connection is not encrypted (no TLS), it is meant for a server in the home network. The password is stored in the
ESP32 only: it is not shown on the page nor saved in the settings backup. The lite build leaves out aircraft, radar and forecast,
a board without PSRAM the radar. No extra library is needed, the MQTT client is part of the ESP32 core.

## Project structure

```
ESP32_Fairy_Curtain.ino   setup() / loop()
build_opt.h         build switches for PNGdec and NimBLE (do not delete)
config.h            curtain size, colours, Bluetooth timing, defaults
fairy_ble.h/.cpp    Bluetooth connection to the curtain (own task, reconnect, keep-alive)
frame.h/.cpp        20×20 picture, colours, 3×5 and 3×7 fonts, rotation/mirroring
screens.h/.cpp      clock, aircraft, weather, radar, setup and test pictures
effects.h/.cpp      motif movement (twinkle, snowfall, line by line)
motifs.h/.cpp       Christmas library (pixel art), custom motifs in NVS
station.h/.cpp      which screen, night mode, brightness, curtain power
mqtt_bridge.h/.cpp  MQTT client, commands, states, Home Assistant discovery
settings, wifi_setup, web, web_page, fetcher, net, time_sync, sun, adsb,
forecast, chmu, rainviewer, png_stream, radar_*  taken from LED_Matrix_Panel
```

Author: [chiptron.cz](https://chiptron.cz)

[Česky](README.md) | **English**
