# Status LEDs: codes and patterns

Status key as in `architecture.md`: **[TBC]** still to confirm (here, on the bench with the real battery and car feed).

Three LEDs, three jobs:

| LED | Where | Shows |
|---|---|---|
| Green | D_GRN on `LED_G` (D10, GPIO18), dim | **G**: what the board is doing (one power state at a time) |
| Yellow | the XIAO's own user LED (GPIO15, active low), seen through the case | **Y**: a limit is getting close (cautions; nothing is broken) |
| Red | D_RED on `LED_R` (D9, GPIO20), bright, driven by PWM | **R**: something is broken (faults) |

Each colour shows one code at a time; with several active, the lowest number wins. The three run independently, so one glance gives the power state, the nearest limit and the worst fault. Home Assistant gets every active code in the **Status** text sensor (for example `G1 on the car feed | R3 12 V output off: switched off from Home Assistant`) and what the LEDs show in **LED code** (for example `G2 Y3 R3`).

The code logic is `firmware/powerpack.h` (tested by `firmware/test/test_powerpack.cpp`) and the pins are in `firmware/powerpack.yaml`. Keep the code numbers, patterns and thresholds here in step with `powerpack.h`.

## All dark

The LEDs need the XIAO to have power. All dark means one of:
- the board is off: the normal end of the hold-up, the soft cutoff, or the hardware low-voltage cutoff (10.97 V nominal, which latches until the ignition returns);
- the first second or two after the ignition comes on, before the firmware runs;
- no XIAO in the socket (the outputs then follow the ignition, or run to the cutoff with JP_HOLD closed).

## Start and stop

| Pattern | Meaning |
|---|---|
| All three on for 1 s | Lamp test at every start. A colour that stays dark here is a dead LED |
| Red and green alternate at 2 Hz for 5 s, then dark | **G4** shutting down: the shutdown report has gone out and `HOLD` is about to be released |

## Green: power state

| Code | Green | Meaning |
|---|---|---|
| G0 | dark (after the lamp test) | Starting: no `VCAR_SENSE` reading yet |
| **G1** | **on, with a 100 ms dark wink every 3 s** | **On the car feed (ignition on). The happy path.** The wink shows the firmware is running; a green that is on and never winks means a hung firmware |
| G2 | 150 ms blip every 2 s | On the battery, hold-up timer running |
| G3 | double blip every 2 s | On the battery, no timer (hold-up time set to 0): runs to the soft cutoff |
| G4 | red and green alternating, 2 Hz | Shutting down (timer expired, or the soft cutoff) |
| G5 | dark | Off. Only seen while the XIAO is on its own USB-C cable (bench), since otherwise it loses power |

## Yellow: cautions

| Code | Yellow | Meaning | When |
|---|---|---|---|
| Y1 | fast blink, 4 Hz | Shutdown in under a minute | Hold-up timer < 60 s |
| Y2 | on | Battery low | On the battery: filtered battery voltage within 0.3 V of the soft cutoff for the battery temperature (so a cold battery shows it sooner). On the car feed: `VBAT_SENSE` below 12.0 V for 60 s (deeply discharged, recharging) |
| Y3 | slow blink, 1 Hz | Hold-up timer running out | Hold-up timer < 5 min |
| Y4 | double blip every 2 s | Car feed marginal | Ignition on and `VCAR_SENSE` below 12.7 V for 5 min (the battery is carrying the load: engine off, or alternator economy mode); or the feed above 15.0 V for 10 s |
| Y5 | 150 ms blip every 3 s | No network | Wi-Fi or MQTT not connected for 60 s: no telemetry, and the shutdown report will not reach Home Assistant |

## Red: faults

R1 to R4 flash that many times (200 ms on, 200 ms off) at 25 % brightness, then stay dark for 2 s. R0 is solid at full brightness.

| Code | Red | Meaning | When | What to do |
|---|---|---|---|---|
| **R0** | **solid, full brightness** | **Critical** | Battery below 10.0 V with the ignition on for 10 s (shorted cell: R_CHG runs hot); battery above 60 °C; car feed above 15.5 V for 10 s (the firmware also switches the 12 V output off until the feed is below 15.0 V for 30 s) | Act now. Pull F_BAT for the battery cases; check the car's charging system for the overvoltage |
| R1 | 1 flash | Battery not charging | Ignition on, feed − `VBAT_SENSE` > 0.5 V and charge current below 20 mA for 60 s: F_CHG blown or R_CHG open. Or the battery current below 10 mA for 30 min with the feed above 13 V: battery or F_BAT missing **[TBC: a full AGM's float current through R_CHG may be close to this]** | Check F_CHG, R_CHG, F_BAT and the battery connector |
| R2 | 2 flashes | Temperature | Battery probe missing for 30 s (the soft cutoff then uses the coldest step, 12.4 V); battery above 50 °C; ESP32 above 85 °C | Check the DS18B20 on J_TEMP; move the unit out of the heat |
| R3 | 3 flashes | 12 V output off | Switched off from Home Assistant; or by the firmware: overvoltage (see R0) or overload (output current, as U_MON_OUT reads it, averaging above 4.5 A over about a minute, or above 7.0 A for 5 s) | Switch "12 V output" on again in Home Assistant. An overload switch-off also resets at the next ignition-on |
| R4 | 4 flashes | Internal fault | A current monitor not answering on I2C (U_MON_IN 0x40, U_MON_OUT 0x41) for 10 s; an ADC reading missing; or, on the battery, SYS and `VBAT_SENSE` more than 1 V apart for 60 s (a divider fault, or the ADC calibration) | Run `firmware/bench.yaml` for a per-part report |

## At a glance

| Green | Yellow | Red | Reads as |
|---|---|---|---|
| on, winking | dark | dark | Driving, all good |
| blip | dark | dark | Parked, holding the loads up |
| blip | slow blink | dark | Parked, under 5 min of hold-up left |
| blip | on | dark | Parked, battery low: it will shut down early |
| on, winking | double blip | dark | Driving, but the battery is carrying the load |
| on, winking | dark | 1 flash | Driving, battery not charging: check F_CHG |
| any | any | solid | Critical: pull F_BAT or check the car's charging now |
| red/green alternating | | | Shutting down |

## Thresholds

The firmware values, all in `Config` in `powerpack.h`. The soft-cutoff steps come from `architecture.md` ("Power control"); the others are starting values for the bench **[TBC]**.

| What | Value |
|---|---|
| Ignition on / off | `VCAR_SENSE` above 9.0 V; off after 5 s below (rides through a crank dip) |
| Soft cutoff (on the battery, SYS voltage filtered, 5 s below) | 11.65 V above 0 °C, 12.2 V from 0 to −20 °C, 12.4 V below −20 °C or with no probe (declared missing after 30 s; until the probe's first reading or that, the soft cutoff waits). The warm step and the 5 s were lowered from 11.9 V and 10 s on 2026-12-01 (owner), after an old 12 Ah SLA sagged 0.6 V under a 20 W load and tripped the cutoff early; 11.65 V stays above the hardware cutoff's worst case (11.45 V) |
| Shutdown display before `HOLD` is released | 5 s |
| Battery voltage reading | SYS from U_MON_IN when it reads 5 V or more, else `VBAT_SENSE`. Below 5 V on both there is no battery reading (XIAO on USB), and the soft cutoff does not act |
| Overload switch-off | 4.5 A average (about 1 min), 7.0 A for 5 s, as U_MON_OUT reads it (12 V output plus the 5 V rail's input). The requirement is 3 A continuous and 5 A peak at 12 V plus 2 A of USB |
| Overvoltage switch-off | above 15.5 V for 10 s; back on below 15.0 V for 30 s |

`VCAR_SENSE` and `VBAT_SENSE` are uncalibrated ESP32 ADC readings (`architecture.md`, "Sensing"), and the ADC at 12 dB saturates at about 20 V on these dividers. Calibrate them in ESPHome before relying on Y2 on the car feed, Y4, R0 (battery below 10 V) and R1.

## Shutdown report

When the timer expires or the soft cutoff acts, the firmware publishes a retained MQTT message on `powerpack/shutdown` before releasing `HOLD`:

```
{"reason":"timer","battery_v":12.61,"battery_c":4.5,"wh":3.12,"minutes":30.0}
```

`reason` is `timer` or `low_battery`; `wh` is the energy out since the ignition went off. A hardware cutoff sends nothing, because the XIAO loses power with the 5 V rail.
