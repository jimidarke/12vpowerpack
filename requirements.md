# Power board — requirements (v3)

Replaces v2 (two-chemistry power manager with charger IC, USB-C PD input, regulated 12 V and display). v3 is a vehicle-only unit and keeps only what the in-car use needs.

Revised 2026-11-14 (v3.1): batch of 5, no USB charging-port IC, two plain status LEDs, firmware soft cutoff, cheaper fuse clips.

## Product
A small in-vehicle UPS: a 12 V sealed AGM battery floated on the car's own charging voltage, a pass-through 12 V output, a 5 V USB-A output, and a socketed ESP32 that times the shutdown and reports status. First use is the carNet in-car UPS (trunk, under an interior flap).

One build. No lithium variant, no charger IC, no USB-C PD input, no 12 V converter, no display.

## Input
- **Car feed only:** ignition-switched 12 V socket or fuse tap, 11–14.8 V (13.8–14.4 V nominal with the engine running), automotive transients, reverse polarity possible. The board starts at about 12.1 V (11.5–12.7 V across part tolerances, so a board at the top of the range may need the engine running to start); once running, the battery carries it through dips and cranking.
- The board never feeds the battery back into the car.
- Surge protection is a simple clamp near 18 V. A 24 V jump start or an alternator load dump may blow the input fuse or the clamp; nothing else is damaged.
- Not for mains adapters: there is no charge regulation, so the input must be a vehicle charging system (about 13.5–14.8 V when running).
- Measure each car's feed with the engine running before relying on it: many cars built since about 2015 lower the alternator to about 12.5–13 V in an economy mode, which barely charges a resistor-fed battery.

## Battery and charging
- 12 V sealed AGM, 2–12 Ah, on a fused connector.
- Charged from the car feed through a current-limiting resistor; charge voltage is whatever the alternator supplies.
- Accepted limits of this method: the battery is undercharged in deep cold (no temperature-compensated voltage), and recharge is slow (about 1 A at most, tapering). It is sized for the carNet duty of about 2.5 Wh per stop, not for heavy battery-only use.

## Outputs
- **12 V unregulated**, straight from the car feed or the battery less 0.1–0.5 V: about 10.8–14.8 V, and 9.9 V worst case at a 5 A peak near the hardware cutoff. A car-side fault passes through, up to about 22 V sustained (29 V during a clamped surge). 3 A continuous, 5 A peak for several seconds, barrel jack (5.5 mm). Loads must tolerate that range.
- **5 V regulated**, 5.02 V (4.86–5.17 V worst case), 2 A minimum on USB-A. Also powers the ESP32. The port is for loads that draw their current regardless (Pi, router, camera); D+ and D− are tied together (the BC1.2 dedicated-charger signature) and there is no charging-port controller IC (owner's decision 2026-11-14).

## Power control
- Ignition on: both outputs on.
- Ignition off: outputs stay on from the battery for a hold-up time, then everything switches off, including the ESP32, until the ignition returns. The hold-up time is a firmware setting, adjustable from Home Assistant without reflashing and kept across power cycles (default 30 min). The shortest time is 1 min. A setting of 0 means no timeout: the outputs stay on until the hardware low-voltage cutoff.
- **Low-voltage cutoff in hardware:** both outputs switch off when the battery falls to about 11.0 V (10.5–11.45 V across part tolerances, measured on `SYS` under load) and stay off until the ignition returns.
- **Soft cutoff in firmware:** the ESP32 switches everything off earlier, at a battery voltage set higher when the battery is cold, so a discharged battery is not left to freeze in a −40 °C trunk. The hardware cutoff stays as the backstop.
- With no ESP32 fitted, a jumper selects the behaviour: outputs on only with the ignition (default), or on until the low-voltage cutoff.
- Standby drain with everything off must be small against the battery's self-discharge.

## Monitoring
- Socketed Seeed XIAO ESP32-C6 running ESPHome; Wi-Fi/MQTT to Home Assistant as carNet does, or BLE.
- Reads car-feed voltage (ignition), battery voltage and battery temperature (probe on the battery). Can switch the 12 V output off.
- Two current monitors (INA226, no more): power in from the car feed, and power out to the loads (12 V output plus the 5 V rail). Battery current is the difference.
- Two status LEDs, red and green, each on its own ESP32 pin, plus the ESP32 module's own yellow LED. What they show is a firmware choice: green the power state, yellow cautions (such as battery low), red faults; the codes are in `led_status.md`.
- No display.

## Safety
- **Safety never depends on the ESP32.** Fuses, the charge limit, reverse-polarity and backfeed blocking, and the low-voltage cutoff are all hardware. An ESP32 that is missing, crashed or mid-update can at worst leave the outputs on until the hardware cutoff, or off.

## Environment
- −40 °C winters (cold-soaked start, warms slowly while driving), trunk summer heat. Parts rated −40 to 85 °C or better.

## Build
- Batch of 5 (the fab minimum): a DIY tool for the owner's own use and for friends' and family's cars, in a 3D-printed case. Not for sale.
- The fab fits the stock SMT parts and the fine-pitch or thermal-pad ICs. The owner hand-solders the through-hole parts and any easy SMT part whose per-order feeder fee is not worth paying.
- Target ≤ C$110 per board excluding battery and enclosure. Price checkpoint after schematic capture.

## Sizing figures
The worked voltage and power budget is in `architecture.md` ("Voltage and power budget").
- 12 V output: 3 A continuous, 5 A peak.
- 5 V rail: 2 A × 5 V = 10 W out; at 90 % efficiency about 1.0 A from an 11 V supply.
- Car feed, ignition on: up to 3 A + 1 A + 1 A charging ≈ 5 A continuous, about 7 A at the output peak.
- Battery, ignition off: up to 4 A continuous, 6 A peak.
- carNet load ≈ 5 W for 30 min ≈ 2.5 Wh ≈ 0.2 Ah per stop.
