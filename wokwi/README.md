# Wokwi simulation

Runs the real control logic on a virtual ESP32-S3 with display, buttons, switches and LEDs. The stove itself is simulated by `oven_sim.h`.

> Demo only, not for the real stove: no thermocouple drivers, no flash storage, and time can run faster.

## Loading it into Wokwi
1. Create a new **ESP32-S3** project (Arduino) on [wokwi.com](https://wokwi.com).
2. Replace the content of `sketch.ino` and `diagram.json` with the files from this folder.
3. Add two files with exactly these names and paste their content: `oven_controller.h` and `oven_sim.h`.
4. In the Library Manager add **Adafruit ILI9341** and **Adafruit GFX Library** (or create `libraries.txt` with the content from this folder).
5. Start the simulation.

## First run
1. Move the *Heat demand* switch to the right.
2. Hold *Start / stop* briefly, or type `s` in the serial monitor.
3. Type `t` to change the speed (x1, x10, x60). It starts at x10.

## Serial commands
| Key | Function |
|---|---|
| `s` / `a` | start/stop, acknowledge |
| `m` | manual mode on/off |
| `d`, then `1`–`5` | debug mode: ignition, ball valve, solenoid, buzzer, stop heartbeat |
| `t` | speed |
| `x` | power loss for 20 s |
| `n` `f` `i` `p` `r` `j` `w` | faults: no spark, flame out, no ignition, pot sensor, flue sensor, ball valve jam, welded solenoid relay |
| `c` | clear all faults |
| `h` | help |

## Differences from the hardware
- Potentiometers replace the MAX31855 modules and use GPIO 7 and 8 as analog inputs. They and the two end position switches only take effect when *Inputs* is set to the right.
- GPIO 38 and 48 are used for the *Heat demand* and *Inputs* switches.
- LEDs stand for the relays. Touch is not included because Wokwi has no XPT2046.

`oven_controller.h` and `oven_sim.h` are copies. After changing the originals run `make wokwi`.

## Status
Pins were checked against Wokwi's board and part definitions, and the sketch was run against a mocked Arduino environment. It has not been compiled or run in Wokwi yet.
