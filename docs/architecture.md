# Architecture

## System overview

```mermaid
flowchart LR
  HA["Home Assistant: setpoint"] --> ESP
  FP["Front panel: display, start/stop, acknowledge"] --> ESP
  TC1["Burner pot type K"] --> ESP
  TC2["Flue type K"] --> ESP
  CT["Ignition current transformer"] --> ESP
  ENDP["Ball valve end positions"] --> ESP
  ESP["ESP32-S3: control logic"] --> RI["Ignition relay"]
  ESP --> RB["Ball valve relay"]
  ESP --> RS["Solenoid valve relay"]
  ESP -- Heartbeat --> WD["Hardware watchdog"]
  V["12 V"] --> F1["Fuse"] --> WD --> ES["Emergency stop"]
  ES --> RB --> BV["Ball valve"]
  ES --> RS --> SV["Solenoid valve"]
```

## Protection layers
1. **Software:** state machine with start release, flame monitoring and plausibility checks
2. **Hardware watchdog:** cuts the valve supply when the heartbeat stops (crash or fault state)
3. **Emergency stop:** cuts the valve supply directly, without software
4. **Valves:** two in series, both closed when unpowered

## Software layers
| Layer | Task | Status |
|---|---|---|
| `src/oven_controller.h` | State machine, sole authority over valves and ignition | done, tested on PC |
| ESPHome | Read sensors, switch relays, store state, Home Assistant | open |
| LVGL user interface | Display and operation | open |

The upper layers only provide input values. They never switch valves or ignition directly.

## State machine

```mermaid
stateDiagram-v2
  state "Init" as INIT
  state "Ready" as READY
  state "Start: checking spark" as SPARK
  state "Start: ball valve" as BALL
  state "Start: waiting for flame" as FLAME
  state "Running" as RUN
  state "Shutting down" as OFF
  state "Cooling down" as COOL
  state "Recharging ball valve" as RECH
  state "Fault" as FAULT
  [*] --> INIT
  INIT --> READY: sensors good, ball valve closed
  INIT --> COOL: burner had oil before
  READY --> SPARK: start and stove cold
  SPARK --> BALL: 5 s of sparks proven
  SPARK --> OFF: stop
  BALL --> FLAME: end position open, charged for 70 s
  BALL --> RECH: stop or spark lost
  FLAME --> RUN: flue +40 K, spark off
  FLAME --> OFF: stop with flame burning
  RUN --> OFF: stop or no demand
  OFF --> COOL: end position closed
  COOL --> READY: cold and lockout elapsed
  RECH --> OFF: charged
  RECH --> FAULT: charged, fault pending
  FAULT --> COOL: acknowledged, ball valve closed
  FAULT --> RECH: acknowledged, ball valve open
```

In addition, any failure leads from any state except Debug to **Fault**. In Debug only the emergency stop does so directly.

**Debug** is entered from Init, Ready, Cooling down or Fault (stove clean and cold) and left to Init, Recharging ball valve or Fault. See [software](software.md#debug-mode).

| State | Ignition | Ball valve | Solenoid valve | Heartbeat |
|---|---|---|---|---|
| Init, Ready, Shutting down, Cooling down | off | closed | closed | running |
| Start: checking spark | on | closed | closed | running |
| Start: ball valve | on | open | closed | running |
| Start: waiting for flame, Running | on¹ | open | open | running |
| Recharging ball valve | off | open | closed | running |
| Fault | off | closed | closed | **stopped** |
| Debug | on request | on request | on request | running, can be stopped on request |

¹ The relay stays on; the thermostat at the burner pot switches the spark off. If sparking resumes while running, the flame is considered lost.

## Operating modes
| | Automatic | Manual |
|---|---|---|
| Release | start button | start button |
| On/off | by heat demand | by button only |
| Start on a warm stove | waits until cold | dropped |
| Safety shutdowns | active | active |
