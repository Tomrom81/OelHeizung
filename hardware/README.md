# Hardware

| Datei / Ordner | Inhalt |
|---|---|
| [`pinbelegung.md`](pinbelegung.md) | GPIO-Belegung des DevKitC-1 |
| [`steckverbinder.md`](steckverbinder.md) | Stecker X1–X7 |
| [`netzliste.csv`](netzliste.csv) | Netze aus dem Stromlaufplan Rev. 0.1 |
| [`stueckliste.csv`](stueckliste.csv) | Bauteile aus dem Stromlaufplan Rev. 0.1 |
| [`schaltplan/`](schaltplan/README.md) | Stromlaufpläne je Revision |
| [`platine/`](platine/README.md) | Trägerplatine |

## Versorgung
- 12-V-Hutschienennetzteil → Step-down auf 5 V → 5V-Pin des DevKitC. Die 3,3 V für Module und Logik kommen vom Regler des DevKitC.
- Ventilzweig: +12 V → F1 → Watchdog-Relais K4 → Not-Aus S0 → K2/K3 → Ventile
- Freilaufdiode am Magnetventil, Elko 470 µF am Ventilzweig

## Regel
230 V nur auf der Hutschiene und an X1/X2. Arbeiten an 230 V gehören in fachkundige Hände.
