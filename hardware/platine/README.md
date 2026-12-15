# Trägerplatine

Noch nicht begonnen. Vorgaben aus dem Konzept:

- Nur Schutzkleinspannung (12 V / 5 V / 3,3 V) auf der Platine, 230 V bleibt auf der Hutschiene
- Buchsenleisten für DevKitC, 2× MAX31855, ZMCT103C, Step-down; Relais in Sockeln oder als Modul
- Stecker X3–X7 an der Platinenkante, Display über 14-poliges Kabel zur Frontplatte
- Hardware-Watchdog als Ladungspumpe: Heartbeat kapazitiv gekoppelt → Diodenpumpe → MOSFET → Relais in der Ventilversorgung. Fällt bei dauerhaft High oder Low ab.
- Not-Aus in Serie hinter dem Watchdog-Relais

Ablage: KiCad-Projekt in diesem Ordner, Fertigungsdaten je Revision unter `fertigung/`.
