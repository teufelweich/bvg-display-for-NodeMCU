# OPNV — Personal Berlin Bus Departure Display

## 1. Project status

The hardware setup is complete and the display is working.

Preserve the existing working configuration, display driver,
pin assignments and PlatformIO environment.

Inspect the repository before making changes.

## 2. Hardware

- LOLIN NodeMCU V3
- ESP8266
- CH340G USB serial converter
- GC9A01 1.28-inch circular TFT
- Resolution: 240 × 240 pixels
- PlatformIO with Arduino framework
- Serial monitor: 9600 baud

Originally planned wiring:

| Display | NodeMCU |
|---------|---------|
| CS      | D1      |
| DC      | D2      |
| RES     | D0      |
| SDA     | D7      |
| SCL     | D5      |
| VCC     | 3V3     |
| GND     | GND     |

The existing working configuration takes precedence.

## 3. Reference projects

Original ESP32 departure display:
https://github.com/AHEMOH/bvg-display-for-ESP32

Alternative departure board with real-time information:
https://github.com/NikBLN/weilSieDichLieben

Investigate both implementations and reuse suitable concepts.
Adapt everything to ESP8266 memory constraints.

## 4. Station configuration

Station: Bismarckstr./Bergstr.
Location: Berlin-Steglitz
VBB Stop ID: 900063104

Only show buses.

### Upper display section

- Line 181 towards U Walther-Schreiber-Platz
- Include N81 towards U Walther-Schreiber-Platz at night
- Exclude the opposite direction
- Display the actual line number

### Lower display section

- Line 170 towards S Priesterweg
- Normal final destination: Baumschulenstr./Fähre
- Display destination as S Priesterweg
- Exclude buses towards Rathaus Steglitz

IMPORTANT: S Priesterweg is an intermediate stop.
Do not filter exclusively by matching the final destination
against "S Priesterweg".

Where possible, verify that short-running services actually
reach the desired destination.

## 5. Departure data providers

### Evaluated candidate (excluded from firmware)

The project README prohibits third-party scripts. Do not query this API again.

https://api.weilsiedichlieben.de/v1

Example request:

https://api.weilsiedichlieben.de/v1/departures?stop=900063104&products=bus&results=12&lang=de

### Primary provider

https://v6.bvg.transport.rest

Example request:

https://v6.bvg.transport.rest/stops/900063104/departures?results=12&bus=true

### Requirements

- Use https://v6.vbb.transport.rest as the public fallback.
- Retain the initial comparison and test permitted providers with real responses.
- Compare real-time information and reliability.
- Verify that API usage is permitted.
- Do not assume one provider is more accurate without testing.
- Implement a common departure data structure.
- Allow switching providers and automatic fallback.
- Filter unwanted lines and directions.
- Retrieve enough departures to populate both sections.
- Initially refresh every 120 seconds.
- Update countdowns locally every second.

## 6. Real-time departure calculations

Relevant API fields:

- plannedWhen
- when
- delay
- cancelled
- direction
- line
- product
- remarks

Use predicted departure times whenever available.

Calculate delay from the difference between expected and
scheduled timestamps, or use the verified API delay field.

Never add the delay twice.

Synchronize system time using NTP.
Handle Europe/Berlin daylight saving time correctly.
Avoid hardcoded timezone offsets.

Display schedule-only departures distinctly when real-time
information is unavailable.

Do not treat missing delay information as confirmed punctuality.

Exclude cancellations entirely. Apply delays to predictions without displaying delay labels.

## 7. Walking-time colour system

This is an important personal preference.

Always display the ACTUAL remaining departure time.

Do not subtract walking time.
Do not display a leave-home countdown.
Do not hide departures that are difficult to reach.

The user wants to develop an intuitive understanding of
departure times and walking speed.

Use colour to indicate urgency.

The continuous RGB565 gradient is a core requirement. Interpolate each
channel linearly between adjacent anchors, rounding to the nearest
representable channel value. Clamp outside the range.

| Actual seconds remaining | Colour | RGB565 |
|---|---|---|
| >= 360 | Pure green | 0x07E0 |
| 300 | Pure yellow | 0xFFE0 |
| 240 | Orange | 0xFD20 |
| 180 | Deep orange | 0xFA20 |
| <= 120 | Pure red | 0xF800 |

Recalculate every second for both primary and following departures
in both directions. Use predicted departure time when available.
Never calculate colour from rounded minutes. Keep anchor times
independently configurable per direction.

## 8. Display design

Visual inspiration: traditional Berlin BVG departure boards.

- Black background
- BVG yellow line badges with black numbers, countdown arcs and a horizontal divider
- Place both destination labels beside the centre divider, below the upper countdowns and above the lower ones.
- Antialiased typography with explicit units. Below 60 seconds, count down
  from 59 s through 0 s for both buses in both sections.
- Use tabular digits at every size and reserve two places for seconds to keep units fixed.
- Yellow destination labels
- Large colour-coded departure numbers
- Smaller following departure numbers
- Current local time at the bottom
- Show the upper stop's Open-Meteo temperature in whole degrees Celsius and the most frequent
  condition of the next four hourly forecasts at the top. Prioritise
  precipitation in ties. Use a moon for clear nights.
- Two fixed departure sections
- German labels
- High readability from a distance

Upper section:
181 — U Walther-Schreiber-Platz

Lower section:
170 — S Priesterweg

Show the next two non-cancelled departures for each section.
Label the following bus “nächster in” without a separate interval label.
Use a neutral grey divider between sections.
Show only on-time running buses in the hardware demo and layout preview.
Do not display cancellation notices or use countdown slots for cancellations.

### Circular countdown arcs

Centre both arcs at (120,120), with 181/N81 at 12 o'clock and 170 at
6 o'clock. Use a 117 px outer radius, 110 px inner boundary, 7 px
thickness and 176° maximum span. Leave gaps at 3 and 9 o'clock.
Use rounded, antialiased ends and a #202020 track. Keep radius,
thickness, gap and duration configurable.

Each second, calculate span = 176° × clamp(remaining seconds / green seconds, 0, 1)
for each primary bus. Draw from centre angle minus half the span to
centre angle plus half the span. Use the same uniform colour as the
primary countdown. Respect increases in predicted time immediately.
At zero keep a grey dot at the centre of the arc until the refill begins.
Show track only without a valid bus. Following buses have
no arcs. Update changed regions without clearing the display.

On departure rollover, ease the arc outward symmetrically over 780 ms to
the new bus's actual span, using its colour throughout. Switch the number
immediately. Ordinary prediction updates do not trigger this animation.

Optimize positioning for the circular 240×240 display.
Avoid clipping text at the curved edges.

Use shortened destination names where necessary.

Avoid unnecessary animations, clutter and screen flickering.

Update only changed display regions where practical.

## 9. Reliability and performance

- Non-blocking program structure where practical
- Automatic WiFi reconnection
- API retry with backoff
- Cached departure information
- Visible stale-data indication
- Secure HTTPS certificate validation
- Memory-efficient JSON parsing
- Avoid full-screen framebuffers
- Avoid unnecessary heap fragmentation
- Keep WiFi credentials out of Git
- Never print passwords to serial output

## 10. Phone setup

The live build starts an access point on first boot. Show the WiFi QR until
a client joins, then switch to http://bvg-display.local/ and show the fallback
192.168.4.1 address. Restore the WiFi QR when the client disconnects.
Use a four-step local wizard for WiFi, two independent bus selections and
review. Allow the same stop twice. Preserve the Steglitz presets. Save only
after confirmation and stop setup on restart or after 15 idle minutes.
List nearby SSIDs by signal strength, with refresh and manual entry for hidden networks.
Proceed to station selection once DHCP succeeds. Sync time in the background,
requiring a valid clock for HTTPS and allowing the presets to be saved while waiting.
Each half uses its own red and green minutes. Green sets the full arc
duration. Space intermediate colour anchors evenly. Use the green threshold for the demo too. Blend scheduled numbers with 60% white and keep live numbers fully coloured.
RST restarts. Hold FLASH after boot, releasing at 5 s for setup or 12 s
to erase settings. Never require holding GPIO0 low during power-up.

### Future features

These are optional and should follow a working core display.

- Configurable refresh interval
- Automatic nighttime brightness adjustment
- OTA firmware updates
- Provider diagnostics

## 11. Recommended implementation order

1. Preserve and inspect the working hardware setup.
2. Implement WiFi and NTP synchronization.
3. Test both departure APIs.
4. Inspect real station responses and direction names.
5. Implement departure filtering.
6. Implement real-time delay calculations.
7. Implement the circular display layout using mock data.
8. Integrate live departures.
9. Verify continuous second-based RGB565 gradients on all four countdowns.
10. Add error handling and reconnection.
11. Optimize memory usage and display performance.
12. Implement optional configuration features.

## 12. Development workflow

Work autonomously where possible.

- Inspect existing code before editing.
- Preserve working functionality.
- Compile after meaningful changes.
- Resolve build errors independently.
- Test using simulated API responses where appropriate.
- Verify colour thresholds and direction filtering.
- Report remaining hardware testing requirements.
- Keep documentation synchronized with implementation.
- The user authorizes routine firmware uploads to this project's ESP8266 without asking again. Verify the target before flashing.

The goal is a reliable, always-on personal departure board
that can be understood at a glance while getting ready
to leave home.
