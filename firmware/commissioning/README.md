# Commissioning firmware (bench only)

ESPHome firmware for bringing up the bench setup T10: ESP32-S3, display with touch, 4-channel relay module, two MAX31855 and a ZHT103 current transformer.

> **Bench only, no 230 V.** No control logic and no protection logic. It must never be used on the stove.

Current version: **V0.9.2** (2026-12-25), built with ESPHome 2026.12.2. Wiring: [`hardware/bench/`](../../hardware/bench/README.md).

| File | Content |
|---|---|
| `oelofen-inbetriebnahme.yaml` | ESPHome configuration |
| `touch_kalibrierung.h` | Touch calibration (5 points, least squares) |
| `max31855_lesen.h` | Reads both MAX31855 including the fault cause |
| `strom_messen.h` | Samples the current transformer (10 kHz, 200 ms RMS window) in its own task |
| `messwerte.h` | 24 h ring buffer in PSRAM and read-only web page |
| `update_wlan.h` | Firmware update over Wi-Fi |
| `bin/` | Ready-to-flash images: `.factory.bin` for USB, `.ota.bin` for Wi-Fi |

Display texts and source comments are in German.

## Flashing
Without an IDE: open <https://web.esphome.io> in Chrome or Edge, connect the board's native USB port and install the `.factory.bin`. If the connection fails, hold BOOT, press RST briefly, release BOOT, then select the port again.

With ESPHome: `esphome run oelofen-inbetriebnahme.yaml`

## Wi-Fi
Credentials are entered over USB after flashing (Improv, "Configure Wi-Fi" on <https://web.esphome.io>) and stored in the flash of the board. They are not part of this repository. The display shows the IP address.

| Path | Content |
|---|---|
| `/` | Live values and the last hour |
| `/messung.csv` | All stored values, one row per second, up to 24 h |
| `/daten.json`, `/verlauf.json` | Data for the page |

The page is unencrypted, has no login and is meant for the home network only. It is read-only: relays cannot be switched over Wi-Fi. Values are lost on restart. Status codes in the CSV: thermocouple 0 missing, 1 ok, 2 open, 3 short to GND, 4 short to VCC; current 0 missing, 1 ok, 2 wrong midpoint, 3 clipped, 4 ADC error.

## Update over Wi-Fi
Needs V0.9 or later, flashed once over USB (the bootloader changed).

1. Tap the "WLAN" row on the display and allow the update. All relays switch off, the permission lasts 5 minutes.
2. Open `http://<address>/update` and upload the `.ota.bin`.
3. Do not power off for one minute after the restart. If the new version does not run for one minute, the previous one is restored.

There is deliberately no password: it would be readable in the published images. The permission on the device replaces it. Transfer is unencrypted and images are not signed, so use it in the home network only.

## Operation
| Action | Effect |
|---|---|
| BOOT, short press | Next step: all off, K1, K2, K3, K4, K1+K2, all on |
| BOOT, hold for 3 s | Calibrate the touch panel (starts by itself without a stored calibration) |
| Tap K1–K4 | Toggle this relay |
| Tap the "Strom" row | 50 Hz test signal on GPIO 4 on/off |
| Tap "ALLES AUS" | All relays and the test signal off |

All relays switch off after 5 minutes without input and are off after every restart. Temperatures and current are displayed only and switch nothing.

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
| Temperature values (since V0.6) | Compiled, not yet tested on hardware |
| 5V and 3V3 with all four relays on, relay contacts | Not yet measured |
