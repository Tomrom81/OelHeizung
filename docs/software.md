# Software: control logic and PC tests (as of 2026-12-15)

| File | Content |
|---|---|
| `src/oven_controller.h` | State machine with all protective functions, no hardware access |
| `test/oven_sim.h` | Simplified stove model with fault injection |
| `test/test_oven.cpp` | 52 directed test cases and one random test |

Running (Linux, macOS, WSL):

    make test              # 1000 random runs
    make test RUNS=5000

## Result
- All 52 test cases and 40,000 random runs (about 349,000 simulated hours, at most one hardware fault per run) passed.
- Counter-check: 21 protective functions were removed one at a time, and tests failed every time.
- This verifies the logic against the model, not safety on the real stove. Model and thresholds are assumptions.

## Additions to the first concept
1. **70 s wait between ball valve and solenoid valve** so that the capacitor is charged. Closes the gap on power loss right after the start.
2. **Ball valve recharge:** if it stays open with an empty capacitor, acknowledging recharges and closes it. The solenoid valve stays closed meanwhile.
3. **Flame loss is judged relative to the rise** (12 % of the rise, at least 6 K within 120 s) instead of a fixed 30 K. The fixed value reacted too late shortly after the start.
4. **Minimum lockout of 2 h** after any oil flow, independent of the pot sensor.
5. **The heartbeat stops on a fault**, so the watchdog relay cuts the valves as well.
6. **Faults survive power cycling**; a reboot while firing leads to a lockout.
7. **Ignition off on a fault and on shutdown** (confirmed 2026-12-15).
8. **Manual mode** (defined 2026-12-15): start/stop by button, ignition permanently on (the thermostat at the burner pot switches the spark off), both valves open. Room control and Home Assistant have no influence. Start sequence and safety shutdowns stay active. A start on a warm stove is dropped; switching to manual does not start.

9. **Debug mode** (added 2026-12-15), see below.
10. **Fire before oil release:** if the stove gets warm while the solenoid valve should still be closed (e.g. welded relay), the start is aborted and the full lockout applies.
11. **Slow current measurement** no longer causes a false "ignition cannot be switched off" alarm.

## Debug mode
For commissioning: every output can be switched on and off on its own. Selected on the device only, never via Home Assistant.

| Request (`Inputs::dbg`) | Effect | Limit |
|---|---|---|
| `ignition` | ignition relay | off after 2 min |
| `ball_valve` | ball valve | off after 2 min; keep it on for at least 70 s, otherwise it stays open |
| `solenoid` | solenoid valve | free while the ball valve is proven closed |
| `ball_valve` + `solenoid` | oil path open | cold stove with working sensors only, 30 s in total per session |
| `buzzer` | buzzer | – |
| `heartbeat_off` | stops the heartbeat, the watchdog must cut the valve supply | – |

- **Entry** only while idle (init, ready, fault, cooling down) and only if no oil has been released since the last complete cool-down. All outputs start switched off; requests already set have no effect.
- **Sensors:** debug mode also works with a missing sensor or a pending sensor fault. Only the oil path is refused then.
- **Exit:** by switching the mode off, after 10 min without a change, or by emergency stop. Everything is switched off, and an uncharged ball valve is recharged first so that it closes.
- **If oil was released**, or the stove gets warm while the ball valve is not proven closed, the alarm "check pot for oil" follows, and after acknowledging the 2 h lockout.
- **On the bench:** to test the solenoid valve without a ball valve, wire the "closed" end position input to GND. The emergency stop input must be wired as well.
- `debug_block()` returns the reason why a request was refused, for the display.
- The protective functions cannot be switched off for normal operation.

## To be determined in the measurement phase
Cold thresholds, cool-down time, ignition current threshold, time to flame, flue temperature rise and fluctuation, maximum temperatures. All of them are in `Config`.

## Notes for the ESPHome integration
- Call `step()` about every 100 ms, with debounced inputs and MAX31855 faults passed as `NAN`.
- Write `persist()` to flash immediately on change and before applying the outputs. ESPHome delays writes by default, so call `global_preferences->sync()`.
- Output `heartbeat` on GPIO 42, from this loop only. Design the charge pump for 5 Hz or increase the rate.

## Known limits
- With a defective sensor or controller, manual mode is locked as well (no emergency operation intended).
- A leaking or stuck solenoid valve is not detected because it has no feedback. The ball valve then blocks alone. It is only noticed indirectly when the stove gets warm too early.
- Check the CR502 capacitor behaviour on the bench (charging time, behaviour after too short a charge).
