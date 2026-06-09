#pragma once
// =============================================================================
// config.h — All compile-time tunables for the Intelligent Orifice Controller
// Edit this file to match your hardware wiring, network, and preferences.
// No other files need to change for a hardware re-spin.
// =============================================================================

// ---------------------------------------------------------------------------
// Debug
// ---------------------------------------------------------------------------
#define DEBUG_ENABLED           1       // 1 = verbose serial debug, 0 = silent

// ---------------------------------------------------------------------------
// Device identity
// ---------------------------------------------------------------------------
#define DEVICE_NAME             "MicroIO-Orifice-Controller"
#define DEVICE_VERSION          "1.0.0"
#define DEVICE_MANUFACTURER     "MicroIO"

// ---------------------------------------------------------------------------
// GPIO — Big Easy Driver stepper
// The BED needs STEP, DIR and optionally MS1/MS2/MS3 for microstepping,
// SLEEP (active HIGH to enable), and RESET (active LOW).
// ---------------------------------------------------------------------------
#define STEPPER_STEP_PIN        25
#define STEPPER_DIR_PIN         26
#define STEPPER_SLEEP_PIN       27      // HIGH = enabled, LOW = sleep/coast
#define STEPPER_RESET_PIN       14      // LOW = reset (active LOW — pull HIGH normally)
#define STEPPER_MS1_PIN         12      // Microstepping select 1
#define STEPPER_MS2_PIN         13      // Microstepping select 2
#define STEPPER_MS3_PIN         -1      // Set -1 if not wired

// ---------------------------------------------------------------------------
// GPIO — Quadrature encoder (attached to motor shaft or leadscrew)
// ---------------------------------------------------------------------------
#define ENCODER_PIN_A           32
#define ENCODER_PIN_B           33

// ---------------------------------------------------------------------------
// GPIO — Buttons (active LOW with internal pull-up)
// ---------------------------------------------------------------------------
#define BTN_NEXT_PIN            34      // Next screen / increment
#define BTN_BACK_PIN            35      // Previous screen / decrement
#define BTN_CONFIRM_PIN         36      // Confirm / select

// ---------------------------------------------------------------------------
// GPIO — DHT temperature / humidity sensor
// ---------------------------------------------------------------------------
#define DHT_PIN                 4
#define DHT_TYPE                DHT22   // Change to DHT11 for DHT11 hardware

// ---------------------------------------------------------------------------
// GPIO — OLED SSD1306 (I2C)
// ESP32 default I2C: SDA=21, SCL=22
// ---------------------------------------------------------------------------
#define OLED_SDA_PIN            21
#define OLED_SCL_PIN            22
#define OLED_I2C_ADDR           0x3C
#define OLED_WIDTH              128
#define OLED_HEIGHT             64

// ---------------------------------------------------------------------------
// WiFi credentials — fill in before flashing
// ---------------------------------------------------------------------------
#define WIFI_SSID               "YOUR_SSID"
#define WIFI_PASSWORD           "YOUR_PASSWORD"
#define WIFI_RECONNECT_MS       10000   // Retry interval when disconnected

// ---------------------------------------------------------------------------
// MQTT
// ---------------------------------------------------------------------------
#define MQTT_BROKER_HOST        "192.168.1.100"
#define MQTT_BROKER_PORT        1883
#define MQTT_CLIENT_ID          "orifice-ctrl-01"   // Must be unique per device
#define MQTT_TOPIC_BASE         "orifice/ctrl01"
#define MQTT_PUBLISH_INTERVAL_MS  5000  // How often to push telemetry (ms)
#define MQTT_ENABLED_DEFAULT    false   // User must explicitly enable via SCPI

// ---------------------------------------------------------------------------
// Stepper motion parameters
// ---------------------------------------------------------------------------
#define STEPPER_STEPS_PER_REV   200     // Full steps per revolution (1.8° motor)
#define STEPPER_MICROSTEPS      8       // Microstepping divisor (BED default 1/8)
#define STEPPER_DEFAULT_SPEED_STEPS_S  400   // Steps/sec default travel speed
#define STEPPER_CAL_SPEED_STEPS_S      150   // Slower speed used during calibration
#define STEPPER_MAX_SPEED_STEPS_S     1600   // Hard cap
#define STEPPER_MIN_SPEED_STEPS_S       50   // Hard floor

// Stall detection — if encoder count doesn't change by at least this many
// ticks within the observation window, the axis is considered stalled.
#define STALL_TICKS_THRESHOLD       2       // Minimum encoder ticks to count as movement
#define STALL_OBSERVE_MS           150      // Observation window (ms)
#define STALL_CONFIRM_COUNT          3      // Consecutive stall windows before declared stall

// ---------------------------------------------------------------------------
// Orifice geometry
// Orifice is a circle. Configure the diameter so mm² can be computed.
// ---------------------------------------------------------------------------
#define ORIFICE_DIAMETER_MM     25.0f   // Diameter of circular orifice cutout (mm)

// ---------------------------------------------------------------------------
// Calibration NVS storage key (Preferences namespace)
// ---------------------------------------------------------------------------
#define NVS_NAMESPACE           "orifice"
#define NVS_KEY_CAL_MIN         "cal_min"   // Encoder count at 0% (fully closed)
#define NVS_KEY_CAL_MAX         "cal_max"   // Encoder count at 100% (fully open)
#define NVS_KEY_CAL_VALID       "cal_valid" // 1 if calibrated, 0 if not

// ---------------------------------------------------------------------------
// Sensor sample rates
// ---------------------------------------------------------------------------
#define DHT_SAMPLE_INTERVAL_MS  3000    // DHT sample interval (min 2000 for DHT22)
#define DISPLAY_REFRESH_MS       250    // OLED refresh interval
#define MQTT_PUBLISH_INTERVAL_DEFAULT_MS  5000

// ---------------------------------------------------------------------------
// Heap watchdog thresholds
// ---------------------------------------------------------------------------
#define HEAP_WARN_BYTES         20480   // 20 KB
#define HEAP_CRIT_BYTES          8192   //  8 KB
#define ERROR_CHECK_MS           1000

// ---------------------------------------------------------------------------
// Button debounce
// ---------------------------------------------------------------------------
#define BTN_DEBOUNCE_MS          50

// ---------------------------------------------------------------------------
// Task stack sizes (bytes) and priorities
// ---------------------------------------------------------------------------
#define STACK_MOTOR             4096
#define STACK_ENCODER           2048
#define STACK_CALIBRATION       4096
#define STACK_DHT               2048
#define STACK_SERIAL            2048
#define STACK_SCPI              3072
#define STACK_MQTT              4096
#define STACK_DISPLAY           3072
#define STACK_BUTTON            2048
#define STACK_WIFI              3072
#define STACK_ERROR             2048

#define PRI_WIFI                4
#define PRI_SERIAL              4
#define PRI_MOTOR               4       // High: motion commands need low latency
#define PRI_ENCODER             4
#define PRI_CALIBRATION         3
#define PRI_DHT                 2
#define PRI_SCPI                3
#define PRI_MQTT                2
#define PRI_BUTTON              3
#define PRI_DISPLAY             2
#define PRI_ERROR               1

// ---------------------------------------------------------------------------
// Single-core build guard (ESP32-C3 etc.)
// When SINGLE_CORE_BOARD is defined all tasks run on core 0.
// ---------------------------------------------------------------------------
#ifdef SINGLE_CORE_BOARD
  #define CORE_0  0
  #define CORE_1  0
#else
  #define CORE_0  0
  #define CORE_1  1
#endif

// ---------------------------------------------------------------------------
// Self-tests
// ---------------------------------------------------------------------------
#define RUN_SELF_TESTS          1       // 0 = skip at boot
