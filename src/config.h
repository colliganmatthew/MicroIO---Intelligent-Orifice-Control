// =============================================================================
// config_xiao.h — GPIO overrides for XIAO ESP32-C3 carrier board
//
// Copy these defines into src/config.h, replacing the original pin assignments.
// All other settings (speeds, timings, credentials) remain unchanged.
//
// XIAO ESP32-C3 pin mapping:
//   Board pin D0 = GPIO2  (STEP)        — ⚠ strapping pin, safe post-boot
//   Board pin D1 = GPIO3  (DIR)
//   Board pin D2 = GPIO4  (ENC_A)
//   Board pin D3 = GPIO5  (ENC_B)
//   Board pin D4 = GPIO6  (I2C SDA)     — hardware I2C
//   Board pin D5 = GPIO7  (I2C SCL)     — hardware I2C
//   Board pin D6 = GPIO21 (BED_SLEEP)   — output only, UART TX at boot
//   Board pin D7 = GPIO20 (DHT_DATA)
//   Board pin D8 = GPIO8  (BTN_NEXT)    — ⚠ strapping pin, pull-up on PCB
//   Board pin D9 = GPIO9  (BTN_BACK)    — ⚠ BOOT button / strapping pin
//   Board pin D10= GPIO10 (BTN_CONFIRM)
//
//   SLEEP+RESET strategy:
//     SLEEP  → GPIO21 (D6)
//     RESET  → hardwired HIGH via R1 (10kΩ to 3V3) — no GPIO needed
//     MS1/2/3→ hardwired on PCB (1/8 step default) — no GPIO needed
// =============================================================================

// ---------------------------------------------------------------------------
// Stepper — Big Easy Driver
// ---------------------------------------------------------------------------
#define STEPPER_STEP_PIN        2       // D0 / GPIO2
#define STEPPER_DIR_PIN         3       // D1 / GPIO3
#define STEPPER_SLEEP_PIN       21      // D6 / GPIO21 (active HIGH = run)
#define STEPPER_RESET_PIN       -1      // Hardwired HIGH on PCB — not used
#define STEPPER_MS1_PIN         -1      // Hardwired on PCB (1/8 step)
#define STEPPER_MS2_PIN         -1      // Hardwired on PCB (1/8 step)
#define STEPPER_MS3_PIN         -1      // Hardwired on PCB (1/8 step)

// ---------------------------------------------------------------------------
// Quadrature encoder
// ---------------------------------------------------------------------------
#define ENCODER_PIN_A           4       // D2 / GPIO4
#define ENCODER_PIN_B           5       // D3 / GPIO5

// ---------------------------------------------------------------------------
// OLED SSD1306 (I2C) — hardware I2C bus on XIAO C3
// Wire.begin() uses these by default on XIAO ESP32-C3
// ---------------------------------------------------------------------------
#define OLED_SDA_PIN            6       // D4 / GPIO6
#define OLED_SCL_PIN            7       // D5 / GPIO7
#define OLED_I2C_ADDR           0x3C
#define OLED_WIDTH              128
#define OLED_HEIGHT             64

// ---------------------------------------------------------------------------
// DHT temperature / humidity sensor
// ---------------------------------------------------------------------------
#define DHT_PIN                 20      // D7 / GPIO20
#define DHT_TYPE                DHT22   // Change to DHT11 for DHT11 hardware

// ---------------------------------------------------------------------------
// Buttons (active LOW — PCB has 10kΩ pull-ups to 3V3)
// ⚠ BTN_BACK = GPIO9 (BOOT strapping pin)
//   PCB has R9 (100Ω series) + C5 (100nF shunt) + R6 (10kΩ pull-up)
//   Do NOT press BACK during power-on.
// ---------------------------------------------------------------------------
#define BTN_NEXT_PIN            8       // D8 / GPIO8
#define BTN_BACK_PIN            9       // D9 / GPIO9  ← BOOT pin
#define BTN_CONFIRM_PIN         10      // D10 / GPIO10

// ---------------------------------------------------------------------------
// SINGLE_CORE_BOARD — ESP32-C3 is single core (RISC-V)
// All tasks will pin to core 0. This is set in platformio.ini build_flags
// for the esp32-c3-devkitm-1 env. If using XIAO ESP32-C3 with the
// "seeed_xiao_esp32c3" board definition, also add -DSINGLE_CORE_BOARD=1
// ---------------------------------------------------------------------------
// #define SINGLE_CORE_BOARD    1    // Uncomment if not set via build_flags

// ---------------------------------------------------------------------------
// PlatformIO board string for XIAO ESP32-C3
// Use in platformio.ini:
//   [env:xiao_esp32c3]
//   platform  = espressif32
//   board     = seeed_xiao_esp32c3
//   framework = arduino
//   build_flags = -DSINGLE_CORE_BOARD=1
// ---------------------------------------------------------------------------
