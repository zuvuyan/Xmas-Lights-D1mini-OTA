# Hardware

## Parts list

| # | Part | Notes | Link |
|---|---|---|---|
| 1 | D1 Mini ESP8266 module (AZ-Delivery, ESP8266MOD 12-F) | 4 MB flash, micro-USB, 3.3 V logic | — |
| 2 | BTF-LIGHTING WS2812B ECO 8 × 32 flexible LED matrix, 256 px | Data on `D3` | [Amazon UK](https://www.amazon.co.uk/dp/B088K1KDW5) |
| 3 | BTF-LIGHTING WS2812E ECO 60 px/m strip, 1 m (3.3 ft), black PCB | Wrapped round the matrix frame | [Amazon UK](https://www.amazon.co.uk/dp/B088B9LK1M) |
| 4 | BTF-LIGHTING transparent-wire WS2812B string, 100 LEDs, 10 m, DC 5 V, IP30 | **50 pixels used** around the window | [Amazon UK](https://www.amazon.co.uk/dp/B01DC0ITX4) |
| 5 | USB-to-DIP adapter, USB 2.0 4-pin female (6-pack) | Used as a USB-A socket to feed power to the D1 Mini | [Amazon UK](https://www.amazon.co.uk/dp/B07MPYF2YV) |
| 6 | StarTech 6 in (15 cm) micro-USB cable, A to Micro-B | Links the USB-A breakout to the D1 Mini | [Amazon UK](https://www.amazon.co.uk/dp/B003YKX6WM) |
| 7 | Custom veroboard | Sockets for the D1 Mini, connectors, protection diodes, capacitors, resistors, trimmer pot, slide switch, push button, 2-way screw terminal | — |
| 8 | 5 V 3 A power supply | Feeds the board's screw terminal | — |
| 9 | Orange mounting plate with four black standoffs | The veroboard sits on the standoffs. Plate material and standoff size to be confirmed. | — |
| 10 | White frame and silver tinsel garland | Frame holds the matrix; tinsel is wrapped over the LED strips. Frame material to be confirmed. | — |

> Prices and availability change; the links above are the products the sign was built from.
> Only 50 pixels of the 100-LED string are used. Firmware addresses the 60 + 50 pixels as one chain (`STRIP_LENGTH 110`).

## Pin map

D1 Mini label → ESP8266 GPIO, as defined by the ESP8266 Arduino core's `pins_arduino.h` for this board:

| Label | GPIO | Used for | Notes |
|---|---|---|---|
| `D0` | 16 | Push button (active low) | GPIO16 has **no internal pull-up** on ESP8266 (the core ignores `INPUT_PULLUP` for this pin), so the board must supply an external pull-up (to be confirmed on the physical board — see [circuit.md](circuit.md)). The sketch declares the pin `INPUT`. |
| `D3` | 0 | Matrix data | Boot-strapping pin: must be high at reset or the chip enters flash mode instead of running the sketch. It works in this build; don't add anything that pulls this line low at power-up. |
| `D4` | 2 | Strip data (110 px) | Boot-strapping pin and the on-board LED (inverted). The on-board LED will flicker with the data stream. |
| `A0` | ADC0 | Brightness pot | D1 Mini has an on-board divider: input range 0–3.3 V reads 0–1023. |
| `5V`, `G` | — | Power | 5 V in via the USB breakout or board rail. |

## Power

| Item | Value |
|---|---|
| Supply | 5 V, 3 A |
| Pixels | 256 (matrix) + 60 (strip) + 50 (string) = **366** |
| Worst case, all white, full brightness | 366 × 60 mA ≈ **22 A** — not achievable on a 3 A supply |

The sign never needs anything close to that, but the margin is thinner than it looks. Estimates for the current firmware at **full pot brightness**:

| Load | Estimate |
|---|---|
| Strip chain (110 px), typical colour-wheel patterns (about one full channel per pixel ≈ 20 mA) | ≈ 2 A |
| Matrix showing white text (several dozen lit pixels × up to 60 mA) | ≈ 2–4 A |
| Both together | can exceed 3 A |

The firmware now includes a shared **power limiter**: before each frame it estimates the current from the pixel data and scales the frame down if the combined matrix + strip load would exceed `SUPPLY_MA - RESERVE_MA` (3000 − 250 mA by default; constants at the top of the sketch). The numbers are estimates (20 mA per colour channel, 1 mA idle per pixel), not measurements, so until you have measured the real draw it is sensible to **keep the brightness pot below maximum** and watch the supply for heat or voltage sag. If you use a different supply, change `SUPPLY_MA`.

Good practice used (or to use) with long WS2812 runs:

- A large electrolytic capacitor across the 5 V rail near the connectors (the board has one — value to be confirmed).
- A small series resistor (~330–470 Ω) in each data line close to the first pixel (the board has two resistors in this area — to be confirmed).
- Power the strips from the 5 V rail directly (the photos show two-pin red JST leads that appear to do this — to be confirmed), not through the D1 Mini's USB port.
- Common ground between the D1 Mini and every strip.

## Logic level

The ESP8266 outputs 3.3 V logic; WS2812 pixels powered from 5 V formally want ≥ 0.7 × Vdd = 3.5 V on the data pin. In practice this works for short runs from the first pixel, as it does here. If you see flicker or corruption, add a level shifter (e.g. 74HCT125 or 74AHCT125) in each data line.

## Connectors

Photos show 3-pin black JST-SM style connectors on the data/power leads of the LED products (these come fitted to the BTF strips) and red 2-pin JST connectors carrying 5 V.

## Mechanical

- The veroboard is mounted on four standoffs on an orange plate (see the [build log](build-log.md)). The USB-A breakout is fixed to the plate with a cable tie.
- The matrix sits in a white frame with a keyring clip at two corners for hanging; the 60-pixel strip runs round the frame and the 50-pixel string runs around the window.
