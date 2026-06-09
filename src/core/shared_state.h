#pragma once
// =============================================================================
// shared_state.h — Shared device state, mutex, queues, and RAII StateLock.
// All inter-task data lives here. Always access through a StateLock scope.
//
// Read pattern:
//   float pos; { StateLock lock; pos = g_state.positionPct; }
//
// Write pattern:
//   { StateLock lock; g_state.targetPct = 50.0f; }
//
// Multi-field snapshot (snapshot first, work outside the lock):
//   float pct, mm2; bool cal;
//   { StateLock lock; pct=g_state.positionPct; mm2=g_state.orificeAreaMm2; cal=g_state.calibrated; }
// =============================================================================

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>

// ---------------------------------------------------------------------------
// Calibration data (also persisted to NVS)
// ---------------------------------------------------------------------------
struct CalibrationData {
    long  encoderMin;       // Encoder count at 0% open (fully closed end)
    long  encoderMax;       // Encoder count at 100% open (fully open end)
    bool  valid;            // true once a calibration has been completed
};

// ---------------------------------------------------------------------------
// Motor / motion state
// ---------------------------------------------------------------------------
enum class MotionState : uint8_t {
    IDLE,
    MOVING_OPEN,
    MOVING_CLOSE,
    CALIBRATING,
    STALLED,
    FAULT
};

// ---------------------------------------------------------------------------
// Calibration FSM state
// ---------------------------------------------------------------------------
enum class CalibrationPhase : uint8_t {
    IDLE,
    MOVING_TO_MIN,      // Driving to closed end
    CONFIRMING_MIN,     // Waiting for stall confirm at closed end
    MOVING_TO_MAX,      // Driving to open end
    CONFIRMING_MAX,     // Waiting for stall confirm at open end
    SAVING,
    COMPLETE,
    FAILED
};

// ---------------------------------------------------------------------------
// UI screen index
// ---------------------------------------------------------------------------
enum class ScreenId : uint8_t {
    STATUS   = 0,       // Main: position%, area mm², speed
    AMBIENT  = 1,       // Temp + humidity
    NETWORK  = 2,       // WiFi + MQTT status
    MOTOR    = 3,       // Encoder count, raw steps
    CALIBRATE= 4,       // Calibration menu / status
    SCREEN_COUNT
};

// ---------------------------------------------------------------------------
// Error severity (mirrors template)
// ---------------------------------------------------------------------------
enum class ErrorSeverity : uint8_t {
    INFO     = 0,
    WARNING  = 1,
    ERROR    = 2,
    CRITICAL = 3
};

struct ErrorEvent {
    ErrorSeverity severity;
    char          message[64];
};

// ---------------------------------------------------------------------------
// Button event queue payload
// ---------------------------------------------------------------------------
enum class ButtonEvent : uint8_t {
    NEXT,
    BACK,
    CONFIRM
};

// ---------------------------------------------------------------------------
// Motor command queue payload
// ---------------------------------------------------------------------------
struct MotorCommand {
    enum class Type : uint8_t {
        MOVE_TO_PCT,      // Move to absolute percentage (0–100)
        MOVE_TO_STEPS,    // Move to absolute encoder/step position
        JOG_STEPS,        // Relative step jog (signed)
        STOP,
        CALIBRATE,
        SET_SPEED
    } type;
    float   floatArg;   // percent or speed
    long    longArg;    // steps
};

// ---------------------------------------------------------------------------
// Main shared state struct
// ---------------------------------------------------------------------------
struct OrificeState {
    // --- Position & motion ---
    float        positionPct        = 0.0f;     // 0.0–100.0 %
    float        targetPct          = 0.0f;     // Commanded target %
    float        orificeAreaMm2     = 0.0f;     // Calculated open area
    float        orificeFullAreaMm2 = 0.0f;     // Pre-computed full area
    long         encoderCount       = 0;        // Live encoder count
    uint32_t     motorSpeedStepsS   = 400;      // Current speed setting (steps/s)
    MotionState  motionState        = MotionState::IDLE;
    bool         motorEnabled       = false;

    // --- Calibration ---
    CalibrationData calibration     = { 0, 0, false };
    bool            calibrated      = false;    // Mirror of calibration.valid
    CalibrationPhase calPhase       = CalibrationPhase::IDLE;

    // --- Environment ---
    float        temperature        = NAN;
    float        humidity           = NAN;
    bool         dhtOk              = false;

    // --- Network ---
    bool         wifiConnected      = false;
    bool         mqttConnected      = false;
    bool         mqttEnabled        = false;    // User opt-in
    uint32_t     mqttPublishIntervalMs = 5000;

    // --- UI ---
    ScreenId     currentScreen      = ScreenId::STATUS;

    // --- System ---
    uint32_t     uptimeMs           = 0;
    size_t       freeHeap           = 0;
    char         lastError[64]      = "";
};

// ---------------------------------------------------------------------------
// Globals — defined in shared_state.cpp
// ---------------------------------------------------------------------------
extern OrificeState         g_state;
extern SemaphoreHandle_t    g_stateMutex;
extern QueueHandle_t        g_serialQueue;      // char[128] lines from UART
extern QueueHandle_t        g_errorQueue;       // ErrorEvent
extern QueueHandle_t        g_buttonQueue;      // ButtonEvent
extern QueueHandle_t        g_motorCmdQueue;    // MotorCommand

// ---------------------------------------------------------------------------
// RAII mutex guard — identical pattern to environment monitor template
// ---------------------------------------------------------------------------
struct StateLock {
    StateLock()  { xSemaphoreTake(g_stateMutex, portMAX_DELAY); }
    ~StateLock() { xSemaphoreGive(g_stateMutex); }
};

// ---------------------------------------------------------------------------
// Helper — push an error without holding the state lock
// ---------------------------------------------------------------------------
void pushError(ErrorSeverity severity, const char* fmt, ...);
