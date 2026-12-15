# Entscheidungen

| Datum | Entscheidung | Begründung |
|---|---|---|
| 14.12.2026 | ESP32-S3-DevKitC-1 N16R8 mit Steckmodulen, zuerst fliegend, danach eigene Trägerplatine | Fertige Relaisboards (Waveshare, LilyGO, KinCony) und CYD verworfen |
| 14.12.2026 | Zwei Ventile in Serie: Kugelhahn und Magnetventil | Dichtheit mit Endlagenmeldung und sofortiges Schließen bei Stromausfall |
| 14.12.2026 | 230 V nur auf der Hutschiene und an X1/X2 | Platine und Steckbrett bleiben auf Schutzkleinspannung |
| 15.12.2026 | Steuerlogik als eigene C++-Klasse, zuerst am PC getestet | Fehlerfälle sind am Ofen nicht gefahrlos testbar |
| 15.12.2026 | Handbetrieb = manuelle Steuerung am Gerät: Zündung dauerhaft ein, Thermostat am Brennkorb schaltet den Funken ab, beide Ventile offen | Betrieb ohne Raumregelung |
| 15.12.2026 | Zündung bei Fehler und beim Abschalten aus | Sie würde sonst dauerhaft laufen |

## Vorschläge aus der Umsetzung, noch nicht ausdrücklich bestätigt
- Schutzabschaltungen bleiben auch im Handbetrieb aktiv, ein defekter Fühler sperrt daher auch den Handbetrieb.
- 70 s Wartezeit vor dem Magnetventil und 2 h Mindestsperre nach jeder Ölzufuhr.
- Umschalten Hand/Auto über das Display.
