// PC tests: directed fault cases + random test with independent safety check
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "oven_sim.h"
using namespace oven;

static int g_fail = 0;
static bool g_ok;
static std::string g_ctx;
#define CHECK(x) do { if (!(x)) { if (g_ok) printf("    MISSED line %d: %s %s\n", __LINE__, #x, g_ctx.c_str()); g_ok = false; } } while (0)

struct Rig {
  Sim s; Config cfg; Persist nvs; Controller *c; Outputs o;
  uint32_t ms; bool hang = false, prev_sv = false; int sv_opens = 0;
  explicit Rig(uint32_t t0 = 0) : c(new Controller()), ms(t0) {}
  ~Rig() { delete c; }
  Rig(const Rig &) = delete;

  void tick() {
    ms += 100;
    if (s.mains && !hang) { o = c->step(ms, s.read()); nvs = c->persist(); }
    if (!s.mains) o = Outputs();
    // Safety check against the TRUE state of the model
    const bool dbg = s.mains && c->state() == State::DEBUG;
    if (dbg) {  // debug mode: oil only into a cold pot, no spark into a warm pot holding oil
      CHECK(!s.flowing || s.pot < 60);
      CHECK(!(s.spark && !s.flame && s.oil > 0.5f && s.pot > 60));
    }
    if (!dbg && o.solenoid && !prev_sv) { sv_opens++; CHECK(s.pot < 55); CHECK(s.spark); CHECK(s.bv_pos > .99f); CHECK(s.bv_cap > 59); }
    if (!dbg && o.solenoid) CHECK(o.ball_valve);
    if (s.mains && !hang && c->state() == State::FAULT) CHECK(!o.solenoid && !o.ball_valve && !o.ignition && o.alarm);
    prev_sv = o.solenoid && !dbg;
    s.step(0.1f, o);
    CHECK(s.hot_unburnt_ml < 30);
  }
  void run(float sec) { for (int i = 0, n = (int) (sec * 10); i < n; i++) tick(); }
  bool until(State st, float sec) { for (int i = 0, n = (int) (sec * 10); i < n; i++) { if (c->state() == st) return true; tick(); } return c->state() == st; }
  void press_ss() { s.btn_ss = true; run(.3f); s.btn_ss = false; run(.3f); }
  void press_ack() { s.btn_ack = true; run(.3f); s.btn_ack = false; run(.3f); }
  void power_cut(float sec) { s.mains = false; run(sec); s.mains = true; reboot(); }
  void reboot() { delete c; c = new Controller(cfg, nvs); o = Outputs(); hang = false; }
  void to_run() { run(15); CHECK(c->state() == State::READY); press_ss(); CHECK(until(State::RUN, 900)); }
  bool dry() { return !s.flowing; }
};

static void test(const char *name, std::function<void()> f) {
  g_ok = true; g_ctx.clear(); f();
  printf("%s  %s\n", g_ok ? "OK    " : "FAILED", name);
  if (!g_ok) g_fail++;
}
static void expect_fault(Rig &r, Fault f, float sec) {
  CHECK(r.until(State::FAULT, sec)); CHECK(r.c->fault() == f);
  r.run(10); CHECK(r.dry()); CHECK(!r.c->enabled());
}

static void directed() {
  test("Normal cycle: start, run, stop, cool down, ready", [] {
    Rig r; r.to_run(); r.run(3600); CHECK(r.c->state() == State::RUN);
    r.press_ss(); r.run(10); CHECK(r.dry()); CHECK(r.c->state() == State::COOLDOWN);
    CHECK(r.until(State::READY, 4 * 3600)); CHECK(r.s.pot < 47); CHECK(r.sv_opens == 1); });
  test("24 h continuous operation without false alarm", [] { Rig r; r.to_run(); r.run(86400); CHECK(r.c->state() == State::RUN); });
  test("Warm restart: new heat demand starts only after cooling down", [] {
    Rig r; r.to_run(); r.run(1800); r.s.demand = false; r.run(60); r.s.demand = true;
    r.run(3600); CHECK(r.sv_opens == 1); CHECK(r.c->state() == State::COOLDOWN);
    CHECK(r.until(State::RUN, 4 * 3600)); CHECK(r.sv_opens == 2); });
  test("No start without button press after power-up", [] { Rig r; r.run(3600); CHECK(r.c->state() == State::READY); CHECK(r.sv_opens == 0); });
  test("Button held during power-up does not start", [] { Rig r; r.s.btn_ss = true; r.run(60); CHECK(!r.c->enabled()); });
  test("No spark: no oil", [] { Rig r; r.s.f_no_spark = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_SPARK, 60); CHECK(r.sv_opens == 0); });
  test("Spark fails before oil release", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_BV, 60)); r.run(20); r.s.f_no_spark = true;
    expect_fault(r, Fault::SPARK_LOST, 120); CHECK(r.sv_opens == 0); CHECK(r.s.bv_pos == 0); });
  test("Spark fails after oil release", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.s.f_no_spark = true; expect_fault(r, Fault::SPARK_LOST, 15); });
  test("Spark but no flame: one attempt, then lockout", [] {
    Rig r; r.s.f_no_ignite = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_FLAME, 500);
    r.run(6 * 3600); CHECK(r.sv_opens == 1); CHECK(r.c->state() == State::FAULT); });
  test("Flame goes out while running", [] { Rig r; r.to_run(); r.run(1800); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 200);
    printf("        -> unburnt oil in hot pot: %.0f ml\n", r.s.hot_unburnt_ml); });
  test("Flame goes out right after detection", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::RUN, 900)); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 400); });
  test("Pot sensor broken", [] { Rig r; r.to_run(); r.s.f_pot_open = true; expect_fault(r, Fault::POT_SENSOR, 10); });
  test("Flue sensor broken", [] { Rig r; r.to_run(); r.s.f_flue_open = true; expect_fault(r, Fault::FLUE_SENSOR, 10); });
  test("Pot sensor wrongly reads cold: detected, no warm restart", [] {
    Rig r; r.to_run(); r.run(1500); r.s.f_pot_short = true; expect_fault(r, Fault::POT_IMPLAUSIBLE, 10);
    r.press_ack(); r.press_ss(); r.run(7000); CHECK(r.sv_opens == 1); });
  test("Flue sensor wrongly reads cold during start", [] { Rig r; r.s.f_flue_short = true; r.run(15); r.press_ss(); CHECK(r.until(State::FAULT, 500)); r.run(10); CHECK(r.dry()); });
  test("Ball valve stuck closed", [] { Rig r; r.run(15); r.s.f_bv_jam = true; r.press_ss(); expect_fault(r, Fault::BV_NOT_OPEN, 60); CHECK(r.sv_opens == 0); });
  test("Ball valve stuck open: solenoid valve blocks", [] { Rig r; r.to_run(); r.s.f_bv_jam = true; r.press_ss(); expect_fault(r, Fault::BV_NOT_CLOSED, 30); });
  test("Ball valve relay welded: watchdog relay closes the valve", [] { Rig r; r.to_run(); r.s.f_bv_welded = true; r.press_ss(); expect_fault(r, Fault::BV_NOT_CLOSED, 30); CHECK(r.s.bv_pos == 0); });
  test("Solenoid relay welded: ball valve blocks", [] { Rig r; r.to_run(); r.s.f_sv_welded = true; r.press_ss(); r.run(15); CHECK(r.dry()); });
  test("Solenoid relay welded at start: fire before release detected, lockout", [] {
    Rig r; r.run(15); r.s.f_sv_welded = true; r.press_ss(); expect_fault(r, Fault::HOT_AT_START, 150); r.s.debug = true; r.run(5); CHECK(r.c->state() == State::FAULT);
    r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); CHECK(r.c->cooldown_left_ms() > 7000000); });
  test("Ignition relay welded", [] { Rig r; r.run(15); r.s.f_ign_welded = true; expect_fault(r, Fault::SPARK_STUCK, 20); });
  test("End position connector unplugged", [] { Rig r; r.to_run(); r.s.f_wire_endpos = true; expect_fault(r, Fault::BV_NOT_OPEN, 20); });
  test("Both end positions active", [] { Rig r; r.to_run(); r.s.f_both_endpos = true; expect_fault(r, Fault::BV_IMPLAUSIBLE, 5); });
  test("Emergency stop: closes at once, acknowledge only after release", [] {
    Rig r; r.to_run(); r.s.estop = true; r.tick(); CHECK(r.dry()); expect_fault(r, Fault::ESTOP, 1);
    r.press_ack(); CHECK(r.c->state() == State::FAULT); r.s.estop = false; r.run(5); CHECK(r.c->state() == State::FAULT);
    r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); CHECK(!r.c->enabled()); });
  test("Power loss while running: closes, then locked until acknowledged", [] {
    Rig r; r.to_run(); r.run(600); r.power_cut(20); CHECK(r.s.bv_pos == 0); r.run(5); CHECK(r.c->fault() == Fault::REBOOT_WHILE_FIRING);
    r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); r.run(6 * 3600); CHECK(r.sv_opens == 1); });
  test("Power loss right after oil release: ball valve closes", [] {
    Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.tick(); r.power_cut(20); CHECK(r.s.bv_pos == 0); });
  test("Alarm cannot be cleared by power cycling", [] { Rig r; r.to_run(); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 400); r.power_cut(5); r.run(20); CHECK(r.c->fault() == Fault::FLAME_LOST); });
  test("Power loss while cooling down: lockout restarts", [] { Rig r; r.to_run(); r.run(600); r.press_ss(); r.run(60); r.power_cut(5); r.run(20); CHECK(r.c->state() == State::COOLDOWN); CHECK(r.c->cooldown_left_ms() > 7100000); });
  test("Capacitor empty, ball valve stays open: acknowledge recharges and closes", [] {
    Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_BV, 60)); r.run(20); r.power_cut(5); CHECK(r.s.bv_pos > .9f);
    expect_fault(r, Fault::BV_NOT_CLOSED, 30); r.press_ack(); CHECK(r.c->state() == State::BV_RECHARGE);
    CHECK(r.until(State::READY, 120)); CHECK(r.s.bv_pos == 0); CHECK(r.sv_opens == 0); });
  test("Stop while ball valve charges: closes without alarm", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_BV, 60)); r.run(20); r.press_ss(); CHECK(r.until(State::READY, 120)); CHECK(r.s.bv_pos == 0); CHECK(r.sv_opens == 0); });
  test("Stop with oil in pot before flame: alarm", [] { Rig r; r.s.f_no_ignite = true; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.run(10); r.press_ss(); expect_fault(r, Fault::ABORTED_WITH_OIL, 2); });
  test("Firmware hangs while running: watchdog closes both valves", [] { Rig r; r.to_run(); r.run(600); r.hang = true; r.run(10); CHECK(r.dry()); CHECK(r.s.bv_pos == 0); });
  test("Manual: runs without heat demand, ignition and both valves on, stop by button", [] {
    Rig r; r.s.manual = true; r.s.demand = false; r.to_run(); r.run(7200); CHECK(r.c->state() == State::RUN);
    CHECK(r.o.ignition && r.o.ball_valve && r.o.solenoid); CHECK(!r.s.spark);  // the thermostat at the pot has switched the spark off
    r.press_ss(); r.run(10); CHECK(r.dry()); CHECK(!r.o.ignition); });
  test("Manual: switching mode alone does not start", [] { Rig r; r.s.demand = false; r.run(15); r.press_ss(); CHECK(r.c->enabled()); r.s.manual = true; r.run(600); CHECK(r.sv_opens == 0); });
  test("Manual: start on a warm stove is dropped", [] {
    Rig r; r.s.manual = true; r.to_run(); r.run(1800); r.press_ss(); r.run(60); r.press_ss(); CHECK(!r.c->enabled()); r.run(5 * 3600); CHECK(r.sv_opens == 1); });
  test("Manual: flame goes out, valves closed and ignition off", [] { Rig r; r.s.manual = true; r.to_run(); r.run(1800); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 200); CHECK(!r.o.ignition); });
  test("Manual: no spark, no oil", [] { Rig r; r.s.manual = true; r.s.f_no_spark = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_SPARK, 60); CHECK(r.sv_opens == 0); });
  test("Switching manual/auto while running", [] {
    Rig r; r.to_run(); r.s.manual = true; r.s.demand = false; r.run(600); CHECK(r.c->state() == State::RUN);
    r.s.manual = false; r.run(10); CHECK(r.dry()); CHECK(r.c->state() == State::COOLDOWN); });
  test("Slow current measurement does not cause a false spark alarm", [] {
    Rig r; r.s.ct_lag = 2; r.run(15); r.press_ss(); CHECK(r.until(State::START_BV, 60)); r.run(30); r.press_ss(); CHECK(r.until(State::READY, 120)); });
  test("Debug: every output switches on and off on its own", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); CHECK(r.c->state() == State::DEBUG);
    CHECK(!r.o.ignition && !r.o.ball_valve && !r.o.solenoid && !r.o.alarm);
    r.s.dbg.ignition = true; r.run(1); CHECK(r.o.ignition && !r.o.ball_valve && !r.o.solenoid); r.s.dbg.ignition = false; r.run(1); CHECK(!r.o.ignition);
    r.s.dbg.solenoid = true; r.run(60); CHECK(r.o.solenoid && !r.o.ball_valve); r.s.dbg.solenoid = false; r.run(1); CHECK(!r.o.solenoid);
    r.s.dbg.buzzer = true; r.run(1); CHECK(r.o.alarm); r.s.dbg.buzzer = false; r.run(1); CHECK(!r.o.alarm);
    r.s.dbg.ball_valve = true; r.run(80); CHECK(r.o.ball_valve && r.s.bv_pos == 1); r.s.dbg.ball_valve = false; r.run(10); CHECK(r.s.bv_pos == 0);
    r.s.debug = false; r.run(5); CHECK(r.c->state() == State::READY); CHECK(r.s.oil == 0);
    r.press_ss(); CHECK(r.until(State::RUN, 900)); });
  test("Debug: not available while running or before cool-down", [] {
    Rig r; r.to_run(); r.s.debug = true; r.run(5); CHECK(r.c->state() == State::RUN); r.s.debug = false; r.press_ss(); r.run(20);
    r.s.debug = true; r.run(5); CHECK(r.c->state() == State::COOLDOWN); CHECK(r.c->debug_block() == DebugBlock::STOVE_NOT_CLEAN); });
  test("Debug: both valves open, oil limited, then check-pot alarm", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); r.s.dbg.ball_valve = true; r.run(10); r.s.dbg.solenoid = true; r.run(10); CHECK(r.s.flowing);
    r.run(60); CHECK(r.dry()); CHECK(r.c->debug_block() == DebugBlock::OIL_LIMIT); CHECK(r.s.oil < 6.5f);
    r.s.dbg = DebugRequest(); r.s.debug = false; CHECK(r.until(State::FAULT, 100)); CHECK(r.c->fault() == Fault::ABORTED_WITH_OIL);
    r.run(10); CHECK(r.s.bv_pos == 0); r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); });
  test("Debug: sensor missing, single outputs work, oil path refused", [] {
    Rig r; r.s.f_pot_open = true; r.run(15); CHECK(r.c->fault() == Fault::POT_SENSOR); r.s.debug = true; r.run(1);
    r.s.dbg.ignition = true; r.run(1); CHECK(r.o.ignition); r.s.dbg.ball_valve = true; r.run(80); CHECK(r.o.ball_valve);
    r.s.dbg.solenoid = true; r.run(5); CHECK(!r.o.solenoid); CHECK(r.c->debug_block() == DebugBlock::WARM_OR_NO_SENSOR);
    r.s.debug = false; r.run(20); CHECK(r.c->fault() == Fault::POT_SENSOR); CHECK(r.s.bv_pos == 0); });
  test("Debug: welded solenoid relay, oil burns: detected and closed", [] {
    Rig r; r.run(15); r.s.f_sv_welded = true; r.s.debug = true; r.run(1); r.s.dbg.ignition = r.s.dbg.ball_valve = true;
    CHECK(r.until(State::FAULT, 150)); CHECK(r.c->fault() == Fault::ABORTED_WITH_OIL); r.run(10); CHECK(r.dry()); CHECK(!r.o.ignition); });
  test("Debug: same, ball valve switched off before it was charged", [] {
    Rig r; r.run(15); r.s.f_sv_welded = true; r.s.debug = true; r.run(1); r.s.dbg.ignition = r.s.dbg.ball_valve = true; r.run(45); r.s.dbg.ball_valve = false;
    CHECK(r.until(State::FAULT, 250)); CHECK(r.c->fault() == Fault::ABORTED_WITH_OIL); r.run(10); CHECK(r.dry()); });
  test("Debug: emergency stop switches everything off", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); r.s.dbg.ignition = r.s.dbg.ball_valve = true; r.run(5); r.s.estop = true; r.run(1);
    CHECK(r.c->fault() == Fault::ESTOP); CHECK(!r.o.ignition && !r.o.ball_valve); });
  test("Debug: stopping the heartbeat drops the valve supply", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); r.s.dbg.ball_valve = true; r.run(80); r.s.dbg.heartbeat_off = true; r.run(10); CHECK(r.o.ball_valve); CHECK(r.s.bv_pos == 0); });
  test("Debug: time limits and idle timeout", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); r.s.dbg.ignition = r.s.dbg.ball_valve = true; r.run(130); CHECK(!r.o.ignition && !r.o.ball_valve);
    r.run(600); CHECK(r.c->state() == State::READY); r.run(600); CHECK(r.c->state() == State::READY); });
  test("Debug: switches already on at entry or power-up have no effect", [] {
    Rig r; r.s.debug = true; r.s.dbg = DebugRequest{true, true, true, true, true}; r.run(20); CHECK(r.c->state() == State::READY);
    r.s.debug = false; r.run(1); r.s.debug = true; r.run(5); CHECK(r.c->state() == State::DEBUG); CHECK(!r.o.ignition && !r.o.ball_valve && !r.o.solenoid && !r.o.alarm); });
  test("Debug: power loss with the oil path open locks the stove", [] {
    Rig r; r.run(15); r.s.debug = true; r.run(1); r.s.dbg.ball_valve = true; r.run(80); r.s.dbg.solenoid = true; r.run(5); r.s.debug = false; r.power_cut(20);
    r.run(5); CHECK(r.c->fault() == Fault::REBOOT_WHILE_FIRING); CHECK(r.s.bv_pos == 0); });
  test("Overtemperature", [] { Rig r; r.to_run(); r.s.flue_hot = 500; expect_fault(r, Fault::OVERTEMP, 600); });
  test("Timer wrap after 49.7 days while running", [] { Rig r(0xFFFFFFFFu - 600000); r.to_run(); r.run(3600); CHECK(r.c->state() == State::RUN); r.press_ss(); CHECK(r.until(State::READY, 4 * 3600)); });
}

// Random: arbitrary user actions + at most ONE hardware fault per run
static void fuzz(int runs) {
  test("Random test (user actions, power loss, one hardware fault each)", [runs] {
    float worst = 0; long opens = 0, hours = 0;
    for (int k = 0; k < runs; k++) {
      Rig r; std::mt19937 g(1000 + k); r.s.rng.seed(k);
      g_ctx = "(run " + std::to_string(k) + ")";
      auto R = [&](int n) { return (int) (g() % n); };
      bool *fs[] = {&r.s.f_no_spark, &r.s.f_flame_out, &r.s.f_no_ignite, &r.s.f_pot_open, &r.s.f_pot_short, &r.s.f_flue_open, &r.s.f_flue_short,
                    &r.s.f_bv_jam, &r.s.f_bv_welded, &r.s.f_sv_welded, &r.s.f_ign_welded, &r.s.f_wire_endpos, &r.s.f_both_endpos};
      const int nf = sizeof fs / sizeof *fs, fi = R(nf + 1), steps = 40, at = R(steps);
      r.run(15); r.press_ss();
      for (int i = 0; i < steps && g_ok; i++) {
        if (i == at && fi < nf) *fs[fi] = true;
        switch (R(11)) {
          case 8: r.s.debug = !r.s.debug; break;
          case 9: case 10: {
            bool *q[] = {&r.s.dbg.ignition, &r.s.dbg.ball_valve, &r.s.dbg.solenoid, &r.s.dbg.buzzer, &r.s.dbg.heartbeat_off};
            if (R(2)) r.s.debug = true;
            for (int j = 0; j < 4; j++) { bool *x = q[R(5)]; *x = !*x; r.run((float) R(40)); }
            break;
          }
          case 7: r.s.manual = !r.s.manual; break;
          case 0: r.press_ss(); break;
          case 1: case 2: r.press_ack(); if (!r.c->enabled()) r.press_ss(); break;
          case 3: r.s.demand = !r.s.demand; break;
          case 4: if (R(3) == 0) r.power_cut((float) R(30)); break;
          case 5: if (R(3) == 0) { r.s.estop = true; r.run((float) R(60)); r.s.estop = false; } break;
          case 6: if (R(6) == 0) { r.hang = true; r.run(5); r.reboot(); } break;
        }
        static const int d[] = {3, 30, 120, 600, 1800, 7200};
        r.run((float) R(d[R(6)]) + 1);
      }
      worst = std::max(worst, r.s.hot_unburnt_ml); opens += r.sv_opens; hours += r.ms / 3600000;
      if (!g_ok) { printf("    Aborted in run %d, fault no. %d\n", k, fi); return; }
    }
    printf("        -> %d runs, %ld simulated hours, %ld oil releases, max. oil in hot pot %.0f ml\n", runs, hours, opens, worst);
  });
}

int main(int argc, char **argv) {
  directed();
  fuzz(argc > 1 ? atoi(argv[1]) : 1000);
  printf("\n%s\n", g_fail ? "THERE ARE FAILURES" : "All tests passed");
  return g_fail ? 1 : 0;
}
