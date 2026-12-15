// PC-Tests: gezielte Fehlerfaelle + Zufallstest mit unabhaengiger Sicherheitspruefung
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
#define CHECK(x) do { if (!(x)) { if (g_ok) printf("    FEHLT Zeile %d: %s %s\n", __LINE__, #x, g_ctx.c_str()); g_ok = false; } } while (0)

struct Rig {
  Sim s; Config cfg; Persist nvs; Controller *c; Outputs o;
  uint32_t ms; bool hang = false, prev_mv = false, allow_hot = false; int mv_opens = 0;
  explicit Rig(uint32_t t0 = 0) : c(new Controller()), ms(t0) {}
  ~Rig() { delete c; }
  Rig(const Rig &) = delete;

  void tick() {
    ms += 100;
    if (s.mains && !hang) { o = c->step(ms, s.read()); nvs = c->persist(); }
    if (!s.mains) o = Outputs();
    // Sicherheitspruefung gegen den WAHREN Zustand des Modells
    if (o.solenoid && !prev_mv) { mv_opens++; CHECK(s.pot < 55); CHECK(s.spark); CHECK(s.kh_pos > .99f); CHECK(s.kh_cap > 59); }
    if (o.solenoid) CHECK(o.ball_valve);
    if (s.mains && !hang && c->state() == State::FAULT) CHECK(!o.solenoid && !o.ball_valve && !o.ignition && o.alarm);
    prev_mv = o.solenoid;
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
  printf("%s  %s\n", g_ok ? "OK    " : "FEHLER", name);
  if (!g_ok) g_fail++;
}
static void expect_fault(Rig &r, Fault f, float sec) {
  CHECK(r.until(State::FAULT, sec)); CHECK(r.c->fault() == f);
  r.run(10); CHECK(r.dry()); CHECK(!r.c->enabled());
}

static void directed() {
  test("Normaler Zyklus: Start, Betrieb, Stopp, Abkuehlen, Bereit", [] {
    Rig r; r.to_run(); r.run(3600); CHECK(r.c->state() == State::RUN);
    r.press_ss(); r.run(10); CHECK(r.dry()); CHECK(r.c->state() == State::COOLDOWN);
    CHECK(r.until(State::READY, 4 * 3600)); CHECK(r.s.pot < 47); CHECK(r.mv_opens == 1); });
  test("24 h Dauerbetrieb ohne Fehlalarm", [] { Rig r; r.to_run(); r.run(86400); CHECK(r.c->state() == State::RUN); });
  test("Warmstart: neuer Waermebedarf startet erst nach dem Abkuehlen", [] {
    Rig r; r.to_run(); r.run(1800); r.s.demand = false; r.run(60); r.s.demand = true;
    r.run(3600); CHECK(r.mv_opens == 1); CHECK(r.c->state() == State::COOLDOWN);
    CHECK(r.until(State::RUN, 4 * 3600)); CHECK(r.mv_opens == 2); });
  test("Kein Start ohne Taster nach dem Einschalten", [] { Rig r; r.run(3600); CHECK(r.c->state() == State::READY); CHECK(r.mv_opens == 0); });
  test("Beim Einschalten gehaltener Taster startet nicht", [] { Rig r; r.s.btn_ss = true; r.run(60); CHECK(!r.c->enabled()); });
  test("Kein Funke: kein Oel", [] { Rig r; r.s.f_no_spark = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_SPARK, 60); CHECK(r.mv_opens == 0); });
  test("Funke faellt vor Oelfreigabe aus", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_KH, 60)); r.run(20); r.s.f_no_spark = true;
    expect_fault(r, Fault::SPARK_LOST, 120); CHECK(r.mv_opens == 0); CHECK(r.s.kh_pos == 0); });
  test("Funke faellt nach Oelfreigabe aus", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.s.f_no_spark = true; expect_fault(r, Fault::SPARK_LOST, 15); });
  test("Funke da, aber keine Flamme: ein Versuch, dann Sperre", [] {
    Rig r; r.s.f_no_ignite = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_FLAME, 500);
    r.run(6 * 3600); CHECK(r.mv_opens == 1); CHECK(r.c->state() == State::FAULT); });
  test("Flamme erlischt im Betrieb", [] { Rig r; r.to_run(); r.run(1800); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 200);
    printf("        -> unverbranntes Oel im heissen Korb: %.0f ml\n", r.s.hot_unburnt_ml); });
  test("Flamme erlischt kurz nach der Erkennung", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::RUN, 900)); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 400); });
  test("Brennkorbfuehler gebrochen", [] { Rig r; r.to_run(); r.s.f_pot_open = true; expect_fault(r, Fault::POT_SENSOR, 10); });
  test("Rauchrohrfuehler gebrochen", [] { Rig r; r.to_run(); r.s.f_flue_open = true; expect_fault(r, Fault::FLUE_SENSOR, 10); });
  test("Brennkorbfuehler zeigt faelschlich kalt: erkannt, kein Warmstart", [] {
    Rig r; r.to_run(); r.run(1500); r.s.f_pot_short = true; expect_fault(r, Fault::POT_IMPLAUSIBLE, 10);
    r.press_ack(); r.press_ss(); r.run(7000); CHECK(r.mv_opens == 1); });
  test("Rauchrohrfuehler zeigt faelschlich kalt beim Start", [] { Rig r; r.s.f_flue_short = true; r.run(15); r.press_ss(); CHECK(r.until(State::FAULT, 500)); r.run(10); CHECK(r.dry()); });
  test("Kugelhahn klemmt zu", [] { Rig r; r.run(15); r.s.f_kh_jam = true; r.press_ss(); expect_fault(r, Fault::KH_NOT_OPEN, 60); CHECK(r.mv_opens == 0); });
  test("Kugelhahn klemmt offen: Magnetventil sperrt", [] { Rig r; r.to_run(); r.s.f_kh_jam = true; r.press_ss(); expect_fault(r, Fault::KH_NOT_CLOSED, 30); });
  test("Kugelhahn-Relais verschweisst: Watchdog-Relais schliesst ihn", [] { Rig r; r.to_run(); r.s.f_kh_welded = true; r.press_ss(); expect_fault(r, Fault::KH_NOT_CLOSED, 30); CHECK(r.s.kh_pos == 0); });
  test("Magnetventil-Relais verschweisst: Kugelhahn sperrt", [] { Rig r; r.to_run(); r.s.f_mv_welded = true; r.press_ss(); r.run(15); CHECK(r.dry()); });
  test("Zuendungs-Relais verschweisst", [] { Rig r; r.run(15); r.s.f_ign_welded = true; expect_fault(r, Fault::SPARK_STUCK, 20); });
  test("Endlagen-Stecker gezogen", [] { Rig r; r.to_run(); r.s.f_wire_endpos = true; expect_fault(r, Fault::KH_NOT_OPEN, 20); });
  test("Beide Endlagen gleichzeitig", [] { Rig r; r.to_run(); r.s.f_both_endpos = true; expect_fault(r, Fault::KH_IMPLAUSIBLE, 5); });
  test("Not-Aus: sofort zu, Quittieren erst nach Entriegeln", [] {
    Rig r; r.to_run(); r.s.estop = true; r.tick(); CHECK(r.dry()); expect_fault(r, Fault::ESTOP, 1);
    r.press_ack(); CHECK(r.c->state() == State::FAULT); r.s.estop = false; r.run(5); CHECK(r.c->state() == State::FAULT);
    r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); CHECK(!r.c->enabled()); });
  test("Stromausfall im Betrieb: zu, danach Sperre bis Quittierung", [] {
    Rig r; r.to_run(); r.run(600); r.power_cut(20); CHECK(r.s.kh_pos == 0); r.run(5); CHECK(r.c->fault() == Fault::REBOOT_WHILE_FIRING);
    r.press_ack(); CHECK(r.c->state() == State::COOLDOWN); r.run(6 * 3600); CHECK(r.mv_opens == 1); });
  test("Stromausfall direkt nach Oelfreigabe: Kugelhahn schliesst", [] {
    Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.tick(); r.power_cut(20); CHECK(r.s.kh_pos == 0); });
  test("Alarm laesst sich nicht durch Aus/Ein loeschen", [] { Rig r; r.to_run(); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 400); r.power_cut(5); r.run(20); CHECK(r.c->fault() == Fault::FLAME_LOST); });
  test("Stromausfall beim Abkuehlen: Sperrzeit beginnt neu", [] { Rig r; r.to_run(); r.run(600); r.press_ss(); r.run(60); r.power_cut(5); r.run(20); CHECK(r.c->state() == State::COOLDOWN); CHECK(r.c->cooldown_left_ms() > 7100000); });
  test("Kondensator leer, Kugelhahn bleibt offen: Quittieren laedt nach und schliesst", [] {
    Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_KH, 60)); r.run(20); r.power_cut(5); CHECK(r.s.kh_pos > .9f);
    expect_fault(r, Fault::KH_NOT_CLOSED, 30); r.press_ack(); CHECK(r.c->state() == State::KH_RECHARGE);
    CHECK(r.until(State::READY, 120)); CHECK(r.s.kh_pos == 0); CHECK(r.mv_opens == 0); });
  test("Stopp waehrend Kugelhahn laedt: schliesst ohne Alarm", [] { Rig r; r.run(15); r.press_ss(); CHECK(r.until(State::START_KH, 60)); r.run(20); r.press_ss(); CHECK(r.until(State::READY, 120)); CHECK(r.s.kh_pos == 0); CHECK(r.mv_opens == 0); });
  test("Stopp mit Oel im Korb vor der Flamme: Alarm", [] { Rig r; r.s.f_no_ignite = true; r.run(15); r.press_ss(); CHECK(r.until(State::START_FLAME, 120)); r.run(10); r.press_ss(); expect_fault(r, Fault::ABORTED_WITH_OIL, 2); });
  test("Programm haengt im Betrieb: Watchdog schliesst beide Ventile", [] { Rig r; r.to_run(); r.run(600); r.hang = true; r.run(10); CHECK(r.dry()); CHECK(r.s.kh_pos == 0); });
  test("Hand: laeuft ohne Waermebedarf, Zuendung und beide Ventile an, Stopp per Taster", [] {
    Rig r; r.s.manual = true; r.s.demand = false; r.to_run(); r.run(7200); CHECK(r.c->state() == State::RUN);
    CHECK(r.o.ignition && r.o.ball_valve && r.o.solenoid); CHECK(!r.s.spark);  // Thermostat am Brennkorb hat abgeschaltet
    r.press_ss(); r.run(10); CHECK(r.dry()); CHECK(!r.o.ignition); });
  test("Hand: Umschalten allein startet nicht", [] { Rig r; r.s.demand = false; r.run(15); r.press_ss(); CHECK(r.c->enabled()); r.s.manual = true; r.run(600); CHECK(r.mv_opens == 0); });
  test("Hand: Start bei warmem Ofen wird verworfen", [] {
    Rig r; r.s.manual = true; r.to_run(); r.run(1800); r.press_ss(); r.run(60); r.press_ss(); CHECK(!r.c->enabled()); r.run(5 * 3600); CHECK(r.mv_opens == 1); });
  test("Hand: Flamme erlischt, Ventile zu und Zuendung aus", [] { Rig r; r.s.manual = true; r.to_run(); r.run(1800); r.s.f_flame_out = true; expect_fault(r, Fault::FLAME_LOST, 200); CHECK(!r.o.ignition); });
  test("Hand: kein Funke, kein Oel", [] { Rig r; r.s.manual = true; r.s.f_no_spark = true; r.run(15); r.press_ss(); expect_fault(r, Fault::NO_SPARK, 60); CHECK(r.mv_opens == 0); });
  test("Wechsel Hand/Auto im Betrieb", [] {
    Rig r; r.to_run(); r.s.manual = true; r.s.demand = false; r.run(600); CHECK(r.c->state() == State::RUN);
    r.s.manual = false; r.run(10); CHECK(r.dry()); CHECK(r.c->state() == State::COOLDOWN); });
  test("Uebertemperatur", [] { Rig r; r.to_run(); r.s.flue_hot = 500; expect_fault(r, Fault::OVERTEMP, 600); });
  test("Zeitzaehler-Ueberlauf nach 49,7 Tagen im Betrieb", [] { Rig r(0xFFFFFFFFu - 600000); r.to_run(); r.run(3600); CHECK(r.c->state() == State::RUN); r.press_ss(); CHECK(r.until(State::READY, 4 * 3600)); });
}

// Zufall: beliebige Bedienung + hoechstens EIN Hardwarefehler je Lauf
static void fuzz(int runs) {
  test("Zufallstest (Bedienung, Stromausfall, je ein Hardwarefehler)", [runs] {
    float worst = 0; long opens = 0, hours = 0;
    for (int k = 0; k < runs; k++) {
      Rig r; std::mt19937 g(1000 + k); r.s.rng.seed(k);
      g_ctx = "(Lauf " + std::to_string(k) + ")";
      auto R = [&](int n) { return (int) (g() % n); };
      bool *fs[] = {&r.s.f_no_spark, &r.s.f_flame_out, &r.s.f_no_ignite, &r.s.f_pot_open, &r.s.f_pot_short, &r.s.f_flue_open, &r.s.f_flue_short,
                    &r.s.f_kh_jam, &r.s.f_kh_welded, &r.s.f_mv_welded, &r.s.f_ign_welded, &r.s.f_wire_endpos, &r.s.f_both_endpos};
      const int nf = sizeof fs / sizeof *fs, fi = R(nf + 1), steps = 40, at = R(steps);
      r.run(15); r.press_ss();
      for (int i = 0; i < steps && g_ok; i++) {
        if (i == at && fi < nf) *fs[fi] = true;
        switch (R(9)) {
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
      worst = std::max(worst, r.s.hot_unburnt_ml); opens += r.mv_opens; hours += r.ms / 3600000;
      if (!g_ok) { printf("    Abbruch in Lauf %d, Fehler Nr. %d\n", k, fi); return; }
    }
    printf("        -> %d Laeufe, %ld simulierte Stunden, %ld Oelfreigaben, max. Oel im heissen Korb %.0f ml\n", runs, hours, opens, worst);
  });
}

int main(int argc, char **argv) {
  directed();
  fuzz(argc > 1 ? atoi(argv[1]) : 1000);
  printf("\n%s\n", g_fail ? "ES GIBT FEHLER" : "Alle Tests bestanden");
  return g_fail ? 1 : 0;
}
