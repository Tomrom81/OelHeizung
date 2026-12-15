// Oil stove safety logic - plain C++ class without any hardware access.
// Runs unchanged on the PC (tests) and later inside ESPHome.
// ALL thresholds in Config are ASSUMPTIONS until determined in the measurement phase.
// bv = ball valve, solenoid = solenoid valve, pot = burner pot, flue = flue pipe
#pragma once
#include <cmath>
#include <cstdint>

namespace oven {

struct Config {
  // Start release
  float pot_cold_c = 45.0f;       // burner pot "cold" (heating oil flash point ~55 C)
  float flue_cold_c = 60.0f;
  uint32_t min_cooldown_ms = 7200000;  // minimum lockout after oil flow, independent of the sensor
  // Ignition
  float spark_ma = 15.0f;         // current transformer threshold (RMS, filtered)
  uint32_t spark_proof_ms = 5000; // continuous sparking required before opening
  uint32_t spark_timeout_ms = 20000;
  uint32_t spark_lost_ms = 5000;
  uint32_t spark_stuck_ms = 5000;
  // Ball valve
  uint32_t bv_travel_ms = 10000;  // end position must be reached within this time
  uint32_t bv_charge_ms = 70000;  // capacitor charged -> valve closes safely on power loss
  uint32_t bv_implausible_ms = 1000;
  // Flame detection during start
  float flame_rise_k = 15.0f;     // first rise of flue temperature
  uint32_t flame_timeout_ms = 300000;
  float run_rise_k = 40.0f;       // running: rise AND spark off
  uint32_t start_timeout_ms = 720000;
  uint32_t spark_off_proof_ms = 10000;
  // Running
  uint32_t relight_ms = 3000;     // spark comes back -> flame is gone
  float flue_drop_frac = 0.12f;   // drop within 120 s, relative to the rise since start:
  float flue_drop_min_k = 6.0f;   // shortly after start the flue is only slightly warm
  float flue_tau_ms = 10000.0f;   // smoothing for drop detection
  float flue_min_run_c = 50.0f;
  uint32_t flue_min_ms = 10000;
  float pot_min_run_c = 80.0f;    // pot sensor plausibility
  uint32_t pot_min_after_ms = 1200000;
  // Limits
  float pot_max_c = 600.0f;
  float flue_max_c = 400.0f;
  float temp_low_c = -20.0f;
  float temp_high_c = 900.0f;
  // Debug mode
  uint32_t dbg_on_max_ms = 120000;   // ignition and ball valve switch off after this time (must exceed bv_charge_ms)
  uint32_t dbg_oil_max_ms = 30000;   // total time per session with the oil path open
  uint32_t dbg_idle_ms = 600000;     // leave debug mode when nothing was switched for this long
  uint32_t sensor_bad_ms = 3000;  // tolerate short disturbances caused by sparks
};

enum class State : uint8_t { INIT, READY, START_SPARK, START_BV, START_FLAME, RUN, SHUTDOWN, COOLDOWN, BV_RECHARGE, FAULT, DEBUG };
enum class Fault : uint8_t {
  NONE, POT_SENSOR, FLUE_SENSOR, ESTOP, BV_NOT_OPEN, BV_NOT_CLOSED, BV_IMPLAUSIBLE,
  NO_SPARK, SPARK_LOST, SPARK_STUCK, HOT_AT_START, NO_FLAME, START_TIMEOUT, FLAME_LOST,
  OVERTEMP, POT_IMPLAUSIBLE, ABORTED_WITH_OIL, REBOOT_WHILE_FIRING
};

inline const char *to_text(State s) {
  static const char *const t[] = {"Init", "Ready", "Start: checking spark", "Start: ball valve", "Start: waiting for flame",
                                  "Running", "Shutting down", "Cooling down", "Recharging ball valve", "Fault", "Debug"};
  return t[(int) s];
}
inline const char *to_text(Fault f) {
  static const char *const t[] = {"-", "Pot sensor", "Flue sensor", "Emergency stop", "Ball valve does not open",
                                  "Ball valve does not close", "End positions implausible", "No spark", "Spark lost",
                                  "Ignition cannot be switched off", "Stove warm at start", "No flame - check pot for oil",
                                  "Start takes too long", "Flame lost - check pot for oil", "Overtemperature",
                                  "Pot sensor implausible", "Start aborted - check pot for oil", "Reboot while firing"};
  return t[(int) f];
}

// Debug mode requests. Every output can be switched on its own; only a change from off to on is accepted.
struct DebugRequest {
  bool ignition = false, ball_valve = false, solenoid = false, buzzer = false;
  bool heartbeat_off = false;       // stops the heartbeat to test the hardware watchdog
};
enum class DebugBlock : uint8_t { NONE, STOVE_NOT_CLEAN, WARM_OR_NO_SENSOR, OIL_LIMIT, TIME_LIMIT };
inline const char *to_text(DebugBlock b) {
  static const char *const t[] = {"-", "Stove was fired - wait for cool-down", "Pot or flue warm, or sensor missing", "Oil limit for this session reached", "Switched off by time limit"};
  return t[(int) b];
}

struct Inputs {
  float pot_c = NAN, flue_c = NAN;  // NAN = MAX31855 reports a fault
  float spark_ma = 0;
  bool bv_open = false, bv_closed = false;
  bool estop_ok = false;            // true = emergency stop not pressed
  bool btn_start_stop = false, btn_ack = false;  // debounced, true = pressed
  bool heat_demand = false;         // room control / Home Assistant
  bool manual = false;              // manual mode, selectable on the device only: on/off by button, heat_demand ignored
  bool debug = false;               // debug mode, selectable on the device only
  DebugRequest dbg;
};
struct Outputs {
  bool ignition = false, ball_valve = false, solenoid = false, alarm = false;
  bool heartbeat = false;           // toggles on every step; stops on a fault
};

// Must survive a reboot (NVS) and be stored BEFORE the outputs are applied.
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
    const uint32_t dt = first_ ? 0 : now_ms - last_ms_;  // safe on counter wrap
    first_ = false;
    last_ms_ = now_ms;

    // --- Timers and filters ---
    add(state_ms_, dt);
    if (!oil_flow_) add(oil_off_ms_, dt); else oil_off_ms_ = 0;
    if (out_.ball_valve) add(bv_on_ms_, dt); else bv_on_ms_ = 0;
    filter(in.pot_c, pot_, pot_bad_ms_, dt);
    filter(in.flue_c, flue_, flue_bad_ms_, dt);
    if (std::isfinite(flue_)) {
      if (!std::isfinite(flue_avg_)) flue_avg_ = flue_;
      flue_avg_ += (flue_ - flue_avg_) * (float) dt / (c_.flue_tau_ms + (float) dt);
    }
    const bool spark = in.spark_ma >= c_.spark_ma;  // NAN yields false
    if (spark) { add(spark_on_ms_, dt); spark_off_ms_ = 0; } else { add(spark_off_ms_, dt); spark_on_ms_ = 0; }
    // counted from the moment the ignition is off, so a slow current measurement does not trip
    if (spark && !out_.ignition) add(spark_stray_ms_, dt); else spark_stray_ms_ = 0;
    const bool bv_match = out_.ball_valve ? in.bv_open : in.bv_closed;
    if (bv_match) bv_bad_ms_ = 0; else add(bv_bad_ms_, dt);
    if (in.bv_open && in.bv_closed) add(bv_both_ms_, dt); else bv_both_ms_ = 0;

    // --- Buttons: edges only; a button held during power-up does not count ---
    const bool start_stop = in.btn_start_stop && !prev_ss_;
    const bool ack = in.btn_ack && !prev_ack_;
    prev_ss_ = in.btn_start_stop;
    prev_ack_ = in.btn_ack;
    // Switching to manual never starts by itself: unless firing, start must be pressed again
    const bool burning = state_ == State::START_FLAME || state_ == State::RUN;
    if (in.manual && !manual_ && !burning) enabled_ = false;
    manual_ = in.manual;
    demand_ = in.manual || in.heat_demand;
    // Manual: a start request on a warm stove is dropped, not queued (no unattended start hours later)
    const bool refuse = in.manual && !enabled_ && state_ != State::READY;
    const bool refuse_hot = in.manual && !enabled_ && !is_cold();
    if (start_stop && !refuse && !refuse_hot && state_ != State::DEBUG && state_ != State::FAULT && state_ != State::INIT && pending_ == Fault::NONE) enabled_ = !enabled_;

    if (in.debug && !prev_debug_) debug_enter(in);
    prev_debug_ = in.debug;

    if (state_ == State::DEBUG) {
      run_debug(in, dt);
    } else {
      if (state_ != State::FAULT) {
        const Fault f = monitor(in, spark);
        if (f != Fault::NONE) trip(f);
      }
      run_state(in, spark, ack);
    }
    set_outputs();
    return out_;
  }

  State state() const { return state_; }
  Fault fault() const { return pending_ != Fault::NONE ? pending_ : p_.fault; }
  bool enabled() const { return enabled_; }
  const Persist &persist() const { return p_; }
  const Outputs &outputs() const { return out_; }
  DebugBlock debug_block() const { return dbg_block_; }  // why the last debug request was refused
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

  // Monitoring that applies in every state
  Fault monitor(const Inputs &in, bool) const {
    if (!in.estop_ok) return Fault::ESTOP;
    if (pot_bad_ms_ >= c_.sensor_bad_ms) return Fault::POT_SENSOR;
    if (flue_bad_ms_ >= c_.sensor_bad_ms) return Fault::FLUE_SENSOR;
    if (pot_ > c_.pot_max_c || flue_ > c_.flue_max_c) return Fault::OVERTEMP;
    if (bv_both_ms_ >= c_.bv_implausible_ms) return Fault::BV_IMPLAUSIBLE;
    if (bv_bad_ms_ >= c_.bv_travel_ms) return out_.ball_valve ? Fault::BV_NOT_OPEN : Fault::BV_NOT_CLOSED;
    if (spark_stray_ms_ >= c_.spark_stuck_ms) return Fault::SPARK_STUCK;
    return Fault::NONE;
  }

  void go(State s) { state_ = s; state_ms_ = 0; }
  void trip(Fault f) {
    p_.fault = pending_ != Fault::NONE ? pending_ : f;  // keep the first cause
    pending_ = Fault::NONE;
    if (p_.phase == OilPhase::FIRING) p_.phase = OilPhase::COOLING;
    enabled_ = false;
    go(State::FAULT);
  }
  // Abort while the ball valve capacitor may not be charged yet (solenoid valve was never open)
  void recharge_then(Fault f) {
    pending_ = f;
    if (f != Fault::NONE) enabled_ = false;
    go(State::BV_RECHARGE);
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
        if (temps_fresh() && in.bv_closed) go(p_.phase == OilPhase::CLEAN ? State::READY : State::COOLDOWN);
        break;

      case State::READY:
        if (enabled_ && demand_ && temps_fresh() && is_cold() && in.bv_closed && cooldown_left_ms() == 0) go(State::START_SPARK);
        break;

      case State::START_SPARK:
        if (!enabled_ || !demand_) { go(State::SHUTDOWN); break; }
        if (!is_cold()) { trip(Fault::HOT_AT_START); break; }
        if (spark_on_ms_ >= c_.spark_proof_ms) go(State::START_BV);
        else if (state_ms_ >= c_.spark_timeout_ms) trip(Fault::NO_SPARK);
        break;

      case State::START_BV:
        if (!enabled_ || !demand_) { recharge_then(Fault::NONE); break; }
        if (!is_cold()) {  // oil is burning although the solenoid is off, e.g. welded relay: full lockout afterwards
          p_.phase = OilPhase::COOLING;
          oil_off_ms_ = 0;
          recharge_then(Fault::HOT_AT_START);
          break;
        }
        if (spark_off_ms_ >= c_.spark_lost_ms) { recharge_then(Fault::SPARK_LOST); break; }
        // Open the solenoid only once the ball valve is sure to close on power loss
        if (in.bv_open && bv_on_ms_ >= c_.bv_charge_ms && spark && temps_fresh()) {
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
        if (in.bv_closed) go(State::COOLDOWN);  // otherwise BV_NOT_CLOSED trips
        break;

      case State::COOLDOWN:
        if (temps_fresh() && is_cold() && cooldown_left_ms() == 0) { p_.phase = OilPhase::CLEAN; go(State::READY); }
        break;

      case State::BV_RECHARGE:
        if (bv_on_ms_ < c_.bv_charge_ms) break;
        if (pending_ != Fault::NONE) trip(pending_); else go(State::SHUTDOWN);
        break;

      case State::FAULT:
        // Acknowledge on the device only, and only once the cause is gone. Never restarts by itself.
        if (!ack || !in.estop_ok || !temps_fresh() || (in.bv_open && in.bv_closed)) break;
        if (pot_ > c_.pot_max_c || flue_ > c_.flue_max_c || spark_stray_ms_ >= c_.spark_stuck_ms) break;
        p_.fault = Fault::NONE;
        bv_bad_ms_ = 0;
        if (in.bv_closed) go(State::COOLDOWN); else go(State::BV_RECHARGE);
        break;

      case State::DEBUG:
        break;  // handled in run_debug()
    }
  }
  void shut_down() { p_.phase = OilPhase::COOLING; go(State::SHUTDOWN); }

  // --- Debug mode ---
  // Entry only while idle and only if no oil has been released since the last complete cool-down.
  void debug_enter(const Inputs &in) {
    dbg_block_ = DebugBlock::NONE;
    const bool idle = state_ == State::INIT || state_ == State::READY || state_ == State::FAULT || state_ == State::COOLDOWN;
    if (!idle || !in.estop_ok) return;
    if (p_.phase != OilPhase::CLEAN) { dbg_block_ = DebugBlock::STOVE_NOT_CLEAN; return; }
    if (pot_ >= c_.pot_cold_c || flue_ >= c_.flue_cold_c) { dbg_block_ = DebugBlock::WARM_OR_NO_SENSOR; return; }
    enabled_ = false;
    dbg_ = DebugRequest();
    // requests already set on entry do not count
    dbg_prev_.ignition = dbg_prev_.ball_valve = dbg_prev_.solenoid = dbg_prev_.buzzer = dbg_prev_.heartbeat_off = true;
    dbg_idle_ = dbg_ign_ms_ = dbg_bv_ms_ = dbg_oil_ms_ = 0;
    dbg_oil_ = dbg_released_ = false;
    go(State::DEBUG);
  }

  void debug_leave(const Inputs &in, Fault f) {
    if (p_.fault != Fault::NONE) f = p_.fault;  // a fault present on entry is still there
    if (dbg_released_) { f = Fault::ABORTED_WITH_OIL; p_.phase = OilPhase::COOLING; oil_off_ms_ = 0; }
    bv_bad_ms_ = bv_both_ms_ = 0;
    dbg_oil_ = false;
    if (!in.estop_ok) trip(f);
    else if (out_.ball_valve || !in.bv_closed) recharge_then(f);  // make sure the ball valve can close
    else if (f != Fault::NONE) trip(f);
    else go(State::INIT);
  }

  bool latch(bool request, bool &prev, bool &on) {
    const bool changed = request != prev;
    if (!request) on = false; else if (changed) on = true;
    prev = request;
    return changed;
  }

  void run_debug(const Inputs &in, uint32_t dt) {
    if (!in.estop_ok) { debug_leave(in, Fault::ESTOP); return; }
    add(dbg_idle_, dt);
    if (!in.debug || dbg_idle_ >= c_.dbg_idle_ms) { debug_leave(in, Fault::NONE); return; }

    bool changed = latch(in.dbg.ignition, dbg_prev_.ignition, dbg_.ignition);
    changed |= latch(in.dbg.ball_valve, dbg_prev_.ball_valve, dbg_.ball_valve);
    changed |= latch(in.dbg.solenoid, dbg_prev_.solenoid, dbg_.solenoid);
    changed |= latch(in.dbg.buzzer, dbg_prev_.buzzer, dbg_.buzzer);
    changed |= latch(in.dbg.heartbeat_off, dbg_prev_.heartbeat_off, dbg_.heartbeat_off);
    if (changed) { dbg_idle_ = 0; dbg_block_ = DebugBlock::NONE; }

    if (out_.ignition) add(dbg_ign_ms_, dt); else dbg_ign_ms_ = 0;
    if (out_.ball_valve) add(dbg_bv_ms_, dt); else dbg_bv_ms_ = 0;
    if (dbg_oil_) add(dbg_oil_ms_, dt);
    if (dbg_ign_ms_ >= c_.dbg_on_max_ms && dbg_.ignition) { dbg_.ignition = false; dbg_block_ = DebugBlock::TIME_LIMIT; }
    if (dbg_bv_ms_ >= c_.dbg_on_max_ms && dbg_.ball_valve) { dbg_.ball_valve = false; dbg_block_ = DebugBlock::TIME_LIMIT; }

    const bool cold = std::isfinite(pot_) && std::isfinite(flue_) && pot_bad_ms_ < c_.sensor_bad_ms && flue_bad_ms_ < c_.sensor_bad_ms && is_cold();
    // The solenoid alone is free only if the ball valve is proven closed; otherwise oil can flow
    const bool bv_proven_closed = !dbg_.ball_valve && !out_.ball_valve && in.bv_closed && !in.bv_open;
    // Stove gets warm while the ball valve is not proven closed (it stays open if switched off before it is charged):
    // oil must be burning, e.g. through a welded solenoid relay
    const bool warm = pot_ >= c_.pot_cold_c || flue_ >= c_.flue_cold_c;  // NAN yields false
    if (warm && !bv_proven_closed) { dbg_released_ = true; debug_leave(in, Fault::NONE); return; }
    dbg_oil_ = false;
    if (dbg_.solenoid && !bv_proven_closed) {
      if (!cold) { dbg_.solenoid = false; dbg_block_ = DebugBlock::WARM_OR_NO_SENSOR; }
      else if (dbg_oil_ms_ >= c_.dbg_oil_max_ms) { dbg_.solenoid = false; dbg_block_ = DebugBlock::OIL_LIMIT; }
      else dbg_oil_ = dbg_released_ = true;
    }
    if (dbg_.ignition && dbg_released_ && !cold) { dbg_.ignition = false; dbg_block_ = DebugBlock::WARM_OR_NO_SENSOR; }
    if (dbg_released_) p_.phase = dbg_oil_ ? OilPhase::FIRING : OilPhase::COOLING;
  }

  void set_outputs() {
    if (state_ == State::DEBUG) {
      if (dbg_.ball_valve != out_.ball_valve) bv_bad_ms_ = 0;
      out_.ignition = dbg_.ignition;
      out_.ball_valve = dbg_.ball_valve;
      out_.solenoid = dbg_.solenoid;
      out_.alarm = dbg_.buzzer;
      oil_flow_ = dbg_oil_;
      if (!dbg_.heartbeat_off) out_.heartbeat = !out_.heartbeat;
      return;
    }
    const bool bv = state_ == State::START_BV || state_ == State::START_FLAME || state_ == State::RUN || state_ == State::BV_RECHARGE;
    if (bv != out_.ball_valve) bv_bad_ms_ = 0;
    out_.ball_valve = bv;
    out_.solenoid = state_ == State::START_FLAME || state_ == State::RUN;
    oil_flow_ = out_.solenoid;
    out_.ignition = state_ == State::START_SPARK || state_ == State::START_BV || out_.solenoid;
    out_.alarm = fault() != Fault::NONE;
    if (state_ != State::FAULT) out_.heartbeat = !out_.heartbeat;  // fault: the watchdog cuts the valve supply as well
  }

  Config c_;
  Persist p_;
  State state_ = State::INIT;
  Fault pending_ = Fault::NONE;
  Outputs out_;
  bool first_ = true, enabled_ = false, prev_ss_ = true, prev_ack_ = true, flame_seen_ = false, manual_ = false, demand_ = false;
  bool oil_flow_ = false, prev_debug_ = true, dbg_oil_ = false, dbg_released_ = false;
  DebugRequest dbg_, dbg_prev_;
  DebugBlock dbg_block_ = DebugBlock::NONE;
  uint32_t dbg_idle_ = 0, dbg_ign_ms_ = 0, dbg_bv_ms_ = 0, dbg_oil_ms_ = 0, spark_stray_ms_ = 0;
  uint32_t last_ms_ = 0, state_ms_ = 0, oil_off_ms_ = 0, bv_on_ms_ = 0, bv_bad_ms_ = 0, bv_both_ms_ = 0;
  uint32_t pot_bad_ms_ = 0, flue_bad_ms_ = 0, spark_on_ms_ = 0, spark_off_ms_ = 0, flue_low_since_ = 0;
  float pot_ = NAN, flue_ = NAN, flue_avg_ = NAN, flue_start_ = 0;
  float hist_[N] = {};
  int hist_n_ = 0, hist_i_ = 0;
  uint32_t hist_t_ = 0;
};

}  // namespace oven
