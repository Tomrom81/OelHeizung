# Ölofen-Automatisierung

Steuerung für einen Ölofen mit Verdampferbrenner: ESP32-S3 mit Display, zwei Ventilen in der Ölleitung, Flammenüberwachung und Anbindung an Home Assistant.

> **Stand: Entwicklung.** Die Steuerlogik ist nur am PC gegen ein vereinfachtes Ofenmodell getestet. Alle Schwellwerte sind Annahmen. Nicht am Ofen betreiben, bevor Messphase und Abklärung mit dem Rauchfangkehrer erledigt sind.

## Aufbau des Repos

| Ordner / Datei | Inhalt |
|---|---|
| [`docs/konzept.md`](docs/konzept.md) | Ausgangslage, Grundprinzip, Komponenten, Ölweg |
| [`docs/architektur.md`](docs/architektur.md) | Systemübersicht, Zustandsautomat, Schutzebenen |
| [`docs/software.md`](docs/software.md) | Steuerlogik, Tests, Hinweise für ESPHome |
| [`docs/entscheidungen.md`](docs/entscheidungen.md) | Getroffene Entscheidungen mit Begründung |
| [`docs/offene-punkte.md`](docs/offene-punkte.md) | Offene Punkte und nächste Schritte |
| [`hardware/`](hardware/README.md) | Pinbelegung, Steckverbinder, Netzliste, Stückliste, Schaltplan, Platine |
| `src/` | Steuerlogik (C++, ohne Hardwarezugriff) |
| `test/` | Ofenmodell und PC-Tests |

## Tests starten

    make test
