# Schematics

| Revision | Date | Status | File |
|---|---|---|---|
| 0.1 | 2026-12-14 | draft, not reviewed | [Drawing in Claude](https://claude.ai/artifact/4seuTxMyE6hVWas8KVguHc) (in German, visible to the owner only), content available as [netlist](../netlist.csv) |
| 0.2 | planned | add charge pump for the watchdog, English names | – |

**Do not build Rev. 0.1:** its watchdog does not match the software yet, see [open items](../../docs/open-items.md).

New revisions go into `rev-0.2/` etc. with source files and a PDF or SVG export. Update netlist and BOM in the same commit.

## Names in the Rev. 0.1 drawing
The drawing uses German names. Names not listed here are unchanged.

| Drawing Rev. 0.1 | Repository |
|---|---|
| L_NETZ / L_F2 / L_Z / L_Z2 | L_MAINS / L_FUSED / L_IGN / L_IGN_CT |
| +12V_V / +12V_EA | +12V_VALVE / +12V_ESTOP |
| KZ / KZ_A1 | KIGN / IGN_COIL |
| KH_PWR / KH_AUF / KH_ZU / REL_KH | BV_PWR / BV_OPEN / BV_CLOSED / REL_BV |
| MV_PWR / REL_MV | SV_PWR / REL_SV |
| REL_ZUEND | REL_IGN |
| BTN_QUIT | BTN_ACK |
| WD_EN | WD_HB |
| OW | ONEWIRE |
