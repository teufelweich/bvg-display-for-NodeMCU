# Berlin bus departures on a round NodeMCU display

A personal departure board for **Bismarckstr./Bergstr. in Berlin-Steglitz** (VBB stop `900063104`). A LOLIN NodeMCU V3 drives a 1.28-inch GC9A01 display. Each half shows the next two buses going in one direction.

<p align="center">
  <img src="images/nodemcu-demo.png" width="320" alt="Simulated departure board showing the 181 in 4 and 24 minutes and the 170 in 2 and 12 minutes">
  <br>
  <em>Preview rendered from the firmware layout with simulated departures.</em>
</p>

| Section | Line | Direction |
| --- | --- | --- |
| Upper | 181 or N81 | U Walther-Schreiber-Platz |
| Lower | 170 | S Priesterweg |

S Priesterweg is an intermediate stop. The firmware recognises selected 170 destinations beyond it, including Baumschulenstr./Fähre and U Blaschkoallee. It excludes Rathaus Steglitz services. It does not check individual trips for diversions.

**Project status** — The display test and offline demo have run on the ESP8266. The live firmware builds and its parser has passed tests with captured BVG and VBB responses. End-to-end WiFi, HTTPS and long-running operation still need verification on the device.

## Reading the display

The large number counts down to the next bus. **„nächster in“** shows how long from now until the following bus. In the preview, the 181 leaves in 4 minutes and the following 181 in 24 minutes. Missing departures appear as dashes.

- Both countdowns switch to seconds below one minute. Predictions already include delays. Cancelled buses are skipped.
- Colours indicate walking urgency without subtracting walking time. They change continuously from green at 6 minutes or more through yellow at 5, orange at 4 and deep orange at 3 to red at 2 minutes or less.
- Each arc represents the first bus in its half. A full arc means at least 10 minutes. It shrinks towards a grey dot at zero, then expands to the next bus’s remaining time.
- `Plan` marks a scheduled time without a confirmed prediction. `Alt` marks stale data. `WLAN aus` indicates a lost WiFi connection.

## Hardware and wiring

Use a LOLIN NodeMCU V3 (ESP8266 with CH340G USB serial), a 240 × 240 GC9A01 SPI display, jumper wires and a USB data cable. Disconnect USB power before wiring. Follow the printed pin labels.

| GC9A01 | NodeMCU | GPIO |
| --- | --- | --- |
| BLK | Left disconnected on the tested module | — |
| CS | D1 | 5 |
| DC | D2 | 4 |
| RES | D0 | 16 |
| SDA (SPI MOSI) | D7 | 13 |
| SCL (SPI clock) | D5 | 14 |
| VCC | 3V3 | — |
| GND | GND | — |

The tested module lights its backlight with BLK open. Other modules may differ. The firmware does not drive BLK.

## Build and upload

Open the repository root in PlatformIO and run the commands below in a PlatformIO terminal. [platformio.ini](platformio.ini) selects the Arduino framework, configures TFT_eSPI and sets upload speed to 115200 baud and serial output to 9600 baud.

### 1. Check the wiring

```sh
pio run -e nodemcuv2 -t upload
```

This is the default environment. Look for a yellow ring, a sample U2 departure, red, green and blue bars, and an increasing uptime counter.

### 2. Try the bus display offline

```sh
pio run -e mock -t upload
```

The demo needs no credentials. It repeats every 400 seconds. Watch the lower arc refill about 19 seconds after reset.

### 3. Connect to live departures

Create `esp8266/board/secrets.h` locally with your WiFi details.

```cpp
#pragma once
#define OPNV_SSID "your-network"
#define OPNV_PASSWORD "your-password"
```

Git ignores this file. Keep compiled live firmware private because it contains the credentials. Without the file the display shows `WLAN Setup`. WiFi and station settings currently require recompilation.

```sh
pio run -e live -t upload
pio device monitor -b 9600
```

If several serial devices are connected, run `pio device list` and identify the CH340G. For example, append `--upload-port COM9` to an upload command and `-p COM9` to the monitor command if your board appears on COM9. To compile without flashing, omit `-t upload`.

The board synchronises its clock with NTP and displays Berlin local time. It requests departures over HTTPS every 120 seconds, starting with [BVG transport.rest](https://v6.bvg.transport.rest/) and switching to [VBB transport.rest](https://v6.vbb.transport.rest/) on failure. Countdowns use the local clock between requests. A network request can briefly delay a redraw.

## Customisation and testing

| Change | File |
| --- | --- |
| Stop ID, preferred provider and polling interval | [main.cpp](esp8266/board/main.cpp) |
| Route filters and walking colours for each direction | [model.h](esp8266/board/model.h) |
| Destination labels and layout | [ui.h](esp8266/board/ui.h) |
| Arc dimensions, duration and refill animation | [arcs.h](esp8266/board/arcs.h) |
| Simulated departures | [demo.h](esp8266/board/demo.h) |

For a different stop, update the stop ID, route filters and labels together. See the [ESP8266 development notes](esp8266/README.md) for provider checks, host tests and font generation.

## Credits and licence

This independent project is a fork of [AHEMOH/bvg-display-for-ESP32](https://github.com/AHEMOH/bvg-display-for-ESP32). The original [ESP32 LCD](MVV_ESP_LCD/) and [OLED](MVV_ESP_OLED/) sketches remain available. The [original README](https://github.com/AHEMOH/bvg-display-for-ESP32/blob/23053612c4bd67c6fc5ddf9f7d648a99b94a1080/README.md) covers those versions.

Project code is distributed under the [GNU GPL v3](LICENSE). Barlow Semi Condensed is included under the [SIL Open Font License](tools/fonts/OFL.txt).
