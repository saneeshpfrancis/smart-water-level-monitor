# Smart Water Level Monitor V1.0 - PCB design report

**Status: design-review release. NOT fabrication-ready.** See section 1.

## 1. Open items (read first)

| # | Item | Impact | Action |
|---|------|--------|--------|
| 1 | **One connection is unrouted:** U3 (TPS62175) pin 8 SLEEP -> 5V. KiCad DRC reports 1 unconnected item. | If SLEEP floats, the 5 V converter's mode is undefined. | Hand-route in KiCad (push-and-shove) or rotate/move U3 and re-route. I tried the autorouter, a custom grid router, and three U3 rotations; each only moved the open connection elsewhere. |
| 2 | **Mode switch footprint is a placeholder** (`SWM:SW_CK_JS203011SCQN`). I could not confirm the C&K land pattern. | Wrong pads = unusable board. | Replace with the C&K datasheet land pattern. |
| 3 | **ERC was not run.** KiCad 7.0.11's command line has no ERC. All symbol pins are typed "passive", so ERC would only catch connectivity problems. | Unknown | Run ERC in the KiCad GUI. KiCad's netlist export also prints "schematic has annotation errors"; open the schematic and re-annotate. |
| 4 | Parts checked from memory only (not against datasheets): PTC 1206L025YR voltage rating (15 V), Bourns SRN4018-100M saturation current, RJ45 RJHSE-5080 vs footprint RJHSE5380, buzzer CMI-1295-85T / 5 V operating range, AO3401A leakage. | Possible wrong part | Verify before ordering. |
| 5 | No bench test, no simulation. Standby current is an estimate. | - | Measure on first boards. |
| 6 | Pick-and-place (CPL.csv) rotations/origin are KiCad's raw values, not adjusted for the assembler. | Mis-rotated parts | Check in the assembler's viewer. |
| 7 | No supplier part numbers (LCSC etc.) in the BOM - I did not invent any. | - | Fill in. |

## 2. Deviations from the specification

| Spec | What I did | Why |
|------|------------|-----|
| Min track 0.30 mm, clearance 0.25 mm | Default 0.25 mm tracks, 0.20 mm clearance; 0.20 mm tracks on nets that touch the two 0.5 mm-pitch WSON converters (VIN, VSW, 5V, 3V3, SW5, SW33, FB5) | The board must be exactly 80 x 50 mm and would not route at the stricter limits. 0.2 mm is within standard 2-layer PCB-fab capability. |
| Main power tracks 0.8-1.0 mm | 0.5 mm on VOR/ADP/BATP; 0.2 mm on converter nets | Pads on the converters are 0.25 mm wide; load currents are < 0.3 A (0.5 mm carries well over 1 A). Check current on SW5/SW33 (inductor current up to ~1 A peak, short traces). |
| MCP1799 always-on LDO (if specified) | TPS62177 fixed 3.3 V buck | MCP1799 quiescent current is ~25 uA typical; that alone breaks the < 10 uA standby target. |
| TPS62177 for the switched 5 V rail (if specified) | TPS62175 (adjustable), 523k/100k divider -> 4.98 V | TPS62177 is a fixed 3.3 V part. |
| Omron B3F-1000 push button | B3F-4000 (6 mm) | Space. |
| Test points on sensor nodes "where space permits" | Removed (TP8-TP13); test points on VIN, 3V3, 5V, GND, DRV, DONE, VSW remain | They sat in the densest area and blocked routing. |
| Copper pour thermal reliefs | Solid connection to pads | Avoids starved-thermal DRC errors; hand soldering of GND pads is slightly harder. |

## 3. Architecture

* **Always-on 3.3 V:** VIN -> TPS62177 (sleep mode enabled, SLEEP tied low) -> TPL5110 only.
* **Switched domain:** TPL5110 DRV (active low) -> Q2 (P-FET, 3.3 V domain) -> Q3 (N-FET) -> gate divider R9/R10 -> Q1 high-side P-FET (AO3401A) -> VSW -> TPS62175 -> 5 V -> ATmega328P, ULN2003, LEDs, buzzer, sensor interface.
* Gate divider: Vgs = -VIN/2 (about -3 V at 6 V battery, -6 V at 12 V adapter), inside the AO3401A +/-12 V limit.
* **Power input:** adapter and 9 V battery OR-ed with SS14 Schottky diodes (D1, D2), then PTC F1, then TVS D3 (SMAJ15A) on VIN. Both diodes also give reverse-polarity protection. Usable battery floor is about 6 V (5 V + converter dropout + diode drop).
* **Mode switch (DP3T):** pole A common = 3V3: CONT throw -> Q5 gate (forces Q1 on); INTERVAL throw -> TPL5110 EN/ONE_SHOT high; MANUAL throw left open (EN pulled low by R4, one-shot mode). Pole B common = GND: CONT throw -> MCU PB2 (internal pull-up), so the MCU knows it is in CONT mode. Only GND-referenced or gate-only signals touch the switch, so the 6 V DC contact rating is not an issue and nothing back-powers the MCU.
* **Manual start:** the TPL5110 needs VDD applied to DELAY/M_DRV (not ground) for >= 20 ms. C6/R2/R3/Q4 form a high-pass: each press gives one ~120 ms pulse (R3 x C6 = 100 k x 1 uF), so a held button cannot retrigger.
* **DONE:** MCU 5 V output is divided by R5/R6 (10 k / 20 k) to 3.33 V for the TPL5110. With the MCU unpowered, the node is pulled to GND (no back-power path).

## 4. Calculations

* **Timer:** TPL5110 datasheet table gives 57.44 kOhm for 600 s. Used 57.6 kOhm (E96, +0.28 %); about +3 s nominal, and the 1 % resistor tolerance adds roughly +/-12 s.
* **5 V rail:** Vout = 0.8 x (1 + 523k/100k) = 4.98 V. Divider current about 8 uA (only while the switched domain is on).
* **LED current:** (5 - Vf(~2.1) - Vce(sat, 0.2-0.9)) / 1 kOhm = about 2.0-2.6 mA per LED.
* **Standby estimate:** TPS62177 about 4.8 uA typical (datasheet sleep-mode Iq) + TPL5110 about 0.035 uA + FET/TVS leakage (nA range, from typical values, not verified) = about 5-6 uA. Not guaranteed under 10 uA; measure it.
* **Sensor measurement:** AC excitation, charge balanced. Phase A: COM = 5 V, BIAS = 0 V; phase B: COM = 0 V, BIAS = 5 V. Score = A + (1023 - B) in ADC counts (0-2046). For a wet electrode with 50 kOhm water resistance: A = 5 x 470/(4.7 + 50 + 100 + 470) = 3.76 V and B = 1.24 V, score about 1500. Dry (open) gives about 0. Thresholds: wet >= 500, dry < 350 (hysteresis), 2-sample confirmation. Settling: 10 nF with about 82 kOhm source impedance gives tau about 0.8 ms; firmware waits 10 ms per phase.
* **Probe DC:** both drive pins return to high-impedance after each measurement, so no standing DC across the electrodes.

## 5. Interfaces

* **RJ45 (sensor only - not Ethernet):** pins 1-6 = level electrodes 1 (lowest) to 6; pins 7 and 8 = common electrode. Shield to GND. Pin 1 is on the left looking into the jack from the front on this footprint; confirm with a continuity test before wiring cables.
* **ISP header J2 (2x3):** pin 1 MISO, 2 VCC (5 V), 3 SCK, 4 MOSI, 5 RESET, 6 GND. The 5 V rail is behind the power switch, so set the mode switch to CONT and power the board normally; do not power the board from the programmer.
* **Fuses:** `avrdude ... -U lfuse:w:0xE2:m -U hfuse:w:0xD9:m -U efuse:w:0xFD:m` (8 MHz internal, no CKDIV8, BOD 2.7 V, SPI enabled).
* **Firmware behaviour (assumptions, confirm against your requirements):** bar-graph LEDs (LED1..LEDn on for n wet electrodes counted from the bottom), three beeps on entering FULL, two chirps when empty at wake-up, 10 s display window then DONE pulse. CONT mode measures every 250 ms and never sends DONE.

## 6. DRC result (KiCad 7 engine, project rules as above)

* Clearance, track width, via, hole, copper-to-edge, thermal: **0 violations**.
* Unconnected: **1** (item 1 above).
* Silkscreen warnings only (silk over copper/overlap/edge clearance), 26 in total, no effect on copper.
* The DRC rules in the project file are the relaxed ones listed in section 2.

## 7. Suggested bring-up

1. Fix the open items; run ERC and DRC in KiCad.
2. Order boards without the battery connected; check VIN, 3V3, then 5V with the mode switch in CONT.
3. Verify DRV goes low at the timer interval and that DONE ends the pulse.
4. Measure standby current with the switch in INTERVAL and the MCU off.
5. Test the sensor channels with a known resistor (e.g. 50 kOhm) between each electrode and COM before using water.
