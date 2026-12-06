# Roadmap

## Issues found in the original firmware

All of these are addressed in the current firmware. **They are compile-verified only (ESP8266 core 2.7.4, `d1_mini`); none has been run on the physical sign yet.** Each has its own commit; see `git log`.

| # | Issue in the original | Status |
|---|---|---|
| 1 | `setBrightness()` called every loop from a noisy `analogRead(A0)`. The Adafruit library rescales stored pixel data in place on each call, so colours slowly degrade (most visibly in the Scanner tail) and brightness jitters. | Fixed: 50 Hz sample, smoothed, applied only on real change; starts at the pot's setting. |
| 2 | `StickComplete()` let `patternindex` reach 6, matching no pattern, so Fade ran twice per cycle. | Fixed: modulo cycling. |
| 3 | `Increment()` tested an unsigned `Index <= 0` in REVERSE mode, so a reverse pattern starting at 0 would run away. | Fixed (no pattern used reverse, so no visible change). |
| 4 | Scroll end hard-coded at `-36`. | Fixed: derived from the measured message width. **Behaviour change:** the message now scrolls fully off the left edge (~14.5 s per pass, was ~10 s with "Xmas!" left on screen when it jumped back). |
| 5 | `pinMode(D0, INPUT_PULLUP)` does nothing on GPIO16. | Declared `INPUT` with a comment. **Superseded (6 Dec 2026):** the button is wired to `RST`, not `D0`, so `D0` is unconnected and no pull-up is needed; see [circuit.md](circuit.md). |
| 6 | The button passed a 24-bit colour to a 16-bit RGB565 text colour, giving meaningless colours. | Fixed: converted with `matrix.Color()`. **Moot on the real sign (6 Dec 2026):** the button is a hardware reset on `RST`, so this colour-on-hold code is never triggered by a button. |
| 7 | WiFi failure looped `ESP.restart()` every 5 s, so with no network the sign never lit. | Fixed: lights start immediately, OTA starts when WiFi connects, reconnection is retried every 30 s. |
| 8 | No OTA password. | Optional: define `OTAPSK` in `secrets.h`. |
| 9 | No current limit; full brightness with white text and bright patterns could exceed the supply or the wiring. (Originally a 5 V 3 A supply; now a 10 A bench supply, where the wiring is the limit.) | Added: estimated-current limiter with a per-device cap (2.5 A, from the JST-SM 3 A rating) and a shared board limit (3 A total, set by the veroboard tracks); constants at the top of the sketch. **Estimates only. The real draw has not been measured.** |
| 10 | Fade was a single one-way fade of about 6 s between two random colours that could be nearly the same hue, so it looked like it did very little. | Fixed (flashed over WiFi, 6 Dec 2026): the two colours are now a third to two thirds of the way round the colour wheel apart, and the strip fades there and back twice (50 steps each way at 100 ms, about 20 s in all; measured at about 21 s on the sign). `Fade()` gained a `cycles` argument. |

## To verify on the hardware

**Verified on the real sign (6 Dec 2026):** USB flash of the build with the power limiter, brightness smoothing and WiFi/OTA changes (boots, joins WiFi); an over-the-air upload of the build with the status page (347 kB, `Result: OK`, back on WiFi within seconds); the status page and `/status` answer by IP and by `xmas8266.local`. Also confirmed by the builder on 6 Dec 2026: the matrix scrolls and runs, the push button is wired to `RST` and restarts the D1 Mini, both data-line resistors measure 220 Ω, and the supply current reads about 1.0 A (scanner, text scrolling) against the firmware's estimate of about 1.04 A. The brightness pot was swept end to end while polling `/status`: raw readings ran from 3 to 1024 and brightness from 1 to 255, smoothly and with no dropouts or early clipping, so it is fed from 3.3 V. At the bottom end the reading sits at 3–4, which maps to brightness 1, not 0, so the pixels are not quite fully off. After the matrix data connector was reseated (it had been intermittent, freezing the text part-way across while the strip kept running), a soak of about 30 minutes ran with no matrix freezes and no resets (uptime 30.9 min, WiFi -41 to -49 dBm, heap steady at 46 KB; the peak estimate reached the 2.75 A limit, so the limiter was exercised). **Not yet checked by eye:** the patterns and heat in the list below.

- Flash the new build (over OTA or USB) and watch each pattern complete a full cycle, including the end of Fade.
- Turn the pot slowly: brightness should change smoothly, reach fully off and fully bright, and not flicker.
- Check the scroll restarts cleanly after "Merry Xmas!" leaves the left edge.
- Button: it is a hardware reset (on `RST`), so pressing it restarts the sign. *(Verified 6 Dec 2026.)* Optional cleanup for the next flash: remove the unused `D0` colour-on-hold code from the sketch, or keep `D0` free for a real button later.
- Power-cycle with the router off: lights should run; once the router is back, `xmas8266` should appear within about 30 s.
- The first measurement is in [hardware.md](hardware.md#measured-current): about 0.7 A at the normal brightness setting, string disconnected. Still to do: maximum brightness, each pattern, white text, and the window string connected; compare with the serial `Power estimate:` line.
- Read the bench supply's current display at maximum brightness and compare it with the firmware's estimate. The firmware holds the LEDs to 2.75 A and each device to 2.5 A (JST-SM connectors are rated 3 A per contact), so expect the display to read at most about 3 A. Feel the veroboard tracks, leads and JST connectors for heat after a few minutes at full brightness.

## Hardware improvements

- **Slide switch in the 5 V feed: confirm its rating, then bypass or replace it** (the bench supply's output switch makes it redundant); see [hardware.md](hardware.md#slide-switch-in-the-5-v-feed). Do this before running at high brightness.
- **Reinforce the 5 V and GND runs on the veroboard** (wire along the tracks, or parallel tracks) before raising `WIRING_MA`; see [hardware.md](hardware.md#veroboard-power-tracks).
- Add an inline 3.15 A fuse to the supply lead and, optionally, resettable fuses in each LED power lead.

## Planned features

1. Web UI **controls** (colours, brightness, on/off) at `xmas8266.local`. The live **status page** (power estimate, brightness, limiter, peak) is already there, and it now has a **scrolling-text box** (up to 30 characters) and a **pattern dropdown** (Auto cycle, or repeat one of the five strip patterns). Both are kept in RAM and return to their defaults ("Merry Xmas!", Auto cycle) on restart; see [build-and-flash.md](build-and-flash.md#live-status-page). Still to do: keep the settings across restarts (LittleFS or EEPROM; deliberately not wanted for now), and a password (low priority: nobody else is on the builder's WiFi).
2. ~~NTP-based schedule (on at dusk / off at night)~~ **Done (6 Dec 2026):** on 1 hour before sunset, off at 01:00, adjustable on the web page; see [build-and-flash.md](build-and-flash.md#live-status-page). The sunset formula was checked on the sign (about 15:52 on 6 Dec at the builder's location, against roughly 15:51 for the earliest sunset of the year nearby), and a timed on/off test switched the lights on the minute set. The **"days until Christmas" message is also done** (6 Dec 2026): a tick box on the web page rotates the scroll through the text, the time (24-hour) and the days to Xmas. Verified on the sign (it showed `16:04` matching the PC clock and `19 days to Xmas` for 6 December), and the day-count method was model-checked on the PC for every day of 2026-2028, including the leap year and both daylight-saving changes (24 Dec gives 1, 25 Dec gives 0 and "Xmas Day!", 26 Dec gives 364). The edge-case dates themselves were not run on the sign, since its clock can't be moved.
3. ~~More matrix animations (snow, twinkle, icons)~~ **Done (6 Dec 2026):** a tick box adds one of six animations (festive line-up of cane, tree, present and snowman; Santa's sleigh and reindeer; holly garland; snowfall; twinkle; fireworks) to the end of the scroll rotation, about 10 s each and never the same one twice running; see [build-and-flash.md](build-and-flash.md#live-status-page). Verified on the sign by polling `/shown` over several minutes (all six appeared and the rotation returned to the text each time); how they look is for the builder to judge. Still to do: settings stored in LittleFS (deliberately not wanted for now).
4. MQTT / Home Assistant integration.
