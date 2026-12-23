# Commissioning firmware (bench only)

ESPHome firmware for bringing up the bench setup T10: ESP32-S3, display with touch, 4-channel relay module, two MAX31855 and a ZHT103 current transformer.

> **Bench only, no 230 V.** No control logic and no protection logic. It must never be used on the stove.

Current version: **V0.7** (2026-12-23), built with ESPHome 2026.12.2. Wiring: [`hardware/bench/`](../../hardware/bench/README.md).

| File | Content |
|---|---|
| `oelofen-inbetriebnahme.yaml` | ESPHome configuration |
| `touch_kalibrierung.h` | Touch calibration (5 points, least squares) |
| `max31855_lesen.h` | Reads both MAX31855 including the fault cause |
| `strom_messen.h` | Samples the current transformer (10 kHz, 200 ms RMS window) in its own task |
| `bin/` | Ready-to-flash images |

Display texts and source comments are in German.

## Flashing
Without an IDE: open <https://web.esphome.io> in Chrome or Edge, connect the board's native USB port and install the `.factory.bin`. If the connection fails, hold BOOT, press RST briefly, release BOOT, then select the port again.

With ESPHome: `esphome run oelofen-inbetriebnahme.yaml`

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
The mA value is only valid after adjusting the potentiometer on the module to 0.5 mV per mA. Test loop: GPIO 4 → 220 Ω → 10 turns through the core → GND. Switch the test signal on, measure the DC voltage U across the resistor and turn the potentiometer until the display shows U / 220 Ω × 10 (about 68 mA at 1.5 V). Accuracy is roughly ±10 %. The value is the transformer current, not proof of a spark.

## Status
| Item | Status |
|---|---|
| Display, touch (2 px error, 83 ms response), relay control, no relay click on restart | Working on hardware with V0.5 |
| Temperature (since V0.6) and current display (V0.7) | Compiled, not yet tested on hardware |
| 5V and 3V3 with all four relays on, relay contacts | Not yet measured |
