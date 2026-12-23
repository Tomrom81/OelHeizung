# Pinout ESP32-S3-DevKitC-1 N16R8

> Rev. 0.1. The bench setup T10 uses different relay pins, see [`bench/`](bench/README.md).

| GPIO | Net | Function |
|---|---|---|
| 1 | CT_ADC | Ignition current transformer (ADC1) |
| 2 | BUZ | Buzzer |
| 4 | BV_OPEN | Ball valve end position "open" (GR, WT to GND, pull-up) |
| 5 | BV_CLOSED | Ball valve end position "closed" (YW) |
| 6 | BTN_START | Start/stop button |
| 7 | TC2_CS | CS MAX31855 flue |
| 8 | TC1_CS | CS MAX31855 burner pot |
| 9 | LCD_DC | Display DC |
| 10 | LCD_CS | Display CS |
| 11 | SPI1_MOSI | Display SDI + touch T_DIN |
| 12 | SPI1_SCK | Display SCK + touch T_CLK |
| 13 | SPI1_MISO | Touch T_DO only (do not connect display SDO) |
| 14 | TP_CS | Touch T_CS |
| 15 | TP_IRQ | Touch T_IRQ |
| 16 | BTN_ACK | Acknowledge button |
| 17 | SPI2_SCK | MAX31855 |
| 18 | SPI2_MISO | MAX31855 SO |
| 21 | LCD_BL | Backlight PWM (via transistor) |
| 38 | ONEWIRE | Room sensor 1-Wire (mind the board revision, see below) |
| 39 | REL_IGN | Ignition relay |
| 40 | REL_BV | Ball valve relay |
| 41 | REL_SV | Solenoid valve relay |
| 42 | WD_HB | Watchdog heartbeat |
| 47 | ESTOP_AUX | Emergency stop auxiliary contact (pull-up, high = pressed or wire open) |
| 48 | – | Spare |

**Do not use:** 0, 3, 45, 46 (strapping) · 19/20 (USB) · 26–32 (flash) · 35–37 (octal PSRAM) · 43/44 (UART0 log).
**38 or 48** is connected to the RGB LED, depending on the board revision.

- Display RESET to EN.
- Relay inputs with pull-down, plus `restore_mode: ALWAYS_OFF` in ESPHome.
