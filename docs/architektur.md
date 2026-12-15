# Architektur

## Systemübersicht

```mermaid
flowchart LR
  HA["Home Assistant: Sollwert"] --> ESP
  FP["Frontplatte: Display, Start/Stopp, Quittieren"] --> ESP
  TC1["Brennkorb Typ K"] --> ESP
  TC2["Rauchrohr Typ K"] --> ESP
  CT["Zündstrom-Wandler"] --> ESP
  END["Kugelhahn-Endlagen"] --> ESP
  ESP["ESP32-S3: Steuerlogik"] --> RZ["Relais Zündung"]
  ESP --> RK["Relais Kugelhahn"]
  ESP --> RM["Relais Magnetventil"]
  ESP -- Heartbeat --> WD["Hardware-Watchdog"]
  V["12 V"] --> F1["Sicherung"] --> WD --> NA["Not-Aus"]
  NA --> RK --> KH["Kugelhahn"]
  NA --> RM --> MV["Magnetventil"]
```

## Schutzebenen
1. **Software:** Zustandsautomat mit Startfreigabe, Flammenüberwachung und Plausibilitätsprüfungen
2. **Hardware-Watchdog:** Bleibt der Heartbeat aus (Absturz oder Fehlerzustand), trennt er die Ventilversorgung
3. **Not-Aus:** trennt die Ventilversorgung direkt, ohne Software
4. **Ventile:** zwei in Serie, beide stromlos geschlossen

## Softwareschichten
| Schicht | Aufgabe | Stand |
|---|---|---|
| `src/oven_controller.h` | Zustandsautomat, entscheidet allein über Ventile und Zündung | fertig, am PC getestet |
| ESPHome | Sensoren einlesen, Relais schalten, Zustand speichern, Home Assistant | offen |
| LVGL-Oberfläche | Anzeige und Bedienung | offen |

Die oberen Schichten liefern nur Eingangswerte. Sie schalten Ventile und Zündung nie direkt.

## Zustandsautomat

```mermaid
stateDiagram-v2
  state "Init" as INIT
  state "Bereit" as READY
  state "Start: Zündung prüfen" as SPARK
  state "Start: Kugelhahn" as KH
  state "Start: Flamme abwarten" as FLAME
  state "Betrieb" as RUN
  state "Abschalten" as OFF
  state "Abkühlen" as COOL
  state "Kugelhahn nachladen" as RECH
  state "Fehler" as FAULT
  [*] --> INIT
  INIT --> READY: Fühler gut, Kugelhahn zu
  INIT --> COOL: vorher war Öl im Brenner
  READY --> SPARK: Start und Ofen kalt
  SPARK --> KH: 5 s Funken nachgewiesen
  SPARK --> OFF: Stopp
  KH --> FLAME: Endlage auf, 70 s geladen
  KH --> RECH: Stopp oder Funke weg
  FLAME --> RUN: Rauchrohr +40 K, Funke aus
  FLAME --> OFF: Stopp bei brennender Flamme
  RUN --> OFF: Stopp oder kein Bedarf
  OFF --> COOL: Endlage zu
  COOL --> READY: kalt und Sperrzeit um
  RECH --> OFF: geladen
  RECH --> FAULT: geladen, Fehler steht an
  FAULT --> COOL: Quittiert, Kugelhahn zu
  FAULT --> RECH: Quittiert, Kugelhahn offen
```

Zusätzlich führt jede Störung aus jedem Zustand nach **Fehler**.

| Zustand | Zündung | Kugelhahn | Magnetventil | Heartbeat |
|---|---|---|---|---|
| Init, Bereit, Abschalten, Abkühlen | aus | zu | zu | läuft |
| Start: Zündung prüfen | ein | zu | zu | läuft |
| Start: Kugelhahn | ein | auf | zu | läuft |
| Start: Flamme abwarten, Betrieb | ein¹ | auf | auf | läuft |
| Kugelhahn nachladen | aus | auf | zu | läuft |
| Fehler | aus | zu | zu | **steht** |

¹ Das Relais bleibt ein, den Funken schaltet der Thermostat am Brennkorb ab. Funkt es im Betrieb wieder, gilt die Flamme als erloschen.

## Betriebsarten
| | Automatik | Handbetrieb |
|---|---|---|
| Freigabe | Start-Taster | Start-Taster |
| Ein/Aus | nach Wärmebedarf | nur per Taster |
| Start bei warmem Ofen | wartet bis kalt | wird verworfen |
| Schutzabschaltungen | aktiv | aktiv |
