// Oil stove controller - Wokwi demo
// Runs the real control logic (oven_controller.h) with a simulated stove (oven_sim.h).
// Not for use on the real stove: no thermocouple drivers, no flash storage, time can run faster.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "oven_controller.h"
#include "oven_sim.h"

// Pins as in hardware/pinout.md
const int PIN_SPARK = 1, PIN_BUZZER = 2, PIN_BV_OPEN = 4, PIN_BV_CLOSED = 5, PIN_START = 6, PIN_ACK = 16;
const int PIN_LCD_DC = 9, PIN_LCD_CS = 10, PIN_IGN = 39, PIN_BV = 40, PIN_SV = 41, PIN_HEARTBEAT = 42, PIN_ESTOP = 47;
// Wokwi only: potentiometers on the thermocouple chip select pins, two extra switches
const int PIN_FLUE_POT = 7, PIN_POT_POT = 8, PIN_DEMAND = 38, PIN_SOURCE = 48;

const uint32_t STEP_MS = 100;
const int SPEEDS[] = {1, 10, 60};

Adafruit_ILI9341 tft(PIN_LCD_CS, PIN_LCD_DC);
oven::Persist stored;  // replaces the flash storage
oven::Controller ctl;
Sim stove;
oven::Inputs in;
oven::DebugRequest dbg;
bool manualMode = false, debugMode = false, useModel = true;
int speedIndex = 1;
uint32_t virtualMs = 0, lastLoop = 0, budget = 0, lastDraw = 0;
int serialStart = 0, serialAck = 0, powerOffSteps = 0;
int lastState = -1, lastFault = -1, lastBlock = -1;
bool buzzing = false;

void printHelp() {
  Serial.println();
  Serial.println("s start/stop   a acknowledge   m manual on/off   t speed x1/x10/x60   x power loss   h help");
  Serial.println("d debug on/off, then: 1 ignition  2 ball valve  3 solenoid  4 buzzer  5 stop heartbeat");
  Serial.println("faults: n no spark  f flame out  i no ignition  p pot sensor  r flue sensor  j ball valve jam  w solenoid relay welded  c clear");
}

void printMode() {
  Serial.printf("mode: %s%s, speed x%d, inputs: %s\n", manualMode ? "manual" : "automatic", debugMode ? " + debug" : "",
                SPEEDS[speedIndex], useModel ? "stove model" : "potentiometers and switches");
}

void toggleFault(bool &flag, const char *name) {
  flag = !flag;
  Serial.printf("fault injection: %s %s\n", name, flag ? "ON" : "off");
}

void clearFaults() {
  stove.f_no_spark = stove.f_flame_out = stove.f_no_ignite = stove.f_pot_open = false;
  stove.f_flue_open = stove.f_bv_jam = stove.f_sv_welded = false;
  Serial.println("fault injection: all off");
}

void readSerial() {
  while (Serial.available()) {
    switch (Serial.read()) {
      case 's': serialStart = 3; break;
      case 'a': serialAck = 3; break;
      case 'm': manualMode = !manualMode; printMode(); break;
      case 'd': debugMode = !debugMode; dbg = oven::DebugRequest(); printMode(); break;
      case 't': speedIndex = (speedIndex + 1) % 3; printMode(); break;
      case 'x': powerOffSteps = 200; Serial.println("power loss for 20 s"); break;
      case '1': dbg.ignition = !dbg.ignition; break;
      case '2': dbg.ball_valve = !dbg.ball_valve; break;
      case '3': dbg.solenoid = !dbg.solenoid; break;
      case '4': dbg.buzzer = !dbg.buzzer; break;
      case '5': dbg.heartbeat_off = !dbg.heartbeat_off; break;
      case 'n': toggleFault(stove.f_no_spark, "no spark"); break;
      case 'f': toggleFault(stove.f_flame_out, "flame out"); break;
      case 'i': toggleFault(stove.f_no_ignite, "no ignition"); break;
      case 'p': toggleFault(stove.f_pot_open, "pot sensor broken"); break;
      case 'r': toggleFault(stove.f_flue_open, "flue sensor broken"); break;
      case 'j': toggleFault(stove.f_bv_jam, "ball valve jammed"); break;
      case 'w': toggleFault(stove.f_sv_welded, "solenoid relay welded"); break;
      case 'c': clearFaults(); break;
      case 'h': printHelp(); break;
    }
  }
}

void readInputs() {
  stove.estop = digitalRead(PIN_ESTOP) == HIGH;  // normally closed contact to GND
  in = stove.read();
  if (!useModel) {
    in.pot_c = analogReadMilliVolts(PIN_POT_POT) * 400.0f / 3300.0f;
    in.flue_c = analogReadMilliVolts(PIN_FLUE_POT) * 300.0f / 3300.0f;
    in.spark_ma = analogReadMilliVolts(PIN_SPARK) * 50.0f / 3300.0f;
    in.bv_open = digitalRead(PIN_BV_OPEN) == LOW;
    in.bv_closed = digitalRead(PIN_BV_CLOSED) == LOW;
  }
  in.estop_ok = !stove.estop;
  in.btn_start_stop = digitalRead(PIN_START) == LOW || serialStart > 0;
  in.btn_ack = digitalRead(PIN_ACK) == LOW || serialAck > 0;
  in.heat_demand = digitalRead(PIN_DEMAND) == LOW;
  in.manual = manualMode;
  in.debug = debugMode;
  in.dbg = dbg;
  if (serialStart > 0) serialStart--;
  if (serialAck > 0) serialAck--;
}

void controlStep() {
  virtualMs += STEP_MS;
  oven::Outputs out;  // all off while there is no power
  if (powerOffSteps > 0) {
    stove.mains = false;
    if (--powerOffSteps == 0) {
      stove.mains = true;
      ctl = oven::Controller(oven::Config(), stored);  // reboot
    }
  } else {
    readInputs();
    out = ctl.step(virtualMs, in);
    stored = ctl.persist();
  }
  stove.step(STEP_MS / 1000.0f, out);
  digitalWrite(PIN_IGN, out.ignition);
  digitalWrite(PIN_BV, out.ball_valve);
  digitalWrite(PIN_SV, out.solenoid);
  digitalWrite(PIN_HEARTBEAT, out.heartbeat);
  if (out.alarm != buzzing) {
    buzzing = out.alarm;
    if (buzzing) tone(PIN_BUZZER, 1500); else noTone(PIN_BUZZER);
  }
}

void logChanges() {
  const int s = (int) ctl.state(), f = (int) ctl.fault(), b = (int) ctl.debug_block();
  if (s != lastState || f != lastFault)
    Serial.printf("[%7lu s] %s%s%s\n", (unsigned long) (virtualMs / 1000), oven::to_text(ctl.state()), f ? " - ALARM: " : "", f ? oven::to_text(ctl.fault()) : "");
  if (b != lastBlock && b) Serial.printf("debug refused: %s\n", oven::to_text(ctl.debug_block()));
  lastState = s;
  lastFault = f;
  lastBlock = b;
}

void drawLine(int y, uint16_t color, const char *text) {
  char buf[27];
  snprintf(buf, sizeof buf, "%-26s", text);  // padding overwrites the old text
  tft.setTextColor(color, ILI9341_BLACK);
  tft.setCursor(4, y);
  tft.print(buf);
}

// Long texts are split at a space into two lines
void drawWrapped(int y, uint16_t color, const char *text) {
  char a[27];
  int cut = strlen(text);
  if (cut > 26) { cut = 26; while (cut > 0 && text[cut] != ' ') cut--; }
  snprintf(a, sizeof a, "%.*s", cut, text);
  drawLine(y, color, a);
  drawLine(y + 18, color, text[cut] ? text + cut + 1 : "");
}

void draw() {
  char b[40];
  const oven::Outputs &o = ctl.outputs();
  const bool off = powerOffSteps > 0, alarm = !off && ctl.fault() != oven::Fault::NONE;
  drawLine(4, ILI9341_WHITE, off ? "POWER OFF" : oven::to_text(ctl.state()));
  drawWrapped(26, ILI9341_RED, alarm ? oven::to_text(ctl.fault()) : "");
  if (std::isfinite(in.pot_c)) snprintf(b, sizeof b, "Pot   %4d C", (int) lroundf(in.pot_c)); else snprintf(b, sizeof b, "Pot   ---- C");
  drawLine(70, ILI9341_YELLOW, b);
  if (std::isfinite(in.flue_c)) snprintf(b, sizeof b, "Flue  %4d C", (int) lroundf(in.flue_c)); else snprintf(b, sizeof b, "Flue  ---- C");
  drawLine(90, ILI9341_YELLOW, b);
  snprintf(b, sizeof b, "Spark %4d mA", (int) lroundf(in.spark_ma));
  drawLine(110, ILI9341_YELLOW, b);
  snprintf(b, sizeof b, "Ign %s BV %s SV %s", !off && o.ignition ? "ON " : "off", !off && o.ball_valve ? "ON " : "off", !off && o.solenoid ? "ON " : "off");
  drawLine(138, ILI9341_CYAN, b);
  snprintf(b, sizeof b, "%s%s x%d", manualMode ? "Manual" : "Auto", debugMode ? "+Debug" : "", SPEEDS[speedIndex]);
  drawLine(166, ILI9341_GREEN, b);
  snprintf(b, sizeof b, "%s, demand %s", ctl.enabled() ? "Released" : "Not released", in.heat_demand ? "yes" : "no");
  drawLine(186, ILI9341_GREEN, b);
  const unsigned long left = ctl.cooldown_left_ms() / 1000;
  if (left) snprintf(b, sizeof b, "Lockout %luh%02lum%02lus", left / 3600, left / 60 % 60, left % 60); else b[0] = 0;
  drawLine(210, ILI9341_MAGENTA, b);
}

void setup() {
  Serial.begin(115200);
  for (int p : {PIN_IGN, PIN_BV, PIN_SV, PIN_HEARTBEAT, PIN_BUZZER}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  for (int p : {PIN_BV_OPEN, PIN_BV_CLOSED, PIN_START, PIN_ACK, PIN_ESTOP, PIN_DEMAND, PIN_SOURCE}) pinMode(p, INPUT_PULLUP);
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(2);
  stove.emi = false;  // steady display; set to true to simulate disturbed sensor readings
  useModel = digitalRead(PIN_SOURCE) == HIGH;
  printHelp();
  printMode();
  lastLoop = millis();
}

void loop() {
  readSerial();
  const bool model = digitalRead(PIN_SOURCE) == HIGH;
  if (model != useModel) { useModel = model; printMode(); }

  const uint32_t now = millis();
  budget += (now - lastLoop) * SPEEDS[speedIndex];
  lastLoop = now;
  int steps = budget / STEP_MS;
  budget %= STEP_MS;
  if (steps > 300) steps = 300;  // slow computer: simulate slower instead of blocking
  while (steps-- > 0) { controlStep(); logChanges(); }

  if (now - lastDraw >= 250) { lastDraw = now; draw(); }
  delay(5);
}
