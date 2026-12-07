# Build and flash

## 1. Install the tools

**Arduino IDE 2.x** or **arduino-cli**, plus:

- ESP8266 board support. In the IDE add `http://arduino.esp8266.com/stable/package_esp8266com_index.json` to *Additional Boards Manager URLs*, then install **esp8266 by ESP8266 Community**. The project was built and compile-tested with core **2.7.4**.
- Libraries (Library Manager):
  - **Adafruit NeoPixel**
  - **Adafruit GFX Library** (and its dependency **Adafruit BusIO**)
  - **Adafruit NeoMatrix**

Compile-tested with Adafruit NeoPixel 1.15.5, GFX 1.12.6, NeoMatrix 1.3.3, BusIO 1.17.4. The current sketch uses about 377 kB of flash (36 %) and 32.2 kB of RAM (39 %) on the D1 Mini, so there is plenty of room for more features.

## 2. Configure WiFi

```
cd firmware/Xmas-Lights-D1mini-OTA
cp secrets.example.h secrets.h        # Windows: copy secrets.example.h secrets.h
```

Edit `secrets.h` and set `STASSID` and `STAPSK` to your 2.4 GHz network. Also set `SITE_LATITUDE` and `SITE_LONGITUDE` to your approximate position in decimal degrees (north and east positive; about 0.1 degree is plenty). The dusk-to-night schedule uses them to work out sunset, and the sketch will not compile without them. `secrets.h` is git-ignored; never commit it, so your location stays out of the repository. (The ESP8266 does not support 5 GHz.)

## 3. Compile

Board: **LOLIN(WEMOS) D1 R2 & mini** (`esp8266:esp8266:d1_mini`).

```
arduino-cli compile --fqbn esp8266:esp8266:d1_mini firmware/Xmas-Lights-D1mini-OTA
```

## 4. First flash over USB

Connect the D1 Mini to your PC by micro-USB. On the finished sign the D1 Mini is normally fed by the short lead from the board's USB-A breakout; unplug that lead and disconnect the 5 V supply first so that two supplies are not feeding the module at once.

```
arduino-cli upload -p COM5 --fqbn esp8266:esp8266:d1_mini firmware/Xmas-Lights-D1mini-OTA
```

Replace `COM5` with your port (`arduino-cli board list`). In the IDE: select the board and port, then Upload.

Open the serial monitor at **115200 baud**. (Every 5 s it also prints a `Power estimate:` line with the firmware's estimate of the LED current; see [hardware.md](hardware.md#measured-current).) You should see:

```
Booting
Ready
IP address: 192.168.x.x
```

The lights start immediately, even without WiFi; "Ready" and the IP address appear once the connection is up. If they never appear, check the SSID/password in `secrets.h` and that you are on a 2.4 GHz network. The sign retries the connection every 30 s.

## 5. Update over the air

Once the sign is on your network it advertises itself as **`xmas8266`** on port **8266** (set in `setup()`).

**Arduino IDE:** *Tools → Port → Network ports → xmas8266 at 192.168.x.x*, then Upload. (Your PC must be on the same network and allow mDNS/Bonjour.)

**Command line**, using the `espota.py` script that ships with the ESP8266 core:

```
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --output-dir build firmware/Xmas-Lights-D1mini-OTA
python "%LOCALAPPDATA%\Arduino15\packages\esp8266\hardware\esp8266\2.7.4\tools\espota.py" -i 192.168.x.x -p 8266 -f build\Xmas-Lights-D1mini-OTA.ino.bin
```

(On macOS/Linux the core lives under `~/Library/Arduino15` or `~/.arduino15`.)

**OTA password (recommended):** by default anyone on your WiFi can flash the sign. Uncomment and set `OTAPSK` in `secrets.h`, flash once, and from then on the IDE (or `espota.py ... -a <password>`) must supply the same password.

## 6. Check it's alive

- The strip should start with a blue scanner, then cycle through patterns.
- The matrix should scroll **"Merry Xmas!"** fully across and off the left edge, then restart in the next colour.
- The trimmer pot should change brightness smoothly (turning it fully down switches everything off).
- The push button is a hardware reset: pressing it restarts the D1 Mini, and the strip and scroll start again from the beginning. It does not change the text colour.

To change the message, edit `MESSAGE` near the top of the sketch.

## Live status page

Once the sign is on WiFi it serves a small page you can open from any phone or PC on the same network:

- **`http://xmas8266.local/`**, or the sign's IP address (printed on the serial port at boot, and listed as `xmas8266` in your router's client list). If `.local` doesn't resolve on your PC, use the IP address.
- **Layout, top to bottom:** a **live picture of the matrix** at the very top (a 32 × 8 grid of dots, redrawn four times a second from the sign's own pixel data, so you can see the scrolling text, the time and the animations from your phone or PC; it is a series of snapshots, so it is not quite as smooth as the real display (the text scrolls about 7 columns a second), and the colours are the ones the program drew, before the brightness pot's dimming), then the controls (*Schedule*, *Pattern* with a "Now running" indicator, *Scrolling text*), then a short *Status* block (brightness, uptime, WiFi, free memory), then everything about power at the bottom (*Power (estimates)* and *Compare with a meter*).
- It refreshes every second and shows: brightness and the pot's raw reading, the firmware's current estimate for the matrix, the strip chain and the total (with the D1 Mini's typical 80 mA added), the LED budget, whether the **limiter is engaged**, the **peak** estimate since boot (with a *Reset peak* button), the current pattern, uptime, WiFi signal and free memory.
- **Compare with a meter:** type the bench supply's reading in amps into the box and it shows *meter ÷ estimate*. Send me that ratio together with the pot position and the matching figures from the page.
- **Scrolling text:** type up to 30 characters into the *Scrolling text* box and press *Set text* (or Enter). The scroll restarts from the right-hand edge with the new text. Only ordinary keyboard characters (printable ASCII) are kept, because the matrix font has nothing else; anything else is dropped, spaces at both ends are trimmed, and the box shows what the sign actually accepted. Leaving the box empty and pressing *Set text* restores the default text. The custom text is held in RAM only, so the sign always starts on the default after a power-up or reset. **The default follows the date:** it is **"Merry Xmas!"** until the end of December and switches by itself to **"Happy New Year!"** at midnight on 1 January (within one scroll pass of midnight), for the rest of January, then back to "Merry Xmas!" on 1 February. It uses the NTP clock, so until the clock is set (a few seconds after power-up) it shows "Merry Xmas!". Text you type yourself is never replaced.
- **Time and days to Xmas:** tick *Also show the time and the days to Xmas, in turn with the text* (in the *Scrolling text* section) and each pass of the scroll rotates through your text, then the **time** (24-hour, hours and minutes, e.g. `16:04`), then the **days to Xmas** (e.g. `19 days to Xmas`, `1 day to Xmas`, `Xmas Day!` on the 25th, and the count to next year's from 26 December). **In January the days-to-Xmas step is skipped** (it would only read "358 days to Xmas"), so the rotation is just the text and the time. It uses the sign's NTP clock, so if the clock is not set it just keeps showing your text. Like the text, the tick box is held in RAM only: it is cleared on every power-up or reset. Setting new text restarts the scroll on the text.
- **Random animations:** tick *Also add a random animation at the end of the rotation* and, after the text (and the time and days to Xmas, if that box is ticked too), the matrix plays one of six pixel-art animations, then the rotation starts again from the text. With only this box ticked the sign alternates text and animation. The animations are a **festive line-up** (candy cane, tree with twinkling star and blinking baubles, present, snowman), **Santa's sleigh** with a galloping reindeer driving across, a drifting **holly garland** with white sparkles, **snowfall**, **twinkle** (random coloured pixels fading) and **fireworks**. Each runs about 10 seconds (the sleigh until it has crossed) and the same one is never chosen twice running. The pictures are small character grids near the top of the animation section of the sketch (letters are colours, `.` is off), so they are easy to redraw. The box is held in RAM only: cleared on every power-up or reset.
- **Pattern:** the *Pattern* dropdown chooses what the strip chain runs. **Auto cycle** goes through all five patterns in turn (the default). Picking one of *Rainbow cycle*, *Theater chase*, *Color wipe*, *Scanner* or *Fade* switches to it straight away and keeps repeating it, with fresh random colours each time round. Choosing Auto cycle again lets the running pattern finish and then carries on with the rotation. As with the text, the choice is held in RAM only, so the sign starts in Auto cycle after a power-up or reset. The matrix text is not affected.
- **Schedule (dusk to night):** by default the lights come on **1 hour before sunset** and go off at **01:00**, every day, by themselves. While they are off the strip and matrix are blank (the power estimate drops to the idle floor), but WiFi, OTA and this page carry on. The *Schedule* section shows the sign's clock, today's sunset, the on and off times and whether the lights are on. Its *Lights* dropdown can force **Always on** or **Always off** (the schedule resumes when you choose *Follow the schedule*), and you can change the on offset (minutes after sunset, negative = before) and the off time, then press *Apply*. How it works:
  - The clock comes from NTP (`pool.ntp.org`, then `time.google.com`) once the sign joins WiFi, with UK time and daylight saving built in (`TZ_Europe_London`; change `SCHED_TZ` in the sketch for another zone).
  - Sunset is calculated on the sign from `SITE_LATITUDE` and `SITE_LONGITUDE` in `secrets.h`, to within a minute or two. No web service is used for it.
  - **If the clock has not been set** (for example no WiFi since power-up), the lights **stay on** until the time is known.
  - The schedule settings are held in RAM only, so a power-up or reset returns to the defaults above with the schedule active.
  - Blanked LEDs still draw their small idle current, and the D1 Mini keeps running. To use no power at night, switch the supply off.
- `http://xmas8266.local/status` returns the readings as JSON. `GET /schedule` returns the schedule state as JSON, and `POST /schedule` sets any of `mode` (`schedule`, `on`, `off`), `offset` (minutes, -300 to 300) and `off` (a time like `01:00`); invalid input is rejected and nothing changes. `GET /message` returns the current text, and `POST /message` with a form field `text` sets it. `GET /clockmsg` returns `1` or `0` for the time-and-days rotation, `POST /clockmsg` with a form field `on` (`1` or `0`) sets it, `GET /animations` returns `1` or `0` and `POST /animations` with a form field `on` (`1` or `0`) sets it, and `GET /display` returns a snapshot of the matrix as 768 bytes (red, green, blue for each of the 256 pixels, row by row from the top left), which the page's picture uses, and `GET /shown` returns, as plain text, what is on the matrix right now (the scrolling text, or `[animation: name]`). `GET /pattern` returns the pattern mode (`auto` or `1` to `5`), and `POST /pattern` with a form field `mode` (`auto`, or `1` = rainbow cycle, `2` = theater chase, `3` = color wipe, `4` = scanner, `5` = fade) sets it. Anything else is rejected with an error.

The page is **read-only** apart from *Reset peak*, the scrolling-text box and the pattern dropdown, but it has **no password**: anyone on your WiFi can open it, reset the peak, change the text and change the pattern. It needs no serial cable, so it works while the sign is wired up and running on the bench supply.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Won't boot, or enters flash mode after power-up | `D3`/`D4` are boot-strapping pins; something is pulling them low at reset |
| Matrix shows scrambled or mirrored text | Check the layout flags in the `Adafruit_NeoMatrix` constructor against how the matrix is oriented |
| Random flicker or wrong colours at the start of a strip | 3.3 V data into 5 V pixels is marginal; add a level shifter and a series resistor |
| Resets or dims when bright | Supply or leads overloaded, or voltage drop along the leads; check the supply is set to 5.0 V, turn the brightness down, and see the power notes in [hardware.md](hardware.md#power) |
| `espota.py` says `No response from device`, `Listen Failed` or `No Answer` | Often transient: it picks a random local port and the sign may be busy or rebooting. Just run it again. After a successful upload the sign reboots, so an immediate second attempt will always fail. Add `-d` for detail. If it never answers, check the PC and sign are on the same subnet and that nothing blocks UDP 8266 or the PC's inbound TCP. |
| OTA port doesn't appear | Different subnet/VLAN, firewall blocking UDP 5353 (mDNS), or the sign isn't on WiFi |
