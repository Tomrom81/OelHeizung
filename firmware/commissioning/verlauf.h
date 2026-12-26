// Verlaufskurve und Ereignisliste fuer das Display, fuer oelofen-inbetriebnahme.yaml ab V1.1.
// Beides entsteht aus den aufgezeichneten Saetzen, daher ist es nach einem Neustart wieder da.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include "protokoll.h"

namespace verlauf {

using mess::KEIN_WERT;
using mess::Satz;

static const int SPALTEN = 272;
static const int DAUERN = 4;
static const uint32_t DAUER[DAUERN] = {600, 3600, 21600, 86400};
static const char *const DAUER_TEXT[DAUERN] = {"10 min", "1 h", "6 h", "24 h"};

// Je Bildspalte kleinster und groesster Wert, damit kurze Spitzen sichtbar bleiben
struct Kurve {
  int16_t tmin[2][SPALTEN], tmax[2][SPALTEN];
  uint16_t strom[SPALTEN];
  uint8_t bits[SPALTEN];
  bool da[SPALTEN];
  uint32_t bis = 0, dauer = 3600;

  void leeren(uint32_t ende, uint32_t d) {
    bis = ende;
    dauer = d;
    for (int i = 0; i < SPALTEN; i++) {
      for (int k = 0; k < 2; k++) { tmin[k][i] = INT16_MAX; tmax[k][i] = KEIN_WERT; }
      strom[i] = 0;
      bits[i] = 0;
      da[i] = false;
    }
  }
  void dazu(const Satz &s) {
    if (s.zeit > bis || bis - s.zeit >= dauer) return;
    const int i = SPALTEN - 1 - (int) ((uint64_t) (bis - s.zeit) * SPALTEN / dauer);
    const int16_t t[2] = {s.brennkorb, s.rauchrohr};
    for (int k = 0; k < 2; k++) {
      if (t[k] == KEIN_WERT) continue;
      tmin[k][i] = std::min(tmin[k][i], t[k]);
      tmax[k][i] = std::max(tmax[k][i], t[k]);
    }
    strom[i] = std::max(strom[i], s.strom);
    bits[i] |= s.bits;
    da[i] = true;
  }
};

enum Art : uint8_t { MARKE, RELAIS, TEST, TC1, TC2, STROM, CO };

struct Ereignis {
  uint32_t nr;  // laufende Nummer des Satzes, die Uhrzeit wird dort nachgesehen
  Art art;
  uint8_t was, wert;
};

// Vergleicht zwei aufeinanderfolgende Saetze und meldet jede Aenderung
template<class F> void vergleichen(const Satz *vor, const Satz &s, uint32_t nr, F melden) {
  const bool start = vor == nullptr || s.marke == 1;
  if (s.marke) melden(Ereignis{nr, MARKE, s.marke, 0});
  const uint8_t alt = start ? 0 : vor->bits;
  for (uint8_t i = 0; i < 4; i++) if ((alt ^ s.bits) >> i & 1) melden(Ereignis{nr, RELAIS, i, (uint8_t) (s.bits >> i & 1)});
  if ((alt ^ s.bits) >> 4 & 1) melden(Ereignis{nr, TEST, 0, (uint8_t) (s.bits >> 4 & 1)});
  if (start) return;
  for (uint8_t i = 0; i < 3; i++) if (vor->status[i] != s.status[i]) melden(Ereignis{nr, (Art) (TC1 + i), 0, s.status[i]});
  if (vor->co != s.co) melden(Ereignis{nr, CO, 0, s.co});
}

class Liste {
 public:
  static const uint32_t MAX = 300;
  void dazu(const Ereignis &e) { e_[n_++ % MAX] = e; }
  uint32_t anzahl() const { return std::min(n_, MAX); }
  const Ereignis &neuestes(uint32_t i) const { return e_[(n_ - 1 - i) % MAX]; }

 protected:
  Ereignis e_[MAX];
  uint32_t n_ = 0;
};

static const char *const RELAIS_NAME[4] = {"K1 Zündung", "K2 Ölventil", "K3 Groß/Klein", "K4 Reserve"};
static const char *const MARKEN_NAME[7] = {"", "Neustart", "Zündung", "Flamme an", "Großbrand", "Flamme aus", "Notiz"};
static const char *const TC_KURZ[5] = {"fehlt", "ok", "Fühler offen", "Schluss zu GND", "Schluss zu 3,3 V"};
static const char *const STROM_KURZ[5] = {"fehlt", "ok", "Mitte falsch", "übersteuert", "ADC-Fehler"};
static const char *const CO_KURZ[6] = {"aus", "wartet", "ok", "kein Signal", "gestört", "ALARM"};

inline void text(const Ereignis &e, char *z, size_t g) {
  switch (e.art) {
    case MARKE: snprintf(z, g, "%s%s", e.was > 1 ? "Markiert: " : "", e.was < 7 ? MARKEN_NAME[e.was] : "?"); break;
    case RELAIS: snprintf(z, g, "%s %s", RELAIS_NAME[e.was & 3], e.wert ? "EIN" : "aus"); break;
    case TEST: snprintf(z, g, "50-Hz-Test %s", e.wert ? "EIN" : "aus"); break;
    case TC1: case TC2: snprintf(z, g, "%s: %s", e.art == TC1 ? "Brennkorb" : "Rauchrohr", TC_KURZ[e.wert < 5 ? e.wert : 0]); break;
    case STROM: snprintf(z, g, "Strom: %s", STROM_KURZ[e.wert < 5 ? e.wert : 0]); break;
    case CO: snprintf(z, g, "CO-Melder: %s", CO_KURZ[e.wert < 6 ? e.wert : 0]); break;
  }
}
// 0 = normal, 1 = eingeschaltet/Hinweis, 2 = Alarm
inline int dringend(const Ereignis &e) {
  if (e.art == CO) return e.wert == 5 ? 2 : e.wert == 3 || e.wert == 4 ? 1 : 0;
  if (e.art == TC1 || e.art == TC2 || e.art == STROM) return e.wert != 1;
  return (e.art == RELAIS || e.art == TEST) && e.wert;
}
// Heute nur Uhrzeit, sonst mit Datum. Geschaetzte Zeit mit "ca."
inline void zeit_text(uint32_t t, uint32_t jetzt, bool geschaetzt, char *z, size_t g) {
  struct tm a, b;
  const time_t x = t, y = jetzt;
  localtime_r(&x, &a);
  localtime_r(&y, &b);
  if (geschaetzt) snprintf(z, g, "ca.");
  else if (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year) strftime(z, g, "%H:%M:%S", &a);
  else strftime(z, g, "%d.%m. %H:%M", &a);
}

}  // namespace verlauf
