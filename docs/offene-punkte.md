# Offene Punkte und nächste Schritte

## Vor dem Aufbau klären
- [ ] **Watchdog im Stromlaufplan ändern:** In Rev. 0.1 geht WD_EN (GPIO 42) direkt auf das Relais K4. Die Software gibt aber einen Takt aus (Wechsel alle 100 ms). K4 würde flattern, und bei dauerhaft High bliebe der Watchdog wirkungslos. Rev. 0.2 braucht die im Konzept vorgesehene Ladungspumpe zwischen GPIO 42 und K4.
- [ ] **Raumsensor auf GPIO 38:** je nach Board-Revision hängt dort die RGB-LED. Revision des gekauften Boards prüfen, sonst GPIO 48 nehmen.
- [ ] Systemspannung festlegen (12 V oder 24 V) und Magnetventil passend bestellen. Rev. 0.1 ist für 12 V gezeichnet.
- [ ] Netzliste Rev. 0.1 prüfen
- [ ] Bedienung Hand/Auto festlegen (Vorschlag: Display)
- [ ] Typenschild des Ofens und Foto des Reglers erfassen

## Software
- [x] Steuerlogik mit PC-Tests
- [ ] ESPHome-Einbindung und Display am PC
- [ ] Pinbelegung und Bootverhalten in Wokwi
- [ ] ESP32 am Tisch mit Tastern, Potis und LEDs

## Hardware
- [ ] Stromlaufplan Rev. 0.2
- [ ] Module beschaffen, fliegender Aufbau
- [ ] Kondensator-Verhalten des CR502 am Tisch prüfen
- [ ] Trägerplatine layouten (Footprints der gekauften Module ausmessen)

## Am Ofen
- [ ] Messphase: nur Sensoren, Ofen wie bisher von Hand betreiben und mitloggen → alle Werte in `Config`
- [ ] Prüfen, ob die Überlaufsicherung des Reglers beim Wiederbefüllen auslöst (ggf. Drossel)
- [ ] CO- und Rauchmelder im Raum
- [ ] Konzept vor dem Dauerbetrieb mit dem Rauchfangkehrer abklären
