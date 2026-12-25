# Modulplan T10-Tisch y (25.12.2026): ESP32, Display, Relais, zwei MAX31855, Stromwandler U6 mit Spannungsteiler R21/R22 und Taster S1, S2. 5 V kommen von U9 (USB-C-Breakout), USB am ESP32 bleibt abgesteckt.
# Verbindungen ueber Netznamen statt langer Leitungen, nur gerade Strecken sind durchgezeichnet.
# Netznamen nach Funktion (Vorgabe 25.12.2026), sie ersetzen SPI1_x, SPI2_x, REL_x aus hardware/netlist.csv. Pins wie T10 und Inbetriebnahme-Software V1.0.
# Lage wie am Steckbrett: Display oben (Stifte links), ESP32 darunter (Antenne oben, USB unten).
# Gestrichelt = noch nicht gesteckt (Farben dort nur Vorschlag), sonst Aderfarben wie gesteckt.
# Erzeugt oelofen-modulplan-t10-tisch.svg.
CO = dict(rot="#d32f2f", schwarz="#111827", violett="#8e4a9e", braun="#6d4527", blau="#2338a8", gelb="#e3b505",
          orange="#f28c1e", weiss="#ffffff", tuerkis="#0f8a8c", usb="#9ca3af", grau="#737985",
          gruen="#15803d", pink="#db2777", hellblau="#0284c7", lila="#6d28d9", oliv="#4d7c0f", wein="#9f1239")
K, B, RED, GR = "#1a1a1a", "#eef4ff", "#b91c1c", "#4b5563"
o = []


def T(x, y, s, z=22, a="start", c=K, b=0):
    o.append(f'<text x="{x}" y="{y}" font-size="{z}" text-anchor="{a}" fill="{c}"' + (' font-weight="bold"' if b else "") + f'>{s}</text>')


def R(x, y, w, h, f="#fff", s=3, c=K, d=0):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{f}" stroke="{c}" stroke-width="{s}"' + (' stroke-dasharray="9 6"' if d else "") + "/>")


def W(k, x1, x2, y, d=0):
    ds = ' stroke-dasharray="16 7"' if d else ""
    if k == "weiss":
        o.append(f'<path d="M{x1} {y}H{x2}" stroke="{GR}" stroke-width="11"{ds}/><path d="M{x1} {y}H{x2}" stroke="#fff" stroke-width="6"/>')
    else:
        o.append(f'<path d="M{x1} {y}H{x2}" stroke="{CO[k]}" stroke-width="8"{ds}/>')


def N(x, y, name, ziel, k, r, d=0):  # Netzname als Fahne, r=1 nach rechts, r=-1 nach links
    w = len(name) * 15 + 26
    W(k, x, x + r * 42, y, d)
    a = x + 42 if r > 0 else x - 42 - w
    hell = k in ("weiss", "gelb", "orange")
    R(a, y - 19, w, 38, CO[k], 3, K if hell else ("#fff" if d else CO[k]), d)
    T(a + w / 2, y + 8, name, 22, "middle", K if hell else "#fff", 1)
    T(a + w + 12 if r > 0 else a - 12, y + 7, ziel, 20, "start" if r > 0 else "end", GR)


def X_(x, y, name):  # entfallene Leitung nach links: graue Fahne, rot durchgestrichen
    w = len(name) * 15 + 26
    a = x - 42 - w
    R(a, y - 19, w, 38, "#fff", 3, "#9ca3af", 1)
    T(a + w / 2, y + 8, name, 22, "middle", "#6b7280", 1)
    o.append(f'<path d="M{a - 8} {y}H{x - 12}" stroke="{RED}" stroke-width="5"/>')
    T(a - 18, y + 7, "entfällt", 20, "end", RED, 1)


def G(k, x1, x2, y, name, d=0):  # direkte Leitung mit Namen
    W(k, x1, x2, y, d)
    T((x1 + x2) / 2, y - 11, name, 20, "middle", K, 1)


def P(x, y, s, off=0, links=0):
    o.append(f'<circle cx="{x}" cy="{y}" r="10" fill="{"#d4d4d4" if off else "#fff"}" stroke="{"#9a9a9a" if off else K}" stroke-width="3"/>')
    T(x + (-22 if links else 22), y + 8, s, 23, "end" if links else "start", "#777" if off else K, not off)


R(20, 20, 2880, 2650, "#fff", 4)
T(60, 85, "Modulplan T10-Tisch: ESP32, Display, Relais, 2 × Temperatur, Strom, Taster", 40, b=1)
T(60, 128, "Versorgung nur über U9. Nie USB am ESP32 und U9 gleichzeitig! Keine 230 V, Relaiskontakte bleiben frei.", 25, c=RED, b=1)

# U2 Display, Stiftleiste links
X, Y = 1400, 280
R(X, 230, 700, 750, B)
T(X + 350, 212, "U2 Display 2,8&quot;, ILI9341 + Touch, von vorne", 24, "middle", b=1)
R(X + 250, 270, 390, 670, "#1f2937")
T(X + 445, 610, "Bildschirm", 28, "middle", "#fff")
for i, (s, net, z, c) in enumerate((("VCC", "3V3", "U1 3V3", "rot"), ("GND", "GND", "U1 G", "schwarz"), ("CS", "SPI_T_DISP_CS_LCD", "U1 10", "violett"),
                                    ("RESET", "RESET_N", "U1 RST", "orange"), ("D/C", "T_DISP_DATA_COMMAND", "U1 9", "braun"),
                                    ("SDI (MOSI)", "SPI_T_DISP_MOSI", "Brücke zu T_DIN", "blau"), ("SCK", "SPI_T_DISP_SCK", "Brücke zu T_CLK", "gelb"),
                                    ("LED", "3V3", "U1 3V3", "rot"), ("SDO (frei)", "", "", ""), ("T_CLK", "SPI_T_DISP_SCK", "U1 12", "gelb"),
                                    ("T_CS", "SPI_T_DISP_CS_TOUCH", "U1 14", "grau"), ("T_DIN", "SPI_T_DISP_MOSI", "U1 11", "blau"),
                                    ("T_OUT", "SPI_T_DISP_MISO", "U1 13", "weiss"), ("T_IRQ (frei)", "", "", ""))):
    if net:
        N(X, Y + 50 * i, net, z, c, -1)
    P(X, Y + 50 * i, s, not net)
X_(X, Y + 50 * 13, "TP_IRQ")

# U1 ESP32
E = 1165
R(X, 1120, 400, 1145, "#20262e")
for y, s, z, b in ((1590, "U1", 38, 1), (1632, "ESP32-S3", 28, 1), (1666, "DevKitC-1", 24, 0), (1696, "N16R8", 24, 0)):
    T(X + 200, y, s, z, "middle", "#fff", b)
T(X + 200, 1152, "Antenne", 20, "middle", "#cbd5e1")
le = {0: ("3V3", "U2 VCC, U7 VCC", "rot"), 1: ("3V3", "U2 LED, U4, U5, U6", "rot"), 2: ("RESET_N", "U2 RESET", "orange"), 3: ("CurrentMeas_Test_50_Hz", "R20", "rot"), 5: ("BTN_START", "S1", "tuerkis", 1), 8: ("BTN_ACK", "S2", "braun", 1), 6: ("SPI_TEMP_CS_TC2", "U5 CS", "gelb", 1),
      9: ("SPI_TEMP_SCK", "U4, U5 CLK", "gruen"), 10: ("SPI_TEMP_MISO", "U4, U5 DO", "blau"),
      11: ("SPI_TEMP_CS_TC1", "U4 CS", "lila"), 14: ("T_DISP_DATA_COMMAND", "U2 D/C", "braun"), 15: ("SPI_T_DISP_CS_LCD", "U2 CS", "violett"),
      16: ("SPI_T_DISP_MOSI", "U2 T_DIN", "blau"), 17: ("SPI_T_DISP_SCK", "U2 T_CLK", "gelb"), 18: ("SPI_T_DISP_MISO", "U2 T_OUT", "weiss"),
      19: ("SPI_T_DISP_CS_TOUCH", "U2 T_CS", "grau"), 20: ("5V", "U9 VBUS", "orange", 1), 21: ("GND", "U2, U4–U6, U9, S1, S2", "schwarz")}
ri = {0: ("GND", "U7 GND", "schwarz"), 4: ("CO_Alive", "U10 LED grün", "oliv", 1), 3: ("CurrentMeas_ADC", "U6, R21, R22", "braun"), 15: ("Relay_Spare", "U7 IN4", "blau")}
# Pinstatus: x = gesperrt (vom Board belegt), v = Vorsicht (Startpin), f = am Tisch frei, fuer den Endausbau geplant
FREI, VORS = "#15803d", "#b45309"
sperr = {"TX": ("x", "USB-Log"), "RX": ("x", "USB-Log"), "37": ("x", ""), "36": ("x", "  PSRAM"), "35": ("x", ""), "20": ("x", "USB D+"), "19": ("x", "USB D−"),
         "0": ("v", "BOOT-Taste"), "45": ("v", "Startpin"), "3": ("v", "Startpin"), "46": ("v", "Startpin"),
         "5": ("f", "für Endlage"), "42": ("f", "für Watchdog"), "38": ("f", "für Raumfühler"), "47": ("f", "für Not-Aus"), "21": ("f", "für Displaylicht")}


def M(x, y, art):  # Zeichen fuer Pinstatus
    f = {"x": RED, "v": VORS, "f": FREI}[art]
    o.append(f'<circle cx="{x}" cy="{y}" r="13" fill="#fff" stroke="{f}" stroke-width="5"/>')
    if art == "x":
        o.append(f'<path d="M{x - 8} {y - 8}L{x + 8} {y + 8}M{x - 8} {y + 8}L{x + 8} {y - 8}" stroke="{f}" stroke-width="5"/>')
    if art == "v":
        T(x, y + 8, "!", 23, "middle", f, 1)


direkt = {6: ("Relay_Ignition", "weiss"), 7: ("Relay_Valve", "grau"), 8: ("Relay_Actuator", "violett")}
for namen, x, r, netze in (("3V3 3V3 RST 4 5 6 7 15 16 17 18 8 3 46 9 10 11 12 13 14 5Vin G", X, -1, le),
                           ("G TX RX 1 2 42 41 40 39 38 37 36 35 0 45 48 47 21 20 19 G G", X + 400, 1, ri)):
    for i, s in enumerate(namen.split()):
        y = E + 50 * i
        c = None
        if i in netze:
            N(x, y, netze[i][0], netze[i][1], netze[i][2], r, len(netze[i]) > 3)
            c = netze[i][2]
        elif r > 0 and i in direkt:
            G(direkt[i][1], x, 2200, y, direkt[i][0])
            c = direkt[i][1]
        elif s == "15":
            c = "pink"
        if s in sperr:
            M(x, y, sperr[s][0])
            T(x + (22 + 18 * (s == "36")) * r, y + 7, sperr[s][1].strip(), 20, "start" if r > 0 else "end", {"x": RED, "v": VORS, "f": FREI}[sperr[s][0]], 1)
        else:
            o.append(f'<circle cx="{x}" cy="{y}" r="12" fill="{CO[c] if c else "#4b5563"}" stroke="{K if c == "weiss" else "#fff"}" stroke-width="3"/>')
        T(x - 24 * r, y + 8, s, 23, "end" if r > 0 else "start", "#fff" if c else "#8f99a6", bool(c))
o.append(f'<path d="M{X + 420} {E + 490}h10v120h-10" stroke="{RED}" stroke-width="4"/>')  # Klammer 37, 36, 35
N(X, E + 50 * 7, "CO_Alarm", "U10 LED rot", "pink", -1, 1)
R(X + 80, 2235, 80, 45, "#d1d5db")
R(X + 240, 2235, 80, 45, "#d1d5db")
T(X + 200, 2306, "✕ USB hier nicht anstecken", 22, "middle", RED, 1)

# U9 USB-C-Breakout: einzige 5-V-Quelle, zwei getrennte Adern ab VBUS
R(X, 2350, 440, 110, "#ecfdf5")
T(X + 220, 2340, "U9 USB-C-Breakout, 5 V", 24, "middle", b=1)
N(X, 2382, "5V", "U1 5Vin und U7 JD-VCC", "orange", -1, 1)
P(X, 2382, "VBUS")
N(X, 2430, "GND", "U1 G", "schwarz", -1, 1)
P(X, 2430, "GND")
T(X + 425, 2390, "zwei getrennte Adern", 20, "end")
T(X + 425, 2438, "übrige Stifte frei", 20, "end")

# U4, U5 MAX31855: um 180 Grad gedreht, Stifte rechts, Klemme links
for u, tc, ort, y0, cs, gp, c in (("U4", "TC1", "Brennkorb", 1130, "SPI_TEMP_CS_TC1", 8, "lila"), ("U5", "TC2", "Rauchrohr", 1620, "SPI_TEMP_CS_TC2", 7, "gelb")):
    R(330, y0, 280, 320, B)
    T(330, y0 - 16, f"{u} MAX31855, {ort}", 24, b=1)
    for i, (s, net, z, k) in enumerate((("CLK", "SPI_TEMP_SCK", "U1 17", "gruen"), ("CS", cs, f"U1 {gp}", c), ("DO", "SPI_TEMP_MISO", "U1 18", "blau"),
                                        ("GND", "GND", "U1 G", "schwarz"), ("3V0 (frei)", "", "", ""), ("Vin", "3V3", "U1 3V3", "rot"))):
        y = y0 + 35 + 50 * i
        if net:
            N(610, y, net, z, k, 1, u == "U5")
        P(610, y, s, not net, 1)
    G("rot" if tc == "TC1" else "grau", 190, 310, y0 + 100, f"{tc}_P", 1)
    G("blau" if tc == "TC1" else "grau", 190, 310, y0 + 220, f"{tc}_N", 1)
    R(310, y0 + 65, 85, 190, "#3f8a56")
    T(352, y0 + 112, "+", 34, "middle", "#fff", 1)
    T(352, y0 + 232, "−", 34, "middle", "#fff", 1)
    R(50, y0 + 65, 140, 190, "#fffbeb", 3, "#b45309")
    T(120, y0 + 140, tc, 28, "middle", b=1)
    T(120, y0 + 172, "Typ K", 21, "middle")
    if tc == "TC2":
        T(120, y0 + 204, "fehlt noch", 21, "middle", RED, 1)

# U7 Relais, IN1 bis IN3 auf Hoehe der ESP32-Pins 41, 40, 39
R(2200, 1355, 470, 620, B)
T(2435, 1337, "U7 Elegoo 4-Kanal-Relais", 24, "middle", b=1)
for y, s, n in ((1415, "GND", ("GND", "U1 G", "schwarz")), (1465, "IN1", 0), (1515, "IN2", 0), (1565, "IN3", 0), (1665, "IN4", ("Relay_Spare", "U1 48", "blau")),
                (1740, "VCC", ("3V3", "U1 3V3", "rot")), (1850, "JD-VCC", ("5V", "U9 VBUS", "orange", -1, 1))):
    if n:
        N(2200, y, *(n if len(n) > 3 else (*n, -1)))
    P(2200, y, s)
T(2220, 1905, "Steckbrücke JD-VCC/VCC", 20, c=RED, b=1)
T(2220, 1933, "bleibt abgezogen!", 20, c=RED, b=1)
for i, s in enumerate(("Zündung", "Ölventil", "Groß/Klein", "Reserve")):
    y = 1385 + 115 * i
    R(2455, y, 190, 95, "#2563eb")
    T(2550, y + 42, f"K{i + 1}", 28, "middle", "#fff", 1)
    T(2550, y + 74, s, 21, "middle", "#fff")
T(2200, 2012, "COM, NO, NC: nichts anschließen,", 21)
T(2200, 2042, "nur mit dem Multimeter prüfen", 21)

# U6 Stromwandler und Pruefschleife
R(2600, 230, 270, 270, B)
T(2735, 212, "U6 Stromwandler ZHT103", 20, "middle", b=1)
for i, (s, net, z, k) in enumerate((("VCC", "3V3", "U1 3V3", "rot"), ("OUT", "CurrentMeas_ADC", "U1 1", "braun"), ("GND", "GND", "U1 G", "schwarz"), ("GND (frei)", "", "", ""))):
    if net:
        N(2600, 280 + 50 * i, net, z, k, -1)
    P(2600, 280 + 50 * i, s, not net)
o.append(f'<circle cx="2810" cy="330" r="46" fill="#1f2937"/><circle cx="2810" cy="330" r="17" fill="#fff"/>')
R(2760, 410, 90, 42, "#2563eb")
T(2805, 439, "Poti", 21, "middle", "#fff", 1)
T(2620, 485, "Loch = Messleitung", 20)
R(2600, 640, 270, 250, "#fffbeb", 3, "#b45309")
T(2735, 622, "Prüfschleife, nur am Tisch", 20, "middle", b=1)
for y, s, n in ((690, "R20, 220 Ω", ("CurrentMeas_Test_50_Hz", "U1 4", "rot")), (840, "W1 Ende", ("GND", "U1 G", "schwarz"))):
    N(2600, y, *n, -1)
    P(2600, y, s)
T(2622, 742, "↓ TEST_R", 21, b=1)
T(2622, 780, "W1: 3 Windungen", 21, b=1)
T(2622, 806, "durch das Loch von U6", 20)

# R21, R22: Mittelspannung fuer GPIO 1, weil OUT am Modul nur Wechselspannung liefert (gemessen 25.12.2026)
R(2600, 980, 270, 310, "#fffbeb", 3, "#b45309")
T(2735, 962, "Pull-up, Pull-down am ADC", 20, "middle", b=1)
o.append(f'<path d="M2600 1020H2655V1250H2600M2600 1135H2655" stroke="{K}" stroke-width="4"/><circle cx="2655" cy="1135" r="8" fill="{K}"/>')
for y, n in ((1020, ("3V3", "U1 3V3", "rot")), (1135, ("CurrentMeas_ADC", "U1 1, U6 OUT", "braun")), (1250, ("GND", "U1 G", "schwarz"))):
    N(2600, y, *n, -1)
    P(2600, y, "")
for y, r, art in ((1045, "R21", "Pull-up"), (1160, "R22", "Pull-down")):
    R(2640, y, 30, 65, "#fff", 4)
    T(2690, y + 28, f"{r}, 10 kΩ", 22, b=1)
    T(2690, y + 56, art, 20)

# U10 CO-Melder FGA-1311, vorlaeufige Option: nur LED-Signale, eigene Batterien
R(2560, 2110, 310, 215, "#fdf2f8", 3, "#9d174d", 1)
T(2715, 2092, "U10 CO-Melder, Option", 22, "middle", b=1)
for y, s, n in ((2150, "LED rot", ("CO_Alarm", "U1 15", "pink")), (2200, "LED grün", ("CO_Alive", "U1 2", "oliv")), (2250, "−V", ("GND", "U1 G", "schwarz"))):
    N(2560, y, *n, -1, 1)
    P(2560, y, s)
T(2582, 2300, "erst Pegel messen!", 20, c=RED, b=1)

# Taster gegen GND, Pull-up im ESP32
R(330, 2110, 280, 220, B)
T(330, 2094, "Taster S1, S2", 24, b=1)
for i, (s, net, z, k) in enumerate((("S1", "BTN_START", "U1 6", "tuerkis"), ("S1", "GND", "U1 G", "schwarz"), ("S2", "BTN_ACK", "U1 16", "braun"), ("S2", "GND", "U1 G", "schwarz"))):
    N(610, 2145 + 50 * i, net, z, k, 1, 1)
    P(610, 2145 + 50 * i, s, 0, 1)
for y, s in ((2170, "nächster Schritt"), (2270, "alles aus")):
    T(350, y + 8, s, 21)
T(330, 2362, "Je Taster zwei schräg gegenüberliegende Beine nehmen.", 21)
T(330, 2392, "Kein Widerstand nötig.", 21)

# Legende Pinstatus
R(50, 2425, 950, 220)
T(75, 2465, "Pins am ESP32", 26, b=1)
for i, (a, s) in enumerate((("x", "Gesperrt: vom Board selbst belegt (Speicher, USB), nie anschließen"), ("v", "Vorsicht: Pegel beim Start entscheidend, nicht verwenden"),
                            ("f", "Am Tisch frei, für den Endausbau aber schon verplant"))):
    M(92, 2505 + 48 * i, a)
    T(120, 2513 + 48 * i, s, 22)

# Hinweise
R(50, 190, 790, 370, "#ecfdf5", 3, "#0f766e")
T(75, 237, "So liest du den Plan", 28, c="#0f766e", b=1)
for i, s in enumerate(("Gleicher Netzname = miteinander verbunden.", "Grau daneben steht, wohin die Ader geht.",
                       "Durchgezogen = gesteckt, in deinen Aderfarben.", "Gestrichelt = noch nicht gesteckt, Farben frei wählbar.",
                       "SPI_T_DISP_SCK und SPI_T_DISP_MOSI: am Display gebrückt,", "zum ESP32 geht je nur eine Ader.")):
    T(75, 287 + 45 * i, s, 23, b=i == 0)
R(50, 600, 790, 410, "#fff7ed", 3, "#c2410c")
T(75, 647, "Neu: U9, TC1, U5 und Taster anschließen", 28, c="#9a3412", b=1)
for i, s in enumerate(("Vorher stromlos machen.", "Vin und VCC an 3V3, nicht an 5V. 3V0 bleibt frei.",
                       "3V3 und GND über die Schienen + und − verteilen.", "U4 und U5 sind um 180° gedreht gezeichnet.",
                       "Maßgeblich ist der Aufdruck am Modul.", "Klemme + liegt beim Aufdruck „Yellow +“.",
                       "TC1_P rot-weiß, TC1_N blau-weiß: mit Magnet prüfen!")):
    T(75, 697 + 45 * i, s, 23, b=i < 2)
R(1990, 2380, 680, 250)
T(2015, 2425, "Rev. T10-Tisch y", 30, b=1)
T(2015, 2463, "Neu: gesperrte und freie Pins am ESP32 markiert", 22, b=1)
T(2015, 2497, "Firmware: oelofen-inbetriebnahme.yaml V1.0", 22)
T(2015, 2531, "BOOT wirkt weiterhin wie S1, RST = Neustart", 22)
T(2015, 2595, "Gezeichnet: Claude (KI), 25.12.2026 · Geprüft: –", 20, c="#555")

open("oelofen-modulplan-t10-tisch.svg", "w").write(
    '<svg role="img" aria-label="Modulplan mit Netznamen: Display oben, ESP32 darunter, zwei Temperaturmodule und Taster links, Relaismodul und Stromwandler rechts" xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2920 2690" font-family="DejaVu Sans, Arial, sans-serif" fill="none" stroke-linejoin="round">'
    + "\n".join(o) + "</svg>")
