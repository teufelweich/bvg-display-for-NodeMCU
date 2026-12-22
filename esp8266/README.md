# Round display test

Open the repository root in PlatformIO. The `nodemcuv2` environment builds
`esp8266/display_test` independently of the ESP32 sketches. All TFT_eSPI
settings are in the root `platformio.ini`.

| GC9A01 | NodeMCU | GPIO |
| --- | --- | --- |
| CS | D1 | 5 |
| DC | D2 | 4 |
| RES | D0 | 16 |
| SDA (SPI MOSI) | D7 | 13 |
| SCL (SPI clock) | D5 | 14 |
| VCC | 3.3V | |
| GND | GND | |

BLK is pending electrical verification. The firmware does not drive it.

Run these commands from the repository root in a PlatformIO terminal.

```sh
pio run -e nodemcuv2
pio run -e nodemcuv2 -t upload
pio device monitor -b 9600
```

Upload uses 115200 baud. If multiple serial devices are connected, select
the CH340G port with `--upload-port COMx` for upload and `-p COMx` for the monitor.

Look for a complete yellow ring, TOP at twelve o'clock, a sample U2
departure and red, green, blue bars from left to right. The bottom number
shows uptime in seconds and should match the serial output. The sample
departure stays fixed. No network connection is needed.

## Personal departure board

Keep the diagnostic build as the default. Run these from the repository root.

| Command | Purpose |
|---|---|
| `pio run -e mock` | Repeating 400-second scenario with on-time 181 and 170 buses |
| `pio run -e live` | Configurable HTTPS board with QR-assisted setup |

Routine uploads to this project's ESP8266 are authorized. Verify the target first.
BLK worked disconnected on the tested board.
For live service follow the [phone setup instructions](../README.md#3-connect-to-live-departures).
The AP is limited to one client. The setup server binds to 192.168.4.1.
The first QR contains the temporary network key. The second opens
http://bvg-display.local/. Only save writes the settings to emulated EEPROM.
Hold FLASH after boot for 5 seconds to reconfigure or 12 seconds to erase.

The left number shows the next running bus and the right number the following
one, in whole minutes from now rounded down. Below one minute both countdowns
switch to seconds from 59 s through 0 s.
The second countdown is labelled “nächster in”. Cancelled trips are skipped.
Predictions include delays without a separate delay label. A dash means
no further service in the cache.

The upper and lower arcs show only the next running bus in each direction.
After a departure the new countdown appears immediately and its arc expands
from the centre over 780 ms. The mock demonstrates this on the 170 about
19 seconds after reset and on the 181 about 112 seconds after reset.
They fill symmetrically to 176° at each configured green time (six minutes in the demo). At zero the tips
meet in a grey dot that anchors the refill. With no bus, only the dark
grey track remains. Configure outer radius, thickness
and angular gap in `board/arcs.h`. TFT_eSPI uses inclusive radii,
so the seven-pixel stroke covers radii 111 through 117, with 110 as the inner boundary.
The antialiased glyphs are generated with `python tools/font.py` using Pillow
and Barlow Semi Condensed (license in tools/fonts/OFL.txt). The generated
header is included so normal PlatformIO builds need no font tools.
Colour uses exact seconds independently of the minute display. The wizard
spaces deep orange, orange and yellow evenly between each pair of red and green times.
RGB565 rounding means adjacent seconds can share a colour. Scheduled numbers mix 60% white into the countdown colour. Live numbers and arcs retain full colour. Alt indicates stale cached data.
WLAN aus indicates a lost connection. Expired entries are removed locally.

### Weather

The upper departure stop supplies the coordinates, even if the two rows
use different stations. If no departures provide a location, the board
requests the stop record directly. [Open-Meteo](https://open-meteo.com/en/docs)
provides current 2 m temperature, day/night and hourly WMO codes. The board
chooses the most frequent condition in the next four hourly samples, breaking
ties in favour of precipitation. It refreshes every 15 minutes, retries after
5 minutes on failure, and hides samples an hour old. Clear nights use a mean
lunar cycle to approximate a full moon within one day of full phase.
See [weather tests](../tests/weather.cpp) and [data attribution](../README.md#reading-the-display).

### Provider checks on 2026-12-21

The [original sketch](../MVV_ESP_LCD/MVV_ESP_LCD.ino) separates departure data
from drawing. The [alternative board](https://github.com/NikBLN/weilSieDichLieben)
uses a table with cancellation labels. The initial candidate request returned
12 records with string line names and no explicit delay in the first record.
Its README prohibits third-party scripts. No client for it is included.

The initial BVG request returned only four records. With a 120-minute horizon
and 32 results, [BVG](https://v6.bvg.transport.rest/) returned 24 and
[VBB](https://v6.vbb.transport.rest/) returned 25. Both document public
unauthenticated access at 100 requests/minute. Both showed predicted and
schedule-only departures and a 181 running one minute early. Two successful
samples each cannot establish relative accuracy or sustained availability.
They share infrastructure and may fail together.

The night query confirmed N81 towards U Walther-Schreiber-Platz.
Trip stopovers confirmed S Priesterweg (900058102) after the origin on sampled
170 trips to Baumschulenstr./Fähre and U Blaschkoallee. Unknown short turns
are excluded. The board does not verify diversions trip by trip.

Each feed starts with BVG. Successful requests normally start 120 seconds
apart. For a nearby departure the next request targets 35 seconds before
departure, with at least 60 seconds between starts. Request or parsing errors alternate providers
after 5 to 160 seconds. The most overdue request runs first. Two custom
directions at one stop share a request. The default routes use separate
downstream stop filters.
Custom selections match the chosen bus line and destination exactly. The parser expects the
departures array first. TLS uses ISRG Root X2 and X1 from the Windows trust
store. Recheck chains if both endpoints fail. NTP must sync before fetching.

### Verification

Build live first to install ArduinoJson. On a host with a C++17 compiler run
`c++ -std=c++17 -I.pio/libdeps/live/ArduinoJson/src tests/board.cpp -o board-test`
and run the resulting executable. Optional arguments are paths to raw JSON
departures responses containing at least two matching buses per direction.
Use `--night` before an N81-only fixture to test the overnight service.
Build `tests/weather.cpp` and `tests/preview.cpp` with the same flags.
Run the preview with the argument `seconds` to check unit alignment during
the countdown. Run `node tests/wizard.cjs` to check WiFi selection.

On hardware check curved edges, umlaut, countdown transitions and WiFi recovery.
Watch free heap at 9600 baud over repeated polls. HTTPS runs synchronously
and may delay a redraw. The next frame recomputes from absolute time.
The serial log prints `Minutes` when a displayed minute value changes.
The four numbers are upper next, upper following, lower next and lower
following. Zero means the seconds countdown is visible. A missing bus
is logged as -1. Compare these values with the website at the same time,
allowing for its brief “Jetzt” display after a bus is due.
