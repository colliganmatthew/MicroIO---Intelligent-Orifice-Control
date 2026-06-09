# Schematic Drawing Guide — Orifice Controller
## How to use this file

The `.net` netlist defines every connection. Import it into KiCad via
**File → Import → Netlist** or use it as the ground truth while placing symbols.
This guide describes how to lay out the schematic sheet logically.

---

## Recommended sheet layout (A3 landscape)

```
┌──────────────────────────────────────────────────────────────────────┐
│  [POWER BLOCK]      [XIAO MODULE]       [CONNECTORS]                 │
│  J1 → D1 → U2      U1 centre of sheet   J2 J3 (BED) — right side   │
│  C1 C2 C3          with all nets         J4 (encoder)               │
│                    fanning out           J5 (OLED)                   │
│                                          J6 (DHT)                    │
│  [BOOT PROTECTION]                       J7 J8 J9 (buttons)          │
│  R9 C5 (GPIO9 RC)                                                     │
│                                                                      │
│  [PULL-UPS / PULL-DOWNS]     [ONBOARD BUTTONS]   [POWER LED]         │
│  R1..R8 in a column           SW1 SW2 SW3         R10 LED1           │
└──────────────────────────────────────────────────────────────────────┘
```

---

## Block 1 — Power input & regulation

**Symbols needed:**
- `Connector:Conn_01x03_Male` → J1 (barrel jack, or use `Mechanical:MountingHole_Pad`)
- `Diode:1N5819` → D1
- `Regulator_Linear:AMS1117-5.0` → U2
- `Device:C` → C1 (100µF), C2 (10µF), C3 (100nF)
- `Diode:BAT54` → D2
- Power symbols: `PWR_FLAG`, `+VIN`, `+5V`, `+5V_XIAO`, `+3V3`, `GND`

**Wire sequence:**
```
J1 pin1 ──── D1 anode                   [net: VIN_RAW]
              D1 cathode ─┬── U2 IN      [net: VIN_FUSED]
                          ├── C1 +
                          └── C3 pin1

U2 OUT ──────────────────┬── C2 +        [net: +5V]
                         ├── J2 pin3 (BED VCC)
                         └── D2 anode

D2 cathode ─────────────── U1 pin7 (XIAO 5V)   [net: +5V_XIAO]

U1 pin9 (3V3 out) → +3V3 power rail
```

**Note on D2:** The XIAO 5V pin requires a diode when fed from external source
(per Seeed wiki). D2 (BAT54) drops ~0.3V which is fine; XIAO's own LDO
handles the rest. If 5V drop is a concern, use a MOSFET ideal diode instead.

---

## Block 2 — XIAO ESP32-C3 module

**Symbol:** Create a custom symbol or use `Connector:Conn_02x07_Counter_Clockwise`
representing the two 7-pin rows. Label each pin with its GPIO function.

**Left row (top→bottom):** 5V | GND | 3V3 | D6(GPIO21) | D7(GPIO20) | D8(GPIO8) | D9(GPIO9) | D10(GPIO10)
**Right row (top→bottom):** D0(GPIO2) | D1(GPIO3) | D2(GPIO4) | D3(GPIO5) | D4(GPIO6) | D5(GPIO7)

Place PWR symbols for 5V, GND, 3V3. Fan named net labels out from signal pins.

---

## Block 3 — Big Easy Driver interface

**J2 (8-pin control header)** — label pins:
```
1: GND
2: GND
3: +5V
4: BED_SLEEP ←── net label connects to U1 D6
5: BED_RESET_N ←── R1 pull-up to 3V3 (no GPIO)
6: BED_MS3 ←── R4 pull-down to GND
7: BED_MS2 ←── R3 pull-up to 3V3
8: BED_MS1 ←── R2 pull-up to 3V3
```

**J3 (3-pin STEP/DIR):**
```
1: STEP ←── net label → U1 D0
2: DIR  ←── net label → U1 D1
3: GND
```

Add a note box: "Solder jumpers JP1/JP2/JP3 on BED_MS1/MS2/MS3 allow
microstepping override. Default: 1/8 step (MS1=H, MS2=H, MS3=L)"

---

## Block 4 — Encoder

**J4 (4-pin):**
```
1: +3V3
2: ENC_A ←── U1 D2
3: ENC_B ←── U1 D3
4: GND
```

---

## Block 5 — OLED display

**J5 (4-pin):**
```
1: +3V3
2: GND
3: I2C_SDA ←── U1 D4 (GPIO6)
4: I2C_SCL ←── U1 D5 (GPIO7)
```
Add C4 (100nF) from +3V3 to GND near J5.

---

## Block 6 — DHT sensor

**J6 (3-pin):**
```
1: +3V3
2: DHT_DATA ──┬── U1 D7 (GPIO20)
              └── R8 (4k7 pull-up to +3V3)
3: GND
```

---

## Block 7 — Buttons & boot protection

**NEXT (GPIO8):**
```
J7 pin1 ──────── BTN_NEXT
SW1 pin1 ─────── BTN_NEXT
R5 (10k, +3V3) ── BTN_NEXT ──── U1 D8
```

**BACK (GPIO9) — BOOT PIN — needs RC filter:**
```
J8 pin1 ──── BTN_BACK_RAW
SW2 pin1 ─── BTN_BACK_RAW
             BTN_BACK_RAW ──── R9 (100Ω) ──── BTN_BACK
                                               ├── R6 (10k) → +3V3
                                               ├── C5 (100nF) → GND
                                               └── U1 D9 (GPIO9)
```
Add schematic note: "⚠ GPIO9 is BOOT strapping pin. R6+C5 ensure HIGH at power-on.
Do not press BACK button during power-on."

**CONFIRM (GPIO10):**
```
J9 pin1 ──── BTN_CONFIRM
SW3 pin1 ─── BTN_CONFIRM
R7 (10k, +3V3) ─── BTN_CONFIRM ──── U1 D10
```

---

## Block 8 — Power LED

```
+3V3 ──── R10 (1kΩ) ──── LED1 anode
                          LED1 cathode ──── GND
```

---

## Solder jumpers (PCB-side, document on schematic)

| Ref | Function            | Default state |
|-----|---------------------|---------------|
| JP1 | BED MS1 override    | Open (R2 holds HIGH) |
| JP2 | BED MS2 override    | Open (R3 holds HIGH) |
| JP3 | BED MS3 override    | Open (R4 holds LOW)  |

Add a 3-pad solder jumper symbol (common pad + two select pads) for each.
The centre pad connects to the MS line; one outer pad to +3V3, other to GND.

---

## KiCad footprint assignments summary

| Ref   | KiCad Footprint Library Path |
|-------|------------------------------|
| U1    | `Connector_PinHeader_2.54mm:PinHeader_2x07_P2.54mm_Vertical` |
| U2    | `Package_TO_SOT_SMD:SOT-223-3_TabPin2` |
| J1    | `Connector_BarrelJack:BarrelJack_CUI_PJ-002A_Horizontal` |
| J2    | `Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical` |
| J3    | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` |
| J4    | `Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical` |
| J5    | `Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical` |
| J6    | `Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical` |
| J7-J9 | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` |
| D1    | `Diode_SMD:D_SOD-123` |
| D2    | `Diode_SMD:D_SOD-323` |
| LED1  | `LED_SMD:LED_0805_2012Metric` |
| C1    | `Capacitor_THT:CP_Radial_D8.0mm_P3.50mm` |
| C2    | `Capacitor_SMD:C_0805_2012Metric` |
| C3-C5 | `Capacitor_SMD:C_0402_1005Metric` |
| R1-R10| `Resistor_SMD:R_0402_1005Metric` |
| SW1-SW3| `Button_Switch_SMD:SW_Push_6mm_H4.3mm` |

---

## Title block info

- Title: Intelligent Orifice Controller
- Company: MicroIO
- Doc No: OC-001
- Rev: A
- Date: 2026-06-09

---

## Post-schematic checklist before PCB

- [ ] Run ERC — resolve all errors
- [ ] Confirm all power pins have PWR_FLAG where needed (GND, +3V3, +5V, VIN)
- [ ] Check D6 (GPIO21) net label connects only to J2 SLEEP — not an input
- [ ] Verify R6 and C5 are on BTN_BACK (GPIO9), not BTN_BACK_RAW
- [ ] SW1/SW2/SW3 are marked DNP in BOM if J7/J8/J9 headers are used
- [ ] LED1_K net connects to GND
- [ ] U3 (74LVC1G04) is DNP — confirm no pins floating if not populated
