# Bench setup T10

ESP32-S3, display, relay module, two MAX31855, a current transformer and two push buttons, powered with 5 V from a USB-C breakout board (U9). No 230 V, relay contacts stay unconnected.

- [`oelofen-modulplan-t10-tisch.svg`](oelofen-modulplan-t10-tisch.svg): module plan with net labels, revision T10-Tisch y (2026-12-25), German
- [`oelofen-modulplan-t10-tisch.py`](oelofen-modulplan-t10-tisch.py): generates the SVG, make changes there

## GPIO assignment
Net names are functional and replace the Rev. 0.1 names in [`netlist.csv`](../netlist.csv). **The relay pins differ from [`pinout.md`](../pinout.md)**, which still describes Rev. 0.1.

| GPIO | Net | Connection |
|---|---|---|
| 1 | CurrentMeas_ADC | U6 OUT, ZHT103 current transformer with LM358, biased by R21/R22 |
| 4 | CurrentMeas_Test_50_Hz | Test loop: 220 Ω and 3 to 5 turns through U6, bench only |
| 6 | BTN_START | S1 to GND, next test step (internal pull-up) |
| 7 | SPI_TEMP_CS_TC2 | U5 MAX31855, flue |
| 8 | SPI_TEMP_CS_TC1 | U4 MAX31855, burner pot |
| RST | RESET_N | U2 RESET, shared with the ESP32 reset (EN on the chip) |
| 9 | T_DISP_DATA_COMMAND | U2 D/C |
| 10 | SPI_T_DISP_CS_LCD | U2 CS |
| 11 | SPI_T_DISP_MOSI | U2 SDI and T_DIN (bridged at the display) |
| 12 | SPI_T_DISP_SCK | U2 SCK and T_CLK (bridged at the display) |
| 13 | SPI_T_DISP_MISO | U2 T_OUT |
| 14 | SPI_T_DISP_CS_TOUCH | U2 T_CS |
| 15 | CO_Alarm | U10 red LED (option, not wired; TP_IRQ was dropped, remove its wire first) |
| 2 | CO_Alive | U10 green LED (option, not wired) |
| 16 | BTN_ACK | S2 to GND, all off (internal pull-up) |
| 17 | SPI_TEMP_SCK | U4 and U5 CLK |
| 18 | SPI_TEMP_MISO | U4 and U5 DO |
| 39 | Relay_Actuator | U7 IN3, K3 high/low fire |
| 40 | Relay_Valve | U7 IN2, K2 oil valve |
| 41 | Relay_Ignition | U7 IN1, K1 ignition |
| 48 | Relay_Spare | U7 IN4, K4 spare (also the RGB LED on this board) |

Pins that are not assigned:

| GPIO | Status | Reason |
|---|---|---|
| 35, 36, 37 | blocked | octal PSRAM of the N16R8 module |
| 19, 20 | blocked | native USB (flashing and log) |
| TX (43), RX (44) | blocked | UART0, connected to the board's USB serial converter |
| 0, 3, 45, 46 | do not use | strapping pins, level is read at start; GPIO 0 is the BOOT button |
| 5, 21, 38, 42, 47 | free on the bench | reserved for the final build: 5 ball valve end position, 21 display backlight, 38 room sensor, 42 watchdog, 47 emergency stop |

- Relay inputs are active low. JD-VCC on 5V, VCC on 3V3, jumper JD-VCC/VCC removed.
- MAX31855: Vin on 3V3. Pin 3V0 is an output and stays open.
- U6: VCC on 3V3, do not supply it from 5V. Measured on 2026-12-25: OUT has no stable DC level, 23 mV AC with the test signal and 0 mV without. Bias: R21 (pull-up) 10 kΩ from GPIO 1 to 3V3 and R22 (pull-down) 10 kΩ from GPIO 1 to GND, measured midpoint 1.29 V (needs firmware V0.9.1).
- Supply: U9 VBUS feeds 5Vin and JD-VCC through two separate wires (planned, not wired yet). Reason: powered through the board's USB port with all four relays on, 5Vin dropped to 4.22 V and 3V3 to 3.07 V.
- The board's solder bridge "IN-OUT" is closed, so 5Vin is connected directly to USB. Never connect USB and U9 at the same time.
- U4, U6 and the test loop are wired. R21 and R22 are wired as well. U5, S1 and S2 are not, and only one thermocouple is available so far.
- Available thermocouple: wires red/white and blue/white, not a standard color code. Probably red/white is positive. For type K, only the negative wire (Alumel) is magnetic; a falling reading while heating means reversed polarity.
- U10 is an optional tap on the LEDs of a Smartwares FGA-1311 CO alarm. Levels have not been measured yet. Per signal: 100 kΩ at the alarm, 220 kΩ to GND, 1 kΩ and 10 nF at the ESP32. An opened alarm is only an extra sensor, an unopened certified CO alarm must stay in the room.
