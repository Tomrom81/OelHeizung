# Modulplan CO-Tisch a (25.12.2026): Analyse-Tischaufbau CO-Melder Smartwares FGA-1311 (Platine CO Z19L09.A0)
# mit eigenem ESP32-S3 (U11). Der ESP32 liest nur mit; einziger Ausgang ist der Optokoppler U15 parallel zur Testtaste S1.
# Alle für die Analyse sinnvollen Punkte des Melders enden an der Abgriffleiste X1 (30-polig).
# Digital: über 74HC4050 (U12-U14, VCC 3,3 V) auf 3,3 V. Analog: Spannungsteiler U16 auf ADC1 (GPIO 1-10).
# Fundstellen mit "?" sind auf der Platine noch zu suchen (Logikanalysator, Oszilloskop, Durchgang).
# Gestrichelt = noch nicht gesteckt, Farben nur Vorschlag. Gleicher Netzname = verbunden.
# Erzeugt co-melder-modulplan-tisch.svg.
CO = dict(rot="#d32f2f", schwarz="#111827", violett="#8e4a9e", braun="#6d4527", blau="#2338a8", gelb="#e3b505",
          orange="#f28c1e", weiss="#ffffff", tuerkis="#0f8a8c", grau="#737985", gruen="#15803d", pink="#db2777",
          hellblau="#0284c7", lila="#6d28d9", oliv="#4d7c0f", wein="#9f1239")
K, B, RED, GR = "#1a1a1a", "#eef4ff", "#b91c1c", "#4b5563"
FREI, VORS = "#15803d", "#b45309"
o = []


def T(x, y, s, z=22, a="start", c=K, b=0):
    o.append(f'<text x="{x}" y="{y}" font-size="{z}" text-anchor="{a}" fill="{c}"' + (' font-weight="bold"' if b else "") + f'>{s}</text>')


def R(x, y, w, h, f="#fff", s=3, c=K, d=0):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{f}" stroke="{c}" stroke-width="{s}"' + (' stroke-dasharray="9 6"' if d else "") + "/>")


def W(k, x1, x2, y, d=1):
    ds = ' stroke-dasharray="16 7"' if d else ""
    if k == "weiss":
        o.append(f'<path d="M{x1} {y}H{x2}" stroke="{GR}" stroke-width="11"{ds}/><path d="M{x1} {y}H{x2}" stroke="#fff" stroke-width="6"/>')
    else:
        o.append(f'<path d="M{x1} {y}H{x2}" stroke="{CO[k]}" stroke-width="8"{ds}/>')


def N(x, y, name, ziel, k, r, d=1):  # Netzname als Fahne, r=1 nach rechts, r=-1 nach links
    w = len(name) * 15 + 26
    W(k, x, x + r * 42, y, d)
    a = x + 42 if r > 0 else x - 42 - w
    hell = k in ("weiss", "gelb", "orange")
    R(a, y - 19, w, 38, CO[k], 3, K if hell else ("#fff" if d else CO[k]), d)
    T(a + w / 2, y + 8, name, 22, "middle", K if hell else "#fff", 1)
    if ziel:
        T(a + w + 12 if r > 0 else a - 12, y + 7, ziel, 20, "start" if r > 0 else "end", GR)


def G(k, x1, x2, y, name, d=1):  # direkte Leitung mit Namen
    W(k, x1, x2, y, d)
    T((x1 + x2) / 2, y - 11, name, 20, "middle", K, 1)


def P(x, y, s, off=0, links=0):
    o.append(f'<circle cx="{x}" cy="{y}" r="10" fill="{"#d4d4d4" if off else "#fff"}" stroke="{"#9a9a9a" if off else K}" stroke-width="3"/>')
    if s:
        T(x + (-22 if links else 22), y + 8, s, 22, "end" if links else "start", "#777" if off else K, not off)


def M(x, y, art):  # Pinstatus am ESP32
    f = {"x": RED, "v": VORS, "f": FREI}[art]
    o.append(f'<circle cx="{x}" cy="{y}" r="13" fill="#fff" stroke="{f}" stroke-width="5"/>')
    if art == "x":
        o.append(f'<path d="M{x - 8} {y - 8}L{x + 8} {y + 8}M{x - 8} {y + 8}L{x + 8} {y - 8}" stroke="{f}" stroke-width="5"/>')
    if art == "v":
        T(x, y + 8, "!", 23, "middle", f, 1)


WW, HH = 3420, 3020
R(20, 20, WW - 40, HH - 40, "#fff", 4)
T(60, 85, "Modulplan CO-Tisch: Analyse CO-Melder FGA-1311 mit eigenem ESP32-S3", 40, b=1)
T(60, 128, "ESP32 liest nur mit. Melder läuft mit eigenen Batterien, gemeinsame Masse. Nie am Sensor selbst messen (max. ±10 mV)!", 25, c=RED, b=1)

# Abgriffe: (X1-Pin, Bezeichnung am Melder, Fundstelle, Netz Melderseite, Farbe, Gruppe)
XM, XC, XO = 760, 1250, 1720          # Melder-Stifte, Eingang Aufbereitung, Ausgang Aufbereitung
y = 300
rows = []                              # (y, pin, label, fund, netz, farbe, art, aufb, esp_netz, gpio)


def row(pin, label, fund, netz, k, art, aufb, esp, gp):
    global y
    rows.append((y, pin, label, fund, netz, k, art, aufb, esp, gp))
    y += 50


def gap(h=90):
    global y
    y += h


analog = [(1, "+V (hinter J1)", "+V-Pad, Platinenseite", "VBAT", "rot", "100k / 100k", "VBAT_ADC", 1),
          (2, "Vdd Logik", "Wdata Vdd", "VDD_LOGIC", "orange", "100k / 100k", "VDD_ADC", 2),
          (3, "Boost VBST", "C25 Plus", "VBST", "wein", "1M / 220k, 10 nF", "VBST_ADC", 4),
          (4, "Horn HB", "SP1 Stift 1 ?", "HORN_HB", "pink", "1M / 220k", "HORN_ADC", 8),
          (5, "Sensor-OPV Ausgang", "U1/R5…R17 ?", "CO_SENS_OUT", "braun", "100k / 220k, 100 nF", "SENS_ADC", 5),
          (6, "Sensor-Referenz", "U1/R5…R17 ?", "CO_SENS_REF", "oliv", "100k / 220k, 100 nF", "REF_ADC", 6),
          (7, "Funkmodul Vcc", "Pad Vcc (Rückseite)", "RF_VCC", "orange", "100k / 100k", "RFVCC_ADC", 7),
          (8, "Prüfspitze frei", "fliegend", "PROBE", "grau", "100k / 100k", "PROBE_ADC", 9)]
buf = {"U12": [(9, "LCD CS", "U1 → LU1 ?", "LCD_CS", "violett", "LCD_CS_3V3", 11),
               (10, "LCD WR (Takt)", "U1 → LU1 ?", "LCD_WR", "gelb", "LCD_WR_3V3", 12),
               (11, "LCD DATA", "U1 → LU1 ?", "LCD_DATA", "blau", "LCD_DATA_3V3", 13),
               (12, "LCD RD", "U1 → LU1 ?", "LCD_RD", "grau", "LCD_RD_3V3", 14),
               (13, "Horn-Enable", "U4 Eingang ?", "HORN_EN", "pink", "HORN_EN_3V3", 18), None],
       "U13": [(14, "LED rot (Alarm)", "R12/R13/R8 ?", "LED_RED", "rot", "LED_RED_3V3", 15),
               (15, "LED gelb (Fehler)", "R12/R13/R8 ?", "LED_YEL", "gelb", "LED_YEL_3V3", 16),
               (16, "LED grün (Power)", "R12/R13/R8 ?", "LED_GRN", "gruen", "LED_GRN_3V3", 17),
               (17, "Wdata MS", "Wdata", "WD_MS", "tuerkis", "WD_MS_3V3", 42),
               (18, "Wdata DO", "Wdata", "WD_DO", "hellblau", "WD_DO_3V3", 41),
               (19, "Wdata DI", "Wdata", "WD_DI", "lila", "WD_DI_3V3", 40)],
       "U14": [(20, "Wdata CK", "Wdata", "WD_CK", "braun", "WD_CK_3V3", 39),
               (21, "Funk Pad 2", "KD-RF/LORA", "RF_P2", "oliv", "RF_P2_3V3", 38),
               (22, "Funk Pad 3", "KD-RF/LORA", "RF_P3", "oliv", "RF_P3_3V3", 48),
               (23, "Funk Pad 4", "KD-RF/LORA", "RF_P4", "oliv", "RF_P4_3V3", 47),
               (24, "Funk Pad 5", "KD-RF/LORA", "RF_P5", "oliv", "RF_P5_3V3", 21), None]}

# Melder U10 und Leiste X1 (links)
gap(0)
y0_melder = y - 60
for a in analog:
    row(a[0], a[1], a[2], a[3], a[4], "ana", a[5], a[6], a[7])
yA = (rows[0][0], rows[-1][0])
gap()
yb = {}
for u, kan in buf.items():
    s0 = y
    for i, c in enumerate(kan):
        if c:
            row(c[0], c[1], c[2], c[3], c[4], "dig", (u, i), c[5], c[6])
        else:
            rows.append((y, None, "", "", "", "", "frei", (u, i), "", None))
            y += 50
    yb[u] = (s0, y - 50)
    gap(70)
y -= 20
for pin in range(25, 29):
    row(pin, f"Funk Pad {pin - 19}", "KD-RF/LORA", f"RF_P{pin - 19}", "oliv", "leiste", "", "", None)
gap(60)
yopto = y
row(29, "Testtaste S1", "S1, Seite ohne GND ?", "S1_HOT", "tuerkis", "opto", "C", "", None)
row(30, "−V / GND", "−V-Pad", "GND", "schwarz", "opto", "E", "", None)
y_end = y

R(60, y0_melder, XM - 60, y_end - y0_melder + 10, "#fdf2f8", 3, "#9d174d")
T(60, y0_melder - 52, "U10 CO-Melder FGA-1311, Platine Z19L09.A0", 24, b=1)
T(60, y0_melder - 20, "X1 Abgriffleiste, 30-polig: Pin · Signal · Fundstelle", 21, c=GR)
for (yy, pin, lab, fund, netz, k, art, aufb, esp, gp) in rows:
    if pin is None:
        continue
    T(80, yy + 8, f"{pin}", 22, b=1)
    T(125, yy + 8, lab, 21, b=1)
    T(XM - 30, yy + 8, fund, 19, "end", RED if "?" in fund else GR)
    P(XM, yy, "")

# Aufbereitung: U16 Teiler, U12-U14 Puffer, X1-Rest, U15 Optokoppler
R(XC, yA[0] - 30, XO - XC, yA[1] - yA[0] + 60, "#fffbeb", 3, "#b45309", 1)
T(XC, yA[0] - 44, "U16 Spannungsteiler (oben / unten)", 22, b=1)
for u, (a, b_) in yb.items():
    R(XC, a - 30, XO - XC, b_ - a + 60, "#eef4ff", 3, K, 1)
    T(XC, a - 44, f"{u} 74HC4050, Pin 1 VCC an 3V3, Pin 8 GND", 22, b=1)
for (yy, pin, lab, fund, netz, k, art, aufb, esp, gp) in rows:
    if art == "frei":
        u, i = aufb
        P(XC, yy, f"{[3, 5, 7, 9, 11, 14][i]} {i + 1}A an GND", 1)
        P(XO, yy, "", 1)
        continue
    G(k, XM, XC, yy, netz)
    if art == "ana":
        P(XC, yy, aufb)
        N(XO, yy, esp, f"U11 {gp}", k, 1)
        P(XO, yy, "")
    elif art == "dig":
        u, i = aufb
        P(XC, yy, f"{[3, 5, 7, 9, 11, 14][i]} {i + 1}A → {i + 1}Y {[2, 4, 6, 10, 12, 15][i]}")
        N(XO, yy, esp, f"U11 {gp}", k, 1)
        P(XO, yy, "")
    elif art == "leiste":
        P(XC, yy, "bei Bedarf umstecken", 1)
yl = rows[[r[1] for r in rows].index(25)][0]
T(XC, yl - 44, "X1 Pin 25–28: nur Leiste, Puffer frei umstecken", 22, b=1)

# U15 Optokoppler parallel zu S1
yc, ye = yopto, yopto + 50
R(XC, yc - 30, XO - XC, 110, "#ecfdf5", 3, "#0f766e", 1)
T(XC, yc - 44, "U15 PC817, simuliert Druck auf S1", 22, b=1)
P(XC, yc, "4 C (Kollektor)")
P(XC, ye, "3 E (Emitter)")
T(XO - 20, yc + 8, "A 1", 22, "end", b=1)
T(XO - 20, ye + 8, "K 2", 22, "end", b=1)
P(XO, yc, "")
P(XO, ye, "")
N(XO, yc, "S1_PRESS", "über 330 Ω an U11 10", "tuerkis", 1)
N(XO, ye, "GND", "U11 G", "schwarz", 1)

# U11 ESP32-S3
X, E = 2480, 330
R(X, E - 45, 400, 1145, "#20262e")
for yy, s, z, b in ((E + 430, "U11", 38, 1), (E + 472, "ESP32-S3", 28, 1), (E + 506, "DevKitC-1", 24, 0), (E + 536, "N16R8", 24, 0), (E + 580, "Analyse", 24, 1)):
    T(X + 200, yy, s, z, "middle", "#fff", b)
T(X + 200, E - 13, "Antenne", 20, "middle", "#cbd5e1")
T(X + 200, E - 70, "U11 zweites ESP32-S3-DevKitC-1 N16R8", 24, "middle", b=1)
le = {0: ("3V3", "U12–U14 VCC", "rot"), 3: ("VBST_ADC", "", "wein"), 4: ("SENS_ADC", "", "braun"), 5: ("REF_ADC", "", "oliv"),
      6: ("RFVCC_ADC", "", "orange"), 7: ("LED_RED_3V3", "", "rot"), 8: ("LED_YEL_3V3", "", "gelb"), 9: ("LED_GRN_3V3", "", "gruen"),
      10: ("HORN_EN_3V3", "", "pink"), 11: ("HORN_ADC", "", "pink"), 14: ("PROBE_ADC", "", "grau"), 15: ("S1_PRESS", "330 Ω", "tuerkis"),
      16: ("LCD_CS_3V3", "", "violett"), 17: ("LCD_WR_3V3", "", "gelb"), 18: ("LCD_DATA_3V3", "", "blau"), 19: ("LCD_RD_3V3", "", "grau"),
      21: ("GND", "alle GND, U10 −V", "schwarz")}
ri = {0: ("GND", "", "schwarz"), 3: ("VBAT_ADC", "", "rot"), 4: ("VDD_ADC", "", "orange"), 5: ("WD_MS_3V3", "", "tuerkis"),
      6: ("WD_DO_3V3", "", "hellblau"), 7: ("WD_DI_3V3", "", "lila"), 8: ("WD_CK_3V3", "", "braun"), 9: ("RF_P2_3V3", "", "oliv"),
      15: ("RF_P3_3V3", "", "oliv"), 16: ("RF_P4_3V3", "", "oliv"), 17: ("RF_P5_3V3", "", "oliv")}
sperr = {"TX": ("x", "USB-Log"), "RX": ("x", "USB-Log"), "37": ("x", ""), "36": ("x", "  PSRAM"), "35": ("x", ""), "20": ("x", "USB D+"),
         "19": ("x", "USB D−"), "0": ("v", "BOOT-Taste"), "45": ("v", "Startpin"), "3": ("v", "Startpin"), "46": ("v", "Startpin")}
for namen, x, r, netze in (("3V3 3V3 RST 4 5 6 7 15 16 17 18 8 3 46 9 10 11 12 13 14 5Vin G", X, -1, le),
                           ("G TX RX 1 2 42 41 40 39 38 37 36 35 0 45 48 47 21 20 19 G G", X + 400, 1, ri)):
    for i, s in enumerate(namen.split()):
        yy = E + 50 * i
        c = None
        if i in netze:
            N(x, yy, netze[i][0], netze[i][1], netze[i][2], r)
            c = netze[i][2]
        if s in sperr:
            M(x, yy, sperr[s][0])
            T(x + (22 + 18 * (s == "36")) * r, yy + 7, sperr[s][1].strip(), 20, "start" if r > 0 else "end", {"x": RED, "v": VORS}[sperr[s][0]], 1)
        else:
            o.append(f'<circle cx="{x}" cy="{yy}" r="12" fill="{CO[c] if c else "#4b5563"}" stroke="{K if c == "weiss" else "#fff"}" stroke-width="3"/>')
        T(x - 24 * r, yy + 8, s, 23, "end" if r > 0 else "start", "#fff" if c else "#8f99a6", bool(c))
o.append(f'<path d="M{X + 420} {E + 490}h10v120h-10" stroke="{RED}" stroke-width="4"/>')
R(X + 80, E + 1070, 80, 45, "#16a34a")
R(X + 240, E + 1070, 80, 45, "#d1d5db")
T(X + 120, E + 1140, "USB: Laptop", 20, "middle", "#15803d", 1)
T(X + 120, E + 1164, "Strom + Log", 20, "middle", "#15803d")
T(X + 280, E + 1140, "frei", 20, "middle", GR)

# Rechte Spalte: Datenbus und Hinweise
xr = 2400
R(xr, 1850, WW - 60 - xr, 600, "#f5f3ff", 3, "#6d28d9")
T(xr + 25, 1895, "Datenbus U1 → LU1 auslesen", 28, c="#5b21b6", b=1)
for i, (s, b) in enumerate((("1. Leitungen finden: Logikanalysator (8 Kanäle,", 1), ("   24 MHz, PulseView) an U1 Pin 9–12, Test drücken.", 0),
                            ("   Erwartet HT1621: CS low, Takt WR, Daten DATA,", 0), ("   übernommen bei steigender WR-Flanke.", 0),
                            ("2. ESP32 als SPI-Slave: CS 11, SCK 12, MOSI 13,", 1), ("   Mode 0, DMA, Länge in Bits.", 0),
                            ("   Rahmen: 101 + Adresse (6) + Daten (je 4) = Schreiben,", 0), ("   100 + Befehl (9) = Steuerbefehl.", 0),
                            ("3. Display-RAM (32 × 4 Bit) im ESP nachführen,", 1), ("   Segmente über Testbilder (En, Err, End, ppm)", 0),
                            ("   den Ziffern zuordnen.", 0))):
    T(xr + 25, 1940 + 44 * i, s, 22, b=b)

R(60, 2620 - 40 + 40, 1100, 360, "#ecfdf5", 3, "#0f766e")
T(85, 2667, "So liest du den Plan", 28, c="#0f766e", b=1)
for i, s in enumerate(("Gleicher Netzname = verbunden. Grau daneben: Ziel.", "Alles gestrichelt: noch nicht gesteckt, Farben frei.",
                       "Rote Fundstelle mit ? = erst auf der Platine suchen.", "Melderseite: Netzname ohne Zusatz (bis 4,8 V).",
                       "ESP-Seite: Zusatz _3V3 oder _ADC (max. 3,1 V).", "J1: Messbrücke im +V für das Multimeter (µA)."), ):
    T(85, 2712 + 42 * i, s, 22, b=i == 0)

R(1200, 2620, 1150, 360, "#fff7ed", 3, "#c2410c")
T(1225, 2667, "Vor dem Stecken", 28, c="#9a3412", b=1)
for i, s in enumerate(("Batterien raus, Litzen nur an Lötpunkte, nie an den Sensor.", "Je Puffereingang 1 kΩ in Reihe, 1 MΩ nach GND (Schutz,",
                       "  offene Pads definiert). Freie 4050-Eingänge an GND.", "Pegel jedes Analogpunkts zuerst mit dem Multimeter: ADC",
                       "  verträgt nach dem Teiler max. 3,1 V.", "S1: Seite gegen GND messen, U15 nur so anschließen.")):
    T(1225, 2712 + 42 * i, s, 22, b=i == 0)

R(2400, 2620, WW - 60 - 2400, 360)
T(2425, 2667, "Rev. CO-Tisch a", 30, b=1)
T(2425, 2707, "Neu: Analyseaufbau mit eigenem ESP32", 22, b=1)
T(2425, 2741, "Firmware: noch keine", 22)
T(2425, 2775, "Basis: Platinenanalyse vom 17.12.2026", 22)
T(2425, 2809, "Belegung am Ofen-ESP (U1 15, 2) bleibt Option", 22)
T(2425, 2900, "Gezeichnet: Claude (KI), 25.12.2026 · Geprüft: –", 20, c="#555")

# Legende Pinstatus
R(xr, 1560, WW - 60 - xr, 230)
T(xr + 25, 1602, "Pins am ESP32", 26, b=1)
for i, (a, s) in enumerate((("x", "Gesperrt: Speicher, USB, Log"), ("v", "Vorsicht: Startpin, nicht verwenden"))):
    M(xr + 42, 1645 + 48 * i, a)
    T(xr + 70, 1653 + 48 * i, s, 22)
T(xr + 25, 1750, "ADC nur GPIO 1–10 (ADC1, läuft mit WLAN)", 22)

open("co-melder-modulplan-tisch.svg", "w").write(
    f'<svg role="img" aria-label="Modulplan Analyse-Tischaufbau CO-Melder: Melder mit Abgriffleiste links, Teiler und Puffer in der Mitte, ESP32 rechts" xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WW} {HH}" font-family="DejaVu Sans, Arial, sans-serif" fill="none" stroke-linejoin="round">'
    + "\n".join(o) + "</svg>")
print("y_end", y_end)
