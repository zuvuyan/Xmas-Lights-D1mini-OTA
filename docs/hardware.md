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
| 8 | DC bench power supply, variable 0–30 V, 10 A, 4-digit LED display, with leads, **set to 5 V** | Has an adjustable current limit and an output on/off switch. Feeds the board's screw terminal. See [Power](#power) for setup and safety. | [Amazon UK](https://www.amazon.co.uk/dp/B083SC2NP1) |
| 8a | Supply feed leads: 22 SWG wire with banana clips at the supply end | Run from the supply's output terminals to the board's screw terminal | — |
| 9 | Orange mounting plate with four black standoffs | The veroboard sits on the standoffs. Plate material and standoff size to be confirmed. | — |
| 10 | White frame and silver tinsel garland | Frame holds the matrix; tinsel is wrapped over the LED strips. Frame material to be confirmed. | — |

> Prices and availability change; the links above are the products the sign was built from.
> Only 50 pixels of the 100-LED string are used. Firmware addresses the 60 + 50 pixels as one chain (`STRIP_LENGTH 110`).

## Pin map

D1 Mini label → ESP8266 GPIO, as defined by the ESP8266 Arduino core's `pins_arduino.h` for this board:

| Label | GPIO | Used for | Notes |
|---|---|---|---|
| `D0` | 16 | Not connected | The push button is **not** on `D0`: it is wired to `RST` and resets the D1 Mini (confirmed by the builder, 6 Dec 2026). GPIO16 has no internal pull-up on ESP8266, so the pin floats. The sketch still declares it `INPUT` and reads it for a colour-on-hold feature that no button drives. |
| `D3` | 0 | Matrix data | Boot-strapping pin: must be high at reset or the chip enters flash mode instead of running the sketch. It works in this build; don't add anything that pulls this line low at power-up. |
| `D4` | 2 | Strip data (110 px) | Boot-strapping pin and the on-board LED (inverted). The on-board LED will flicker with the data stream. |
| `A0` | ADC0 | Brightness pot | D1 Mini has an on-board divider: input range 0–3.3 V reads 0–1023. |
| `5V`, `G` | — | Power | 5 V in via the USB breakout or board rail. |

## Power

| Item | Value |
|---|---|
| Supply | Variable DC bench supply, 0–30 V, 10 A, 4-digit display, **set to 5.0 V** (specs from the product title; see the note below) |
| Pixels | 256 (matrix) + 60 (strip) + 50 (string) = **366** |
| Worst case, all white, full brightness | 366 × 60 mA ≈ **22 A**, more than even this supply can deliver |

### Setting up the bench supply

This supply can output up to **30 V**, six times what the LEDs and the D1 Mini tolerate. Set it up before connecting the sign, and never leave it where the voltage knob can be bumped:

1. With the sign **disconnected** and the supply's **output switch off**, set the voltage to **5.0 V** and the current limit (see step 2). Then switch the output **on** and confirm 5.0 V with a multimeter (the front display is only as good as its calibration). Switch the output off again.
2. Set the **current limit (CC)** to about **3.3–3.5 A**, just above the firmware's total (see below). A 10 A source does not protect veroboard tracks, thin wire or small connectors; it will happily overheat them. With the limit set this low, a short circuit is held to a current the tracks can survive briefly (the voltage collapses instead).
3. Fit an **inline fuse of about 3.15 A** in the positive lead to the sign, whatever the supply does. It must be sized for the weakest part (the veroboard track, or the slide switch if it is rated lower), not for the supply. For extra protection of the 3 A connectors, a resettable fuse of about 2.5 A in each LED power lead is a cheap option.
4. With the output switch **off**, connect the sign (check polarity at the screw terminal: the board's protection against a reversed supply is **to be confirmed**, see [circuit.md](circuit.md)), then switch the output **on**. Use the output switch, not the plug, to power the sign up and down; connect and disconnect only with the output off.
5. **Check the voltage at the board under load.** The 22 SWG feed leads have about 43 mΩ per metre per conductor, so with the sign drawing current the board sees less than the supply's display shows:

   | Lead length (each way) | Drop at 2 A | Drop at 3 A |
   |---|---|---|
   | 0.5 m | 0.09 V | 0.13 V |
   | 1 m | 0.17 V | 0.26 V |
   | 2 m | 0.35 V | 0.52 V |

   This build's feed run is about **1 m** each way, so expect about **4.83 V** at the board at 2 A and about **4.74 V** at the firmware's maximum of roughly 3 A, with the supply at 5.0 V. That is fine: WS2812 pixels are typically specified for about 3.5–5.3 V. **Leave the supply at 5.0 V.**

With the sign running at full brightness, measure across the screw terminal to confirm. Aim for **4.7 V or better**. If it is lower, **shorten or thicken the leads** (or run two leads in parallel per side) rather than turning the supply up: with the load off the voltage rises again by the amount of the drop, higher voltage tightens the already-marginal 3.3 V data-line level, and the typical WS2812 maximum is about 5.3 V. Never go above about 5.2 V at the board.
6. The supply's current display now lets you **measure the real draw** and compare it with the firmware's estimate.

> **What is known about this supply:** from the product title, variable 0–30 V, 10 A, 4-digit LED display, supplied leads; from the builder, it has an adjustable **current limit** and an **output on/off switch**. The Amazon page could not be read, so over-voltage / short-circuit protection is **not confirmed**; check the manual. The supply end of the feed uses banana clips on 22 SWG wire (stated by the builder). Cover or sleeve exposed banana-clip metal so it can't short across the terminals, and terminate the board end with ferrules (or a proper connector) rather than bare strands in the screw terminal.

### What the sign needs

Estimates for the firmware at **full pot brightness** (not measurements):

| Load | Estimate |
|---|---|
| Strip chain (110 px), typical colour-wheel patterns (about one full channel per pixel ≈ 20 mA) | ≈ 2 A |
| Matrix showing white text (several dozen lit pixels × up to 60 mA) | ≈ 2–4 A |
| Both together | up to roughly 4–6 A |

### Measured current

| Conditions | Measured |
|---|---|
| D1 Mini + 8×32 matrix + 60-pixel strip, at the builder's **current brightness setting** (pot position not recorded), **50-pixel window string disconnected** | **about 0.7 A** in total |

What this tells us (the idle figures are datasheet-style estimates, not measurements):

- Just powered, with every pixel dark, the board would draw about **0.4 A**: the D1 Mini (about 80 mA) plus about 1 mA for each of the 316 connected pixels. So roughly **0.3 A** of the 0.7 A is lit pixels.
- At this setting the sign uses about a quarter of the firmware's 2.75 A LED budget, so the limiter does not engage, and the slide switch, veroboard tracks and connectors are all well inside their limits.
- It is **not** the worst case. It is at an ordinary brightness, with the 50-pixel string disconnected. The worst case (pot at maximum, white text on the matrix, a bright strip pattern, the string connected) has not been measured. The 2–4 A estimates in the table above are still unverified.

**Please measure next:**

1. Pot at maximum, strip chain running each pattern in turn (note the peak reading), matrix text in white (the fourth colour in the cycle).
2. The same with the 50-pixel window string connected. It is part of the same 110-pixel chain, so it lights with the patterns, and it adds roughly 50/60 of the strip's share.

The firmware shows its own estimate live on the **status page** at `http://xmas8266.local/` (see [build-and-flash.md](build-and-flash.md#live-status-page)); it also has a *Compare with a meter* box. Without WiFi, or with the D1 Mini on the PC, the same estimate is printed every 5 s on the serial port (115200 baud), for example `Power estimate: matrix 410 mA, strip 150 mA, LEDs 560 mA (+~80 mA D1 Mini), brightness 128/255`. Compare either with your meter at the same moment. If the meter reads noticeably higher or lower, tell me both numbers and I will adjust `MA_PER_CHANNEL` and `MA_IDLE_PER_PIXEL` to fit. Set `POWER_LOG_MS` to 0 to turn the log off.

### Firmware power limiter

Before each frame the firmware estimates the current from the pixel data and scales the frame down if it would exceed either of two limits (constants at the top of the sketch):

```
Per device   : matrix <= DEVICE_MAX_MA (2500 mA),  strip chain <= DEVICE_MAX_MA (2500 mA)
Combined     : matrix + strip <= lower of ( SUPPLY_MA ,  WIRING_MA ) - RESERVE_MA
                               = lower of ( 10000 ,  3000 ) - 250  =  2750 mA   (defaults)
```

With this supply it is the **wiring** that limits, not the supply:

| Part | Rating | Used for |
|---|---|---|
| LED leads | 22 AWG (stated by the builder) | Comfortable at 2.5 A. |
| Supply feed leads | 22 SWG (0.71 mm, about 0.40 mm², slightly thicker than 22 AWG), banana clips at the supply end (stated by the builder) | Comfortable at 3 A; the voltage drop is the issue, see below. |
| LED connectors | JST-SM, **3 A per contact** (stated by the builder) | The 5 V and GND contacts each carry the device's whole current, so each device is held to **2.5 A** (about 80 % of the rating). If the 50-pixel string is powered through the 60-pixel strip's connector, the whole 110-pixel chain is held to that 2.5 A. |
| **Slide switch** in series with the 5 V feed (stated by the builder: it disconnects the supply terminals from the rest of the board) | **unknown**; many small PCB slide switches are rated only about 0.3–0.5 A (some 1 A) | **Possibly the weakest link, and a fire risk if under-rated.** It carries the whole board current. See [Slide switch](#slide-switch-in-the-5-v-feed). |
| **Veroboard copper tracks** carrying 5 V and GND (stated by the builder) | about **2.5–3 A** for one unreinforced track (estimate, see below) | The weakest link *that has been rated*. `WIRING_MA` is **3 A for the whole board**, including the D1 Mini (`RESERVE_MA`, 250 mA), leaving **2.75 A for the LEDs**. **This assumes the slide switch is rated for it.** |
| Screw terminal, red 2-pin connectors | not checked | Typical blue 2-way terminals are rated well above 3 A. The red connectors' type is unconfirmed. |

The numbers are estimates (20 mA per colour channel, 1 mA idle per pixel), not measurements. Until the real draw is measured, keep the brightness pot below maximum and feel the leads and connectors for heat after a few minutes at full brightness.

At several amps a 5 V rail droops along thin leads, and whites turn yellow-pink toward the end of a long run. If you see that, feed 5 V into the far end of the strip chain as well.


Good practice used (or to use) with long WS2812 runs:

- A large electrolytic capacitor across the 5 V rail near the connectors (the board has one — value to be confirmed).
- A small series resistor (~330–470 Ω) in each data line close to the first pixel (the board has two resistors in this area — to be confirmed).
- Power the strips from the 5 V rail directly (the photos show two-pin red JST leads that appear to do this — to be confirmed), not through the D1 Mini's USB port.
- Common ground between the D1 Mini and every strip.

### Slide switch in the 5 V feed

The board's slide switch is wired **in series with the 5 V feed**: with it off, the supply terminals are disconnected from the rest of the veroboard (D1 Mini, USB breakout and LEDs included). So it carries the full board current, up to about 3 A at the firmware's limit.

**Action needed:** read the rating printed on the switch body or its packaging. It looks like a small metal-bodied PCB slide switch; parts of that size are often rated only **0.3–0.5 A**. Contacts passing several times their rating overheat and can melt, and this board is wrapped in tinsel. Until the rating is confirmed, keep the pot well below maximum and check the switch for warmth.

Options, best first:

1. **Bypass it.** The bench supply already has an **output on/off switch**, so the board switch is redundant. Replace it with a wire link (or leave the switch fitted but permanently *on* with a jumper across its two outer pins), and power the sign up and down with the supply's output switch.
2. **Replace it** with a switch (slide, toggle or rocker) rated for **5 A or more at 5 V DC**.
3. **Keep it** only if its marked rating is at least about 4 A (DC), and never operate it while the LEDs are lit.

If you keep a low-rated switch, tell me its rating and I will lower the firmware limit to suit it (the combined LED budget would drop to roughly the switch rating minus the D1 Mini's share).

### Veroboard power tracks

Plain stripboard copper is usually 35 µm (1 oz) and a 2.54 mm-pitch strip is about 2 mm wide, but the holes leave a neck of only about 1.0–1.2 mm. The IPC-2221 trace formula gives roughly:

| Neck width | 10 °C rise | 20 °C rise | 30 °C rise |
|---|---|---|---|
| 1.2 mm, 35 µm copper | 2.7 A | 3.7 A | 4.4 A |
| 1.0 mm, 35 µm copper | 2.4 A | 3.2 A | 3.9 A |
| 1.2 mm, 18 µm copper (cheap boards) | | 2.3 A | |

This is an estimate for a clean, intact, single track. It ignores poor solder joints and a tight, enclosed, tinsel-covered position, so the firmware's 3 A total is deliberately cautious.

**To use more than about 3 A, reinforce the high-current runs first** (from the screw terminal to the LED connectors, on both 5 V and GND):

1. Solder a length of 22 AWG (or thicker) wire along each track, tacked at every few holes, **or**
2. Bridge several adjacent tracks in parallel for 5 V and for GND, **or**
3. At minimum, tin the tracks heavily with solder (helps, but adds less than the other two).

Then raise `WIRING_MA` in the sketch, raise the supply's current limit and the fuse to match, and check the board for heat at full brightness. Each LED device stays capped at 2.5 A by its 3 A JST-SM connector regardless.

## Logic level

The ESP8266 outputs 3.3 V logic; WS2812 pixels powered from 5 V formally want ≥ 0.7 × Vdd = 3.5 V on the data pin. In practice this works for short runs from the first pixel, as it does here. If you see flicker or corruption, add a level shifter (e.g. 74HCT125 or 74AHCT125) in each data line.

## Connectors

The 3-pin black connectors on the data/power leads of the LED products (fitted to the BTF strips) are **JST-SM, rated 3 A per contact**, with **22 AWG** leads. The red 2-pin connectors seen in the photos appear to carry 5 V; their type and rating are **not yet confirmed**.

## Mechanical

- The veroboard is mounted on four standoffs on an orange plate (see the [build log](build-log.md)). The USB-A breakout is fixed to the plate with a cable tie.
- The matrix sits in a white frame with a keyring clip at two corners for hanging; the 60-pixel strip runs round the frame and the 50-pixel string runs around the window.
