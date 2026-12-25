# CO alarm analysis bench (CO-Tisch a)

Separate bench setup with a second ESP32-S3-DevKitC-1 N16R8 (U11) to analyse a Smartwares FGA-1311 CO alarm (U10, PCB "CO Z19L09.A0") and to read its display data bus. Draft, not checked, nothing wired, no firmware yet. Independent of the oil heater bench.

- [`co-melder-modulplan-tisch.svg`](co-melder-modulplan-tisch.svg): module plan with net labels, revision CO-Tisch a (2026-12-25), German
- [`co-melder-modulplan-tisch.py`](co-melder-modulplan-tisch.py): generates the SVG, make changes there

The ESP32 only listens. The alarm keeps running on its own batteries; grounds are shared (alarm −V = ESP32 GND). Never probe the electrochemical sensor itself (max. ±10 mV across it).

## Signal path
- X1: 30-pin tap header soldered to the alarm PCB. Locations marked "?" in the plan still have to be found on the board.
- Digital signals: 3 × 74HC4050 (U12–U14, VCC 3V3, inputs tolerate the alarm's 4.8 V), 1 kΩ in series and 1 MΩ to GND per input, unused inputs to GND.
- Analog signals: dividers U16 to ADC1 (GPIO 1–10, usable with Wi-Fi on). After the divider max. 3.1 V; measure each point with a multimeter first.
- Only output: U15 PC817 across the test button S1, driven from GPIO 10 through 330 Ω. Check which side of S1 is GND first.
- J1: jumper in the +V line to insert a multimeter (µA) for current measurement.

## GPIO assignment (U11)
| GPIO | Net | Alarm side | Conditioning |
|---|---|---|---|
| 1 | VBAT_ADC | +V behind J1 | 100k / 100k |
| 2 | VDD_ADC | Wdata Vdd | 100k / 100k |
| 4 | VBST_ADC | boost output, C25 | 1M / 220k, 10 nF |
| 5 | SENS_ADC | sensor op-amp output (to find) | 100k / 220k, 100 nF |
| 6 | REF_ADC | sensor reference (to find) | 100k / 220k, 100 nF |
| 7 | RFVCC_ADC | radio footprint pad Vcc | 100k / 100k |
| 8 | HORN_ADC | piezo HB, SP1 | 1M / 220k |
| 9 | PROBE_ADC | free probe | 100k / 100k |
| 10 | S1_PRESS | U15 LED (output) | 330 Ω |
| 11 | LCD_CS_3V3 | U1 → LU1 CS (to find) | U12 |
| 12 | LCD_WR_3V3 | U1 → LU1 WR, clock | U12 |
| 13 | LCD_DATA_3V3 | U1 → LU1 DATA | U12 |
| 14 | LCD_RD_3V3 | U1 → LU1 RD | U12 |
| 18 | HORN_EN_3V3 | horn enable at U4 (to find) | U12 |
| 15, 16, 17 | LED_RED/YEL/GRN_3V3 | LED resistors R12/R13/R8 (assignment to measure) | U13 |
| 42, 41, 40 | WD_MS/DO/DI_3V3 | Wdata header | U13 |
| 39 | WD_CK_3V3 | Wdata header | U14 |
| 38, 48, 47, 21 | RF_P2…P5_3V3 | radio footprint "KD-RF/LORA" pads 2–5 | U14 |

Radio pads 6–9 go to X1 only and can be patched onto a spare buffer input. Blocked/avoid: 19, 20 (USB), 35–37 (PSRAM), 43/44 (UART), 0, 3, 45, 46 (strapping). USB (native port) supplies the board and carries the log.

## Reading the display bus
1. Find the lines with a logic analyser (8 channels, 24 MHz, PulseView) on U1 pins 9–12 while pressing TEST. Expected HT1621-style protocol: CS low, WR as clock, DATA sampled on the rising WR edge.
2. ESP32 as SPI slave: CS 11, SCK 12 (WR), MOSI 13 (DATA), mode 0, DMA, transaction length in bits. Frame `101` + 6-bit address + 4-bit data nibbles = write, `100` + 9-bit command = control.
3. Mirror the display RAM (32 × 4 bit) and map segments to digits using known screens (En, Err, End, ppm values).

An opened alarm is no longer certified; it is only an extra sensor. An unopened certified CO alarm must stay in the room.
