# Carrier board

Not started yet. Requirements from the concept:

- Extra-low voltage only (12 V / 5 V / 3.3 V) on the board; 230 V stays on the DIN rail
- Socket headers for DevKitC, 2× MAX31855, ZMCT103C, step-down; relays in sockets or as a module
- Connectors X3–X7 at the board edge, display via 14-pin cable to the front panel
- Hardware watchdog as a charge pump: capacitively coupled heartbeat → diode pump → MOSFET → relay in the valve supply. Drops out on a permanent high or low level.
- Emergency stop in series after the watchdog relay

Filing: KiCad project in this folder, manufacturing data by revision under `fabrication/`.
