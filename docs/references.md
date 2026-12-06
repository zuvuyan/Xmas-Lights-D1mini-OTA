# References

Material the project is based on or that helped during the build:

- **Adafruit Learning System: [Multi-tasking the Arduino, Part 3 — "Put it all together..."](https://learn.adafruit.com/multi-tasking-the-arduino-part-3/put-it-all-together-dot-dot-dot)**. Source of the `NeoPatterns` class and the callback-driven pattern sequencing used for the strip.
- **Gammon Forum: [How to do multiple things at once ... like cook bacon and eggs](http://www.gammon.com.au/blink)**. Background on non-blocking `millis()` programming.
- **Elementz Tech Blog: [Over the Air (OTA) Programming Using WeMos D1](https://elementztechblog.wordpress.com/2017/07/07/over-the-airota-programming-using-wemos-d1/)**. ArduinoOTA on the D1 Mini.
- **Makuna NeoPixelBus: [wiki](https://github.com/Makuna/NeoPixelBus/wiki)**. Alternative NeoPixel library for the ESP8266 (DMA/UART driven, doesn't disable interrupts). Not used yet; a candidate for the future.
- **ESP8266 Arduino core:** the board's `pins_arduino.h` for the D1 Mini defines `D0 = 16`, `D1 = 5`, `D2 = 4`, `D3 = 0`, `D4 = 2`, `D5 = 14`, `D6 = 12`, `D7 = 13`, `D8 = 15` (see the [pin map](hardware.md#pin-map)).
