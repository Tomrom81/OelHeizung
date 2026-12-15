// Sicherheitslogik Oelofen - reine C++-Klasse ohne Hardwarezugriff.
// Laeuft unveraendert am PC (Tests) und spaeter in ESPHome.
// ALLE Schwellwerte in Config sind ANNAHMEN, bis sie in der Messphase bestimmt wurden.
#pragma once
#include <cmath>
#include <cstdint>

namespace oven {

struct Config {
  // Startfreigabe
  float pot_cold_c = 45.0f;       // Brennkorb "kalt" (Flammpunkt Heizoel ~55 C)
  float flue_cold_c = 60.0f;
  uint32_t min_cooldown_ms = 7200000;  // Mindestsperre nach Oelzufuhr, unabhaengig vom Fuehler
  // Zuendung
  float spark_ma = 15.0f;         // Schwelle Stromwandler (Effektivwert, gefiltert)
  uint32_t spark_proof_ms = 5000; // so lange muss es vor dem Oeffnen durchgehend funken
  uint32_t spark_timeout_ms = 20000;
  uint32_t spark_lost_ms = 5000;
  uint32_t spark_stuck_ms = 5000;
  // Kugelhahn
  uint32_t kh_travel_ms = 10000;  // Endlage muss in dieser Zeit erreicht sein
  uint32_t kh_charge_ms = 70000;  // Kondensator geladen -> Rueckstellung bei Stromausfall sicher
  uint32_t kh_implausible_ms = 1000;
  // Flammenerkennung beim Start
  float flame_rise_k = 15.0f;     // erster Anstieg Rauchrohr
  uint32_t flame_timeout_ms = 300000;
  float run_rise_k = 40.0f;       // Betrieb: Anstieg UND Zuendung aus
  uint32_t start_timeout_ms = 720000;
  uint32_t spark_off_proof_ms = 10000;
  // Betrieb
  uint32_t relight_ms = 3000;     // Zuendung springt an -> Flamme weg
  float flue_drop_frac = 0.12f;   // Abfall innerhalb 120 s, relativ zum Anstieg seit dem Start:
  float flue_drop_min_k = 6.0f;   // kurz nach dem Start ist das Rauchrohr erst wenig erwaermt
  float flue_tau_ms = 10000.0f;   // Glaettung fuer die Abfallerkennung
  float flue_min_run_c = 50.0f;
  uint32_t flue_min_ms = 10000;
  float pot_min_run_c = 80.0f;    // Plausibilitaet Brennkorbfuehler
  uint32_t pot_min_after_ms = 1200000;
  // Grenzen
  float pot_max_c = 600.0f;
  float flue_max_c = 400.0f;
  float temp_low_c = -20.0f;
  float temp_high_c = 900.0f;
  uint32_t sensor_bad_ms = 3000;  // kurze Stoerungen durch Funken tolerieren
};

enum class State : uint8_t { INIT, READY, START_SPARK, START_KH, START_FLAME, RUN, SHUTDOWN, COOLDOWN, KH_RECHARGE, FAULT };
enum class Fault : uint8_t {
  NONE, POT_SENSOR, FLUE_SENSOR, ESTOP, KH_NOT_OPEN, KH_NOT_CLOSED, KH_IMPLAUSIBLE,
  NO_SPARK, SPARK_LOST, SPARK_STUCK, HOT_AT_START, NO_FLAME, START_TIMEOUT, FLAME_LOST,
  OVERTEMP, POT_IMPLAUSIBLE, ABORTED_WITH_OIL, REBOOT_WHILE_FIRING
};

inline const char *to_text(State s) {
  static const char *const t[] = {"Init", "Bereit", "Start: Zuendung pruefen", "Start: Kugelhahn", "Start: Flamme abwarten",
                                  "Betrieb", "Abschalten", "Abkuehlen", "Kugelhahn nachladen", "Fehler"};
  return t[(int) s];
}
inline const char *to_text(Fault f) {
  static const char *const t[] = {"-", "Brennkorbfuehler", "Rauchrohrfuehler", "Not-Aus", "Kugelhahn oeffnet nicht",
                                  "Kugelhahn schliesst nicht", "Endlagen unplausibel", "Kein Zuendfunke", "Zuendfunke ausgefallen",
                                  "Zuendung laesst sich nicht abschalten", "Ofen warm beim Start", "Keine Flamme - Brennkorb auf Oel pruefen",
                                  "Start dauert zu lange", "Flamme erloschen - Brennkorb auf Oel pruefen", "Uebertemperatur",
                                  "Brennkorbfuehler unplausibel", "Start abgebrochen - Brennkorb auf Oel pruefen", "Neustart waehrend Betrieb"};
  return t[(int) f];
}

struct Inputs {
  float pot_c = NAN, flue_c = NAN;  // NAN = MAX31855 meldet Fehler
  float spark_ma = 0;
  bool kh_open = false, kh_closed = false;
  bool estop_ok = false;            // true = Not-Aus nicht betaetigt
  bool btn_start_stop = false, btn_ack = false;  // entprellt, true = gedrueckt
  bool heat_demand = false;         // Raumregelung / Home Assistant
  bool manual = false;              // Handbetrieb, nur am Geraet waehlbar: Ein/Aus per Taster, heat_demand wird ignoriert
};
struct Outputs {
  bool ignition = false, ball_valve = false, solenoid = false, alarm = false;
  bool heartbeat = false;           // wechselt bei jedem Schritt; steht im Fehlerfall
};

// Muss einen Neustart ueberleben (NVS) und VOR dem Setzen der Ausgaenge gespeichert werden.
enum class OilPhase : uint8_t { CLEAN = 0, COOLING = 1, FIRING = 2 };
struct Persist {
  Fault fault = Fault::NONE;
  OilPhase phase = OilPhase::CLEAN;
  bool operator!=(const Persist &o) const { return fault != o.fault || phase != o.phase; }
};

class Controller {
 public:
  explicit Controller(const Config &c = Config(), const Persist &p = Persist()) : c_(c), p_(p) {
    if (p_.phase == OilPhase::FIRING) {
      p_.phase = OilPhase::COOLING;
      if (p_.fault == Fault::NONE) p_.fault = Fault::REBOOT_WHILE_FIRING;
    }
    if (p_.phase == OilPhase::CLEAN) oil_off_ms_ = MAX;
    if (p_.fault != Fault::NONE) state_ = State::FAULT;
  }

  const Outputs &step(uint32_t now_ms, const Inputs &in) {
    const uint32_t dt = first_ ? 0 : now_ms - last_ms_;  // ueberlaufsicher
    first_ = false;
    last_ms_ = now_ms;

    // --- Zeiten und Filter ---
    add(state_ms_, dt);
    if (!out_.solenoid) add(oil_off_ms_, dt); else oil_off_ms_ = 0;
    if (out_.ball_valve) add(kh_on_ms_, dt); else kh_on_ms_ = 0;
    filter(in.pot_c, pot_, pot_bad_ms_, dt);
    filter(in.flue_c, flue_, flue_bad_ms_, dt);
    if (std::isfinite(flue_)) {
      if (!std::isfinite(flue_avg_)) flue_avg_ = flue_;
      flue_avg_ += (flue_ - flue_avg_) * (float) dt / (c_.flue_tau_ms + (float) dt);
    }
    const bool spark = in.spark_ma >= c_.spark_ma;  // NAN ergibt false
    if (spark) { add(spark_on_ms_, dt); spark_off_ms_ = 0; } else { add(spark_off_ms_, dt); spark_on_ms_ = 0; }
    const bool kh_match = out_.ball_valve ? in.kh_open : in.kh_closed;
    if (kh_match) kh_bad_ms_ = 0; else add(kh_bad_ms_, dt);
    if (in.kh_open && in.kh_closed) add(kh_both_ms_, dt); else kh_both_ms_ = 0;

    // --- Taster: nur Flanken; beim Einschalten gehaltene Taster zaehlen nicht ---
    const bool start_stop = in.btn_start_stop && !prev_ss_;
    const bool ack = in.btn_ack && !prev_ack_;
    prev_ss_ = in.btn_start_stop;
    prev_ack_ = in.btn_ack;
    // Umschalten auf Hand startet nie selbst: ausserhalb des Brennens muss Start neu gedrueckt werden
    const bool burning = state_ == State::START_FLAME || state_ == State::RUN;
    if (in.manual && !manual_ && !burning) enabled_ = false;
    manual_ = in.manual;
    demand_ = in.manual || in.heat_demand;
    // Hand: Start bei warmem Ofen wird verworfen, nicht vorgemerkt (kein unbeaufsichtigter Start Stunden spaeter)
    const bool refuse = in.manual && !enabled_ && state_ != State::READY;
    const bool refuse_hot = in.manual && !enabled_ && !is_cold();
    if (start_stop && !refuse && !refuse_hot && state_ != State::FAULT && state_ != State::INIT && pending_ == Fault::NONE) enabled_ = !enabled_;

    if (state_ != State::FAULT) {
      const Fault f = monitor(in, spark);
      if (f != Fault::NONE) trip(f);
    }
    run_state(in, spark, ack);
    set_outputs();
    return out_;
  }

  State state() const { return state_; }
  Fault fault() const { return pending_ != Fault::NONE ? pending_ : p_.fault; }
  bool enabled() const { return enabled_; }
  const Persist &persist() const { return p_; }
  const Outputs &outputs() const { return out_; }
  bool is_cold() const { return pot_ < c_.pot_cold_c && flue_ < c_.flue_cold_c; }
  uint32_t cooldown_left_ms() const { return oil_off_ms_ >= c_.min_cooldown_ms ? 0 : c_.min_cooldown_ms - oil_off_ms_; }

 private:
  static constexpr uint32_t MAX = 0xFFFFFFFFu;
  static constexpr int N = 12;
  static void add(uint32_t &t, uint32_t dt) { t = (MAX - t < dt) ? MAX : t + dt; }

  void filter(float raw, float &val, uint32_t &bad, uint32_t dt) {
    if (std::isfinite(raw) && raw > c_.temp_low_c && raw < c_.temp_high_c) { val = raw; bad = 0; }
    else add(bad, dt);
  }
  bool temps_fresh() const { return pot_bad_ms_ == 0 && flue_bad_ms_ == 0 && std::isfinite(pot_) && std::isfinite(flue_); }

  // Ueberwachungen, die in jedem Zustand gelten
  Fault monitor(const Inputs &in, bool) const {
    if (!in.estop_ok) return Fault::ESTOP;
    if (pot_bad_ms_ >= c_.sensor_bad_ms) return Fault::POT_SENSOR;
    if (flue_bad_ms_ >= c_.sensor_bad_ms) return Fault::FLUE_SENSOR;
    if (pot_ > c_.pot_max_c || flue_ > c_.flue_max_c) return Fault::OVERTEMP;
    if (kh_both_ms_ >= c_.kh_implausible_ms) return Fault::KH_IMPLAUSIBLE;
    if (kh_bad_ms_ >= c_.kh_travel_ms) return out_.ball_valve ? Fault::KH_NOT_OPEN : Fault::KH_NOT_CLOSED;
    if (!out_.ignition && spark_on_ms_ >= c_.spark_stuck_ms) return Fault::SPARK_STUCK;
    return Fault::NONE;
  }

  void go(State s) { state_ = s; state_ms_ = 0; }
  void trip(Fault f) {
    p_.fault = pending_ != Fault::NONE ? pending_ : f;  // Erstursache behalten
    pending_ = Fault::NONE;
    if (p_.phase == OilPhase::FIRING) p_.phase = OilPhase::COOLING;
    enabled_ = false;
    go(State::FAULT);
  }
  // Abbruch, solange der Kugelhahn-Kondensator evtl. noch nicht geladen ist (Magnetventil war nie offen)
  void recharge_then(Fault f) {
    pending_ = f;
    if (f != Fault::NONE) enabled_ = false;
    go(State::KH_RECHARGE);
  }

  void flue_window_reset() { hist_n_ = 0; hist_i_ = 0; hist_t_ = state_ms_; }
  bool flue_dropped() {
    if (hist_n_ == 0 || state_ms_ - hist_t_ >= 10000) {
      hist_[hist_i_] = flue_avg_; hist_i_ = (hist_i_ + 1) % N; if (hist_n_ < N) hist_n_++;
      hist_t_ = state_ms_;
    }
    float m = flue_avg_;
    for (int i = 0; i < hist_n_; i++) if (hist_[i] > m) m = hist_[i];
    const float limit = std::fmax(c_.flue_drop_min_k, c_.flue_drop_frac * (m - flue_start_));
    return m - flue_avg_ >= limit;
  }

  void run_state(const Inputs &in, bool spark, bool ack) {
    switch (state_) {
      case State::INIT:
        if (temps_fresh() && in.kh_closed) go(p_.phase == OilPhase::CLEAN ? State::READY : State::COOLDOWN);
        break;

      case State::READY:
        if (enabled_ && demand_ && temps_fresh() && is_cold() && in.kh_closed && cooldown_left_ms() == 0) go(State::START_SPARK);
        break;

      case State::START_SPARK:
        if (!enabled_ || !demand_) { go(State::SHUTDOWN); break; }
        if (!is_cold()) { trip(Fault::HOT_AT_START); break; }
        if (spark_on_ms_ >= c_.spark_proof_ms) go(State::START_KH);
        else if (state_ms_ >= c_.spark_timeout_ms) trip(Fault::NO_SPARK);
        break;

      case State::START_KH:
        if (!enabled_ || !demand_) { recharge_then(Fault::NONE); break; }
        if (!is_cold()) { recharge_then(Fault::HOT_AT_START); break; }
        if (spark_off_ms_ >= c_.spark_lost_ms) { recharge_then(Fault::SPARK_LOST); break; }
        // Magnetventil erst, wenn der Kugelhahn bei Stromausfall sicher zurueckfaehrt
        if (in.kh_open && kh_on_ms_ >= c_.kh_charge_ms && spark && temps_fresh()) {
          flue_start_ = flue_;
          flame_seen_ = false;
          p_.phase = OilPhase::FIRING;
          go(State::START_FLAME);
        }
        break;

      case State::START_FLAME: {
        const float rise = flue_ - flue_start_;
        if (!flame_seen_ && rise >= c_.flame_rise_k) { flame_seen_ = true; flue_window_reset(); }
        if (!enabled_) { if (flame_seen_) shut_down(); else trip(Fault::ABORTED_WITH_OIL); break; }
        if (!flame_seen_) {
          if (spark_off_ms_ >= c_.spark_lost_ms) trip(Fault::SPARK_LOST);
          else if (state_ms_ >= c_.flame_timeout_ms) trip(Fault::NO_FLAME);
          break;
        }
        if (flue_dropped()) trip(Fault::FLAME_LOST);
        else if (rise >= c_.run_rise_k && spark_off_ms_ >= c_.spark_off_proof_ms) { flue_low_since_ = 0; go(State::RUN); flue_window_reset(); }
        else if (state_ms_ >= c_.start_timeout_ms) trip(Fault::START_TIMEOUT);
        break;
      }

      case State::RUN:
        if (flue_ >= c_.flue_min_run_c) flue_low_since_ = state_ms_;
        if (spark_on_ms_ >= c_.relight_ms || flue_dropped() || state_ms_ - flue_low_since_ >= c_.flue_min_ms) trip(Fault::FLAME_LOST);
        else if (state_ms_ >= c_.pot_min_after_ms && pot_ < c_.pot_min_run_c) trip(Fault::POT_IMPLAUSIBLE);
        else if (!enabled_ || !demand_) shut_down();
        break;

      case State::SHUTDOWN:
        if (in.kh_closed) go(State::COOLDOWN);  // sonst greift KH_NOT_CLOSED
        break;

      case State::COOLDOWN:
        if (temps_fresh() && is_cold() && cooldown_left_ms() == 0) { p_.phase = OilPhase::CLEAN; go(State::READY); }
        break;

      case State::KH_RECHARGE:
        if (kh_on_ms_ < c_.kh_charge_ms) break;
        if (pending_ != Fault::NONE) trip(pending_); else go(State::SHUTDOWN);
        break;

      case State::FAULT:
        // Quittieren nur am Geraet und nur, wenn die Ursache weg ist. Startet nie von selbst.
        if (!ack || !in.estop_ok || !temps_fresh() || (in.kh_open && in.kh_closed)) break;
        if (pot_ > c_.pot_max_c || flue_ > c_.flue_max_c || spark_on_ms_ >= c_.spark_stuck_ms) break;
        p_.fault = Fault::NONE;
        kh_bad_ms_ = 0;
        if (in.kh_closed) go(State::COOLDOWN); else go(State::KH_RECHARGE);
        break;
    }
  }
  void shut_down() { p_.phase = OilPhase::COOLING; go(State::SHUTDOWN); }

  void set_outputs() {
    const bool kh = state_ == State::START_KH || state_ == State::START_FLAME || state_ == State::RUN || state_ == State::KH_RECHARGE;
    if (kh != out_.ball_valve) kh_bad_ms_ = 0;
    out_.ball_valve = kh;
    out_.solenoid = state_ == State::START_FLAME || state_ == State::RUN;
    out_.ignition = state_ == State::START_SPARK || state_ == State::START_KH || out_.solenoid;
    out_.alarm = fault() != Fault::NONE;
    if (state_ != State::FAULT) out_.heartbeat = !out_.heartbeat;  // Fehler: Watchdog trennt zusaetzlich die Ventile
  }

  Config c_;
  Persist p_;
  State state_ = State::INIT;
  Fault pending_ = Fault::NONE;
  Outputs out_;
  bool first_ = true, enabled_ = false, prev_ss_ = true, prev_ack_ = true, flame_seen_ = false, manual_ = false, demand_ = false;
  uint32_t last_ms_ = 0, state_ms_ = 0, oil_off_ms_ = 0, kh_on_ms_ = 0, kh_bad_ms_ = 0, kh_both_ms_ = 0;
  uint32_t pot_bad_ms_ = 0, flue_bad_ms_ = 0, spark_on_ms_ = 0, spark_off_ms_ = 0, flue_low_since_ = 0;
  float pot_ = NAN, flue_ = NAN, flue_avg_ = NAN, flue_start_ = 0;
  float hist_[N] = {};
  int hist_n_ = 0, hist_i_ = 0;
  uint32_t hist_t_ = 0;
};

}  // namespace oven
