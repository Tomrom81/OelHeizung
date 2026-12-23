# Oil Stove Automation

Controller for an oil stove with a vaporizing pot burner: ESP32-S3 with display, two valves in the oil line, flame monitoring and Home Assistant integration.

> **Status: in development.** The control logic has only been tested on a PC against a simplified stove model. All thresholds are assumptions. Do not operate it on the stove before the measurement phase is complete and the chimney sweep has been consulted.

## Repository layout

| Folder / file | Content |
|---|---|
| [`docs/concept.md`](docs/concept.md) | Starting point, basic principle, components, oil path |
| [`docs/architecture.md`](docs/architecture.md) | System overview, state machine, protection layers |
| [`docs/software.md`](docs/software.md) | Control logic, tests, notes for ESPHome |
| [`docs/decisions.md`](docs/decisions.md) | Decisions and their reasons |
| [`docs/open-items.md`](docs/open-items.md) | Open items and next steps |
| [`hardware/`](hardware/README.md) | Pinout, connectors, netlist, BOM, schematic, PCB |
| [`firmware/commissioning/`](firmware/commissioning/README.md) | ESPHome firmware for bench commissioning (no 230 V) |
| `src/` | Control logic (C++, no hardware access) |
| `test/` | Stove model and PC tests |
| [`wokwi/`](wokwi/README.md) | Virtual setup for wokwi.com |

Project language is English.

## Running the tests

    make test
