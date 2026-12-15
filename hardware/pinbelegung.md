# Pinbelegung ESP32-S3-DevKitC-1 N16R8

| GPIO | Netz | Funktion |
|---|---|---|
| 1 | CT_ADC | Stromwandler Zündung (ADC1) |
| 2 | BUZ | Summer |
| 4 | KH_AUF | Kugelhahn Endlage „auf“ (GR, WT an GND, Pull-up) |
| 5 | KH_ZU | Kugelhahn Endlage „zu“ (YW) |
| 6 | BTN_START | Taster Start/Stopp |
| 7 | TC2_CS | CS MAX31855 Rauchrohr |
| 8 | TC1_CS | CS MAX31855 Brennkorb |
| 9 | LCD_DC | Display DC |
| 10 | LCD_CS | Display CS |
| 11 | SPI1_MOSI | Display SDI + Touch T_DIN |
| 12 | SPI1_SCK | Display SCK + Touch T_CLK |
| 13 | SPI1_MISO | nur Touch T_DO (Display-SDO nicht anschließen) |
| 14 | TP_CS | Touch T_CS |
| 15 | TP_IRQ | Touch T_IRQ |
| 16 | BTN_QUIT | Taster Quittieren |
| 17 | SPI2_SCK | MAX31855 |
| 18 | SPI2_MISO | MAX31855 SO |
| 21 | LCD_BL | Hintergrundbeleuchtung PWM (über Transistor) |
| 38 | OW | Raumsensor 1-Wire (Board-Revision beachten, siehe unten) |
| 39 | REL_ZUEND | Relais Zündung |
| 40 | REL_KH | Relais Kugelhahn |
| 41 | REL_MV | Relais Magnetventil |
| 42 | WD_EN | Watchdog-Heartbeat |
| 47 | ESTOP_AUX | Not-Aus Hilfskontakt (Pull-up, High = betätigt oder Leitung offen) |
| 48 | – | Reserve |

**Gesperrt:** 0, 3, 45, 46 (Strapping) · 19/20 (USB) · 26–32 (Flash) · 35–37 (Octal-PSRAM) · 43/44 (UART0-Log).
**38 oder 48** ist je nach Board-Revision mit der RGB-LED belegt.

- Display-RESET an EN.
- Relaiseingänge mit Pull-down, in ESPHome zusätzlich `restore_mode: ALWAYS_OFF`.
