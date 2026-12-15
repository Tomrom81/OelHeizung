# Software: Steuerlogik und PC-Tests (Stand 15.12.2026)

| Datei | Inhalt |
|---|---|
| `src/oven_controller.h` | Zustandsmaschine mit allen Schutzfunktionen, ohne Hardwarezugriff |
| `test/oven_sim.h` | Vereinfachtes Ofenmodell mit einspeisbaren Fehlern |
| `test/test_oven.cpp` | 39 gezielte Testfälle und ein Zufallstest |

Starten (Linux, macOS, WSL):

    make test              # 1000 Zufallsläufe
    make test RUNS=5000

## Ergebnis
- Alle 39 Testfälle und 5000 Zufallsläufe (rund 43 000 simulierte Stunden, höchstens ein Hardwarefehler je Lauf) bestanden.
- Gegenprobe: 10 Schutzfunktionen einzeln entfernt, jedes Mal schlugen Tests fehl.
- Das belegt die Logik gegenüber dem Modell, nicht die Sicherheit am echten Ofen. Modell und Schwellwerte sind Annahmen.

## Ergänzungen gegenüber dem ersten Konzept
1. **70 s Wartezeit zwischen Kugelhahn und Magnetventil**, damit der Kondensator geladen ist. Schließt die Lücke bei Stromausfall direkt nach dem Start.
2. **Kugelhahn nachladen:** Bleibt er mit leerem Kondensator offen, lädt Quittieren ihn nach und schließt ihn. Das Magnetventil bleibt dabei zu.
3. **Flammenverlust relativ bewertet** (12 % des Anstiegs, mindestens 6 K in 120 s) statt fester 30 K. Der feste Wert reagierte kurz nach dem Start zu spät.
4. **Mindestsperre 2 h** nach jeder Ölzufuhr, unabhängig vom Brennkorbfühler.
5. **Im Fehler stoppt der Heartbeat**, das Watchdog-Relais trennt die Ventile zusätzlich.
6. **Fehler bleiben über Aus/Ein gespeichert**, ein Neustart im Betrieb führt zur Sperre.
7. **Zündung aus bei Fehler und Abschalten** (bestätigt 15.12.2026).
8. **Handbetrieb** (Definition 15.12.2026): Start/Stopp per Taster, Zündung dauerhaft ein (der Thermostat am Brennkorb schaltet den Funken ab), beide Ventile offen. Raumregelung und Home Assistant sind ohne Einfluss. Startablauf und Schutzabschaltungen bleiben aktiv. Start bei warmem Ofen wird verworfen, Umschalten auf Hand startet nicht.

## In der Messphase zu bestimmen
Kalt-Schwellen, Abkühlzeit, Zündstrom-Schwelle, Zeit bis zur Flamme, Rauchrohr-Anstieg und -Schwankung, Maximaltemperaturen. Alles steht in `Config`.

## Für die ESPHome-Einbindung
- `step()` etwa alle 100 ms aufrufen, Eingänge entprellt, MAX31855-Fehler als `NAN`.
- `persist()` bei Änderung sofort und vor dem Setzen der Ausgänge in den Flash schreiben. ESPHome speichert sonst verzögert, daher `global_preferences->sync()` aufrufen.
- `heartbeat` auf GPIO 42 ausgeben, nur aus dieser Schleife. Die Ladungspumpe auf 5 Hz auslegen oder den Takt erhöhen.

## Offen
- Bei defektem Fühler oder Steuergerät ist auch der Handbetrieb gesperrt (Notbetrieb nicht vorgesehen).
- Ein undichtes oder hängendes Magnetventil wird nicht erkannt, weil es keine Rückmeldung hat. Der Kugelhahn sperrt dann allein.
- Kondensator-Verhalten des CR502 am Tisch prüfen (Ladezeit, Verhalten bei zu kurzer Ladung).
