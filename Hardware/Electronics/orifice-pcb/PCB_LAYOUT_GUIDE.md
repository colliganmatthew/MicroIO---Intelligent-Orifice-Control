# PCB Layout Guide — Orifice Controller
## Board specification

| Parameter         | Value                        |
|-------------------|------------------------------|
| Dimensions        | 70 × 55 mm (suggested)       |
| Layers            | 2 (F.Cu + B.Cu)              |
| Copper weight     | 1 oz (standard)              |
| Surface finish    | HASL lead-free or ENIG       |
| Solder mask       | Green (or black for aesthetics) |
| Min track width   | 0.2 mm signal / 1.0 mm power |
| Min clearance     | 0.2 mm                       |
| Min drill         | 0.3 mm                       |
| Board outline     | 0.05 mm line on Edge.Cuts layer |
| Mounting holes    | 4× M3 (3.2 mm drill) at corners, 3.5 mm from edges |

---

## Component placement zones

```
┌───────────────────────────────────────────────────┐
│  [J1 BARREL]    [U2 AMS1117]  [D1 D2]            │  ← TOP EDGE
│  (top-left)     (near J1)     (near U2)           │
├───────────────────────────────────────────────────┤
│                                                   │
│         [U1 XIAO ESP32-C3]                        │  ← CENTRE-LEFT
│         (leave USB-C accessible at board edge)    │
│                                                   │
├───────────────────────────────────────────────────┤
│  [J2 BED 8P]    [J3 STEP/DIR]                    │  ← RIGHT SIDE
│  (right edge,   (right edge, below J2)            │
│   right-angle)                                    │
│                                                   │
│  [J4 ENCODER]   [J5 OLED]    [J6 DHT]            │  ← BOTTOM-RIGHT
│  (right edge)   (right edge)  (right edge)         │
│                                                   │
├───────────────────────────────────────────────────┤
│  [SW1 SW2 SW3]           [J7 J8 J9 BTN HDRS]     │  ← BOTTOM EDGE
│  (optional onboard btns) (if using external btns) │
├───────────────────────────────────────────────────┤
│  [LED1 + R10]   [C1 bulk]                         │  ← BOTTOM-LEFT
└───────────────────────────────────────────────────┘
```

**Key placement rules:**
- U1 (XIAO): orient so USB-C port faces **board edge** for accessibility
  without case opening. Place at left-centre.
- J1 (barrel jack): top-left corner, horizontal orientation, barrel pointing
  off board edge or toward edge within 5 mm.
- J2/J3 (BED headers): right edge, right-angle headers pointing toward right.
  Wire loom exits cleanly.
- C1 (100µF THT): place close to U2 Vin. Tallest component — check height
  clearance for enclosure.
- All signal connectors (J4–J9): group at right/bottom edge for cable routing.

---

## Layer strategy

### F.Cu (front copper)
- All SMD components (U2, Cx, Rx, Dx, SWx, LED1)
- Signal routing for GPIO traces
- Ground pour (GND) — leave thermals on all THT pads

### B.Cu (back copper)
- Ground plane (full pour GND)
- Power traces (+5V, +3V3) where F.Cu is congested
- XIAO sits on front, so bottom is mostly clear

### Silkscreen (F.Silkscreen)
- Reference designators for all components
- Connector labels: "ENCODER", "OLED I2C", "DHT", "BED CTRL", "BED STEP/DIR"
- Button labels: "NEXT", "BACK", "CONFIRM"
- Polarity markers on D1, D2, C1, LED1
- Barrel jack polarity: "+  ○  –" near J1
- Warning near GPIO9 header: "⚠ DO NOT PRESS BACK AT POWER-ON"
- Board title, version, date in bottom-left corner

---

## Routing priorities (route in this order)

1. **GND pour last** — route everything else first, then pour B.Cu GND
2. **Power rails first:**
   - VIN_FUSED: 1.0 mm, J1→D1→U2 IN, shortest path
   - +5V: 1.0 mm, U2 OUT→J2 VCC, with C2 bypass tap
   - +3V3: 0.8 mm, U1 3V3→pull-up resistors and sensor connectors
3. **GPIO signal traces:** 0.25 mm minimum, keep short
   - STEP/DIR: short, clean, no vias if possible
   - ENC_A/B: route away from STEP pulses — keep 1 mm clearance
   - I2C_SDA/SCL: route together, 0.25 mm, short loop to J5
   - BTN traces: 0.25 mm, not critical
4. **Boot protection RC (R9/C5):** place R9 as close to J8 as possible,
   C5 as close to U1 D9 as possible. Keep this loop tight.

---

## Critical layout notes

### AMS1117 thermal
SOT-223 tab (pin 2, OUT) must connect to at least 4× thermal vias to B.Cu
GND pour for heat spreading. The AMS1117 can dissipate (Vin−5V)×Iload.
At 12V in, 1A out: (12−5)×1 = 7W — too hot without heatsinking.
**Recommended:** limit input voltage to ≤9V, or add SMD heatsink pad.
At 9V in, 500mA: (9−5)×0.5 = 2W — still warm but SOT-223 manages with copper.
Add copper fill under U2 on F.Cu connected to the tab.

### XIAO USB-C access
XIAO USB-C must be accessible for programming. Orient U1 so USB-C is flush
with or slightly overhanging the board edge. Add a cutout/notch in board
outline if needed.

### Encoder signal integrity
Quadrature signals can be noisy from the stepper driver. Recommendations:
- Add 33pF caps on ENC_A and ENC_B to GND (0402, place at J4)
- Route encoder traces on opposite side from STEP trace
- Use ground pour separation if both on same layer

### GPIO9 strapping
R6 (10kΩ pull-up) and C5 (100nF) must be as close to U1 D9 pin as possible.
R9 (100Ω) is between external button and this node. This RC creates a ~10µs
time constant which is sufficient to hold GPIO9 HIGH during the brief boot
strapping window even if button is pressed slowly.

---

## JLCPCB order settings

| Option              | Selection                           |
|---------------------|-------------------------------------|
| Base material       | FR4                                 |
| Layers              | 2                                   |
| Dimensions          | 70 × 55 mm (adjust to your design) |
| PCB thickness       | 1.6 mm                              |
| PCB colour          | Green / Black                       |
| Silkscreen          | White                               |
| Surface finish      | LeadFree HASL or ENIG (+cost)       |
| Outer copper weight | 1 oz                                |
| Via covering        | Tented                              |
| Board outline tol.  | ±0.2 mm                             |
| Confirm prod file   | No (or Yes if first order)         |

### JLCPCB SMT assembly notes
For SMT assembly, provide:
1. **Gerber files** (zip from KiCad plot dialog, all standard layers)
2. **BOM CSV** — use the provided `BOM.csv`, add/remove DNP items
3. **CPL (Component Placement List)** — export from KiCad:
   File → Fabrication Outputs → Component Placement (.pos file)
   Select "Generate separate files for front and back"

**JLCPCB will NOT assemble:**
- U1 (XIAO — not in their library, hand solder)
- J1 (THT barrel jack — hand solder)
- C1 (THT capacitor — hand solder)
- JP1/JP2/JP3 (solder bridges — PCB-only feature)

Mark all THT parts and U1 as "Do Not Place" in your CPL upload, or use the
JLCPCB web interface to deselect them.

---

## Gerber export checklist (KiCad → File → Plot)

Layer files to export:
- [ ] F.Cu (GTL)
- [ ] B.Cu (GBL)
- [ ] F.Paste (GTP)
- [ ] B.Paste (GBP)
- [ ] F.Silkscreen (GTO)
- [ ] B.Silkscreen (GBO)
- [ ] F.Mask (GTS)
- [ ] B.Mask (GBS)
- [ ] Edge.Cuts (GKO)

Drill files:
- [ ] Drill file (Excellon, merged PTH+NPTH)
- [ ] Drill map (optional)

Plot settings:
- Format: Gerber
- Coordinate format: 4.6 mm
- Use Protel filename extensions: Yes
- Generate gerber job file: Yes
- Subtract soldermask from silkscreen: Yes
- Tent vias: Yes

Zip all files and upload to JLCPCB.

---

## Suggested enclosure

The board fits a standard **Hammond 1591XXSFLBK** (100×75×25mm) or similar.
Add M3 brass inserts to standoffs for repeated assembly/disassembly.
Cut panel openings for:
- Barrel jack J1 (left side)
- XIAO USB-C (left or bottom for programming)
- OLED window (front face) — if OLED is remote via header, no cutout needed
- Button holes × 3 (front face) — 6mm holes for tactile caps
