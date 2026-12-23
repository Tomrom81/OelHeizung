// Zwei MAX31855 (Typ K) lesen, fuer oelofen-inbetriebnahme.yaml ab V0.6.
// Eigene Leseroutine statt der ESPHome-Komponente, weil die Fehlerursache angezeigt werden soll.
// Nur Anzeige, schaltet nichts.
#pragma once
#include <cstdint>
#include <cstdio>

namespace tc {

enum Status { FEHLT, OK, OFFEN, GEGEN_GND, GEGEN_VCC };

struct Wert {
  Status status = FEHLT;
  float fuehler = 0, modul = 0;
};

inline Wert auswerten(uint32_t d) {
  Wert w;
  // Bit 17 und Bit 3 sind beim MAX31855 immer 0. Nur Einsen (Pull-up) oder nur Nullen: kein Modul.
  if (d == 0 || (d & 0x00020008u)) return w;
  w.fuehler = ((int32_t) d >> 18) * 0.25f;
  w.modul = ((int16_t) (d & 0xFFF0) >> 4) * 0.0625f;
  if (d & 1) w.status = OFFEN;
  else if (d & 2) w.status = GEGEN_GND;
  else if (d & 4) w.status = GEGEN_VCC;
  else if (d & 0x10000) w.status = OFFEN;
  else w.status = OK;
  return w;
}

// "23,5 °C (Modul 24,1)" oder Klartext der Ursache
inline void text(const Wert &w, char *ziel, size_t groesse) {
  switch (w.status) {
    case FEHLT: snprintf(ziel, groesse, "nicht angeschlossen"); return;
    case OFFEN: snprintf(ziel, groesse, "Fühler offen"); return;
    case GEGEN_GND: snprintf(ziel, groesse, "Kurzschluss gegen GND"); return;
    case GEGEN_VCC: snprintf(ziel, groesse, "Kurzschluss gegen 3,3 V"); return;
    case OK: break;
  }
  snprintf(ziel, groesse, "%.1f °C  (Modul %.1f)", w.fuehler, w.modul);
  for (char *p = ziel; *p; p++) if (*p == '.') *p = ',';
}

}  // namespace tc

#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "esp_rom_sys.h"

namespace tc {

static const gpio_num_t CLK = GPIO_NUM_17, DO = GPIO_NUM_18;
static const gpio_num_t CS[2] = {GPIO_NUM_8, GPIO_NUM_7};  // U4 Brennkorb, U5 Rauchrohr
static Wert werte[2];

inline uint32_t lesen(int i) {
  static bool bereit = false;
  if (!bereit) {
    for (auto p : {CS[0], CS[1], CLK}) {
      gpio_reset_pin(p);
      gpio_set_level(p, p == CLK ? 0 : 1);
      gpio_set_direction(p, GPIO_MODE_OUTPUT);
    }
    gpio_reset_pin(DO);
    gpio_set_direction(DO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DO, GPIO_PULLUP_ONLY);
    bereit = true;
    esp_rom_delay_us(20);
  }
  uint32_t d = 0;
  gpio_set_level(CS[i], 0);
  esp_rom_delay_us(5);
  for (int b = 0; b < 32; b++) {
    gpio_set_level(CLK, 1);
    esp_rom_delay_us(4);
    d = d << 1 | gpio_get_level(DO);
    gpio_set_level(CLK, 0);
    esp_rom_delay_us(4);
  }
  gpio_set_level(CS[i], 1);
  return d;
}

}  // namespace tc
#endif
