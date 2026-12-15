# Open items and next steps

## To clarify before building
- [ ] **Change the watchdog in the schematic:** in Rev. 0.1, GPIO 42 drives relay K4 directly. The software, however, outputs a toggling signal (change every 100 ms). K4 would chatter, and with a permanent high level the watchdog would be ineffective. Rev. 0.2 needs the charge pump described in the concept between GPIO 42 and K4.
- [ ] **Room sensor on GPIO 38:** depending on the board revision, the RGB LED is connected there. Check the revision of the purchased board, otherwise use GPIO 48.
- [ ] Decide on the system voltage (12 V or 24 V) and order a matching solenoid valve. Rev. 0.1 is drawn for 12 V.
- [ ] Review the Rev. 0.1 netlist
- [ ] Decide how manual/automatic/debug is selected (proposal: display)
- [ ] Record the stove's type plate and a photo of the regulator

## Software
- [x] Control logic with PC tests
- [ ] ESPHome integration and display on the PC
- [ ] Wokwi demo with the control logic: files are in `wokwi/`, first run in Wokwi pending
- [ ] Pinout and boot behaviour of the ESPHome firmware in Wokwi
- [ ] ESP32 on the bench with buttons, potentiometers and LEDs

## Hardware
- [ ] Schematic Rev. 0.2
- [ ] Order modules, breadboard setup
- [ ] Check the CR502 capacitor behaviour on the bench
- [ ] Carrier board layout (measure the footprints of the purchased modules)

## On the stove
- [ ] Measurement phase: sensors only, operate the stove by hand as before and log → all values in `Config`
- [ ] Check whether the regulator's overflow protection trips on refilling (add a restrictor if necessary)
- [ ] CO and smoke detectors in the room
- [ ] Review the concept with the chimney sweep before continuous operation
