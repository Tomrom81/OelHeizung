// Dauerhaftes Mitschreiben im Flash (Partition "messung"), fuer oelofen-inbetriebnahme.yaml ab V1.0.
// Ringpuffer aus 4-KB-Sektoren: 16 Byte Kopf + 255 Saetze zu 16 Byte. Bei Stromausfall fehlt hoechstens die letzte Minute.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace mess {

static const int16_t KEIN_WERT = INT16_MIN;
static const uint8_t GESCHAETZT = 0x80;

struct Satz {
  uint32_t zeit;                 // Unixzeit in s
  int16_t brennkorb, rauchrohr;  // 0,1 Grad C, KEIN_WERT bei Fehler
  uint16_t strom;                // 0,1 mV effektiv
  uint8_t status[3];             // tc::Status, tc::Status, strom::Status
  uint8_t bits;                  // Bit 0-3 K1-K4, 4 Testsignal, 5 S1, 6 S2, 7 Uhrzeit nur geschaetzt
  uint8_t co;                    // co::Status
  uint8_t marke;                 // 0 = keine, sonst Ereignis, siehe MARKE
};
static_assert(sizeof(Satz) == 16, "Satz muss 16 Byte haben");

inline bool gueltig(const Satz &s) {
  return s.zeit != 0 && s.zeit != 0xFFFFFFFF && s.status[0] < 8 && s.status[1] < 8 && s.status[2] < 8 && s.co < 8 && s.marke < 32;
}

// F braucht groesse(), lesen(ab, ziel, n), schreiben(ab, quelle, n), loeschen(ab, n)
template<class F> class Protokoll {
 public:
  static const uint32_t SEKTOR = 4096, JE = 255, MAGIE = 0x314D454F;
  F f;

  bool oeffnen() {
    sektoren_ = f.groesse() / SEKTOR;
    if (sektoren_ < 2) return da_ = false;
    seq_ = 0;
    akt_ = sektoren_ - 1;
    pos_ = JE;
    for (uint32_t i = 0; i < sektoren_; i++) {
      uint32_t k[2];
      if (!f.lesen(i * SEKTOR, k, 8)) return da_ = false;
      if (k[0] == MAGIE && k[1] != 0xFFFFFFFF && k[1] > seq_) { seq_ = k[1]; akt_ = i; }
    }
    if (seq_ > 0) {
      pos_ = 0;
      Satz s[15];
      for (uint32_t i = 0; i < JE; i += 15) {
        if (!f.lesen(akt_ * SEKTOR + 16 + i * 16, s, sizeof(s))) return da_ = false;
        for (int j = 0; j < 15; j++) if (!leer(s[j])) pos_ = i + j + 1;
      }
    }
    return da_ = true;
  }

  bool anhaengen(const Satz *s, uint32_t n) {
    while (da_ && n > 0) {
      if (pos_ >= JE) {
        akt_ = (akt_ + 1) % sektoren_;
        const uint32_t kopf[4] = {MAGIE, seq_ + 1, 0, 0};
        if (!f.loeschen(akt_ * SEKTOR, SEKTOR) || !f.schreiben(akt_ * SEKTOR, kopf, 16)) return da_ = false;
        seq_++;
        pos_ = 0;
      }
      const uint32_t k = n < JE - pos_ ? n : JE - pos_;
      if (!f.schreiben(akt_ * SEKTOR + 16 + pos_ * 16, s, k * 16)) return da_ = false;
      pos_ += k;
      s += k;
      n -= k;
    }
    return da_;
  }

  // Liest den Sektor mit laufender Nummer nr, bis zu JE Saetze. 0 = nicht (mehr) vorhanden
  int sektor(uint32_t nr, Satz *ziel) {
    if (!da_ || nr == 0 || nr > seq_ || seq_ - nr >= sektoren_) return 0;
    const uint32_t i = (akt_ + sektoren_ - (seq_ - nr)) % sektoren_;
    uint32_t k[2];
    if (!f.lesen(i * SEKTOR, k, 8) || k[0] != MAGIE || k[1] != nr) return 0;
    if (!f.lesen(i * SEKTOR + 16, ziel, JE * 16)) return 0;
    int n = 0;
    for (uint32_t j = 0; j < JE; j++) if (gueltig(ziel[j])) ziel[n++] = ziel[j];
    return n;
  }

  bool da() const { return da_; }
  uint32_t letzter() const { return seq_; }
  uint32_t erster() const { return seq_ >= sektoren_ ? seq_ - sektoren_ + 1 : 1; }
  uint32_t platz() const { return sektoren_ * JE; }

 protected:
  static bool leer(const Satz &s) {
    const auto *b = reinterpret_cast<const uint8_t *>(&s);
    for (int i = 0; i < 16; i++) if (b[i] != 0xFF) return false;
    return true;
  }
  bool da_ = false;
  uint32_t sektoren_ = 0, akt_ = 0, pos_ = 0, seq_ = 0;
};

}  // namespace mess
