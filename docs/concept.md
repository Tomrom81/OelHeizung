# Concept

## Starting point
- Oil stove (probably Meller) installed as an insert behind a fireplace surround, vaporizing pot burner, gravity feed
- External tank, approx. 5 m of 8 × 1 mm copper pipe to the regulator
- Toby float regulator (similar to DRV 5211), operated by hand so far: ignition on, regulator fixed at level 3
- Spark ignition (approx. 3 sparks/s); a thermostat at the burner pot switches it off once the stove is warm
- **Known hazard:** deflagration when restarting with a warm burner pot and no spark (has already happened)

## Basic principle
- On/off is controlled through the oil supply; the regulator stays fixed at level 3
- A start is only allowed with a cold stove and proven sparking
- All safety logic runs locally on the ESP32; Home Assistant only provides the setpoint and convenience functions
- Every alarm is acknowledged at the device, never remotely

## Oil path
Tank → manual valve → ball valve CR502 → solenoid valve → regulator (level 3) → burner

**Why two valves:** The ball valve seals reliably at gravity pressure and reports its end position, but needs more than 1 min to charge its return capacitor. The solenoid valve closes immediately by spring on power loss.

## Components
| Function | Part |
|---|---|
| Controller | ESP32-S3-DevKitC-1 N16R8 with plug-in modules, ESPHome with LVGL, mounted outside the surround |
| Display | 2.8" ILI9341 + XPT2046 (option: 3.5" ST7796) |
| Burner pot temperature | Sheathed type K thermocouple clamped to the outside of the pot, MAX31855 → start release |
| Flue temperature | Sheathed type K thermocouple, separate MAX31855 → flame detection |
| Ignition current | ZMCT103C current transformer on the ignition line, to ADC1 |
| Room temperature | Local sensor or via Home Assistant |
| Valve 1 | Motorized ball valve CR502, 1/4", AC/DC 9–24 V, capacitor return, end positions GR/YW/WT, FKM/PTFE |
| Valve 2 | Solenoid valve, normally closed, direct acting, 1/4", NBR or Viton |
| Oil fittings | Male stud coupling L8 × 1/4" (G with ED seal, or R with liquid thread sealant resistant to heating oil), 8 × 1 support sleeves |
| Operation | Display, start/stop button, acknowledge button, emergency stop, buzzer |
| Supply | 12 V DIN rail power supply (e.g. Mean Well HDR-60-12), 12 → 5 V step-down |

For pins, connectors and parts see [`hardware/`](../hardware/README.md).
