# Roadmap

## Issues found in the original firmware

All of these are addressed in the current firmware. **They are compile-verified only (ESP8266 core 2.7.4, `d1_mini`); none has been run on the physical sign yet.** Each has its own commit; see `git log`.

| # | Issue in the original | Status |
|---|---|---|
| 1 | `setBrightness()` called every loop from a noisy `analogRead(A0)`. The Adafruit library rescales stored pixel data in place on each call, so colours slowly degrade (most visibly in the Scanner tail) and brightness jitters. | Fixed: 50 Hz sample, smoothed, applied only on real change; starts at the pot's setting. |
| 2 | `StickComplete()` let `patternindex` reach 6, matching no pattern, so Fade ran twice per cycle. | Fixed: modulo cycling. |
| 3 | `Increment()` tested an unsigned `Index <= 0` in REVERSE mode, so a reverse pattern starting at 0 would run away. | Fixed (no pattern used reverse, so no visible change). |
| 4 | Scroll end hard-coded at `-36`. | Fixed: derived from the measured message width. **Behaviour change:** the message now scrolls fully off the left edge (~14.5 s per pass, was ~10 s with "Xmas!" left on screen when it jumped back). |
| 5 | `pinMode(D0, INPUT_PULLUP)` does nothing on GPIO16. | Declared `INPUT` with a comment; the button circuit needs an external pull-up (confirm on the board, see [circuit.md](circuit.md)). |
| 6 | The button passed a 24-bit colour to a 16-bit RGB565 text colour, giving meaningless colours. | Fixed: converted with `matrix.Color()`. Colours while the button is held will look different (a proper colour wheel). |
| 7 | WiFi failure looped `ESP.restart()` every 5 s, so with no network the sign never lit. | Fixed: lights start immediately, OTA starts when WiFi connects, reconnection is retried every 30 s. |
| 8 | No OTA password. | Optional: define `OTAPSK` in `secrets.h`. |
| 9 | No current limit; full brightness with white text and bright patterns could exceed the supply or the wiring. (Originally a 5 V 3 A supply; now a 10 A bench supply, where the wiring is the limit.) | Added: estimated-current limiter with a per-device cap (2.5 A, from the JST-SM 3 A rating) and a shared board limit (3 A total, set by the veroboard tracks); constants at the top of the sketch. **Estimates only. The real draw has not been measured.** |

## To verify on the hardware

**Verified on the real sign (6 Dec 2026):** USB flash of the build with the power limiter, brightness smoothing and WiFi/OTA changes (boots, joins WiFi); an over-the-air upload of the build with the status page (347 kB, `Result: OK`, back on WiFi within seconds); the status page and `/status` answer by IP and by `xmas8266.local`. **Not yet checked by eye:** the patterns, scrolling text, pot, button and heat in the list below.

- Flash the new build (over OTA or USB) and watch each pattern complete a full cycle, including the end of Fade.
- Turn the pot slowly: brightness should change smoothly, reach fully off and fully bright, and not flicker.
- Check the scroll restarts cleanly after "Merry Xmas!" leaves the left edge.
- Hold the button: the text colour should change; release: it keeps the last colour until the next pass.
- Power-cycle with the router off: lights should run; once the router is back, `xmas8266` should appear within about 30 s.
- The first measurement is in [hardware.md](hardware.md#measured-current): about 0.7 A at the normal brightness setting, string disconnected. Still to do: maximum brightness, each pattern, white text, and the window string connected; compare with the serial `Power estimate:` line.
- Read the bench supply's current display at maximum brightness and compare it with the firmware's estimate. The firmware holds the LEDs to 2.75 A and each device to 2.5 A (JST-SM connectors are rated 3 A per contact), so expect the display to read at most about 3 A. Feel the veroboard tracks, leads and JST connectors for heat after a few minutes at full brightness.

## Hardware improvements

- **Slide switch in the 5 V feed: confirm its rating, then bypass or replace it** (the bench supply's output switch makes it redundant); see [hardware.md](hardware.md#slide-switch-in-the-5-v-feed). Do this before running at high brightness.
- **Reinforce the 5 V and GND runs on the veroboard** (wire along the tracks, or parallel tracks) before raising `WIRING_MA`; see [hardware.md](hardware.md#veroboard-power-tracks).
- Add an inline 3.15 A fuse to the supply lead and, optionally, resettable fuses in each LED power lead.

## Planned features

1. Web UI **controls** (message text, pattern, colours, brightness, on/off) at `xmas8266.local`. A read-only live **status page** (power estimate, brightness, limiter, peak) is already there; see [build-and-flash.md](build-and-flash.md#live-status-page).
2. NTP-based schedule (on at dusk / off at night) and "days until Christmas" message.
3. More matrix animations (snow, twinkle, icons), settings stored in LittleFS.
4. MQTT / Home Assistant integration.
