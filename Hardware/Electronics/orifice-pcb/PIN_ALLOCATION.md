# XIAO ESP32-C3 Pin Allocation — Orifice Controller
## Constraint analysis

The XIAO ESP32-C3 exposes exactly 11 user GPIOs. This project needs:

| Signal group         | Ideal count | After consolidation |
|----------------------|-------------|---------------------|
| Stepper (STEP/DIR)   | 2           | 2 (mandatory)       |
| Stepper ENABLE       | 1           | 1 (SLEEP+RESET tied via hardware) |
| Stepper MS1/MS2/MS3  | 3           | 0 → hardwired 1/8 via PCB solder jumpers |
| Encoder A/B          | 2           | 2 (mandatory)       |
| I2C (OLED)           | 2           | 2 (SDA/SCL, hardware-fixed D4/D5) |
| DHT sensor           | 1           | 1                   |
| Buttons ×3           | 3           | 3 (NEXT/BACK/CONFIRM) |
| UART SCPI            | 2           | 0 → USB-CDC on-chip (no GPIO cost) |
| **Total**            | **16**      | **11 ✓**            |

## Consolidation decisions

### SLEEP + RESET → single ENABLE pin
The Big Easy Driver SLEEP (active HIGH = run) and RESET (active LOW = run)
can be tied together to one GPIO through the PCB:
- GPIO → 10kΩ → BED SLEEP pin  (HIGH = enabled)
- GPIO → inverter (74LVC1G04 SOT-23) → BED RESET pin (LOW when GPIO HIGH)
This saves one pin at the cost of one SOT-23 inverter. Net GPIO cost: 1.

Alternatively: RESET can be hardwired HIGH via a 10kΩ pull-up to 3.3V.
The BED only needs RESET pulled low momentarily to clear fault state; since
no fault recovery is needed, **RESET is hardwired HIGH** (no inverter needed).
SLEEP alone is exposed as the enable pin.

### MS1/MS2/MS3 → solder jumpers
Hardwired to 1/8 microstepping (BED default on power-on):
- MS1 = HIGH (10kΩ pull-up to 3.3V)
- MS2 = HIGH (10kΩ pull-up to 3.3V)
- MS3 = LOW (10kΩ pull-down to GND)
Solder jumpers JP1/JP2/JP3 allow overriding to other step modes.

### UART SCPI → USB-CDC
ESP32-C3 has a hardware USB-CDC controller. Serial output over USB requires
no GPIO pins. D6 (GPIO21/TX) and D7 (GPIO20/RX) are **not used for SCPI**
and can be left unconnected (D6 should not be driven as input per Seeed note).

---

## Final pin assignment

| XIAO Pin | GPIO | Signal        | Notes                                              |
|----------|------|---------------|----------------------------------------------------|
| D0       | G2   | STEP          | Stepper step pulse. Avoid boot strapping issues — GPIO2 is safe after boot |
| D1       | G3   | DIR           | Stepper direction                                  |
| D2       | G4   | ENCODER_A     | Quadrature encoder channel A                       |
| D3       | G5   | ENCODER_B     | Quadrature encoder channel B                       |
| D4       | G6   | SDA           | I2C data — OLED SSD1306                           |
| D5       | G7   | SCL           | I2C clock — OLED SSD1306                         |
| D6       | G21  | STEPPER_SLEEP | BED SLEEP (HIGH=run, LOW=sleep). Note: D6 is UART TX; use output-only |
| D7       | G20  | DHT_DATA      | DHT11/DHT22 data line                              |
| D8       | G8   | BTN_NEXT      | Active LOW, 10kΩ pull-up. Strapping pin — safe as input post-boot |
| D9       | G9   | BTN_BACK      | Active LOW. Connected to BOOT button — also used as input per Seeed |
| D10      | G10  | BTN_CONFIRM   | Active LOW, 10kΩ pull-up                           |
| 5V       | —    | 5V_IN         | 5V from onboard regulator (fed from barrel jack PSU) |
| 3V3      | —    | 3V3_OUT       | 3.3V rail (max 700 mA draw)                        |
| GND      | —    | GND           |                                                    |

## ⚠️ Strapping pin notes
- **GPIO2 (D0/STEP)**: Pull-up state doesn't matter at boot; STEP is driven by firmware. Safe.
- **GPIO8 (D8/BTN_NEXT)**: Must be HIGH at boot if GPIO9=0. Add 10kΩ pull-up on PCB → satisfied.
- **GPIO9 (D9/BTN_BACK)**: Internal pull-up exists (BOOT button). Pressing BACK at power-on would
  put device in download mode — **add debounce RC (100Ω + 100nF)** on this line and
  document in assembly notes: "do not press BACK during power-on".

## Software config.h changes required for XIAO ESP32-C3

```cpp
// Stepper
#define STEPPER_STEP_PIN    2   // D0
#define STEPPER_DIR_PIN     3   // D1
#define STEPPER_SLEEP_PIN   21  // D6
#define STEPPER_RESET_PIN   -1  // Hardwired HIGH — not used
#define STEPPER_MS1_PIN     -1  // Hardwired on PCB
#define STEPPER_MS2_PIN     -1  // Hardwired on PCB
#define STEPPER_MS3_PIN     -1  // Hardwired on PCB

// Encoder
#define ENCODER_PIN_A       4   // D2
#define ENCODER_PIN_B       5   // D3

// I2C / OLED (hardware I2C)
#define OLED_SDA_PIN        6   // D4
#define OLED_SCL_PIN        7   // D5

// DHT
#define DHT_PIN             20  // D7

// Buttons
#define BTN_NEXT_PIN        8   // D8
#define BTN_BACK_PIN        9   // D9
#define BTN_CONFIRM_PIN     10  // D10
```
