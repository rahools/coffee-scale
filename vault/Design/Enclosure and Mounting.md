---
tags: [design, mechanical]
status: parked until electronics are finalised
---
# Enclosure and Mounting (3D printed)

Plan: design the enclosure and load cell mount together **after** the electronics are settled. User has a 3D printer.

## Printer and materials
- **Creality Ender 3**: bed about 220 × 220 mm, height about 250 mm **(verify your variant)**. Nozzle size not yet known (assume 0.4 mm).
- **PLA and PETG** both available. Suggestion: PETG for the load-bearing parts (cell clamp, platform) and anything near warm electronics or a hot cup, since PLA softens around 55–60 °C and creeps under steady load. PLA is fine for prototypes and the cosmetic shell. **(verify by testing)**

## Load cell geometry
Source: Joy-it SEN-HX711-05 datasheet ([PDF](https://www.gotronic.fr/pj2-fiche-technique-sen-hx711-05-37591a-2720.pdf)), a 5 kg aluminium bar cell sold with an HX711 board. Your Quartz Components cell looks like the same generic form factor but is not confirmed identical, so **measure your cell with calipers before modelling**.

| Item | Value |
|---|---|
| Bar size | 75 × 12.7 (width) × 14.2 mm (height) |
| Mounting holes | 4 × M4, two at each end |
| Hole position | first hole 5.5 mm from the end, second 15.5 mm further along (so at 5.5 and 21 mm from each end) |
| Hole spacing across | the pairs sit on the centre line, 12.7 mm wide bar |
| Centre slot | a figure-8 cut-out in the middle of the bar that makes it flex |
| Cable | 25 cm, exits from one end |
| Accuracy | ±0.02 % full scale |

Fix one end (2 × M4) to the base and load the other end (2 × M4) via the platform. Sense direction is marked on the cell **(verify, usually an arrow)**.

## Inputs we'll need before starting
- Final board footprints: XIAO ESP32-C6, HX711 module, OLED, TP4056 module, 18650 holder, 2 buttons.
- Calipers measurement of the real load cell (see above).

## Requirements to keep in mind
- **Load path**: one end of the bar fixed to the base on spacers, free end carrying the platform. The platform must never touch the base or the housing, and needs overload stops so a heavy press can't bend the cell.
- Stiff, flat, level platform; printed parts flex and creep, so keep the load path short and thick or use screws into a rigid base. Test creep and drift ([[Core Algorithms]]).
- The cell has M4 mounting holes, so print M4-sized screw bosses or use M4 screws with nuts, and leave clearance under the free end (the spacer must lift the fixed end by a few mm).
- Check M4 screw length: through the cell (14.2 mm) plus spacer, so the screws don't bottom out in the blind holes **(verify)**.
- Drip tray / splash protection over the electronics; keep the HX711 away from the battery heat and radio antenna.
- OLED window at the front, 2 button access, USB-C access to the TP4056 for charging, and a way to remove the cell.
- Reachable battery holder; vent for the charge module.
- Feet with rubber pads; target footprint roughly espresso-scale size (**decide**).
- Print orientation and tolerances (hole sizes, screw bosses).

## Process
1. Measure the real parts.
2. Sketch layout and load path.
3. Parametric CAD (decide tool: Fusion 360 / FreeCAD / OpenSCAD / CadQuery).
4. Print the mount first, test the weighing, then the full enclosure.
