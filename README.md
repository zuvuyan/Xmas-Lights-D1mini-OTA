# Xmas-Lights-D1mini-OTA

A window-sized Christmas sign built around a **Wemos/AZ-Delivery D1 Mini (ESP8266)**. A 32 × 8 NeoPixel matrix scrolls a seasonal message, a 60-pixel strip frames the matrix, and a further 50-pixel string lights the window around it. The firmware is updated **over the air** (ArduinoOTA), so once the sign is hung in the window it never needs to be unplugged to change the code.

![The finished sign in the window](docs/images/12-sign-in-window.jpg)

| | |
|---|---|
| ![Sign lit, green](docs/images/10-sign-lit-green.jpg) | ![Sign lit, rainbow](docs/images/11-sign-lit-rainbow.jpg) |

![The installed sign showing the festive line-up animation](docs/images/14-installed-lineup.jpg)

Videos (720p, no audio): [pattern demo](docs/media/demo-patterns.mp4) · [in the window](docs/media/demo-in-window.mp4) · [installed, one full round of text, time, days to Xmas and an animation](docs/media/demo-installed.mp4)

## What it does

- Scrolls **"Merry Xmas!"** across the 8 × 32 matrix (it changes itself to **"Happy New Year!"** at midnight on 1 January), changing the text colour (red, green, blue, white) on each pass. A tick box on the web page makes it alternate that text with the **time** (24-hour) and the **days to Xmas**, and a second tick box adds one of six random pixel-art **animations** (festive line-up, Santa's sleigh, holly garland, snowfall, twinkle, fireworks) at the end of each round.
- Runs five animated patterns on the 110-pixel strip chain (rainbow cycle, theatre chase, colour wipe, scanner, fade) and moves on to the next when each finishes. Colours are picked at random.
- A **trimmer potentiometer** sets overall brightness (smoothed, so it doesn't flicker).
- A **push button** on the board resets (restarts) the D1 Mini. It is wired to `RST`, not to a GPIO, so the firmware does not read it.
- **Wireless firmware updates** via ArduinoOTA (hostname `xmas8266`, port 8266), with an optional password.
- A **live status page** at `http://xmas8266.local/` shows a live picture of the matrix (refreshed four times a second), the power estimate, brightness, limiter state and peak, and has a box to change the scrolling text (up to 30 characters) and a dropdown to pick the strip pattern (or Auto cycle through all five). Both return to their defaults ("Merry Xmas!" and Auto cycle) when the sign restarts. No serial cable needed, and no password, so anyone on your WiFi can use it.
- A **dusk-to-night schedule**: the lights come on 1 hour before sunset and go off at 01:00 (both adjustable from the web page, with Always on / Always off overrides). The clock comes from NTP and sunset is calculated on the sign from your approximate latitude and longitude, which you put in the git-ignored `secrets.h`. If the clock is not set the lights stay on.
- A shared **power limiter** keeps the estimated load within a safe budget for the supply and wiring.
- The lights run even if WiFi is down; the sign reconnects on its own.
- Both the matrix and the strip are driven without blocking, using the Adafruit "multitasking" pattern (`millis()`-based updates, no `delay()` in the main loop).

## Hardware at a glance

| Part | Connection |
|---|---|
| D1 Mini (ESP8266) | on a custom veroboard, in socket headers |
| 8 × 32 WS2812B matrix (256 px) | data on `D3` |
| 60 px WS2812E strip + 50 px string (110 px chained) | data on `D4` |
| Brightness trimmer pot | wiper to `A0` |
| Push button | `RST` to GND (hardware reset; not read by the firmware) |
| Power | 30 V 10 A variable bench supply **set to 5 V**, to a screw terminal on the board ([setup and safety](docs/hardware.md#power)) |

Full parts list, pin map and power notes: **[docs/hardware.md](docs/hardware.md)**.
Firmware memory use (flash, RAM and persistent storage): **[docs/systemusage-20261207-1632.txt](docs/systemusage-20261207-1632.txt)**.
Wiring (drafted from photos, with open questions marked): **[docs/circuit.md](docs/circuit.md)**.

## Build it

1. Build the board and sign — see **[docs/build-log.md](docs/build-log.md)** for the construction photos.
2. Create your WiFi credentials file:
   ```
   cd firmware/Xmas-Lights-D1mini-OTA
   copy secrets.example.h secrets.h      (Windows)   |   cp secrets.example.h secrets.h   (macOS/Linux)
   ```
   then edit `secrets.h`. This file is git-ignored.
3. Compile and flash — see **[docs/build-and-flash.md](docs/build-and-flash.md)**.

## Repository layout

```
firmware/Xmas-Lights-D1mini-OTA/   Arduino sketch (+ secrets.example.h)
docs/                              hardware, circuit, build log, flashing guide, references
docs/images/                       resized construction and result photos
docs/media/                        compressed demo videos
```

## Status

The first commit is the original working build (with WiFi credentials moved to `secrets.h`). Later commits fix bugs found in review, add safeguards and add the web page features (see [docs/roadmap.md](docs/roadmap.md)). **The current firmware is running on the physical sign** and its features have been tested there; the roadmap lists what is still to be checked (mainly heat and full-brightness current) and what is planned. If anything misbehaves, the first commit is the known-good original firmware.

## Credits and licence

Code derives from Adafruit's [Multi-tasking the Arduino, Part 3](https://learn.adafruit.com/multi-tasking-the-arduino-part-3/put-it-all-together-dot-dot-dot), the Adafruit NeoMatrix examples and the ESP8266 ArduinoOTA examples. See [NOTICE.md](NOTICE.md). Original work in this repository is released under the [MIT licence](LICENSE).
