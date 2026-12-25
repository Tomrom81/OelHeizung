// Stromwandler ZHT103 mit LM358 an GPIO 1, fuer oelofen-inbetriebnahme.yaml ab V0.7.
// Tastet in einer eigenen Task mit 10 kHz ab, damit Display und Touch nicht warten.
// Nur Anzeige, schaltet nichts. Misst den Strom im Trafo, nicht den Zuendfunken.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace strom {

// Soll nach dem Einstellen des Potis am Modul: 0,5 mV am Ausgang je mA im Leiter (1 Durchfuehrung).
static const float MV_JE_MA = 0.5f;

enum Status { FEHLT, OK, MITTE_FALSCH, UEBERSTEUERT, ADC_FEHLER };

struct Wert {
  Status status = FEHLT;
  float mitte_mv = 0, eff_mv = 0, roh_mv = 0, plus_mv = 0, minus_mv = 0;  // eff: nur Netzanteil, roh: alles
};

// n Werte in mV (schon ueber je 8 Abtastwerte gemittelt), Fenster = ganze 50-Hz-Perioden
inline Wert auswerten(const float *v, int n) {
  Wert w;
  double s = 0, q = 0;
  float lo = v[0], hi = v[0];
  for (int i = 0; i < n; i++) { s += v[i]; lo = std::min(lo, v[i]); hi = std::max(hi, v[i]); }
  const double m = s / n;
  for (int i = 0; i < n; i++) q += (v[i] - m) * (v[i] - m);
  w.mitte_mv = m;
  w.roh_mv = std::sqrt(q / n);
  // Nur 50 Hz und die Oberwellen 100, 150, 250, 350 Hz zaehlen. Stoerungen (z. B. WLAN ueber 3V3) fallen weg.
  // Sinus aus einer Tabelle: eine 50-Hz-Periode sind genau 25 Werte (10 kHz / 8 / 50 Hz).
  static float tab[25];
  static bool fertig = false;
  if (!fertig) { for (int i = 0; i < 25; i++) tab[i] = std::sin(6.2831853f * i / 25); fertig = true; }
  const float mf = m;
  float netz = 0;
  for (int k : {1, 2, 3, 5, 7}) {
    float a = 0, b = 0;                                // beliebige Phase: sin und um 6/25 Periode versetzt
    for (int i = 0, j = 0; i < n; i++, j = (j + k) % 25) { a += (v[i] - mf) * tab[j]; b += (v[i] - mf) * tab[(j + 6) % 25]; }
    const float c6 = tab[6], d6 = tab[(6 + 6) % 25];   // sin(w), sin(2w) mit w = 6/25 Periode
    const float cosw = d6 / (2 * c6), re = (b - a * cosw) / c6;
    netz += 2 * (re * re + a * a) / ((float) n * n);
  }
  w.eff_mv = std::sqrt(netz);
  w.plus_mv = hi - m;
  w.minus_mv = m - lo;
  // OUT liefert nur Wechselspannung, die Mitte kommt von R21/R22 (2 x 10 kOhm) an GPIO 1.
  // Durch Pull-down und Modul liegt sie unter VCC/2, gemessen 1,29 V (25.12.2026).
  if (m < 300) w.status = FEHLT;                       // ohne Teiler zieht der Pull-down auf 0
  else if (m < 1000 || m > 1900) w.status = MITTE_FALSCH;
  // Rand des ADC oder abgeschnittene obere Halbwelle (der LM358 kommt bei 3,3 V nach oben nicht weit)
  else if (lo < 100 || hi > 2900 || (w.minus_mv > 100 && w.plus_mv < 0.75f * w.minus_mv)) w.status = UEBERSTEUERT;
  else w.status = OK;
  return w;
}

// Median der letzten 5 Fenster (1 s), damit einzelne Ausreisser nicht durchschlagen
class Ruhe {
 public:
  float dazu(const Wert &w) {
    if (w.status != OK) { n_ = 0; return w.eff_mv; }
    werte_[pos_] = w.eff_mv;
    pos_ = (pos_ + 1) % 5;
    if (n_ < 5) n_++;
    float s[5];
    for (int i = 0; i < n_; i++) s[i] = werte_[(pos_ + 4 - i) % 5];
    std::sort(s, s + n_);
    return n_ % 2 ? s[n_ / 2] : (s[n_ / 2 - 1] + s[n_ / 2]) / 2;
  }

 protected:
  float werte_[5] = {};
  int pos_ = 0;
  int n_ = 0;
};

inline void text(const Wert &w, char *ziel, size_t groesse) {
  switch (w.status) {
    case FEHLT: snprintf(ziel, groesse, "nicht angeschlossen"); return;
    case ADC_FEHLER: snprintf(ziel, groesse, "ADC-Fehler"); return;
    case MITTE_FALSCH: snprintf(ziel, groesse, "Mitte %.2f V, soll ca. 1,3", w.mitte_mv / 1000); break;
    case UEBERSTEUERT: snprintf(ziel, groesse, "%.0f mV, übersteuert", w.roh_mv); break;
    case OK: snprintf(ziel, groesse, "%.1f mV (ca. %.0f mA)", w.eff_mv, w.eff_mv / MV_JE_MA); break;
  }
  for (char *p = ziel; *p; p++) if (*p == '.' && p[1] >= '0' && p[1] <= '9') *p = ',';
}

}  // namespace strom

#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_continuous.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace strom {

static const int RATE = 10000, MITTELN = 8, FENSTER = 250;  // 250 * 8 / 10 kHz = 200 ms = 10 Perioden
static Wert wert;
static portMUX_TYPE sperre = portMUX_INITIALIZER_UNLOCKED;

inline void melden(const Wert &w) {
  portENTER_CRITICAL(&sperre);
  wert = w;
  portEXIT_CRITICAL(&sperre);
}

inline Wert lesen() {
  portENTER_CRITICAL(&sperre);
  const Wert w = wert;
  portEXIT_CRITICAL(&sperre);
  return w;
}

inline bool vorbereiten(adc_continuous_handle_t *adc, adc_cali_handle_t *kal) {
  adc_cali_curve_fitting_config_t k = {};
  k.unit_id = ADC_UNIT_1;
  k.chan = ADC_CHANNEL_0;  // GPIO 1
  k.atten = ADC_ATTEN_DB_12;
  k.bitwidth = ADC_BITWIDTH_12;
  if (adc_cali_create_scheme_curve_fitting(&k, kal) != ESP_OK) return false;
  adc_continuous_handle_cfg_t h = {};
  h.max_store_buf_size = 8192;
  h.conv_frame_size = 1024;
  if (adc_continuous_new_handle(&h, adc) != ESP_OK) return false;
  adc_digi_pattern_config_t p = {};
  p.atten = ADC_ATTEN_DB_12;
  p.channel = ADC_CHANNEL_0;
  p.unit = ADC_UNIT_1;
  p.bit_width = ADC_BITWIDTH_12;
  adc_continuous_config_t c = {};
  c.pattern_num = 1;
  c.adc_pattern = &p;
  c.sample_freq_hz = RATE;
  c.conv_mode = ADC_CONV_SINGLE_UNIT_1;
  if (adc_continuous_config(*adc, &c) != ESP_OK) return false;
  gpio_set_pull_mode(GPIO_NUM_1, GPIO_PULLDOWN_ONLY);
  return adc_continuous_start(*adc) == ESP_OK;
}

inline void task(void *) {
  static uint8_t puffer[1024];
  static float fenster[FENSTER];
  static Ruhe ruhe;
  adc_continuous_handle_t adc = nullptr;
  adc_cali_handle_t kal = nullptr;
  Wert fehler;
  fehler.status = ADC_FEHLER;
  if (!vorbereiten(&adc, &kal)) {
    melden(fehler);
    vTaskDelete(nullptr);
    return;
  }
  int n = 0, teil = 0;
  uint32_t summe = 0;
  while (true) {
    uint32_t laenge = 0;
    if (adc_continuous_read(adc, puffer, sizeof(puffer), &laenge, 1000) != ESP_OK) {
      melden(fehler);
      n = teil = 0;
      summe = 0;
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    for (uint32_t i = 0; i + SOC_ADC_DIGI_RESULT_BYTES <= laenge; i += SOC_ADC_DIGI_RESULT_BYTES) {
      const auto *d = reinterpret_cast<const adc_digi_output_data_t *>(&puffer[i]);
      if (d->type2.channel != ADC_CHANNEL_0) continue;
      summe += d->type2.data;
      if (++teil < MITTELN) continue;
      // Zwischen zwei ganzen ADC-Stufen interpolieren, sonst gehen Bruchteile eines mV verloren
      const float roh = (float) summe / MITTELN;
      const int unten = std::min((int) roh, 4094);
      int a = 0, b = 0;
      adc_cali_raw_to_voltage(kal, unten > 20 ? unten - 20 : 0, &a);
      adc_cali_raw_to_voltage(kal, std::min(unten + 20, 4095), &b);
      const float r0 = unten > 20 ? unten - 20 : 0, r1 = std::min(unten + 20, 4095);
      fenster[n++] = a + (b - a) * (roh - r0) / (r1 - r0);
      teil = 0;
      summe = 0;
      if (n == FENSTER) {
        Wert w = auswerten(fenster, n);
        w.eff_mv = ruhe.dazu(w);
        melden(w);
        n = 0;
      }
    }
  }
}

inline void starten() { xTaskCreate(task, "strom", 4096, nullptr, 2, nullptr); }

}  // namespace strom
#endif
