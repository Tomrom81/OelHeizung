// Menue und Seiten fuer das Display 320 x 240, fuer oelofen-inbetriebnahme.yaml ab V1.1.
// Zeichnet nur und sagt, welches Feld getroffen wurde. Geschaltet wird in der YAML-Datei.
// B braucht flaeche(x,y,b,h,farbe), linie(x1,y1,x2,y2,farbe), text(x,y,gross,farbe,lage,text), qr(x,y,mass)
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "verlauf.h"

namespace menue {

enum Seite { MENUE, MONITOR, TEST, LOG, WLAN, EINST, SYSTEM, MARKIEREN, SEITEN };
enum Aktion {
  NICHTS, ALLES_AUS, ZURUECK, OEFFNEN,      // OEFFNEN: wert = Seite
  RELAIS, SCHRITT, TESTSIGNAL,              // RELAIS: wert = 0-3
  ZEITRAUM, KURVE, MARKE,                   // MARKE: wert = Nummer
  AELTER, NEUER, NEU_EINRICHTEN, UPDATE, KALIBRIEREN, CO_SCHALTER, ABSCHALTZEIT
};
struct Treffer { Aktion a = NICHTS; int wert = 0; };

enum Farbe { WEISS, GRAU, DUNKEL, ORANGE, SCHWARZ, ROT, BLAU, TUERKIS, LILA, HELLGRAU };
enum Lage { LINKS, MITTE, RECHTS };  // LINKS und RECHTS: y = Oberkante, MITTE: Mittelpunkt

struct Stand {
  Seite seite = MENUE;
  char uhr[8] = "";
  int schritt = 0;
  bool hand = false, relais[4] = {}, testsignal = false, s1 = false, s2 = false, boot = false;
  int tc[2] = {}, strom = 0, co = 0;    // Statuswerte
  float grad[2] = {}, mv = 0, ma = 0;
  bool markiert = false;
  int zeitraum = 1, kurve = 0;          // kurve: 0 Temperatur, 1 Strom
  const verlauf::Kurve *k = nullptr;
  int log_seite = 0, log_seiten = 1, log_n = 0;
  struct { char zeit[16]; char text[48]; int dringend; } log[7] = {};
  bool wlan = false, wlan_da = false, probe = false;
  char ssid[33] = "", ip[40] = "";
  int rssi = 0, abschalt_min = 5;
  float touch_px = 0;
  int touch_ms = 0;
  const char *version = "";
  char neustart[40] = "";
  uint32_t laufzeit = 0, ram_kb = 0, psram_kb = 0, flash_tage = 0;
  bool flash = false;
};

struct Rechteck {
  int x, y, b, h;
  bool drin(float px, float py) const { return px >= x && px < x + b && py >= y && py < y + h; }
};
static const Rechteck R_AUS = {212, 209, 104, 29}, R_ZURUECK = {0, 0, 96, 36};
inline Rechteck kachel(int i) { return {6 + i % 3 * 104, 34 + i / 3 * 86, 100, 82}; }
inline Rechteck relais_feld(int i) { return {8 + i * 77, 60, 72, 50}; }
inline Rechteck marken_feld(int i) { return {6 + i % 2 * 156, 34 + i / 2 * 57, 152, 53}; }
inline Rechteck zeile(int i) { return {6, 34 + i * 57, 308, 53}; }
static const Rechteck R_TEST50 = {8, 116, 149, 34}, R_SCHRITT = {162, 116, 150, 34};
static const Rechteck R_ZEITRAUM = {6, 176, 92, 28}, R_KURVE = {102, 176, 104, 28}, R_MARKE = {210, 176, 104, 28};
static const Rechteck R_NEUER = {6, 176, 100, 28}, R_AELTER = {214, 176, 100, 28};
static const Rechteck R_EINR = {6, 158, 152, 44}, R_UPDATE = {162, 158, 152, 44};
static const char *const TITEL[SEITEN] = {"", "Monitoring", "Einzeltest", "Log", "WLAN", "Einstellungen", "System", "Markieren"};

inline Treffer druck(const Stand &s, float x, float y) {
  // Felder unten und oben etwas groesser als gezeichnet
  if (x >= 206 && y >= 206) return {ALLES_AUS};
  if (s.seite != MENUE && R_ZURUECK.drin(x, y)) return {ZURUECK};
  switch (s.seite) {
    case MENUE:
      for (int i = 0; i < 6; i++) if (kachel(i).drin(x, y)) return {OEFFNEN, MONITOR + i};
      break;
    case MONITOR:
      if (R_ZEITRAUM.drin(x, y)) return {ZEITRAUM};
      if (R_KURVE.drin(x, y)) return {KURVE};
      if (R_MARKE.drin(x, y)) return {OEFFNEN, MARKIEREN};
      break;
    case TEST:
      for (int i = 0; i < 4; i++) if (relais_feld(i).drin(x, y)) return {RELAIS, i};
      if (R_TEST50.drin(x, y)) return {TESTSIGNAL};
      if (R_SCHRITT.drin(x, y)) return {SCHRITT};
      break;
    case LOG:
      if (R_NEUER.drin(x, y)) return {NEUER};
      if (R_AELTER.drin(x, y)) return {AELTER};
      break;
    case WLAN:
      if (R_EINR.drin(x, y)) return {NEU_EINRICHTEN};
      if (R_UPDATE.drin(x, y) && s.wlan && !s.probe) return {UPDATE};
      break;
    case EINST:
      if (zeile(0).drin(x, y)) return {KALIBRIEREN};
      if (zeile(1).drin(x, y)) return {CO_SCHALTER};
      if (zeile(2).drin(x, y)) return {ABSCHALTZEIT};
      break;
    case MARKIEREN:
      for (int i = 0; i < 5; i++) if (marken_feld(i).drin(x, y)) return {MARKE, i + 2};
      break;
    default: break;
  }
  return {};
}

inline void komma(char *p) { for (; *p; p++) if (*p == '.' && p[1] >= '0' && p[1] <= '9') *p = ','; }
inline void grad_text(const Stand &s, int i, bool gross, char *z, size_t g) {
  if (s.tc[i] == 1) { snprintf(z, g, "%.1f °C", s.grad[i]); komma(z); }
  else snprintf(z, g, "%s", gross ? "–" : verlauf::TC_KURZ[s.tc[i] >= 0 && s.tc[i] < 5 ? s.tc[i] : 0]);
}
inline void strom_text(const Stand &s, bool gross, char *z, size_t g) {
  if (s.strom == 1 || s.strom == 3) snprintf(z, g, gross ? "%.0f mA" : "%.0f mA (%.1f mV)", s.ma, s.mv);
  else snprintf(z, g, "%s", gross ? "–" : verlauf::STROM_KURZ[s.strom >= 0 && s.strom < 5 ? s.strom : 0]);
  komma(z);
}
inline Farbe tc_farbe(int st) { return st == 1 ? WEISS : st == 0 ? HELLGRAU : ORANGE; }
inline Farbe co_farbe(int st) { return st < 2 ? HELLGRAU : st == 2 ? WEISS : ORANGE; }

template<class B> void knopf(B &b, const Rechteck &r, const char *t, Farbe f = GRAU, bool gross = false) {
  b.flaeche(r.x, r.y, r.b, r.h, f);
  b.text(r.x + r.b / 2, r.y + r.h / 2, gross, f == ORANGE ? SCHWARZ : WEISS, MITTE, t);
}
template<class B> void dick(B &b, int x1, int y1, int x2, int y2, Farbe f) {
  b.linie(x1, y1, x2, y2, f);
  b.linie(x1, y1 + 1, x2, y2 + 1, f);
}

// Kleine Bildzeichen, Mitte bei x, y
template<class B> void zeichen(B &b, int i, int x, int y) {
  const Farbe f = BLAU;
  switch (i) {
    case 0: dick(b, x - 18, y + 8, x - 8, y - 2, f); dick(b, x - 8, y - 2, x + 2, y + 4, f); dick(b, x + 2, y + 4, x + 18, y - 11, f); break;
    case 1: b.flaeche(x - 18, y - 9, 36, 18, f); b.flaeche(x + 2, y - 7, 14, 14, SCHWARZ); break;
    case 2: for (int j = -1; j < 2; j++) { b.flaeche(x - 17, y + j * 9 - 2, 4, 4, f); b.flaeche(x - 9, y + j * 9 - 1, 26, 3, f); } break;
    case 3: for (int j = 0; j < 4; j++) b.flaeche(x - 17 + j * 9, y + 10 - (j + 1) * 5, 6, (j + 1) * 5, f); break;
    case 4: for (int j = -1; j < 2; j++) { b.flaeche(x - 17, y + j * 9 - 1, 34, 2, f); b.flaeche(x + (j == 0 ? 5 : -11), y + j * 9 - 4, 7, 8, f); } break;
    case 5: b.flaeche(x - 10, y - 10, 20, 20, f); b.flaeche(x - 5, y - 5, 10, 10, SCHWARZ);
      for (int j = -1; j < 2; j++) { b.flaeche(x - 15, y + j * 6 - 1, 5, 2, f); b.flaeche(x + 10, y + j * 6 - 1, 5, 2, f); } break;
  }
}

template<class B> void s_menue(B &b, const Stand &s) {
  char z[6][32];
  grad_text(s, 0, false, z[0], 32);
  int an = 0;
  for (bool r : s.relais) an += r;
  if (an || s.testsignal) snprintf(z[1], 32, "%s", "aktiv"); else snprintf(z[1], 32, "alles aus");
  snprintf(z[2], 32, s.log_n == 1 ? "%d Eintrag" : "%d Einträge", s.log_n);
  snprintf(z[3], 32, "%s", s.wlan ? "verbunden" : s.wlan_da ? "sucht" : "einrichten");
  snprintf(z[4], 32, "CO: %s", verlauf::CO_KURZ[s.co]);
  snprintf(z[5], 32, "%s", s.version);
  for (int i = 0; i < 6; i++) {
    const auto r = kachel(i);
    b.flaeche(r.x, r.y, r.b, r.h, DUNKEL);
    zeichen(b, i, r.x + 50, r.y + 20);
    b.text(r.x + 50, r.y + 47, false, WEISS, MITTE, TITEL[MONITOR + i]);
    b.text(r.x + 50, r.y + 67, false, i == 0 ? tc_farbe(s.tc[0]) : i == 4 ? co_farbe(s.co) : HELLGRAU, MITTE, z[i]);
  }
}

template<class B> void s_monitor(B &b, const Stand &s) {
  char z[48];
  static const char *const KOPF[3] = {"Brennkorb", "Rauchrohr", "Strom"};
  static const Farbe F[3] = {ORANGE, TUERKIS, LILA};
  for (int i = 0; i < 3; i++) {
    const int x = 6 + i * 106;
    b.flaeche(x, 37, 8, 8, F[i]);
    b.text(x + 13, 31, false, WEISS, LINKS, KOPF[i]);
    if (i < 2) grad_text(s, i, true, z, sizeof(z)); else strom_text(s, true, z, sizeof(z));
    b.text(x, 47, true, WEISS, LINKS, z);
  }
  // Diagramm: x 44-315, y 80-152, darunter K1-K4
  const int X0 = 44, Y0 = 82, H = 64;
  const bool st = s.kurve == 1;
  int lo = INT32_MAX, hi = INT32_MIN;
  bool daten = false;
  if (s.k != nullptr) {
    for (int i = 0; i < verlauf::SPALTEN; i++) {
      if (!s.k->da[i]) continue;
      daten = true;
      if (st) { hi = std::max(hi, (int) s.k->strom[i]); continue; }
      for (int t = 0; t < 2; t++) if (s.k->tmax[t][i] != mess::KEIN_WERT) {
        lo = std::min(lo, (int) s.k->tmin[t][i]);
        hi = std::max(hi, (int) s.k->tmax[t][i]);
      }
    }
  }
  if (st) { lo = 0; hi = std::max(hi, 100); }
  if (daten && hi >= lo) {
    // Raster: runde Werte in 0,1 Grad bzw. 0,1 mV (1 mV = 2 mA)
    static const int STUFE[] = {20, 50, 100, 200, 250, 500, 1000, 2000, 2500, 5000, 10000};
    int sw = 20000;
    for (int q : STUFE) if ((hi - lo) / q < 3) { sw = q; break; }
    lo = (lo >= 0 ? lo / sw : -((-lo + sw - 1) / sw)) * sw;
    hi = std::max((hi + sw - 1) / sw * sw, lo + sw);
    if (hi - lo > 3 * sw) sw *= 2;
    auto Y = [&](int v) { return Y0 + H - (int) ((int64_t) (v - lo) * H / (hi - lo)); };
    for (int v = lo; v <= hi; v += sw) {
      b.linie(X0, Y(v), X0 + verlauf::SPALTEN - 1, Y(v), GRAU);
      snprintf(z, sizeof(z), "%d%s", st ? v / 5 : v / 10, st ? "" : "°");
      b.text(X0 - 4, Y(v) - 10, false, HELLGRAU, RECHTS, z);
    }
    for (int t = 0; t < (st ? 1 : 2); t++) {
      int vor = INT32_MIN;
      for (int i = 0; i < verlauf::SPALTEN; i++) {
        const bool da = s.k->da[i] && (st || s.k->tmax[t][i] != mess::KEIN_WERT);
        if (!da) { vor = INT32_MIN; continue; }
        int o = Y(st ? s.k->strom[i] : s.k->tmax[t][i]), u = Y(st ? s.k->strom[i] : s.k->tmin[t][i]);
        if (vor != INT32_MIN) { o = std::min(o, vor); u = std::max(u, vor); }
        b.flaeche(X0 + i, o - 1, 1, u - o + 2, st ? LILA : t ? TUERKIS : ORANGE);
        vor = Y(st ? s.k->strom[i] : (s.k->tmin[t][i] + s.k->tmax[t][i]) / 2);
      }
    }
  } else {
    b.text(180, 114, false, HELLGRAU, MITTE, daten ? "Kein Fühler angeschlossen" : "Noch keine Messwerte");
  }
  b.text(X0 - 1, 153, false, HELLGRAU, RECHTS, "K1–4");
  for (int r = 0; r < 4; r++) {
    b.linie(X0, 157 + r * 4, X0 + verlauf::SPALTEN - 1, 157 + r * 4, DUNKEL);
    int ab = -1;
    for (int i = 0; i <= verlauf::SPALTEN; i++) {
      const bool an = i < verlauf::SPALTEN && s.k != nullptr && s.k->da[i] && (s.k->bits[i] >> r & 1);
      if (an && ab < 0) ab = i;
      if (!an && ab >= 0) { b.flaeche(X0 + ab, 156 + r * 4, i - ab, 3, WEISS); ab = -1; }
    }
  }
  knopf(b, R_ZEITRAUM, verlauf::DAUER_TEXT[s.zeitraum]);
  knopf(b, R_KURVE, st ? "Strom" : "Temperatur");
  knopf(b, R_MARKE, s.markiert ? "Markiert" : "Markieren", s.markiert ? ORANGE : BLAU);
}

template<class B> void s_test(B &b, const Stand &s) {
  static const char *const NAME[7] = {"Alles aus", "K1 Zündung", "K2 Ölventil", "K3 Groß/Klein", "K4 Reserve", "K1 + K2", "Alle Relais"};
  char z[48];
  if (s.hand) snprintf(z, sizeof(z), "Schalten per Touch");
  else snprintf(z, sizeof(z), "Schritt %d: %s", s.schritt, NAME[s.schritt % 7]);
  b.text(8, 29, true, WEISS, LINKS, z);
  for (int i = 0; i < 4; i++) {
    const auto r = relais_feld(i);
    const Farbe f = s.relais[i] ? SCHWARZ : WEISS;
    b.flaeche(r.x, r.y, r.b, r.h, s.relais[i] ? ORANGE : GRAU);
    snprintf(z, sizeof(z), "K%d", i + 1);
    b.text(r.x + 36, r.y + 16, true, f, MITTE, z);
    b.text(r.x + 36, r.y + 38, false, f, MITTE, s.relais[i] ? "EIN" : "aus");
  }
  knopf(b, R_TEST50, s.testsignal ? "50-Hz-Test EIN" : "50-Hz-Test aus", s.testsignal ? ORANGE : GRAU);
  knopf(b, R_SCHRITT, "Schritt weiter");
  static const char *const N[3] = {"Brennkorb:", "Rauchrohr:", "Strom:"};
  static const char *const TA[3] = {"S1", "S2", "BOOT"};
  const bool an[3] = {s.s1, s.s2, s.boot};
  for (int i = 0; i < 3; i++) {
    if (i < 2) grad_text(s, i, false, z, sizeof(z)); else strom_text(s, false, z, sizeof(z));
    b.text(8, 152 + i * 18, false, HELLGRAU, LINKS, N[i]);
    b.text(94, 152 + i * 18, false, i < 2 ? tc_farbe(s.tc[i]) : s.strom == 1 ? WEISS : tc_farbe(s.strom), LINKS, z);
    b.text(290, 152 + i * 18, false, an[i] ? ORANGE : HELLGRAU, RECHTS, TA[i]);
    b.flaeche(298, 157 + i * 18, 10, 10, an[i] ? ORANGE : GRAU);
  }
}

template<class B> void s_log(B &b, const Stand &s) {
  char z[24];
  for (int i = 0; i < 7; i++) {
    if (s.log[i].text[0] == 0) continue;
    b.text(8, 31 + i * 20, false, HELLGRAU, LINKS, s.log[i].zeit);
    b.text(108, 31 + i * 20, false, s.log[i].dringend == 2 ? ROT : s.log[i].dringend ? ORANGE : WEISS, LINKS, s.log[i].text);
  }
  if (s.log_n == 0) b.text(160, 100, false, HELLGRAU, MITTE, "Noch keine Ereignisse");
  knopf(b, R_NEUER, "Neuer", s.log_seite > 0 ? GRAU : DUNKEL);
  knopf(b, R_AELTER, "Älter", s.log_seite + 1 < s.log_seiten ? GRAU : DUNKEL);
  snprintf(z, sizeof(z), "%d von %d", s.log_seite + 1, s.log_seiten);
  b.text(160, 190, false, WEISS, MITTE, z);
}

template<class B> void paar(B &b, int i, const char *n, const char *w, Farbe f = WEISS) {
  b.text(8, 34 + i * 24, false, HELLGRAU, LINKS, n);
  b.text(112, 34 + i * 24, false, f, LINKS, w);
}

template<class B> void s_wlan(B &b, const Stand &s) {
  char z[64];
  if (s.wlan) {
    paar(b, 0, "Status:", "verbunden");
    snprintf(z, sizeof(z), "%.24s%s", s.ssid, strlen(s.ssid) > 24 ? "…" : "");
    paar(b, 1, "Netz:", z);
    snprintf(z, sizeof(z), "http://%s", s.ip);
    paar(b, 2, "Webseite:", z);
    snprintf(z, sizeof(z), "%s (%d dBm)", s.rssi >= -60 ? "sehr gut" : s.rssi >= -70 ? "gut" : s.rssi >= -80 ? "schwach" : "sehr schwach", s.rssi);
    paar(b, 3, "Empfang:", z, s.rssi >= -70 ? WEISS : ORANGE);
  } else {
    paar(b, 0, "Status:", s.wlan_da ? "sucht das eingestellte Netz" : "nicht eingerichtet", ORANGE);
    paar(b, 1, "", s.wlan_da ? "Netz oder Passwort falsch?" : "Das geht mit dem Handy:");
    paar(b, 2, "", "„Neu einrichten“ antippen.");
  }
  if (s.probe) paar(b, 4, "Update:", "neue Version auf Probe", ORANGE);
  knopf(b, R_EINR, "Neu einrichten", BLAU);
  knopf(b, R_UPDATE, "Update erlauben", s.wlan && !s.probe ? GRAU : DUNKEL);
}

template<class B> void s_einst(B &b, const Stand &s) {
  char z[3][40], w[24];
  if (s.touch_ms) snprintf(z[0], 40, "Fehler %.0f px, zuletzt %d ms", s.touch_px, s.touch_ms);
  else snprintf(z[0], 40, "Fehler %.0f px", s.touch_px);
  snprintf(z[1], 40, "Status: %s", verlauf::CO_KURZ[s.co]);
  snprintf(z[2], 40, "Relais ohne Eingabe aus");
  snprintf(w, sizeof(w), "%d min", s.abschalt_min);
  const char *const n[3] = {"Touch kalibrieren", "CO-Melder", "Abschaltzeit"};
  const char *const r[3] = {"Start", s.co ? "EIN" : "aus", w};
  for (int i = 0; i < 3; i++) {
    const auto q = zeile(i);
    b.flaeche(q.x, q.y, q.b, q.h, DUNKEL);
    b.text(q.x + 8, q.y + 6, false, WEISS, LINKS, n[i]);
    b.text(q.x + 8, q.y + 28, false, HELLGRAU, LINKS, z[i]);
    knopf(b, {q.x + 226, q.y + 8, 74, q.h - 16}, r[i], i == 1 && s.co ? ORANGE : GRAU);
  }
}

template<class B> void s_system(B &b, const Stand &s) {
  char z[64];
  snprintf(z, sizeof(z), "%s, Tischtest", s.version);
  paar(b, 0, "Version:", z);
  const unsigned t = s.laufzeit;
  if (t >= 86400) snprintf(z, sizeof(z), "%u Tage %u h %02u min", t / 86400, t / 3600 % 24, t / 60 % 60);
  else snprintf(z, sizeof(z), "%u h %02u min %02u s", t / 3600, t / 60 % 60, t % 60);
  paar(b, 1, "Läuft seit:", z);
  snprintf(z, sizeof(z), "%.26s", s.neustart[0] ? s.neustart : "–");
  paar(b, 2, "Startgrund:", z);
  if (s.flash) snprintf(z, sizeof(z), "bleibt, ca. %u Tage", (unsigned) s.flash_tage);
  else snprintf(z, sizeof(z), "bei Neustart weg");
  paar(b, 3, "Messdaten:", z, s.flash ? WEISS : ORANGE);
  snprintf(z, sizeof(z), "%u KB, PSRAM %.1f MB", (unsigned) s.ram_kb, s.psram_kb / 1024.0f);
  komma(z);
  paar(b, 4, "RAM frei:", z);
  if (!s.flash) paar(b, 5, "", "Einmal .factory.bin per USB");
}

template<class B> void s_marke(B &b, const Stand &) {
  for (int i = 0; i < 5; i++) knopf(b, marken_feld(i), verlauf::MARKEN_NAME[i + 2], i == 4 ? GRAU : BLAU, true);
}

// Kopfzeile: rot = Tischaufbau. CO-Alarm verdraengt den Titel auf jeder Seite.
template<class B> void kopf(B &b, const Stand &s) {
  b.flaeche(0, 0, 320, 28, ROT);
  if (s.co == 5) {
    b.flaeche(0, 0, 320, 28, WEISS);
    b.text(160, 14, true, ROT, MITTE, "CO-ALARM – LÜFTEN!");
    if (s.seite != MENUE) b.text(8, 5, false, ROT, LINKS, "<");
    return;
  }
  if (s.seite == MENUE) b.text(8, 5, false, WEISS, LINKS, "TISCHTEST – OHNE 230 V");
  else {
    b.text(8, 5, false, WEISS, LINKS, "< Zurück");
    b.text(160, 14, true, WEISS, MITTE, TITEL[s.seite]);
  }
  b.text(314, 5, false, WEISS, RECHTS, s.uhr);
}

template<class B> void fuss(B &b, const Stand &s) {
  for (int i = 0; i < 4; i++) {
    char z[4];
    snprintf(z, sizeof(z), "K%d", i + 1);
    b.flaeche(6 + i * 32, 212, 28, 22, s.relais[i] ? ORANGE : DUNKEL);
    b.text(20 + i * 32, 223, false, s.relais[i] ? SCHWARZ : HELLGRAU, MITTE, z);
  }
  if (s.probe) b.text(138, 214, false, ORANGE, LINKS, "Probe!");
  else b.text(138, 214, false, s.wlan ? WEISS : HELLGRAU, LINKS, s.wlan ? "WLAN ok" : "WLAN –");
  knopf(b, R_AUS, "ALLES AUS", ROT);
}

template<class B> void malen(B &b, const Stand &s) {
  switch (s.seite) {
    case MENUE: s_menue(b, s); break;
    case MONITOR: s_monitor(b, s); break;
    case TEST: s_test(b, s); break;
    case LOG: s_log(b, s); break;
    case WLAN: s_wlan(b, s); break;
    case EINST: s_einst(b, s); break;
    case SYSTEM: s_system(b, s); break;
    case MARKIEREN: s_marke(b, s); break;
    default: break;
  }
  kopf(b, s);
  fuss(b, s);
}

// Bild waehrend der WLAN-Einrichtung, z = einr::Zustand
struct Einrichtung { int z; const char *ssid, *passwort, *netz, *ip; int rest_s; };
static const Rechteck R_EINR_AUS = {206, 200, 108, 36};
template<class B> void einrichten(B &b, const Einrichtung &e) {
  char t[64];
  b.flaeche(0, 0, 320, 28, BLAU);
  b.text(160, 14, true, WEISS, MITTE, "WLAN einrichten");
  if (e.z == 1) b.text(160, 110, true, WEISS, MITTE, "Suche WLANs …");
  if (e.z == 2) {
    b.flaeche(6, 36, 136, 136, WEISS);
    b.qr(16, 46, 4);
    b.text(150, 34, false, HELLGRAU, LINKS, "1. Code scannen oder");
    b.text(150, 52, false, HELLGRAU, LINKS, "    WLAN verbinden:");
    b.text(150, 74, false, WEISS, LINKS, e.ssid);
    b.text(150, 92, true, ORANGE, LINKS, e.passwort);
    b.text(150, 128, false, HELLGRAU, LINKS, "2. Seite öffnen:");
    b.text(150, 148, false, WEISS, LINKS, "http://192.168.4.1");
    b.text(8, 178, false, HELLGRAU, LINKS, "Mobile Daten dabei eventuell ausschalten.");
    snprintf(t, sizeof(t), "Noch %d:%02d", e.rest_s / 60, e.rest_s % 60);
    b.text(8, 210, false, WEISS, LINKS, t);
  }
  if (e.z >= 3) {
    b.text(160, 80, true, e.z == 5 ? ORANGE : WEISS, MITTE, e.z == 3 ? "Verbinde …" : e.z == 4 ? "Verbunden" : "Keine Verbindung");
    snprintf(t, sizeof(t), "%.32s", e.netz);
    b.text(160, 112, false, WEISS, MITTE, t);
    if (e.z == 4) { snprintf(t, sizeof(t), "Webseite: http://%s", e.ip); b.text(160, 140, false, WEISS, MITTE, t); }
    if (e.z == 5) b.text(160, 140, false, WEISS, MITTE, "Passwort prüfen und nochmal versuchen.");
  }
  if (e.z >= 2) knopf(b, R_EINR_AUS, e.z == 2 || e.z == 3 ? "Abbrechen" : "Schließen");
}

}  // namespace menue
