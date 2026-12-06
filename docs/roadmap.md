# Roadmap

## Known issues in the original firmware

| # | Issue | Effect |
|---|---|---|
| 1 | `setBrightness()` is called every loop from a noisy `analogRead(A0)` | The Adafruit library rescales stored pixel data in place on each call, so colours slowly degrade, most visibly in the Scanner's fading tail. Brightness also jitters. |
| 2 | `StickComplete()` lets `patternindex` reach 6, which matches no pattern | After Fade, the previous pattern repeats once before the cycle wraps to Rainbow. |
| 3 | `NeoPatterns::Increment()` tests `Index <= 0` on an unsigned value in REVERSE mode | Reverse patterns would run away (no pattern currently uses reverse). |
| 4 | Scroll end is a hard-coded `-36` | Changing the message needs a manual re-tune of the number. |
| 5 | `pinMode(D0, INPUT_PULLUP)` does nothing on GPIO16 | The button needs an external pull-up (see [circuit.md](circuit.md)). The button is also not debounced. |
| 6 | WiFi failure loops `ESP.restart()` every 5 s | A sign with no WiFi never shows any lights. |
| 7 | No OTA password | Anyone on the network can flash the sign. |
| 8 | No current limit | At full brightness with white text and bright patterns the load can exceed the 3 A supply (see [hardware.md](hardware.md#power)). |

## Planned features

1. Web UI (message text, pattern, colours, brightness, on/off) at `xmas8266.local`.
2. NTP-based schedule (on at dusk / off at night) and "days until Christmas" message.
3. More matrix animations (snow, twinkle, icons), settings stored in LittleFS.
4. MQTT / Home Assistant integration.
