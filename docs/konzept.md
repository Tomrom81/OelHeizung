# Konzept

## Ausgangslage
- Ölofen (vermutlich Meller) als Einsatz in einer Kaminverkleidung, Verdampferbrenner, Schwerkraftzulauf
- Externer Tank, ca. 5 m Kupferleitung 8 × 1 mm zum Regler
- Toby-Schwimmerregler (ähnlich DRV 5211), bisher von Hand: Zündung an, Regler fest auf Stufe 3
- Funkenzündung (ca. 3 Funken/s), ein Thermostat am Brennkorb schaltet sie ab, sobald der Ofen warm ist
- **Bekanntes Risiko:** Verpuffung bei Wiederstart mit warmem Brennkorb ohne Funken (ist schon passiert)

## Grundprinzip
- Ein/Aus über die Ölzufuhr, der Regler bleibt fest auf Stufe 3
- Gestartet wird nur bei kaltem Ofen mit nachweislich funkender Zündung
- Die gesamte Sicherheitslogik läuft lokal auf dem ESP32, Home Assistant liefert nur Sollwert und Komfort
- Nach jedem Alarm wird am Gerät quittiert, nie aus der Ferne

## Ölweg
Tank → Handhahn → Kugelhahn CR502 → Magnetventil → Regler (Stufe 3) → Brenner

**Warum zwei Ventile:** Der Kugelhahn dichtet bei Schwerkraftdruck zuverlässig und meldet seine Endlage, braucht aber über 1 min zum Laden des Rückstell-Kondensators. Das Magnetventil schließt bei Stromausfall sofort per Feder.

## Komponenten
| Funktion | Bauteil |
|---|---|
| Steuerung | ESP32-S3-DevKitC-1 N16R8 mit Steckmodulen, ESPHome mit LVGL, außerhalb der Verkleidung |
| Display | 2,8" ILI9341 + XPT2046 (Option: 3,5" ST7796) |
| Brennkorb-Temperatur | Mantelthermoelement Typ K, außen am Topf geklemmt, MAX31855 → Startfreigabe |
| Rauchrohr-Temperatur | Mantelthermoelement Typ K, eigener MAX31855 → Flammenerkennung |
| Zündstrom | Stromwandler ZMCT103C auf der Zündungsleitung, an ADC1 |
| Raumtemperatur | lokaler Sensor oder über Home Assistant |
| Ventil 1 | Motorkugelhahn CR502, 1/4", AC/DC 9–24 V, Kondensator-Rückstellung, Endlagen GR/YW/WT, FKM/PTFE |
| Ventil 2 | Magnetventil stromlos geschlossen, direkt gesteuert, 1/4", NBR oder Viton |
| Anschlüsse Öl | Einschraubverschraubung L8 × 1/4" (G mit ED-Dichtung oder R mit heizölbeständiger flüssiger Gewindedichtung), Stützhülsen 8 × 1 |
| Bedienung | Display, Taster Start/Stopp, Quittieren, Not-Aus, Summer |
| Versorgung | Hutschienen-Netzteil 12 V (z. B. Mean Well HDR-60-12), Step-down 12 → 5 V |

Einzelheiten zu Pins, Steckern und Bauteilen: [`hardware/`](../hardware/README.md).
