# Circuit

> **Status: drafted from the construction photos and the firmware.** The veroboard was hand-wired and no schematic was kept. Each statement below is tagged:
>
> - **[code]**: required by the firmware, so certain.
> - **[photo]**: seen in the construction photos.
> - **[tbc]**: inferred, to be confirmed against the physical board (continuity-test it before relying on it).

## Block diagram

```mermaid
flowchart LR
    PSU["Bench supply 10 A, set to 5 V<br/>(+ inline fuse, 22 SWG leads)"] --> TERM["2-way screw terminal"]
    TERM --> SW["Slide switch, in series with the 5 V feed<br/>(rating UNKNOWN, carries all board current)"]
    SW --> RAIL["5 V / GND rails<br/>(electrolytic + ceramic caps, protection diode(s))"]
    RAIL -->|"2-pin JST (red)"| LEDPWR["LED power: matrix, strip, string"]
    RAIL --> USBA["USB-A breakout socket"]
    USBA -->|"15 cm micro-USB lead"| D1["D1 Mini (ESP8266)"]
    D1 -- "D3 (GPIO0) via 220 ohm series resistor" --> MAT["8x32 matrix DIN"]
    D1 -- "D4 (GPIO2) via 220 ohm series resistor" --> STR["Strip DIN: 60 px then 50 px"]
    POT["Trimmer pot"] -- "wiper" --> D1A["A0"]
    BTN["Push button"] -- "to GND: resets the D1 Mini" --> RST["RST"]
```

## Signals required by the firmware **[code]**

| Function | D1 Mini pin | Details |
|---|---|---|
| Matrix data | `D3` / GPIO0 | 32 × 8 matrix, first pixel top-left, wired in columns, zigzag (`NEO_MATRIX_TOP + LEFT + COLUMNS + ZIGZAG`), GRB, 800 kHz |
| Strip data | `D4` / GPIO2 | 110 pixels chained, GRB, 800 kHz |
| Brightness | `A0` | 0–1023 mapped to brightness 0–255. Brightness 0 turns everything off. |
| Button | `RST` (not a GPIO) | Hardware reset only. The sketch still reads `D0` / GPIO16 for a colour-on-hold feature, but nothing is connected to `D0`, so that code does nothing useful. |
| Common | `G` (GND) | All LED grounds joined to the D1 Mini GND |

## What the photos show **[photo]**

Board: [top view](images/02-veroboard-populated-top.jpg), [D1 Mini removed](images/04-veroboard-d1mini-removed.jpg), [detail](images/05-veroboard-detail.jpg), [current](images/13-board-current-2026.jpg).

- Two 8-pin female socket strips for the D1 Mini.
- A **2-way blue screw terminal** at the bottom edge with a blue lead going off the board (5 V in).
- A **tactile push button** next to the terminal.
- A **blue trimmer potentiometer** and a **radial electrolytic capacitor** (value not legible in the photos) at the left edge.
- A **yellow ceramic capacitor** and a second small **red/brown ceramic disc capacitor** (value not legible).
- A **slide switch** (small, SPDT-style) with a white wire.
- **Two blue axial resistors**, each with black sleeving over one lead, near the connector end, and at least one **small black axial diode** near the connector cluster. The black round heads at the board corners are standoff screws, not components.
- A cluster of **black 3-pin connectors** at the top-left of the board with red, green, yellow, orange, brown and blue wires heading off to the LED products.
- The **USB-A breakout board** sits off the right-hand edge; its **VBUS and GND** pins are wired to the board ([bare plate photo](images/07-base-plate-standoffs-usb-breakout.jpg)) so that a short micro-USB lead can power (and program) the D1 Mini from the board's 5 V rail.

## Open questions **[tbc]**

Please fill these in from the physical board, then delete this list.

1. **Slide switch rating**: the switch is in series with the 5 V feed (it disconnects the supply terminals from the rest of the board, per the builder) so it carries all board current. What is the rating marked on it? See [hardware.md](hardware.md#slide-switch-in-the-5-v-feed).
2. **Resistors**: ~~values and what they are in series with~~ answered by the builder on 6 Dec 2026: the two blue axial resistors are **220 Ω each** (measured), one in series with the matrix data line (`D3`) and one with the strip data line (`D4`). There is no pull-up on `D0`; the push button is on `RST`, not `D0`.
3. **Diodes**: which of them are reverse-polarity protection on the 5 V input, and which (if any) isolate USB from the board rail.
4. **Capacitors**: electrolytic value and voltage (typical 470–1000 µF / 10 V), and what the ceramic discs decouple.
5. **Trimmer value**: ~~marking hard to read~~ the legend on top reads **103 = 10 kΩ** (builder, 6 Dec 2026). Still to confirm: what it is wired between (3V3 and GND?) so that the wiper stays within the 0–3.3 V `A0` range. The status page's `pot_raw` reading can show this: if it reaches 1023 well before the end of the pot's travel, it is fed from 5 V.
6. **Wire colours** for each connector (data / 5 V / GND) per LED product.
7. **Power tracks**: which tracks carry 5 V and GND from the screw terminal to the LED connectors, how many run in parallel, and whether any are reinforced with solder or wire (they are plain veroboard copper; see [hardware.md](hardware.md#veroboard-power-tracks)).
8. **Reverse-polarity protection** at the screw terminal: does a diode block a reversed supply? (Matters more now that the source can deliver 10 A.)
9. **Is the 5 V from the screw terminal the only supply?** Both the USB-A breakout and the LED power leads appear to hang off the same 5 V rail.

When these are known, this page should gain a proper schematic (KiCad or an SVG export) and a veroboard layout drawing.

## Safety notes

- The bench supply can output 30 V. Set and check it at **5.0 V with nothing connected** before attaching the sign (see [hardware.md](hardware.md#power)). Use an inline fuse of about 3.15 A (sized for the veroboard track, the weakest part) and heat-shrink exposed joints; a 10 A source will not protect tracks or thin wire.
- Never power the LEDs through the D1 Mini USB port. Use the supply rail.
- Always connect GND before the data line when hot-plugging a pixel strip.
