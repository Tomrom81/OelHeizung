// Vereinfachtes Ofenmodell fuer die PC-Tests. KEINE Messdaten - alle Zahlen sind Annahmen.
#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include "oven_controller.h"

struct Sim {
  // Modellannahmen
  float ambient = 20, flow_ml_s = 12.0f / 60;  // Stufe 3
  float pot_hot = 350, flue_hot = 220;
  float tau_pot_up = 300, tau_flue_up = 180, tau_pot_dn = 2400, tau_flue_dn = 600;

  // wahrer Zustand
  float pot = 20, flue = 20, oil = 0, flame_delay = 0, kh_pos = 0, kh_cap = 0;
  bool flame = false, thermostat = true, spark = false, flowing = false, wd = false;
  bool hb_last = false; float hb_age = 99;

  // Fehler-Einspeisung
  bool f_no_spark = false, f_flame_out = false, f_no_ignite = false;
  bool f_pot_open = false, f_pot_short = false, f_flue_open = false, f_flue_short = false;
  bool f_kh_jam = false, f_kh_welded = false, f_mv_welded = false, f_ign_welded = false, f_wire_endpos = false, f_both_endpos = false;
  bool emi = true;

  // Bedienung
  bool mains = true, estop = false, btn_ss = false, btn_ack = false, demand = true, manual = false;

  // Auswertung: Oel, das ohne Flamme und ohne Funken in den heissen Brennkorb laeuft (Verpuffungsgefahr)
  float hot_unburnt_ml = 0, max_cold_oil_ml = 0;

  std::mt19937 rng{1};
  float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

  void step(float dt, const oven::Outputs &o) {
    // Hardware-Watchdog
    if (o.heartbeat != hb_last) { hb_last = o.heartbeat; hb_age = 0; } else hb_age += dt;
    wd = mains && hb_age < 1.0f;
    const bool valve_supply = wd && !estop;
    const bool kh_pwr = valve_supply && (o.ball_valve || f_kh_welded);
    const bool mv = valve_supply && (o.solenoid || f_mv_welded);

    // Kugelhahn: bestromt = auf, stromlos = zu, aber nur mit geladenem Kondensator
    if (kh_pwr) { kh_cap = std::min(60.f, kh_cap + dt); if (!f_kh_jam) kh_pos = std::min(1.f, kh_pos + dt / 5); }
    else if (kh_cap >= 59.5f && kh_pos > 0 && !f_kh_jam) { kh_pos = std::max(0.f, kh_pos - dt / 5); if (kh_pos == 0) kh_cap = 0; }

    flowing = kh_pos > 0.05f && mv;
    if (pot > 120) thermostat = false; else if (pot < 90) thermostat = true;
    spark = mains && (o.ignition || f_ign_welded) && thermostat && !f_no_spark;

    if (flowing) {
      oil += flow_ml_s * dt;
      if (!flame && !spark && pot > 55) hot_unburnt_ml += flow_ml_s * dt;
    }
    if (!flame) {
      if (spark && oil > 3 && !f_no_ignite && !f_flame_out) { flame_delay += dt; if (flame_delay > 20) flame = true; }
      else flame_delay = 0;
      if (pot < 55) max_cold_oil_ml = std::max(max_cold_oil_ml, oil);
      if (pot > 100) oil = std::max(0.f, oil - 0.1f * dt);  // verdampft
    } else {
      oil = std::max(0.f, std::min(oil, 15.f) - flow_ml_s * dt);
      if (flowing) oil = std::max(oil, 5.f);
      if (oil <= 0 || f_flame_out) { flame = false; flame_delay = 0; }
    }
    pot += ((flame ? pot_hot : ambient) - pot) * dt / (flame ? tau_pot_up : tau_pot_dn);
    flue += ((flame ? flue_hot : ambient) - flue) * dt / (flame ? tau_flue_up : tau_flue_dn);
  }

  oven::Inputs read() {
    oven::Inputs i;
    i.pot_c = f_pot_open ? NAN : (f_pot_short ? ambient : pot) + rnd(-1, 1);
    i.flue_c = f_flue_open ? NAN : (f_flue_short ? ambient : flue) + rnd(-3, 3);
    if (emi && spark) { if (rnd(0, 1) < 0.1f) i.pot_c = NAN; if (rnd(0, 1) < 0.1f) i.flue_c = NAN; }
    i.spark_ma = spark ? rnd(30, 50) : rnd(0, 4);
    i.kh_open = f_both_endpos || (!f_wire_endpos && kh_pos >= 0.99f);
    i.kh_closed = f_both_endpos || (!f_wire_endpos && kh_pos <= 0.01f);
    i.estop_ok = !estop;
    i.btn_start_stop = btn_ss; i.btn_ack = btn_ack; i.heat_demand = demand; i.manual = manual;
    return i;
  }
};
