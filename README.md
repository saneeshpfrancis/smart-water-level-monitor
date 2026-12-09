# Smart Water Level Monitor (PCB V1.0)

A low-power, 6-level water tank monitor on an 80 × 50 mm two-layer PCB. It runs from a 12 V DC adapter or a 9 V battery. A TPL5110 nano-power timer wakes the system on an interval, or on a button press, so standby current stays in the low-µA range. An ATmega328P reads six electrodes and shows the level on six LEDs and a buzzer, then tells the timer to cut power again.

> **Status: design-review release, not fabrication-ready.** Read [Known issues](#known-issues) before ordering boards.

## Features
- Three modes from one 3-position switch: **CONT** (always on), **MANUAL** (press to read), **INTERVAL** (wakes every ~10 min)
- High-side P-MOSFET power gating driven by the TPL5110 (active-low DRV)
- Always-on 3.3 V rail (TPS62177) and switched 5 V rail (TPS62175)
- Adapter and battery OR-ing with reverse-polarity blocking, PTC fuse and TVS protection
- AC (charge-balanced) electrode excitation, so there is no standing DC across the probes
- 6 level LEDs (ULN2003 driver), active buzzer, AVR ISP header
- Sensor connector is an RJ45 jack used as a plain 8-pin connector. **It is not Ethernet.**

## Repository layout
| Path | Contents |
|------|----------|
| `kicad/` | KiCad 7 project (unzip `SmartWaterMonitor_KiCad_project.zip` here): schematic, PCB, project footprint/symbol libraries |
| `gerber/` | Gerbers, Excellon drill file, drill map, and a ready-to-upload zip |
| `assembly/` | `BOM.csv`, `BOM_JLC_template.csv`, `CPL.csv` (pick-and-place) |
| `docs/` | `Design_Report.md`, `Schematic.pdf`, `PCB_layers.pdf`, `Assembly_top.pdf`, `PCB_preview.png`, `netlist.xml` |
| `firmware/` | `main.c` (avr-gcc, no Arduino core) and compiled `main.hex` |

## Board summary
| Item | Value |
|------|-------|
| Size / layers | 80 × 50 mm, 2 layers, FR4, 1.6 mm |
| Tracks / clearance | 0.25 mm default, 0.20 mm clearance (0.20 mm tracks near the two WSON converters), 0.5 mm on adapter/battery power |
| Vias | 0.6 mm pad / 0.3 mm drill |
| Mounting | four 3.2 mm non-plated holes |
| Inputs | 5.5 × 2.1 mm DC jack (12 V), 9 V battery solder pads |
| Design source | Circuit data in `circuit_definition.py` inside the project zip generates both the schematic and the PCB netlist |

## Firmware
```bash
cd firmware
avr-gcc -mmcu=atmega328p -Os -Wall -Wextra -DF_CPU=8000000UL main.c -o main.elf
avr-objcopy -O ihex -R .eeprom main.elf main.hex

# fuses: 8 MHz internal RC, no CKDIV8, BOD 2.7 V, SPI enabled
avrdude -c usbasp -p m328p -U lfuse:w:0xE2:m -U hfuse:w:0xD9:m -U efuse:w:0xFD:m -U flash:w:main.hex
```
Program with the mode switch in **CONT** and the board powered normally. Do not power the board from the programmer.

## Sensor connector (RJ45, sensor only)
| Pin | Signal |
|-----|--------|
| 1–6 | Level electrodes 1 (lowest) to 6 (highest) |
| 7, 8 | Common electrode |
| Shield | GND |

Confirm pin order with a continuity test before wiring cables.

## Known issues
1. **One connection is unrouted:** U3 (TPS62175) pin 8 SLEEP needs to be connected to 5 V. Hand-route it in KiCad.
2. **The mode switch footprint is a placeholder** for the C&K JS203011SCQN. Replace it with the land pattern from the datasheet before ordering PCBs.
3. **ERC has not been run** (KiCad 7.0.11's command line has no ERC). Run it in the KiCad GUI and re-annotate the schematic.
4. **Parts to verify against datasheets:** PTC 1206L025YR voltage rating, Bourns SRN4018-100M saturation current, RJ45 RJHSE-5080 vs the RJHSE5380 footprint, buzzer CMI-1295-85T.
5. **Not bench-tested or simulated.** The standby current of about 5–6 µA is an estimate.
6. `CPL.csv` uses KiCad's raw coordinates and rotations. Check them in your assembler's viewer.
7. The BOM has no supplier part numbers.

KiCad's DRC reports 0 clearance, track-width, via, hole or thermal violations, 1 unconnected item (issue 1) and 26 silkscreen warnings.

## Deviations from the original specification
- Routing rules relaxed from 0.30 / 0.25 mm to 0.25 / 0.20 mm, because the board must be exactly 80 × 50 mm.
- TPS62177 used for the always-on 3.3 V rail instead of the MCP1799 (about 25 µA quiescent current); TPS62175 used for the 5 V rail because the TPS62177 is fixed 3.3 V.
- 6 mm tactile switch (B3F-4000) instead of the B3F-1000.
- The six sensor-node test points were removed to free routing space.

See `docs/Design_Report.md` for the calculations and a suggested bring-up sequence.

## License
Add a license before publishing (for example CERN-OHL-P for hardware and MIT for firmware).
