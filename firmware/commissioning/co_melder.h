// CO-Melder Smartwares FGA-1311 mitlesen, fuer oelofen-inbetriebnahme.yaml ab V1.0.
// Liest nur die LED-Signale: rot (Alarm) an GPIO 15, gruen (Lebenszeichen alle 45 s) an GPIO 2.
// Zeigt und zeichnet nur auf, schaltet nichts. Ersetzt keinen eigenstaendigen, ungeoeffneten CO-Melder.
// Gezaehlt werden Pegelwechsel, daher ist egal, ob die LED gegen GND oder gegen +V schaltet.
#pragma once
#include <atomic>
#include <cstdint>

namespace co {

enum Status { AUS, WARTET, OK, STILL, GESTOERT, ALARM };  // nach Dringlichkeit
static const char *const TEXT[] = {"aus", "wartet auf Lebenszeichen", "ok", "kein Lebenszeichen", "Signal gestört", "ALARM"};

static const uint32_t STILL_MS = 180000;  // 4 gruene Blitze ausgeblieben
static const int ALARM_WECHSEL = 10;      // 5 rote Blitze in 4 s. Der Melder blitzt 15-mal in 4 s, dann 3 s Pause
static const int STOER_WECHSEL = 60;      // so schnell blinkt keine LED: offener Eingang oder Netzbrummen
static const uint32_t ALARM_ENDE_MS = 10000;

// Entprellt (2 gleiche Abfragen) und merkt sich die Pegelwechsel der letzten 4 s
class Kanal {
 public:
  void leeren() { *this = Kanal(); }
  bool abfragen(bool pegel, uint32_t ms) {  // true = Pegelwechsel
    if (!an_) { an_ = true; stand_ = roh_ = pegel; return false; }
    const bool gleich = pegel == roh_;
    roh_ = pegel;
    if (!gleich || pegel == stand_) return false;
    stand_ = pegel;
    zeit_[n_ % PLATZ] = ms;
    n_++;
    return true;
  }
  int wechsel(uint32_t ms) const {
    int k = 0;
    for (uint32_t i = 0; i < PLATZ && i < n_; i++) k += ms - zeit_[i] < 4000;
    return k;
  }

 protected:
  static const uint32_t PLATZ = 64;
  uint32_t zeit_[PLATZ] = {}, n_ = 0;
  bool an_ = false, stand_ = false, roh_ = false;
};

class Melder {
 public:
  void start(uint32_t ms) { rot_.leeren(); gruen_.leeren(); status_ = WARTET; gesehen_ = false; leben_ = ms; alarm_ = false; stoer_ = false; }
  Status abfragen(bool rot, bool gruen, uint32_t ms) {
    const bool wr = rot_.abfragen(rot, ms), wg = gruen_.abfragen(gruen, ms);
    const int nr = rot_.wechsel(ms), ng = gruen_.wechsel(ms);
    if (nr >= STOER_WECHSEL || ng >= STOER_WECHSEL) { stoer_ = true; stoer_ms_ = ms; }
    if (stoer_ && ms - stoer_ms_ > 5000) { stoer_ = false; start(ms); }
    if (stoer_) return status_ = GESTOERT;
    if (wr) rot_ms_ = ms;
    if (nr >= ALARM_WECHSEL) alarm_ = true;
    if (alarm_ && ms - rot_ms_ > ALARM_ENDE_MS) { alarm_ = false; leben_ = ms; }
    if (wg) { leben_ = ms; gesehen_ = true; }
    if (alarm_) return status_ = ALARM;
    if (ms - leben_ > STILL_MS) return status_ = STILL;
    return status_ = gesehen_ ? OK : WARTET;
  }

 protected:
  Kanal rot_, gruen_;
  Status status_ = WARTET;
  bool gesehen_ = false, alarm_ = false, stoer_ = false;
  uint32_t leben_ = 0, rot_ms_ = 0, stoer_ms_ = 0;
};

}  // namespace co

#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace co {

static std::atomic<bool> aktiv{false};
static std::atomic<int> status{AUS};

inline void task(void *) {
  static Melder m;
  bool lief = false;
  while (true) {
    const uint32_t ms = (uint32_t) (esp_timer_get_time() / 1000);
    if (!aktiv) {
      lief = false;
      status = AUS;
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    if (!lief) { m.start(ms); lief = true; }
    status = m.abfragen(gpio_get_level(GPIO_NUM_15), gpio_get_level(GPIO_NUM_2), ms);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

inline void starten() {
  gpio_config_t c = {};
  c.pin_bit_mask = 1ULL << 15 | 1ULL << 2;
  c.mode = GPIO_MODE_INPUT;  // ohne Pull-up/-down, der Teiler sitzt am Melder
  gpio_config(&c);
  xTaskCreate(task, "co", 3072, nullptr, 2, nullptr);
}

}  // namespace co
#endif
