<div align="center">

# licwid

**A liquid-filled visual countdown timer for the Waveshare ESP32-S3 1.75" round AMOLED.**

Spin the wheels, tap Start, and watch the screen slowly fill with water, waves and bubbles as time runs out.

[![PlatformIO](https://img.shields.io/badge/PlatformIO-espressif32-orange?logo=platformio)](https://platformio.org)
[![LVGL](https://img.shields.io/badge/LVGL-9.2-blue)](https://lvgl.io)
[![Board](https://img.shields.io/badge/board-ESP32--S3--Touch--AMOLED--1.75C-8A2BE2)](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm)
[![Licence: MIT](https://img.shields.io/badge/licence-MIT-green.svg)](LICENSE)

<img src="docs/picker.png" width="240" alt="Time picker"> <img src="docs/countdown.png" width="240" alt="Countdown filling with liquid"> <img src="docs/long-timer.png" width="240" alt="Timer over an hour">

</div>

## Contents

- [Features](#features)
- [Hardware](#hardware)
- [Getting started](#getting-started)
- [Using it](#using-it)
- [Web settings](#web-settings)
- [Child lock](#child-lock)
- [Development](#development)
- [Project layout](#project-layout)
- [Contributing](#contributing)
- [Licence](#licence)

## Features

- **Liquid countdown.** Animated waves and bubbles rise as time passes, rendered at 25 to 30 fps on a 466×466 AMOLED.
- **Scroll-wheel picker.** Minutes and seconds wheels, with an optional hours wheel for timers up to 23:59:59.
- **Four presets.** One tap starts 5, 10, 15 or 25 minutes. Each one can be changed from the web page.
- **Remembers your last timer.** Stop a timer and the wheels show it again, ready to restart.
- **Alarm.** A chime through the onboard speaker and a soft red pulse over the screen when the timer ends.
- **Status bar.** Time, date and battery (icon or percentage) on every screen, sized for the round display.
- **Quick settings on the device.** Tap the status bar for sound, volume, brightness, battery style, child lock and network details.
- **Web settings.** Wi-Fi, time zone, NTP, themes, colours, presets, sound, timeouts and child lock from any browser.
- **Power saving.** The screen dims, then turns off, then the board goes into deep sleep. Touch or a button wakes it.
- **Child lock.** A 4-digit PIN stops anyone else pausing or stopping a running timer.
- **Nine themes.** Ocean, Lagoon, Sunset, Lava, Mint, Grape, Honey, Rose and Mono, or pick your own colours.

<div align="center">
<img src="docs/hours.png" width="200" alt="Hours wheel"> <img src="docs/settings.png" width="200" alt="Quick settings"> <img src="docs/locked.png" width="200" alt="Locked timer"> <img src="docs/pin.png" width="200" alt="PIN pad">
</div>

## Hardware

| Part | Chip | Notes |
| --- | --- | --- |
| Board | [Waveshare ESP32-S3-Touch-AMOLED-1.75C](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm) | ESP32-S3R8, 8 MB PSRAM, 16 MB flash or more |
| Display | CO5300 | 466×466 round AMOLED over QSPI |
| Touch | CST9217 | I²C `0x5A` |
| Power | AXP2101 | Battery level, charging, PWR button |
| Audio | ES8311 + speaker amp | I²S, MCLK on GPIO16 |
| Battery | Any 3.7 V LiPo with an MX1.25 plug | Optional |

The non-C 1.75" board should also work. It has a PCF85063 clock chip (used automatically when found) and its audio master clock is on GPIO42, so change `PIN_I2S_MCLK` in [`include/board.h`](include/board.h).

## Getting started

### Prerequisites

- [PlatformIO](https://platformio.org/install/cli) (CLI or the VS Code extension)
- A USB-C data cable

### Build and flash

```bash
git clone https://github.com/alankey-dev/licwid.git
cd licwid
pio run -t upload
```

PlatformIO downloads the toolchain and libraries on the first build. If more than one serial device is connected, add `--upload-port /dev/cu.usbmodemXXXX`.

> [!TIP]
> If the upload cannot find the board, hold **BOOT**, tap **RESET**, then release **BOOT** to enter download mode.

### First run

1. With no Wi-Fi saved, the timer opens its own network called `Licwid-XXXX` with the password `licwidtimer`.
2. Join it from a phone or laptop. The settings page should open by itself; if not, browse to <http://192.168.4.1>.
3. Under **Wi-Fi**, scan, pick your network and save.
4. Once connected, the page is at <http://licwid.local> or the IP address shown under **Network** in quick settings.

The clock is set over NTP once the board is online. You can also press **Use this device's time** on the web page.

### Update over Wi-Fi

After one flash over USB, later builds can be installed over the network. The timer must be awake and on the same network. Its update code is under the Wi-Fi details: tap the status bar, then **Settings**, **Wi-Fi**.

```bash
LICWID_CODE=xxxxxxxx tools/ota.sh
```

Pass an IP address as an argument if `licwid.local` does not resolve. You can also upload `.pio/build/amoled175c/firmware.bin` from the web page under **Device**, **Firmware update**.

New firmware that crashes or restarts within its first 15 seconds is rolled back to the previous version.

## Using it

### Touch

| Action | Result |
| --- | --- |
| Spin a wheel | Set hours, minutes or seconds |
| `+hr` / `-hr` | Show or hide the hours wheel |
| Preset button | Start that timer straight away |
| **Start** | Start the time on the wheels |
| Pause / stop icons | Pause, resume or stop a running timer |
| Tap anywhere when the timer ends | Dismiss the alarm |
| Swipe down from the top, or tap the status bar | Open the panel: **Display**, **Sound** and **Settings** |
| Swipe up from the bottom | Close the panel |

### Buttons

| Button | Short press | Long press |
| --- | --- | --- |
| **BOOT** | Start, pause, resume or dismiss | Stop the timer |
| **PWR** | Screen off or on | Power off (handled by the AXP2101) |

When the screen is off, the first touch or button press only wakes it.

### Power saving

| Setting | Default | Applies |
| --- | --- | --- |
| Dim after | 30 s | Always |
| Screen off after | 120 s | Only when no timer is running |
| Deep sleep after screen off | 60 s | Only when no timer is running |

Set any of them to `0` to turn it off.

## Web settings

The settings page is served by the board itself and needs no app or account.

| Section | Options |
| --- | --- |
| Timer | Status, quick start, custom start |
| Display | Brightness, 24-hour clock, battery as icon or percentage, dim, screen off and sleep timeouts |
| Theme | Nine presets plus custom background, liquid and accent colours |
| Presets | The four preset times |
| Sound | On or off, volume, alarm length, test alarm |
| Child lock | Lock on or off, set the PIN |
| Date and time | Time zone, NTP server, set from your browser or by hand |
| Wi-Fi | Scan, SSID, password, hostname |

<details>
<summary>HTTP API</summary>

| Method | Path | Body | Purpose |
| --- | --- | --- | --- |
| `GET` | `/api/settings` | | Current settings |
| `POST` | `/api/settings` | Any subset of the settings JSON | Change settings |
| `GET` | `/api/status` | | Timer state, battery, network |
| `GET` | `/api/scan` | | Nearby Wi-Fi networks |
| `POST` | `/api/time` | `{"epoch": 1765296000}` | Set the clock |
| `POST` | `/api/timer` | `{"action": "start", "seconds": 300}` | `start`, `pause` or `stop` |
| `POST` | `/api/alarm-test` | | Play the alarm |
| `POST` | `/api/reboot` | | Restart |
| `POST` | `/api/update` | Multipart firmware file, `X-Update-Code` header | Install new firmware |

```bash
curl -X POST http://licwid.local/api/timer -d '{"action":"start","seconds":600}'
```

</details>

## Power modes, Wi-Fi and scene objects

- **Power modes.** Normal, Battery saver and Ultra low power (tap the status bar, then Settings, Power, or use the web Power page). Modes lower the CPU clock, frame rate, brightness and liquid brightness, shorten screen timeouts, and let Wi-Fi sleep when unused on battery. Ultra also switches the screen off while timing and light-sleeps between wake-ups. Auto saver steps down at 20% and 8% when not charging.
- **Wi-Fi on/off and join.** Turn Wi-Fi off from the device (status bar, Settings, Wi-Fi) or the web Wi-Fi page. On the device, Join scans for networks and offers an on-screen keyboard for the password.
- **Scene objects.** The Look page adds one object that floats (duck, dinghy, pirate ship, bottle, row boat, yacht, surfboard, big ship, flamingo ring) and one that swims (fish, shark, submarine, jellyfish). Preview sprites on a PC with `tools/sprite_sheet.cpp`.

## Child lock

Turn it on in quick settings (you choose a 4-digit PIN the first time) or on the web page.

While a timer is running or paused:

- the pause and stop buttons are replaced by a padlock;
- the **BOOT** button does nothing;
- quick settings ask for the PIN.

Hold the padlock for one second to enter the PIN. After a correct PIN, quick settings stay open without asking for two minutes. Five wrong attempts lock the pad for 30 seconds.

> [!NOTE]
> The web page does not ask for the PIN, so anyone on your Wi-Fi can turn the lock off.

## Development

### Serial commands

Open the serial monitor at 115200 baud (`pio device monitor`) and type:

| Command | Effect |
| --- | --- |
| `shot` | Dump the screen as raw RGB565 |
| `tap X Y` | Simulated touch |
| `drag X1 Y1 X2 Y2 MS` | Simulated swipe |
| `set {json}` | Apply settings, same as the web API |
| `time EPOCH` | Set the clock |
| `fps` | Measure frame rate and render times |
| `touchlog on` / `off` | Print raw touch points |
| `status` | Timer, battery, memory and network state |

[`tools/dev.py`](tools/dev.py) runs a sequence of these and saves screenshots as PNG:

```bash
python tools/dev.py /dev/cu.usbmodem2101 "tap 233 386" "sleep 2" "shot countdown.png"
```

### Fonts

The Poppins fonts in [`src/fonts`](src/fonts) were generated with [lv_font_conv](https://github.com/lvgl/lv_font_conv), for example:

```bash
npx lv_font_conv --no-compress --bpp 4 --format lvgl --lv-include lvgl.h \
  --size 118 --font Poppins-ExtraLight.ttf -r 0x30-0x3A -r 0x20 \
  -o src/fonts/font_time.c --lv-font-name font_time
```

## Project layout

```
include/
  board.h        pins and chip addresses
  lv_conf.h      LVGL configuration
src/
  main.cpp       setup, loop and serial commands
  hal.cpp        display, touch, PMU, audio, buttons, sleep
  liquid.cpp     wave and bubble renderer
  ui.cpp         screens, picker, quick settings, child lock
  net.cpp        Wi-Fi, captive portal, NTP, web server
  ota.cpp        firmware updates over Wi-Fi, rollback
  settings.cpp   stored settings and JSON
  web_page.h     the settings page
  fonts/         generated LVGL fonts
tools/
  dev.py         serial automation and screenshots
  ota.sh         build and install over Wi-Fi
docs/            screenshots
```

## Contributing

Issues and pull requests are welcome. For larger changes, open an issue first to talk it through. Please build with `pio run` before sending a pull request, and include a screenshot (`tools/dev.py`) for anything visual.

## Licence

[MIT](LICENSE) © Alan Gardner
