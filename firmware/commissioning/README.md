# Commissioning firmware (bench only)

ESPHome firmware for bringing up the bench setup T10: ESP32-S3, display with touch, 4-channel relay module, two MAX31855 and a ZHT103 current transformer.

> **Bench only, no 230 V.** No control logic and no protection logic. It must never be used on the stove.

Current version: **V1.1** (2026-12-26), built with ESPHome 2026.12.2. Wiring: [`hardware/bench/`](../../hardware/bench/README.md).

| File | Content |
|---|---|
| `oelofen-inbetriebnahme.yaml` | ESPHome configuration |
| `touch_kalibrierung.h` | Touch calibration (5 points, least squares) |
| `max31855_lesen.h` | Reads both MAX31855 including the fault cause |
| `strom_messen.h` | Samples the current transformer (10 kHz, 200 ms RMS window) in its own task |
| `co_melder.h` | Decodes the LED signals of an optional CO alarm (GPIO 15 red, GPIO 2 green) |
| `protokoll.h` | Ring log in the flash partition `messung` |
| `partitionen.csv` | Partition table with the 9.5 MB log partition |
| `messwerte.h` | 24 h ring buffer in PSRAM, web page with chart and CSV |
| `verlauf.h` | Trend curve and event list for the display, derived from the log |
| `menue.h` | Menu and all display pages, independent of ESPHome (can be rendered on a PC) |
| `wlan_einrichten.h` | Wi-Fi setup with a phone through a temporary access point |
| `qrcodegen.c`, `qrcodegen.h` | QR code generator by Project Nayuki, MIT license, unchanged |
| `update_wlan.h` | Firmware update over Wi-Fi |
| `bin/` | Ready-to-flash images: `.factory.bin` for USB, `.ota.bin` for Wi-Fi |

Display texts and source comments are in German.

## Flashing
Without an IDE: open <https://web.esphome.io> in Chrome or Edge, connect the board's native USB port and install the `.factory.bin`. If the connection fails, hold BOOT, press RST briefly, release BOOT, then select the port again.

With ESPHome: `esphome run oelofen-inbetriebnahme.yaml`

## Wi-Fi
With a phone (since V1.1): open "WLAN" on the display, tap "Neu einrichten" and scan the QR code. The board opens its own access point "Oelofen" (WPA2) for at most 5 minutes, with a new random password every time. The setup page opens by itself or at `http://192.168.4.1`, and it is only reachable through this access point. The home network is disconnected meanwhile and all relays are off.

Alternatively over USB (Improv, "Configure Wi-Fi" on <https://web.esphome.io>). Credentials are stored in the flash of the board and are not part of this repository. The "WLAN" page on the display shows the address.

| Path | Content |
|---|---|
| `/` | Live values and one chart with temperatures, transformer current, relays, buttons, CO alarm and events (10 min to 24 h) |
| `/messung.csv?h=24` | One row per second, last 24 h. `h=0` returns the whole flash log |
| `/daten.json`, `/verlauf.json` | Data for the page |

The page is unencrypted, has no login and is meant for the home network only. Relays cannot be switched over Wi-Fi, the page can only set event markers in the log.

The log survives a restart only if the partition `messung` exists. It is created by flashing a `.factory.bin` of V1.0 or later over USB once (about 7 days at one row per second, at most one minute is lost on power failure). After an update over Wi-Fi alone, values stay in PSRAM and are lost on restart.

CO status: 0 off, 1 waiting for the first sign of life, 2 ok, 3 no sign of life for 3 minutes, 4 disturbed signal, 5 alarm. Status codes in the CSV: thermocouple 0 missing, 1 ok, 2 open, 3 short to GND, 4 short to VCC; current 0 missing, 1 ok, 2 wrong midpoint, 3 clipped, 4 ADC error.

## Update over Wi-Fi
Needs V0.9 or later, flashed once over USB (the bootloader changed).

1. Open "WLAN" on the display, tap "Update erlauben" and confirm. All relays switch off, the permission lasts 5 minutes.
2. Open `http://<address>/update` and upload the `.ota.bin`.
3. Do not power off for one minute after the restart. If the new version does not run for one minute, the previous one is restored.

There is deliberately no password: it would be readable in the published images. The permission on the device replaces it. Transfer is unencrypted and images are not signed, so use it in the home network only.

## Operation
| Page | Content |
|---|---|
| Monitoring | Temperatures, transformer current, curve over 10 min, 1 h, 6 h or 24 h, relay lanes, event markers |
| Einzeltest | Relays K1–K4, 50 Hz test signal on GPIO 4, test steps, buttons, live values |
| Log | Events of the last 24 h: restarts, relays, sensor faults, CO alarm, markers |
| WLAN | Status, address, signal, Wi-Fi setup, allow update |
| Einstellungen | Touch calibration, CO alarm input on/off (off by default), switch-off time (1, 5, 15, 30 min) |
| System | Version, uptime, reset reason, memory, whether the log survives a restart |

- Relays can only be switched on the page "Einzeltest". Leaving the page switches everything off.
- "ALLES AUS" is on every page, S2 does the same.
- S1 or BOOT, short press: opens "Einzeltest", there it selects the next step (all off, K1, K2, K3, K4, K1+K2, all on).
- BOOT, hold for 3 s: calibrate the touch panel (starts by itself without a stored calibration).

All relays switch off after 5 minutes (adjustable) without input and are off after every restart. Temperatures, current and the CO alarm are displayed and logged only, they switch nothing.

## Adjusting the current transformer
The module output carries AC only. Two 10 kΩ resistors from GPIO 1 to 3V3 and GND set the midpoint (measured 1.29 V). V0.9.1 accepts 1.0 to 1.9 V, earlier versions reject it. With V0.9.1 the reading fluctuated between 1 and 12 mV without current and showed 20 to 23 mV with the test loop. V0.9.2 counts only 50 Hz and its harmonics 100, 150, 250 and 350 Hz and shows the median of one second, so the value is slightly below true RMS for distorted currents.

The mA value is only valid after adjusting the potentiometer on the module to 0.5 mV per mA. Test loop: GPIO 4 → 220 Ω → N turns (3 to 5) through the core → GND. Switch the test signal on, measure the DC voltage U across the resistor and turn the potentiometer until the display shows U / 220 Ω × N (about 34 mA at 1.5 V and 5 turns). Accuracy is roughly ±10 %. The value is the transformer current, not proof of a spark.

## Status
| Item | Status |
|---|---|
| Display, touch (2 px error, 83 ms response), relay control, no relay click on restart | Working on hardware with V0.5 |
| Wi-Fi and update over Wi-Fi (V0.9) | Working on hardware |
| MAX31855 U4 answers and reports the open thermocouple | Working on hardware |
| V0.9.2: current transformer adjusted with the test loop (median 9.7 mV with test signal, 0.4 mV without), CSV logging | Working on hardware |
| V1.1: menu, Wi-Fi setup with a phone | Compiled, pages rendered and logic tested on a PC, not yet on hardware |
| V1.0: chart, flash log, CO decoding | Tested on a PC with simulated data, not yet on hardware |
| Temperature values (since V0.6) | Compiled, not yet tested on hardware |
| 5V and 3V3 with all four relays on | Measured over USB: 4.22 V and 3.07 V, too low; supply through U9 planned |
| Relay contacts | Not yet measured |
