# Power board: plan (v3)

## Context

v1 was a 4S lithium pack with 12 V out. v2 grew into a two-chemistry power manager with a buck-boost charger, USB-C PD input, a regulated 12 V converter, current monitors and a display; its ten most expensive parts alone came to about C$73 per board, and two Flux capture runs (9.1 credits) placed 31 lithium-protector parts with no wiring.

On 2026-11-13 the scope was cut back to what the first real use needs: a vehicle-only UPS for carNet. The v2 plan, architecture and briefs are in git at tag `v0.2.1`; the v2 briefs are also in `blocks/retired/`.

## Requirements (as agreed, v3)

- Vehicle only: ignition-switched car feed in, about 14 V when running.
- 12 V sealed AGM battery, charged straight from the car feed through a current-limiting resistor. No charger IC.
- 12 V output passed through unregulated (about 10.9–14.8 V), 3 A continuous, 5 A peak, barrel jack.
- 5 V 2 A USB-A from a buck converter, for loads that need no charger signature (D+ tied to D−).
- Socketed XIAO ESP32-C6 (ESPHome): ignition-off timer (a firmware setting: default 30 min, minimum 1 min, 0 = no timeout, run to the low-voltage cutoff), car and battery voltage, battery temperature, power in and power out. No display.
- Batch of 5 (changed from ~12 on 2026-11-14: a DIY build for the owner, friends and family, in a 3D-printed case), ≤ C$110 per board excluding battery and enclosure.
- Environment: trunk, −40 °C winters.

## Design rule

**The board must be safe with the ESP32 unplugged, crashed or mid-update.** Fuses, the charge limit, backfeed and reverse-polarity blocking and the low-voltage cutoff are hardware. The ESP32 only times the hold-up, reports, and can switch the 12 V output off.

## Part choices

| Function | Choice | Why | Status |
|---|---|---|---|
| Car input diode | TI LM74700-Q1 + CSD18543Q3A (60 V, 8.1 mΩ) | reverse polarity, no backfeed to the car, 20 mV drop | datasheet read |
| Battery discharge diode | second LM74700-Q1 + CSD18543Q3A | same part; no 0.4 V loss or heat at 4–6 A | datasheet read |
| Charge limit | Vishay AC10 3.3 Ω 10 W (straight leads, from Mouser Canada; out of stock 2026-12-01, so the first boards take a generic 3 Ω 10 W cement resistor, see Status) + Schurter UMT 250 1.6 A time-lag fuse | about 1 A into a flat battery; the fuse covers a reversed or dead-short battery | datasheets read |
| Fuses | ATO/ATC blade fuses in Keystone 3557-2 holders (changed from 3560 on 2026-11-14) | user-replaceable, 30 A, −50 to 145 °C, about C$1.92 against C$4.16 | datasheet read |
| 5 V inductor | Bourns SRP6540-8R2M | 8.2 µH, 5 A saturation | datasheet read |
| 5 V rail and low-voltage cutoff | TI LMR33630 | 36 V in, precision enable sets the cutoff, power-good drives the 12 V switch | datasheet read |
| Surge clamp | SMCJ18CA, bought as Diodes Inc. SMCJ18CA-13-F, DigiKey SMCJ18CA-FDICT-ND (the automotive SMCJ18CAQ-13-F first planned has the same footprint; bidirectional, 18 V stand-off, 29.2 V clamp) | keeps the rail under the 36 V parts; a jump start or load dump blows the fuse (owner's decision) | datasheet read |
| 12 V output switch | Diodes DMP4015SK3 (−40 V, 11 mΩ) with a 7.5 A fuse | simplest switch that follows the 5 V rail's power-good | datasheet read |
| Power-control small parts | BSS84, 2N7002 ×2, BAT46W | hold switch, gate drivers, ignition diode | datasheets read |
| USB-A port | D+ tied to D− (dedicated-charger signature); TPS2514A removed 2026-11-14 | the loads are a Pi, router or camera, not phones | no part |
| Controller | Seeed XIAO ESP32-C6, socketed 2×7 | carried over from v2; −40 to 85 °C | pin map read; socket footprint to choose at layout |
| Current monitors | TI INA226 ×2 with 5 mΩ shunts: car input and total load | power in and out; battery current by difference; ESPHome native. Sourced from LCSC with the assembly order (owner's decision), two only | datasheet read |
| Temperature | DS18B20 probe on the battery, 3-way screw terminal | −55 to 125 °C, ±2 °C over the full range; ESPHome native | datasheet read |
| Status LEDs | red and green 0603 LEDs, 1 kΩ each, on D9 and D10 (replaced the SK6812 on 2026-11-14) | fab stock parts with no feeder fee; no 3.3 V-data-into-5 V-LED question at −40 °C | parts in the LCSC table |
| Barrel jack | Same Sky PJ-063AH (8 A, 2.0 mm pin, for 5.5 × 2.1 mm plugs) | carried over | rated only to −25 °C; accepted by the owner |

The ideal-diode FETs are CSD18543Q3A rather than the CSD18540Q5B of the v2 design (about C$5 each); the smaller part does the job at 7 A. It is US$1.15 at JLCPCB (2026-11-14).

Considered and not chosen:
- **BQ25751 charger:** proper three-stage charging with cold compensation and mains-adapter input, at about C$25–30 per board with its FETs and inductor. Dropped by the owner's decision; the cost is undercharging in deep cold.
- **eFuse for the 12 V output:** adds an electronic current limit, but the ones I know are rated near 23 V, below the surge clamp level. Revisit if the fuse-only protection proves a nuisance.
- **Hardware timer instead of the ESP32:** cheaper, but fixed and with no reporting.

## Price checkpoint, batch of 5 (2026-11-14, second pass)

This replaces the 2026-11-13 checkpoint, which priced a batch of 12 from DigiKey and Mouser snapshots at about C$85–95 per board (it is in git history).

Basis: per board, at a batch of 5, in CAD at 1.39 CAD/USD, excluding battery, enclosure, wiring, tax, duty and brokerage. The fab-fitted and LCSC parts are priced from the JLCPCB and LCSC APIs, read live on 2026-11-14 (USD, at the quantity for 5 boards; the LCSC line includes LCSC's minimum quantities). JLCPCB fees are from its assembly price page (updated 2026-10-22, re-read 2026-11-14). DigiKey Canada lines were read live on 2026-11-14. The AC10 line is from aggregator listings of the Mouser part (Mouser blocks automated reads). "est." marks a line with no price found.

| Item | Per board (C$) | Source |
|---|---|---|
| Fab-fitted parts (4 E IC types, plus every Basic and Preferred Extended part) | 13.98 | JLCPCB library, live (LMR33630 up from US$0.53 to 0.63) |
| JLCPCB Economic PCBA fees: setup US$8.18, stencil US$1.53, 4 feeder fees × US$3.07, placement check US$0.45, about 900 joints × US$0.0016; US$23.88 per order | 6.64 | JLCPCB price page, re-read 2026-11-14 (unchanged) |
| PCB, 5 × 2-layer 1 oz ≤ 100 × 100 mm, and shipping to Canada | 5.56–8.34 | est.: board US$2–5, shipping US$15–25 (economy to DHL) |
| Hand-soldered SMT from LCSC (DMP4015, SMCJ18CA, SRP6540, shunts ×2, BZT52C12 ×2, BAT46W ×2, green LED, 887 k, 102 k, 24.9 k), with LCSC minimum quantities | 5.63 | LCSC, live (DMP4015 and SRP6540 up about 20 %) |
| Keystone 3557-2 ×3 | 4.70 | DigiKey Canada, live (C$1.566 at 10+) |
| Seeed XIAO ESP32-C6 | 8.52 | DigiKey Canada, live |
| Vishay AC10 3.3 Ω | 4.14 | US$2.98 at 1–9, aggregator listings of the Mouser part; Mouser shipping not included |
| Schurter UMT 250 1.6 A | 2.36 | DigiKey Canada, live (C$2.356 at 5+) |
| PJ-063AH | 2.42 | DigiKey Canada, live |
| Phoenix MKDS 1,5 terminals: 2-way ×2, 3-way ×1 | 2.11 | LCSC, live (DigiKey Canada would be 5.98) |
| Würth USB-A | 1.49 | DigiKey Canada, live |
| 1×7 headers ×2 | 0.40 | LCSC, live (HCTL PM254-1-07-Z-8.5) |
| DS18B20 probe | 2.69 | Universal Solder, 3–9 price (any source) |
| Blade fuses ×3 | 1.95 | DigiKey Canada reference price (any source) |
| LCSC minimum-quantity extras and the LCSC share of shipping | about 3 | est. |
| **Total** | **about 66–68** | target ≤ 110 |

Result: about C$66–68 per board before tax (second pass, 2026-11-14), against C$85–95 for the batch-of-12 checkpoint. The PCB and shipping line was not re-quoted. The fixed costs (fab fees, board and shipping) are about C$12–15 of that. Expect GST/HST on the imports, and DHL brokerage if Express is chosen.

Where the saving came from:
- Fuse holders, from the 3560 to the 3557-2: about C$6.70.
- Fab-fitted and LCSC parts at JLCPCB prices instead of DigiKey snapshots. For example, the LMR33630 is US$0.53 against C$4.50, and the INA226 US$0.56.
- TPS2514A and the SK6812 network removed: about C$1.50, plus two part types.
- Hand-soldering eleven E part types instead of paying their feeder fees: about C$9.40 per board. Paying them instead puts the total at about C$75–80.

Footprint and stock points this created (all in `netlist.md`, LCSC part table):
- The Schurter UMT 250 is out of stock at LCSC; buy it from DigiKey Canada.
- (Superseded 2026-12-01: the AC10 is out of stock at Mouser too; a 3 Ω generic cement resistor is used, see Status.) The Vishay AC10 is out of stock at LCSC, and DigiKey Canada lists it only at 3,000 minimum; buy the straight-lead AC10000003308JAB00 from Mouser Canada and bend the leads to 52 mm. Mouser Canada ships free only over C$100 (not confirmed), so a five-resistor order likely pays shipping.
- The Keystone 3557-2 has none at LCSC; buy it from DigiKey Canada.
- The Phoenix terminals and the XIAO headers come from LCSC with the JLCPCB order (moved from DigiKey on 2026-11-14).
- Low stock at LCSC (2026-11-14): SRP6540-8R2M 58 and SMCJ18CA-13-F 62, against 5 needed. Order early; the inductor's fallback is DigiKey Canada (C$1.84).
- Blade fuses and the DS18B20 probe are common parts from any source (Amazon, AliExpress, a car-parts store).
- The SRP6540-8R2M is C2041807; the Flux part's C1329351 is the 4.7 µH value.

Options looked at and not taken:
- The MX74700T (Maxinmicro) for the LM74700-Q1, at US$0.41 against US$2.46: not a drop-in, since its quiescent current is 300 µA against 80 µA, which would roughly triple the standby drain.
- Replacing 887 k / 102 k / 24.9 k with Basic values: the low-voltage cutoff and the 5 V setpoint would move by more than 0.5 %. Hand-soldering three 0603 resistors is cheaper than the error.
- An SMD fuse for F_IN, F_BAT and F_OUT: the 3557-2 is already cheap and keeps the fuses user-replaceable.

## Status (2026-12-01)

- Requirements, architecture and part choices: v3.1 (cost trim for a batch of 5).
- Schematic: moved to KiCad 10 on 2026-11-14 (`kicad/`), generated from `netlist.md`, ERC clean, every pin checked. The Flux capture is archived; comparing it net by net found Q_OR2's gate unwired there.
- Board: 100 × 70 mm outline, 4 × M3, every part placed; first routing pass done on 2026-11-14 (power pours by `kicad/gen/route_pcb.py`, signal nets by Freerouting; DRC clean, 0 unconnected). Silkscreen pass the same day (`kicad/gen/silk_pcb.py`: reference labels 0.8 mm, 35 labels: polarity, fuse and output ratings, test-point nets). Review on 2026-11-14 found three routing fixes (GND plane pinched on the way to J_CAR pin 2 by the `TEMP_DQ` track, one GND via at D_TVS, few GND vias at the buck capacitors; `kicad/README.md`), and the `Power` net class not applied (fixed in the project file). The three fixes were made the same day (0.8.1: `TEMP_DQ` onto the top layer near J_TEMP, 5 vias at D_TVS, more GND vias at the buck capacitors), and the four parts without 3D models got them. Thermal vias under Q_OR1, Q_OR2 and Q_OUT and three fiducials were added in 0.8.2. First placed from `blocks/04-placement-gen.py` at 100 × 80 mm, then re-placed by `kicad/gen/place_pcb.py` on 2026-11-14 so the parts are spread out and every silkscreen label is readable. The owner lays it out in KiCad on the laptop.
- Price checkpoint: about C$66–68 per board at a batch of 5 (second pass 2026-11-14, table above).
- JLCPCB order placed 2026-11-14 (v0.9.0 files from `kicad/gen/fab_jlc.py`): 5 boards, Economic PCBA, all 23 BOM lines matched. Quote before shipping C$112.63 (C$22.53 per board): PCB C$5.70; fitted parts C$72.12; setup C$11.73, stencil C$2.21, Extended fees C$17.60 (the 4 E types; the 3 PE parts free), SMT C$1.97, nitrogen reflow C$1.30. The first quote came out as Standard PCBA (C$178.46) because the surface finish chosen was outside Economic's list; JLCPCB's message only said the specs did not fit Economic. Express shipping was quoted at C$44.24. With that, the build is about C$72–76 per board, against the C$110 target.
- Boards received 2026-11-24 (owner's photo of one board, `pcb.jpg`): all 52 fab-fitted parts are present and the hand-soldered sites are bare, as planned. The silkscreen is readable, including the 0.8 mm reference labels. The finish is HASL; the tab pad of Q_OUT has solder humped around its open thermal vias. The photo is too coarse to read the pin-1 marks on U_OR1, U_OR2, Q_OR1, Q_OR2, U_MON_IN, U_MON_OUT and U_5V, and `ROT_OFFSET` in `fab_jlc.py` was never filled in from JLCPCB's preview, so check those marks under a loupe before power-up, and check D_5V and D_RED with a meter's diode test (cathode is pad 1, on the left as the board reads).
- Hand-soldered parts ordered 2026-11-30 from DigiKey Canada: C$167.25, plus GST C$8.36, C$175.61 in all, with no shipping charge. The SMT parts first planned for LCSC came in the same order. Five lines are different parts of the same kind: Bourns CRF2512 shunts, onsemi MMSZ5242B Zeners, MCC BAT46W, a Kingbright green LED and Yageo resistors. Each was checked against its datasheet and the board's pads (`netlist.md`, DigiKey table). Spares were bought where a part is likely to fail or is hard to hand-solder: 5 each of Q_OUT, D_TVS and F_CHG, 5 of each SOD-123 diode type, and a sixth XIAO for the bench (two 3-packs; the single board was out of stock). Not ordered: the terminal blocks and XIAO headers (the owner's stock; check the terminals are rated to −40 °C), R_CHG (Mouser), the blade fuses and the DS18B20 probes.
- R_CHG (2026-12-01): the AC10 is out of stock at Mouser and the other distributors checked, so the owner ordered a generic 10 W 3 Ω cement resistor (DKARDU, 20 pcs, Amazon, about $18, due 2026-12-10; 50 mm body, fitted with wire links). The 3 Ω value and its charge-current numbers are in `netlist.md`, after the Mouser table. Until it is fitted the boards work but the battery does not charge: test without a battery or with one charged on a bench charger.
- First board assembled (2026-12-01, owner): every component soldered except R_CHG, which waits for the stand-in. Hand-soldering notes: the board is 2-layer 1 oz with large GND and power pours, so the big through-hole pads and the Q_OUT tab sink heat; a 2–3 mm chisel tip, flux paste on the pad, a bottom preheat or hot air for Q_OUT and D_TVS, and 350–380 °C (lead-free) work better than a thin tip at a higher setting. Not recorded yet: the pin-1 check of U_OR1, U_OR2, Q_OR1, Q_OR2, U_MON_IN, U_MON_OUT and U_5V, the polarity check of D_5V and D_RED, whether the footprints fit the parts in hand (`kicad/README.md`, "To check on the laptop"), and any rework.
- Before first power-up, with no battery and no car feed: D_TVS should read OL both ways in a meter's diode test (a bidirectional part has no polarity; a short means it failed or is bridged, a one-way reading means an SMCJ18A without the C was fitted), and `VIN_CAR` to `GND`, `SYS` to `GND` and `VBAT` to `GND` should show no short (the capacitors make a resistance reading creep up; that is normal). The clamp itself (breakdown 20.0–22.1 V, 1 mA) can be checked off the board with a bench supply at 30 V through 10 kΩ.
- **Do not short or bypass R_CHG.** It is the only charge-current limit, not a surge part: with it shorted a battery at 11 V on a 14 V feed sees a few milliohms and F_CHG opens (or an unlimited adapter pushes tens of amps). A current-limited bench supply set to about 14.0 V and 1 A can stand in for it; the board is not for mains adapters (`requirements.md`).
- First test on USB only (2026-12-01): fuses fitted, R_CHG open, no car feed, no battery; the XIAO powered from its USB-C cable. Bench firmware `firmware/bench.yaml` (ESPHome 2026.11.1, venv `.venv/`) ran clean, 13 PASS, 0 FAIL: all nine XIAO signal pins drive and read back (no shorts or bridges); LED_G and LED_R light (owner, by eye); R_SDA, R_SCL and R_DQ are fitted (the I2C bus works with the internal pull-ups off; `TEMP_DQ` reads high against the internal pull-down); U_MON_IN answers at 0x40 and U_MON_OUT at 0x41, both with TI's IDs (0x5449, die 0x2260), so their pin 1, supply and address straps are right; a three-wire DS18B20 probe on J_TEMP (black `GND` pin 1, white `TEMP_DQ` pin 2, red `3V3` pin 3) is found (ROM 0x1100000961D6A028) and reads 22.7 °C against the ESP32's 23.5 °C. `VCAR_SENSE`, `VBAT_SENSE`, `SYS` and `LOAD` all read 0 V, as they should. Not covered without power: U_5V, U_OR1, U_OR2, Q_OUT, the hold-up, and whether `HOLD` glitches high at boot (needs a scope; it happens before the firmware runs).
- Network baseline (2026-12-01, owner's office: noisy, with monitors and other gear between the board and the access point; antenna raised and the U.FL plug re-seated). `firmware/rftest.yaml` (and `rftest_ble.yaml`), run by `rf_matrix.sh`: 15 configurations of 2 min each. Each run logged RSSI once a second, MQTT delivery to 192.168.1.40, and ping at 5 Hz from the server; results in `firmware/rf-results/2026-12-01-office.jsonl`, table from `rf_summary.py`. The home network is a mesh with three Darke_Net access points (channels 1, 6 and 11); every run but one joined the same one (channel 11). The repeat of the first run at the end read 1.6 dB lower, which is the drift to allow for. Findings: (1) the XIAO's built-in antenna beats the 3 dBi antenna on its U.FL by 9–10 dB in every mode (−66 against −75 dBm mean, same access point). The U.FL antenna, its cable or its band is suspect, so try another before relying on one in the case. (2) Power save off (`NONE`) gives a ping of about 6 ms against about 106 ms for light (ESPHome's default) or high, at the same RSSI and with no losses. (3) Transmit power: 14 dBm is as good as 20; at 8.5 dBm 9 % of pings were lost and MQTT stalled for up to 4.3 s, and on the U.FL antenna it never joined. The uplink is the weak direction, so keep 20 dBm. (4) Bluetooth LE scanning alongside Wi-Fi (10 % and 100 % scan duty; 2 and 23 adverts/s heard) left RSSI, MQTT delivery and ping loss unchanged, but doubled the time from boot to Wi-Fi (4.4 s to about 10 s). ESP-IDF accepted power save `NONE` together with Bluetooth (ping 19 ms). The traffic was light (one message a second), so heavy Wi-Fi traffic during scanning is still untested. The bench firmware now uses the built-in antenna, power save `NONE` and 20 dBm, and passes 15/15 at −67 dBm. Owner's decision (2026-12-01): use the XIAO's built-in antenna and drop the external U.FL antenna. If it reaches the access point through this office, it will reach one inside the car, where the access point and the board share the cabin. Keep the board out of metal (the 3D-printed case is plastic) and check RSSI once it is mounted.
- First power-up on a battery (2026-12-01): an old 12 Ah SLA on J_SLA, R_CHG still out, no car feed, the XIAO also on USB-C, running the first product firmware (`firmware/powerpack.yaml`, LED codes in `led_status.md`). U_OR2 feeds `SYS`; SYS read 13.25 V and `VBAT_SENSE` 13.21 V (the owner's meter read about 10 % low on a weak meter battery). The 5 V rail started and carried a phone (0.53 A, see "Next board revision" item 4), a Raspberry Pi (about 0.4 A, to 0.86 A peaks, at 5 V) and a Pi plus a second USB load (0.72 A); U_MON_OUT's power reading agreed with the owner's inline meter. 12 V LEDs on J_12V drew 1.6 A (20 W). The battery sagged about 0.6–0.8 V under that load (roughly 0.4–0.7 Ω in the battery and leads, against about 0.02–0.03 Ω for a healthy 12 Ah), so the soft cutoff tripped twice within a minute: at 11.80 V (11.9 V step, 1.51 Wh) and, after the owner lowered the warm step to 11.65 V for 5 s, at 11.61 V (0.20 Wh). Both times Y2 came first, then the shutdown report, G4 and `HOLD` released; the LEDs went dark and the battery recovered to about 12.47 V. Log: `firmware/bench-results/2026-12-01-burnin.csv` (`log_mqtt.py`). A second, freshly charged battery is next for the heavy-load test.
- Next: the heavy-load run on the charged battery; power-up from a bench supply on J_CAR (13–14 V, limited to about 0.5 A, no battery); fit R_CHG when it arrives (2026-12-10); ADC calibration of `VCAR_SENSE` and `VBAT_SENSE`; the bench plan below. The firmware's start-up fix (the soft cutoff waits for the first probe reading) is in git but not yet flashed.

## Next board revision

Changes to carry into the next PCB spin. Rev 1 is built as ordered.

1. **GPS header** (owner's request 2026-12-01). The XIAO now does all of carNet's work: GPS, the keys-left tag scan and OBD over Bluetooth, so carNet's separate ESP32-S3 is dropped (owner's decision 2026-12-01). Expose the XIAO's free UART as a header for a GPS module: D7 (GPIO17, RX: GPS TX in), D6 (GPIO16, TX: optional, for configuring the module), `3V3` and `GND`. Use a connector rated −40 °C, like J_TEMP (the Phoenix MKDS 1,5 family; not JST-XH, which is −25 °C). On rev 1 the module's wires are soldered onto the XIAO socket pins.
2. **No more tiny hand-soldered parts** (owner, 2026-12-01). D_GRN (0603) and the three exact-value 0603 resistors (R_EN1 887 kΩ, R_EN2 102 kΩ, R_FBB 24.9 kΩ) were the hardest parts to hand-solder on rev 1; the larger hand-soldered parts were fine. Next spin, every 0603 part goes on JLCPCB's Basic or Preferred Extended list, so JLCPCB fits it with no feeder fee. An extra resistor in series or parallel is fine if it means no hand soldering, and "close enough" values are fine where the tolerance allows:
   - **R_FBB:** 24 kΩ + 1 kΩ in series = 25 kΩ gives 1.0 V × (1 + 100/25) = 5.00 V **[calc]**. 1 kΩ is Basic (C21190); 24 kΩ was noted as Basic on 2026-11-14 (LCSC number to look up **[TBC]**).
   - **R_EN1 / R_EN2:** keep the ratio at 8.70 (±0.5 %), with the total near 1 MΩ. With R_EN2 = 100 kΩ (Basic, C25803), R_EN1 needs about 870 kΩ. The values already Basic in this BOM (1, 4.7, 47, 100, 470 kΩ, 1 MΩ; 560 kΩ PE) do not reach that with two parts per leg. Look through JLCPCB's full Basic list at the next order: for example 820 kΩ + 47 kΩ = 867 kΩ over 100 kΩ gives on at 11.90 V and off at 10.94 V **[calc]**, against 11.94 V and 10.97 V now. That's well inside the VEN-H spread (11.43–12.44 V), if 820 kΩ is Basic **[TBC]**.
   - **D_GRN:** any colour JLCPCB fits as Basic (owner, 2026-12-01: red is fine too). Keep it to a red, orange, yellow or green LED, with a forward voltage of about 2 V: from a 3.3 V pin through 1 kΩ, a blue or white LED (about 2.9–3.2 V) would get only 0.1–0.4 mA. The KENTO 0603 green or yellow LED on the Basic list is the first choice **[TBC: check Basic status]**. A second red LED (C2286, already Basic) also works, though it is told apart from D_RED only by position.
3. **R_CHG footprint** (2026-12-01). The AC10 footprint is 44 mm long on a 52 mm pitch, and the AC10 is hard to get. Draw one for a 48–50 mm cement body (the Yageo SQP10 / generic 10 W size, 9.5 × 9 mm, 0.8 mm leads) with room for the lead bend, such as a 56–58 mm pitch, so the common part fits without wire links.
4. **USB-A charge rate** (owner's request 2026-12-01). On the first battery test a phone on J_USBA drew only 0.53 A (owner's inline meter; U_MON_OUT read 0.215 A in at 13.0 V, 2.80 W, about 95 % of the 2.65 W out). The port and the 5 V rail are good for 2 A; the phone sets its own draw from the D+/D− signature, and rev 1 has only the BC1.2 dedicated-charger short (D+ tied to D−, `USB_D`). That gets most Android phones full rate, but Apple devices limit themselves to about 0.5–1 A without Apple's divider voltages (`architecture.md`, "Rails"). Which phone it was, and its state of charge, are **[TBC]**: confirm with an Android phone below 80 % before choosing. Options:
   - **A charger-ID IC again:** the TPS2514A that v3.1 removed (`netlist.md` module 4; v2 design at tag `v0.2.1`). It watches the data lines and switches between the divider modes (D+/D− at 2.0/2.7 V, 2.7/2.0 V, 2.7/2.7 V), a 1.2 V mode (some tablets) and the BC1.2 short **[DS TPS2514A, Table 1 and §8.3]**, so Apple and Android devices both see a signature they charge at full rate from. One small part; check its JLCPCB Basic or Preferred status, per item 2.
   - **Apple divider resistors** on D+ and D− (about 2.0 V and 2.7 V for 2.1 A) instead of the short: four resistors, but some Android phones then drop to slow charging.
   - **Keep the short** if the units' phones are Android.

## Next steps

From 2026-11-14 the work is in KiCad (`kicad/README.md`): hand finishing by the owner on the laptop, then DRC and the JLCPCB files (Gerbers, BOM and pick-and-place filtered on the `Fit` field) generated here with `kicad-cli`. The Flux steps below are history.

### Flux steps (history)

1. ~~v3.1 schematic edits~~ done and checked 2026-11-14. Leftovers: delete the six empty net labels.
2. **Part properties:** package, MPN and LCSC number from the LCSC part table, by hand or with the properties-only agent draft (part B; about 1 credit; send only on the owner's go).
3. **Footprints** (part C): the 3557-2 holders, F_CHG, J_TEMP and the screw terminals, the BSS84 pin check, the XIAO socket, R_CHG.
4. **Board outline and mounting holes** (owner, by hand): ≤ 100 × 100 mm, 2 layers, 1 oz, 4 × M3. Size it to the case.
5. **Placement:** agent message 1 in `blocks/03-layout-brief.md` (one objective; verify with `get_layout` and the layout image; refine by hand).
6. **Routing**, then **DRC**, then the **manufacturing export** for JLCPCB: one message each, never chained.
7. In parallel: ESPHome configuration (hold-up timer, soft cutoff with cold steps, INA226 ×2, DS18B20, two LEDs) and the bench plan below.

## Open items

1. Results of the checks on the first assembled board (pin-1 marks, D_5V and D_RED polarity, footprints against the parts in hand, the 3557-2 pad pairing), to be recorded here and in `kicad/README.md`.
2. The price checkpoint still rests on the JLCPCB quote (C$112.63 before shipping, express shipping quoted at C$44.24). Record the invoice, tax and duty when known; the DigiKey order (C$175.61 with GST) and the R_CHG stand-in (about $18 for 20) are actual.
3. CJ 2N7002 temperature rating; the effective capacitance of the 1206 X5R parts on the buck (`netlist.md`).
4. GPIO19 glitch at boot (bench); ESP32-C6 tolerance for the sense dividers' injected current.
5. ESPHome: a "last gasp" report before releasing `HOLD` (no LiPo backup; owner's decision 2026-11-14); the hold-up timer as an adjustable, stored setting (0 = no timeout, otherwise 1 min or more); the soft-cutoff voltages per temperature (`architecture.md`, power control); Wi-Fi/MQTT (as carNet does) or BLE. ESPHome's BLE server support needs checking before relying on it.
6. Confirm the barrel plugs in use are 5.5 × 2.1 mm; battery size per unit; each car's running feed voltage.

## Working method with KiCad (from 2026-11-14)

The owner found Flux's layout cumbersome, so capture moved to KiCad 10 before layout started. `netlist.md` stays the source: `kicad/gen/gen_sch.py` writes the schematic from it and `kicad/gen/check_sch.py` proves it pin by pin, at no cost and in seconds. The owner owns the board and lays it out in the KiCad GUI on the laptop; this box (headless) runs DRC, renders and the fab exports with `kicad-cli`. Git carries the files both ways. Details in `kicad/README.md`.

## Working method with Flux (history)

**Principle:** research here, capture there, check with the free reads.

How the v3 schematic was captured, and what it cost:
- The owner wired the schematic by hand in the Flux editor from `netlist.md`, one module at a time. Wiring by hand costs no credits. After each module the result was read back with `get_nets` and compared with the table; the errors found that way were three shifted XIAO pins, a monitor wired as a copy of the other, one mislabelled net, and a ground net that lost about 40 pins during an edit.
- The Flux agent was used only to reset the project and to place parts, unwired: 3.8 credits for the reset and three place-only runs (80 parts). One further credit went on restoring a part deleted by accident.
- By comparison, the two v2 runs that asked the agent to place and wire a block cost 8.7 credits and wired nothing.

What worked with the agent:
- Place-only messages with the exact library link or part UID for each designator, values included, and "set no other properties".
- One edit for the whole batch; "if an edit fails, do not retry: stop and report".
- Watching the run and sending a stop message when it begins retrying a failed edit.

What to avoid:
- Asking it to wire, research, write part notes or run the electrical check.
- Relying on undo in the editor: a deleted part does not come back with its wires.
- Library entries that would not place (`lcsc/csd18543q3a`) or that mislabel pins (the XIAO "SMD Version" entry carries ESP32-C3 GPIO numbers).

Order of work from here: tidy the capture differences, the price checkpoint, then layout (placement, then routing, then manufacturing files). Never chain capture, layout and export in one agent message.

## Verification

- After any edit to the schematic: `get_components`, `get_nets`, `get_bom` (free) compared against `netlist.md`. Done for the whole schematic on 2026-11-13.
- Before layout: Flux's electrical check clean, and the capture differences settled.
- Bench, before it goes in the car:
  - reverse polarity on the car input and on the battery connector;
  - no current back into the car input with the battery connected;
  - ignition-off handover with a 5 A load on the 12 V output;
  - low-voltage cutoff near 11.0 V and restart only when the car feed returns, with the ESP32 removed and with it fitted;
  - hold-up timer expiry switching everything off;
  - charge current into a battery at 11 V, and F_CHG opening on a 9 V supply standing in for a failed battery;
  - standby drain with everything off;
  - the soft cutoff stepping up with a cold battery (DS18B20 in a freezer);
  - `VCAR_SENSE` with the ignition off and the board at 85 °C (D_IGN leakage);
  - each car's feed voltage with the engine running, before relying on it to charge.
