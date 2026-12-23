# Bench setup T10

ESP32-S3, display, relay module, two MAX31855, a current transformer and two push buttons, powered only through USB. No 230 V, relay contacts stay unconnected.

- [`oelofen-modulplan-t10-tisch.svg`](oelofen-modulplan-t10-tisch.svg): module plan with net labels, revision T10-Tisch k (2026-12-23), German
- [`oelofen-modulplan-t10-tisch.py`](oelofen-modulplan-t10-tisch.py): generates the SVG, make changes there

## GPIO assignment
Net names follow [`netlist.csv`](../netlist.csv). **The relay pins differ from [`pinout.md`](../pinout.md)**, which still describes Rev. 0.1.

| GPIO | Net | Connection |
|---|---|---|
| 1 | CT_ADC | U6 OUT, ZHT103 current transformer with LM358 |
| 4 | TEST_50HZ | Test loop: 220 Ω and 10 turns through U6, bench only |
| 6 | BTN_START | S1 to GND, next test step (internal pull-up) |
| 7 | TC2_CS | U5 MAX31855, flue |
| 8 | TC1_CS | U4 MAX31855, burner pot |
| 9 | LCD_DC | U2 D/C |
| 10 | LCD_CS | U2 CS |
| 11 | SPI1_MOSI | U2 SDI and T_DIN (bridged at the display) |
| 12 | SPI1_SCK | U2 SCK and T_CLK (bridged at the display) |
| 13 | SPI1_MISO | U2 T_OUT |
| 14 | TP_CS | U2 T_CS |
| 15 | TP_IRQ | U2 T_IRQ (wired, not used since V0.4) |
| 16 | BTN_ACK | S2 to GND, all off (internal pull-up) |
| 17 | SPI2_SCK | U4 and U5 CLK |
| 18 | SPI2_MISO | U4 and U5 DO |
| 39 | REL_M1 | U7 IN3, K3 high/low fire |
| 40 | REL_SV | U7 IN2, K2 oil valve |
| 41 | REL_IGN | U7 IN1, K1 ignition |
| 48 | REL_SPARE | U7 IN4, K4 spare (also the RGB LED on this board) |

- Relay inputs are active low. JD-VCC on 5V, VCC on 3V3, jumper JD-VCC/VCC removed.
- MAX31855: Vin on 3V3. Pin 3V0 is an output and stays open.
- U6: VCC on 3V3, so the output idles at about 1.65 V. Do not supply it from 5V.
- The board's solder bridge "IN-OUT" is closed so that 5Vin supplies the relays from USB. Never connect USB and a second 5 V source at the same time.
- U4, U5, U6, S1 and S2 are not wired yet, and only one thermocouple is available so far.
