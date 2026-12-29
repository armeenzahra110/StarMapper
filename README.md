
# StarMapper
StarMapper is a portable sky-brightness meter built around a TSL2591 light sensor, a 650 nm IR-cut filter and a 3D-printed optical baffle. The baffle restricts the sensor's field of view to a 20° cone pointed at the zenith — the same approach commercial Sky Quality Meters use. Readings are tagged with position and UTC time from a GNSS receiver and written to an SD card as CSV. It was built to measure how bright the night sky has become over Gujranwala.

## Hardware

| Component | Role | Interface |
|---|---|---|
| ESP32-S3-DevKitC-1 N16R8 | Microcontroller — sampling, logging, display | USB |
| TSL2591 | Light sensor; auto-ranges across four gain settings (1×, 25×, 428×, 9876×) at 300 ms integration | I2C `0x29` |
| SH1106 OLED, 128×64 | Live readout of lux, active gain and satellite count | I2C `0x3C` |
| INA219 | Supply voltage and current monitor, for power budgeting | I2C `0x40` |
| GNSS receiver (GPS + BeiDou) | Latitude, longitude and UTC time for every reading | UART, 9600 baud, GPIO 18 |
| microSD card adapter | CSV logging | SPI |
| IR-cut filter, 650 nm, Ø10 × 1.1 mm | Blocks near-infrared the eye cannot see but the sensor can | optical |
| 3D-printed baffle, black PETG | Restricts the field of view to a 20° cone at the zenith | optical |
| 2 × momentary pushbutton | A: log a single reading. B: toggle logging every 5 s | GPIO 5, GPIO 14 |
| RGB LED + 3 × 220 Ω | Status: booting, GPS fix, card write, fault | GPIO 15, 6, 7 |
| 830-point breadboard | Wiring | — |
| Plywood base, 22 × 16 cm | Rigid mounting for field use | — |

The ESP32-S3-DevKitC-1 was diagnosed via a multimeter to show its 5 V pin produced no output. But the SD card module adapter required 5 V. Hence, a MT3608 boost converter was chosen to convert the 3.3 V to 5 V and solve the issue.

Powered over USB. A battery chain (18650 cell, TP4056 charger) will be added as next step so the device is portable. 


## Pin map

| Function | ESP32-S3 pin |
|---|---|
| I2C SDA | GPIO 8 |
| I2C SCL | GPIO 9 |
| SD card CS | GPIO 10 |
| SD card SCK | GPIO 12 |
| SD card MOSI | GPIO 4 |
| SD card MISO | GPIO 13 |
| GPS TX in | GPIO 18 |
| Button A | GPIO 5 |
| Button B | GPIO 14 |
| LED red | GPIO 15 |
| LED green | GPIO 6 |
| LED blue | GPIO 7 |

Buttons use the ESP32's internal pull-ups and switch to ground.
GPIO 19/20 are reserved for native USB, 26–37 for flash and PSRAM,
and 0, 3, 45, 46 are strapping pins — none are available.

## Schematics
`StarMapper.pdf` was built in KiCad 10 in which every connection is made with net labels. When the ERC test was run, it reported 0 errors.

## Optics
The baffle restricts the sensor's field of view to a 20° cone, matching
the Unihedron SQM-L. A narrow field matters because it excludes glow from
the horizon and from nearby streetlights, so the reading describes the
zenith sky alone.

The geometry follows from that angle. A 20° full field is a 10° half-angle,
so the baffle length must be 2.84 times the bore diameter. Three internal
knife-edge rings sit on the line from the sensor to the top rim, catching
light that would otherwise reflect down the walls.

Without the IR-cut filter the TSL2591 counts near-infrared that the eye
cannot see. The sensor has two channels, so infrared can be subtracted
mathematically — but the filter removes it optically, before the
measurement is taken, which is cleaner than correcting afterwards.

Measured indoors under a fixed light source: the filter reduced the reading
from 9.4 to 6.7 lux (-29%), and adding the baffle brought it to 0.4 lux,
a further factor of 17.

The STL file as a mesh for 3D Printing `StarMapper Optical Baffle cone - Armeen.stl` and the SCAD file as a parametric source `StarMapper Optical Baffle cone - Armeen.scad` are also available. 

## Firmware

Arduino IDE, board set to **ESP32S3 Dev Module**. Serial Monitor at 115200.

| Sketch | Purpose |
|---|---|
| `StarMapperComponentTest.ino` | Main firmware. Tests all seven subsystems on boot and prints a pass/fail table, then runs the measurement loop with auto-ranging and SD logging. |
| `StarMapperGPSVerdict.ino` | Diagnostic. Counts satellites in view and their signal strength, so antenna problems can be separated from a slow cold start. |
| `StarMapperGPSRaw.ino` | Diagnostic. Dumps raw NMEA sentences for inspecting what the receiver actually reports. |
| `StarMapperSDDump.ino` | Utility. Prints the whole CSV to the serial monitor, read-only, so data can be retrieved without removing the card. It was used before I had a card reader. |

### Libraries

- Adafruit TSL2591
- Adafruit INA219
- Adafruit SH110X  (SH1106 — **not** SSD1306)
- Adafruit GFX
- Adafruit BusIO
- SdFat (Bill Greiman)
- TinyGPS++

`Wire` and `SPI` are built in.

## Data format

One CSV row per reading, written to `starmapper.csv`.

```
date,time_utc,lat,lon,lux,raw_full,gain,volts,milliamps,trigger
```

| Column | Meaning |
|---|---|
| `date` | YYYY-MM-DD from GPS. Empty when there is no fix. |
| `time_utc` | HH:MM:SS UTC from GPS. Empty when there is no fix. |
| `lat`, `lon` | Decimal degrees. Empty when there is no fix. |
| `lux` | Illuminance computed from both sensor channels. |
| `raw_full` | Raw full-spectrum count, 0–65535. |
| `gain` | Active gain: `1x`, `25x`, `428x` or `9876x`. |
| `volts` | Bus voltage from the INA219. |
| `milliamps` | Current from the INA219. |
| `trigger` | `manual` (button A), `auto` (button B), or a `# self test` marker written at every boot. |

Keeping `raw_full` and `gain` alongside `lux` means readings taken at
different gains can be checked against each other — dividing the raw
count by the gain should track the lux across the whole range.

When the sensor saturates the firmware writes `lux = -1` with
`raw_full = 65535`, so the row is visibly flagged rather than carrying a
plausible-looking wrong number. One such row is present in the log and
is excluded from analysis.

## Status

### Working

- All seven subsystems pass the boot self-test: display, light sensor,
  current sensor, GPS data, SD card, both buttons, status LED.
- Auto-ranging validated across roughly a 1000× change in light, with
  `raw_full / gain` tracking `lux` correctly across gain transitions.
- Optics measured twice. On the bench: IR-cut filter −29%, baffle a
  further factor of 17. Repeated 21 December in a different room:
  17.54 lux with a bare sensor against 0.618 lux with the cone and IR-cut filter on top of the sensor, a factor of 28.4,
  with the gain stepping 428× to 9876× and raw counts mid-range at both.
- **GPS fix confirmed.** External active antenna fitted 21 December:
  antenna status went OPEN to OK, 2 satellites at 27 dB-Hz to 10 at 43,
  and a full fix at 19:44 (UTC+5) — 19 satellites, HDOP 0.7. Position and UTC
  are stamped on every row since.
- Logging to SD confirmed outdoors: 0.023–0.028 lux on a terrace in
  Gujranwala, repeatable across three independent runs to within 5%.
- First field transect, 23 December: two sites 112 m apart differing by
  32%, with 1.4% spread at each.
- Mounted on a rigid base for field use.

### Not working yet

- **No calibration.** Readings are relative, not traceable to a
  reference instrument, so they can be compared with each other but
  not quoted as absolute sky brightness.
- **Not yet battery powered.** Runs from USB.
- **Conditions are not logged per row.** Optical configuration and sky
  conditions were written down by hand rather than recorded in the file.

### Next

1. Battery chain — 18650, TP4056 charger
2. Add a configuration column to the log
3. Repeat the transect on a moonless night with more sites
4. Extend it out to darker rural roads
5. Calibrate against a reference meter
6. Weatherproof housing, including the dew problem at the aperture


## Problems found during the build

| Symptom | Cause | How it was found |
|---|---|---|
| A button never registered a press | The tactile switch was rotated 90°. Its four legs are two permanently-connected pairs*; in that orientation both wires sat on the same pair, so they were already joined and pressing changed nothing. | A multimeter showed continuity whether or not the button was pressed — which looked like a *working* switch, and was why it took so long. Rotating it 90° put the wires across the two pairs and it worked. |
| RGB LED would not light | A single resistor on the common leg. Red conducts from about 2 V while green and blue need nearer 3 V*, so the red channel took most of the current and the other two stayed dark. | The LED was lifted off the board and lit on bare jumper wires with one resistor, which proved the part was fine. Each colour needs its own resistor — three 220 Ω fixed it. |
| Two wires "in the same column" were not connected | A breadboard's centre channel splits every numbered column into two separate halves, `a–e` and `f–j`. Wires on opposite sides of the channel share a number but share no connection. Made harder to spot because the column numbers on this board run in opposite directions along its two edges. | Continuity test: the multimeter stayed silent between two wires that looked, by their numbers, like they were in the same column. |
| First baffle unusable | Printed in white. White is close to a perfect diffuse reflector — the worst possible interior for a baffle, since it returns stray light to the sensor. | Reprinted in black PETG. |
| GPS reported 0 satellites indefinitely | Two separate issues. The on-screen count reads satellites *used in a fix*, which stays at zero until a fix exists, so it could never show progress. The real fault was a weak on-board patch antenna. | A diagnostic sketch reading satellites *in view* answered in 20 seconds what 441 seconds of waiting could not: 2 satellites at 27 dB-Hz, antenna status OPEN. An external active antenna changed it to 10 at 43 dB-Hz and status OK, with a full fix 8 minutes later — 19 satellites, HDOP 0.7. |

*I fixed the problems myself. The explanation of why they happened, the paired legs and forward voltages, was later worked out with AI. 

## Data

`starmapper_public.csv` — the device's working log during development,
not a results dataset. It holds every reading taken while building and
testing, at different stages and in different optical configurations.
Rows before 21 December have empty position columns: the GPS was not yet
working. `# self test` lines mark each power-on. One row has `lux = -1`
and `raw_full = 65535` — the sensor saturated and the firmware wrote its
error value. The configuration was not recorded per row, so individual
early readings cannot be interpreted on their own.

`transect_2026-12-23.csv` — the measurement. Two sites 112 m apart, four
minutes apart on 23 December, baffle fitted, under a near-full moon at
roughly 40° elevation. Site 1 mean 0.6345 lux (n=7), site 2 mean 0.8368
lux (n=10), spread 1.4% at each.

Coordinates in both files are offset by a fixed amount to protect the
author's location. Relative positions and all distances between sites
are unchanged.


## Use of AI

I used Claude for the documentation. I used its help to tidy the wording of parts of the README. The firmware was also written using Claude's assistance. I tested and adapted the code and debugged it on the hardware. The build of the device, all measurements, schematics, charts, clips and all fault diagnosis are mine. I detected the faults and afterwards used AI for explanation regarding why the errors occurred, as I mentioned above. 
