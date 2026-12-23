# Hardware

| File / folder | Content |
|---|---|
| [`bench/`](bench/README.md) | Bench setup T10: module plan and current GPIO assignment |
| [`pinout.md`](pinout.md) | GPIO assignment of the DevKitC-1 |
| [`connectors.md`](connectors.md) | Connectors X1–X7 |
| [`netlist.csv`](netlist.csv) | Nets from schematic Rev. 0.1, English names |
| [`bom.csv`](bom.csv) | Parts from schematic Rev. 0.1 |
| [`schematic/`](schematic/README.md) | Schematics by revision |
| [`pcb/`](pcb/README.md) | Carrier board |

## Supply
- 12 V DIN rail supply → step-down to 5 V → 5V pin of the DevKitC. The 3.3 V for modules and logic come from the DevKitC regulator.
- Valve branch: +12 V → F1 → watchdog relay K4 → emergency stop S0 → K2/K3 → valves
- Freewheeling diode at the solenoid valve, 470 µF electrolytic capacitor on the valve branch

## Rule
230 V only on the DIN rail and at X1/X2. Work on 230 V must be done by a qualified person.
