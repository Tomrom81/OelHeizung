# Commissioning firmware (bench only)

ESPHome firmware for bringing up the bench setup T10: ESP32-S3, display with touch, 4-channel relay module and two MAX31855.

> **Bench only, no 230 V.** No control logic and no protection logic. It must never be used on the stove.

Current version: **V0.6** (2026-12-23), built with ESPHome 2026.12.2. Wiring: [`hardware/bench/`](../../hardware/bench/README.md).

| File | Content |
|---|---|
| `oelofen-inbetriebnahme.yaml` | ESPHome configuration |
| `touch_kalibrierung.h` | Touch calibration (5 points, least squares) |
| `max31855_lesen.h` | Reads both MAX31855 including the fault cause |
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
| Tap "ALLES AUS" | All relays off |

All relays switch off after 5 minutes without input and are off after every restart. Temperatures are displayed only and switch nothing.

## Status
| Item | Status |
|---|---|
| Display, touch (2 px error, 83 ms response), relay control, no relay click on restart | Working on hardware with V0.5 |
| Temperature display (V0.6) | Compiled, not yet tested on hardware |
| 5V and 3V3 with all four relays on, relay contacts | Not yet measured |
