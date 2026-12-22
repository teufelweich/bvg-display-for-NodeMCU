# Berlin bus departures on a round NodeMCU display

A personal Berlin bus departure board for a LOLIN NodeMCU V3 and a 1.28-inch GC9A01 display. Configure a stop, direction and walking times for each half from your phone. Both halves can use the same stop. The defaults below serve **Bismarckstr./Bergstr. in Berlin-Steglitz** (VBB stop `900063104`).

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

**Project status** — The display test, offline demo, setup wizard, live BVG departures and weather have run on the ESP8266. Long-term reliability still needs testing.

## Reading the display

The top shows the **current outdoor temperature** in °C and one **four-hour outlook** for the upper stop. The bottom shows Berlin local time. If the board loses connectivity or departure data goes stale, the status replaces the weather. The demo uses simulated weather.

Weather data comes from [Open-Meteo](https://open-meteo.com/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The device sends the upper stop’s coordinates rounded to four decimal places every 15 minutes. It groups the next four hourly weather codes by condition, favouring precipitation in a tie. A clear night uses a crescent or an approximate full-moon symbol. The temperature is a model estimate for the location.

The large number counts down to the next bus. **„nächster in“** shows how long from now until the following bus. In the preview, the 181 leaves in 4 minutes and the following 181 in 24 minutes. Missing departures appear as dashes.

- Both countdowns switch to seconds below one minute. Predictions already include delays. Cancelled buses are skipped.
- Colours indicate walking urgency without subtracting walking time. The default gradient goes from green at 6 minutes or more through yellow at 5, orange at 4 and deep orange at 3 to red at 2 minutes or less. The wizard lets you set the green and red times for each half.
- Each arc represents the first bus in its half. The arc stays full at or above the configured green time and shrinks below it. The arc shrinks towards a grey dot at zero, then expands to the next bus’s remaining time.
- Live predictions use full colour. Scheduled countdown numbers have a lighter tint. `Alt` marks stale data. `WLAN aus` indicates a lost WiFi connection.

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

```sh
pio run -e live -t upload
pio device monitor -b 9600
```

1. Scan **1 / 2** on the TFT to join the temporary password-protected `OPNV-…` network. Stay connected even if the phone reports no internet. The screen also shows the network name and key for manual entry.
2. Once connected, scan **2 / 2** or open [bvg-display.local](http://bvg-display.local/). If the name fails, use [192.168.4.1](http://192.168.4.1/). Disconnecting the phone restores the first code.
3. Select a password-protected 2.4 GHz network from **Verfügbare WLANs** and enter its password. The strongest signals appear first. Tap **Neu suchen** to refresh or type a hidden network name manually. If your phone drops the setup network during a channel change, reconnect. The wizard retries the status check for 45 seconds. Once the router assigns an IP address, the clock syncs in the background. You can save the presets immediately. Online searches need a synchronised clock.
4. Choose the top and bottom stops and directions. Keep the Steglitz presets or search for a stop and choose a bus from the next two hours. Custom routes match the exact line and destination. Use a short display label, with ae, oe, ue or ss for German characters.
5. Set **Rot bis** (probably too late) and **Grün ab** (comfortable) for each trip. Choose whole minutes from 0 to 60 with green above red. Review and tap **Speichern**. The device saves settings locally, shuts down setup WiFi and restarts.

The wizard uses local HTTP on the temporary WiFi network. Keep the QR code private. Credentials are stored in device flash without encryption. The wizard closes after 15 minutes of inactivity.

### Change settings or reset

| Button | Action |
| --- | --- |
| RST | Restart with the saved settings |
| FLASH after boot, release when **Setup** appears (5 seconds) | Reopen setup, retaining saved settings until you save |
| FLASH after boot, release when **Reset** appears (12 seconds) | Erase saved WiFi and both selections and restart setup |

Keep FLASH released during power-up and reset. Holding it during startup selects the ESP8266 bootloader.

If several serial devices are connected, run `pio device list` and identify the CH340G. For example, append `--upload-port COM9` to an upload command and `-p COM9` to the monitor command if your board appears on COM9. To compile without flashing, omit `-t upload`.

The board synchronises its clock with NTP and displays Berlin local time. It normally requests departures over HTTPS every 120 seconds, starting with [BVG transport.rest](https://v6.bvg.transport.rest/) and switching to [VBB transport.rest](https://v6.vbb.transport.rest/) on failure. To catch last-minute delays, the board can bring the next poll forward to 35 seconds before departure, keeping successful requests for a feed at least 60 seconds apart. Countdowns use the local clock between requests. A network request can briefly delay a redraw.

## Customisation and testing

| Change | File |
| --- | --- |
| Setup wizard and local storage | [setup_portal.h](esp8266/board/setup_portal.h), [page.h](esp8266/board/page.h) |
| Departure requests, fallback and polling interval | [network.h](esp8266/board/network.h) |
| Route filters and walking colours for each direction | [model.h](esp8266/board/model.h) |
| Destination labels and layout | [ui.h](esp8266/board/ui.h) |
| Arc dimensions, duration and refill animation | [arcs.h](esp8266/board/arcs.h) |
| Simulated departures | [demo.h](esp8266/board/demo.h) |

See the [ESP8266 development notes](esp8266/README.md) for provider checks, host tests and font generation.

## Credits and licence

This independent project is a fork of [AHEMOH/bvg-display-for-ESP32](https://github.com/AHEMOH/bvg-display-for-ESP32). The original [ESP32 LCD](MVV_ESP_LCD/) and [OLED](MVV_ESP_OLED/) sketches remain available. The [original README](https://github.com/AHEMOH/bvg-display-for-ESP32/blob/23053612c4bd67c6fc5ddf9f7d648a99b94a1080/README.md) covers those versions.

Project code is distributed under the [GNU GPL v3](LICENSE). Barlow Semi Condensed is included under the [SIL Open Font License](tools/fonts/OFL.txt).
