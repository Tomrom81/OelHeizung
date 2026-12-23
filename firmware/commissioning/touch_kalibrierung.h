// Touch-Kalibrierung fuer oelofen-inbetriebnahme.yaml (ab V0.4).
// Sammelt Rohwerte waehrend einer Beruehrung und rechnet sie in Bildpunkte um.
// Gleicht Drehung, Spiegelung, vertauschte Achsen und Massstab in einem Schritt aus.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace touchkal {

static const int ZIELE = 5;
static const float ZIEL_X[ZIELE] = {30, 290, 290, 30, 160};
static const float ZIEL_Y[ZIELE] = {40, 40, 210, 210, 125};
static const float MAX_FEHLER_PX = 20;

struct Sammler {
  static const int MAX = 100;
  float x[MAX], y[MAX];
  int n = 0;
  bool aktiv = false;
  void leeren() { n = 0; aktiv = false; }
  void dazu(float rx, float ry) {
    aktiv = true;
    if (n < MAX) { x[n] = rx; y[n] = ry; n++; }
  }
  // Schnelle Erkennung fuer Schaltfelder: erster Wert verworfen, die letzten 3 muessen zusammenpassen.
  bool stabil(float &mx, float &my) const {
    if (n < 4 || n >= MAX) return false;
    const float *a = x + n - 3, *b = y + n - 3;
    if (std::max({a[0], a[1], a[2]}) - std::min({a[0], a[1], a[2]}) > 150) return false;
    if (std::max({b[0], b[1], b[2]}) - std::min({b[0], b[1], b[2]}) > 150) return false;
    mx = (a[0] + a[1] + a[2]) / 3;
    my = (b[0] + b[1] + b[2]) / 3;
    return true;
  }
  // Median ohne die ersten und letzten 2 Werte (Aufsetzen und Loslassen sind unruhig).
  // false, wenn zu kurz gedrueckt oder die Werte zu stark streuen.
  bool auswerten(int mindestens, float &mx, float &my) const {
    const int m = n - 4;
    if (m < mindestens || m < 1) return false;
    float a[MAX], b[MAX];
    std::copy(x + 2, x + 2 + m, a);
    std::copy(y + 2, y + 2 + m, b);
    std::sort(a, a + m);
    std::sort(b, b + m);
    if (a[m * 3 / 4] - a[m / 4] > 200 || b[m * 3 / 4] - b[m / 4] > 200) return false;
    mx = a[m / 2];
    my = b[m / 2];
    return true;
  }
};

static Sammler sammler;
static float roh_x[ZIELE], roh_y[ZIELE];

inline void umrechnen(const float *k, float rx, float ry, float &px, float &py) {
  const float u = rx / 4096.0f, v = ry / 4096.0f;
  px = k[0] * u + k[1] * v + k[2];
  py = k[3] * u + k[4] * v + k[5];
}

// Kleinste Quadrate ueber alle Ziele. Liefert den groessten Fehler in Bildpunkten, -1 = nicht loesbar.
inline float berechnen(const float *rx, const float *ry, float *k) {
  double m[3][5] = {};
  for (int i = 0; i < ZIELE; i++) {
    const double z[3] = {rx[i] / 4096.0, ry[i] / 4096.0, 1.0};
    for (int r = 0; r < 3; r++) {
      for (int c = 0; c < 3; c++) m[r][c] += z[r] * z[c];
      m[r][3] += z[r] * ZIEL_X[i];
      m[r][4] += z[r] * ZIEL_Y[i];
    }
  }
  for (int s = 0; s < 3; s++) {
    int p = s;
    for (int r = s + 1; r < 3; r++) if (std::fabs(m[r][s]) > std::fabs(m[p][s])) p = r;
    if (std::fabs(m[p][s]) < 1e-4) return -1;
    if (p != s) for (int c = 0; c < 5; c++) std::swap(m[p][c], m[s][c]);
    for (int r = 0; r < 3; r++) {
      if (r == s) continue;
      const double f = m[r][s] / m[s][s];
      for (int c = 0; c < 5; c++) m[r][c] -= f * m[s][c];
    }
  }
  for (int i = 0; i < 3; i++) {
    k[i] = m[i][3] / m[i][i];
    k[3 + i] = m[i][4] / m[i][i];
  }
  float fehler = 0;
  for (int i = 0; i < ZIELE; i++) {
    float px, py;
    umrechnen(k, rx[i], ry[i], px, py);
    fehler = std::max(fehler, std::hypot(px - ZIEL_X[i], py - ZIEL_Y[i]));
  }
  return fehler;
}

}  // namespace touchkal
