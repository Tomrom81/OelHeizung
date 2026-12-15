# Decisions

| Date | Decision | Reason |
|---|---|---|
| 2026-12-14 | ESP32-S3-DevKitC-1 N16R8 with plug-in modules, breadboard first, custom carrier board later | Ready-made relay boards (Waveshare, LilyGO, KinCony) and CYD rejected |
| 2026-12-14 | Two valves in series: ball valve and solenoid valve | Tight seal with end position feedback, plus immediate closing on power loss |
| 2026-12-14 | 230 V only on the DIN rail and at X1/X2 | PCB and breadboard stay at extra-low voltage |
| 2026-12-15 | Control logic as a separate C++ class, tested on the PC first | Fault cases cannot be tested safely on the stove |
| 2026-12-15 | Manual mode = manual control at the device: ignition permanently on, thermostat at the burner pot switches the spark off, both valves open | Operation without room control |
| 2026-12-15 | Ignition off on a fault and on shutdown | It would otherwise run permanently |
| 2026-12-15 | Debug mode: every output can be switched individually | Commissioning and fault finding |
| 2026-12-15 | Project language is English | – |

## Proposals from the implementation, not explicitly confirmed yet
- Safety shutdowns stay active in manual mode, so a defective sensor also locks manual mode.
- 70 s wait before the solenoid valve and 2 h minimum lockout after any oil flow.
- Debug mode limits: cold, clean stove only, oil path at most 30 s per session, automatic switch-off.
- Manual/automatic/debug is selected on the display.
