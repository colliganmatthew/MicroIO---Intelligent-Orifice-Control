// =============================================================================
// task_motor.cpp — Stepper motor control via Big Easy Driver.
//
// Responsibilities:
//   • Execute MotorCommands from g_motorCmdQueue (MOVE_TO_PCT, JOG, STOP, etc.)
//   • Step generation with configurable speed
//   • Stall detection via encoder count change observation
//   • Calibration FSM: drive to min end (stall), record, drive to max end (stall), record
//   • NVS persistence of calibration endpoints
//   • Update g_state.motionState and g_state.calPhase throughout
//
// Big Easy Driver wiring:
//   STEP  — one HIGH pulse = one microstep
//   DIR   — HIGH = open direction, LOW = close direction
//   SLEEP — must be HIGH to enable driver (LOW = driver off / motor coasts)
//   RESET — must be HIGH during normal operation (LOW = reset internal state)
//   MS1/MS2/MS3 — microstepping (default BED power-on state = 1/8 stepping)
// =============================================================================

#include "task_motor.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <Arduino.h>
#include <Preferences.h>

// ---------------------------------------------------------------------------
// Direction convention
// Adjust OPEN_DIR / CLOSE_DIR if your mechanical linkage is reversed.
// ---------------------------------------------------------------------------
#define OPEN_DIR   HIGH
#define CLOSE_DIR  LOW

// ---------------------------------------------------------------------------
// Stall detection state
// ---------------------------------------------------------------------------
struct StallDetector {
    long     lastCount      = 0;
    uint8_t  stallWindows   = 0;    // Consecutive windows with insufficient movement
    uint32_t lastObserveMs  = 0;

    void reset(long currentCount) {
        lastCount    = currentCount;
        stallWindows = 0;
        lastObserveMs = millis();
    }

    // Returns true when stall confirmed over STALL_CONFIRM_COUNT windows
    bool update(long currentCount) {
        uint32_t now = millis();
        if ((now - lastObserveMs) < STALL_OBSERVE_MS) return false;
        lastObserveMs = now;

        long delta = abs(currentCount - lastCount);
        lastCount  = currentCount;

        if (delta < STALL_TICKS_THRESHOLD) {
            stallWindows++;
        } else {
            stallWindows = 0;
        }
        return stallWindows >= STALL_CONFIRM_COUNT;
    }
};

// ---------------------------------------------------------------------------
// Step generation helpers
// ---------------------------------------------------------------------------
static void stepOnce(uint8_t dir, uint32_t halfPeriodUs) {
    digitalWrite(STEPPER_DIR_PIN, dir);
    delayMicroseconds(1);
    digitalWrite(STEPPER_STEP_PIN, HIGH);
    delayMicroseconds(halfPeriodUs);
    digitalWrite(STEPPER_STEP_PIN, LOW);
    delayMicroseconds(halfPeriodUs);
}

static uint32_t speedToHalfPeriodUs(uint32_t stepsPerSec) {
    if (stepsPerSec == 0) stepsPerSec = 1;
    return 500000UL / stepsPerSec;   // 1 000 000 µs / steps/s / 2 halves
}

static void enableDriver()  { digitalWrite(STEPPER_SLEEP_PIN, HIGH); delayMicroseconds(1000); }
static void disableDriver() { digitalWrite(STEPPER_SLEEP_PIN, LOW);  }

// ---------------------------------------------------------------------------
// NVS helpers
// ---------------------------------------------------------------------------
static Preferences s_prefs;

static void saveCalibration(const CalibrationData& cal) {
    s_prefs.begin(NVS_NAMESPACE, false);
    s_prefs.putLong(NVS_KEY_CAL_MIN, cal.encoderMin);
    s_prefs.putLong(NVS_KEY_CAL_MAX, cal.encoderMax);
    s_prefs.putBool(NVS_KEY_CAL_VALID, cal.valid);
    s_prefs.end();
    DBG("motor", "Calibration saved: min=%ld max=%ld", cal.encoderMin, cal.encoderMax);
}

static bool loadCalibration(CalibrationData& cal) {
    s_prefs.begin(NVS_NAMESPACE, true);
    cal.valid       = s_prefs.getBool(NVS_KEY_CAL_VALID, false);
    cal.encoderMin  = s_prefs.getLong(NVS_KEY_CAL_MIN, 0);
    cal.encoderMax  = s_prefs.getLong(NVS_KEY_CAL_MAX, 0);
    s_prefs.end();
    DBG("motor", "Cal loaded from NVS: valid=%d min=%ld max=%ld",
        cal.valid, cal.encoderMin, cal.encoderMax);
    return cal.valid;
}

// ---------------------------------------------------------------------------
// Calibration routine
// Two-pass: drive to closed end until stall, record; drive to open end until
// stall, record; save to NVS.
// ---------------------------------------------------------------------------
static void runCalibration() {
    StallDetector stall;
    uint32_t calHalfUs = speedToHalfPeriodUs(STEPPER_CAL_SPEED_STEPS_S);

    auto setPhase = [](CalibrationPhase ph) {
        StateLock lock; g_state.calPhase = ph;
    };

    DBG("motor", "=== Calibration start ===");
    enableDriver();

    // ---- Phase 1: drive toward CLOSE end ----
    setPhase(CalibrationPhase::MOVING_TO_MIN);
    { StateLock lock; g_state.motionState = MotionState::CALIBRATING; }

    long encCount;
    { StateLock lock; encCount = g_state.encoderCount; }
    stall.reset(encCount);

    bool minStalled = false;
    while (!minStalled) {
        // Check for abort command
        MotorCommand cmd;
        if (xQueueReceive(g_motorCmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd.type == MotorCommand::Type::STOP) {
                setPhase(CalibrationPhase::FAILED);
                pushError(ErrorSeverity::WARNING, "Calibration aborted by STOP");
                disableDriver();
                return;
            }
        }
        stepOnce(CLOSE_DIR, calHalfUs);
        { StateLock lock; encCount = g_state.encoderCount; }
        setPhase(CalibrationPhase::CONFIRMING_MIN);
        minStalled = stall.update(encCount);
    }

    long minCount;
    { StateLock lock; minCount = g_state.encoderCount; }
    DBG("motor", "Min stall detected at encoder count %ld", minCount);

    // Brief back-off to relieve mechanical stress
    for (int i = 0; i < 20; i++) stepOnce(OPEN_DIR, calHalfUs);
    vTaskDelay(pdMS_TO_TICKS(200));

    // ---- Phase 2: drive toward OPEN end ----
    setPhase(CalibrationPhase::MOVING_TO_MAX);
    { StateLock lock; encCount = g_state.encoderCount; }
    stall.reset(encCount);

    bool maxStalled = false;
    while (!maxStalled) {
        MotorCommand cmd;
        if (xQueueReceive(g_motorCmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd.type == MotorCommand::Type::STOP) {
                setPhase(CalibrationPhase::FAILED);
                pushError(ErrorSeverity::WARNING, "Calibration aborted by STOP");
                disableDriver();
                return;
            }
        }
        stepOnce(OPEN_DIR, calHalfUs);
        { StateLock lock; encCount = g_state.encoderCount; }
        setPhase(CalibrationPhase::CONFIRMING_MAX);
        maxStalled = stall.update(encCount);
    }

    long maxCount;
    { StateLock lock; maxCount = g_state.encoderCount; }
    DBG("motor", "Max stall detected at encoder count %ld", maxCount);

    if (maxCount == minCount) {
        setPhase(CalibrationPhase::FAILED);
        pushError(ErrorSeverity::ERROR, "Cal failed: min==max encoder count");
        disableDriver();
        return;
    }

    // ---- Phase 3: save ----
    setPhase(CalibrationPhase::SAVING);
    CalibrationData cal{ minCount, maxCount, true };
    saveCalibration(cal);

    {
        StateLock lock;
        g_state.calibration = cal;
        g_state.calibrated  = true;
        g_state.calPhase    = CalibrationPhase::COMPLETE;
        g_state.motionState = MotionState::IDLE;
    }

    // Return to 0% open position
    long target;
    { StateLock lock; target = g_state.calibration.encoderMin; }
    long current;
    { StateLock lock; current = g_state.encoderCount; }
    long diff = target - current;
    uint8_t dir = (diff > 0) ? OPEN_DIR : CLOSE_DIR;
    long steps = abs(diff);
    for (long i = 0; i < steps; i++) stepOnce(dir, calHalfUs);

    disableDriver();
    DBG("motor", "=== Calibration complete ===");
}

// ---------------------------------------------------------------------------
// Move to an absolute encoder target (used by MOVE_TO_PCT)
// Returns false if stall detected en-route (unexpected obstruction).
// ---------------------------------------------------------------------------
static bool moveToEncoder(long targetCount, uint32_t speedStepsS) {
    enableDriver();
    uint32_t halfUs = speedToHalfPeriodUs(speedStepsS);
    StallDetector stall;

    long current;
    { StateLock lock; current = g_state.encoderCount; }
    stall.reset(current);

    uint8_t dir = (targetCount > current) ? OPEN_DIR : CLOSE_DIR;
    { StateLock lock;
      g_state.motionState = (dir == OPEN_DIR) ? MotionState::MOVING_OPEN : MotionState::MOVING_CLOSE;
    }

    while (true) {
        { StateLock lock; current = g_state.encoderCount; }

        // Check abort
        MotorCommand cmd;
        if (xQueueReceive(g_motorCmdQueue, &cmd, 0) == pdTRUE) {
            if (cmd.type == MotorCommand::Type::STOP) break;
            if (cmd.type == MotorCommand::Type::SET_SPEED) {
                speedStepsS = (uint32_t)cmd.floatArg;
                halfUs = speedToHalfPeriodUs(speedStepsS);
            }
        }

        // Arrived?
        long remaining = abs(targetCount - current);
        if (remaining <= 2) break;

        if (stall.update(current)) {
            pushError(ErrorSeverity::WARNING, "Unexpected stall during move");
            { StateLock lock; g_state.motionState = MotionState::STALLED; }
            disableDriver();
            return false;
        }

        stepOnce(dir, halfUs);
    }

    { StateLock lock; g_state.motionState = MotionState::IDLE; }
    disableDriver();
    return true;
}

// ---------------------------------------------------------------------------
// Main motor task
// ---------------------------------------------------------------------------
static void taskMotor(void*) {
    // Pin setup
    pinMode(STEPPER_STEP_PIN,  OUTPUT);
    pinMode(STEPPER_DIR_PIN,   OUTPUT);
    pinMode(STEPPER_SLEEP_PIN, OUTPUT);
    pinMode(STEPPER_RESET_PIN, OUTPUT);
    if (STEPPER_MS1_PIN >= 0) { pinMode(STEPPER_MS1_PIN, OUTPUT); digitalWrite(STEPPER_MS1_PIN, HIGH); }
    if (STEPPER_MS2_PIN >= 0) { pinMode(STEPPER_MS2_PIN, OUTPUT); digitalWrite(STEPPER_MS2_PIN, HIGH); }
    if (STEPPER_MS3_PIN >= 0) { pinMode(STEPPER_MS3_PIN, OUTPUT); digitalWrite(STEPPER_MS3_PIN, LOW);  }

    digitalWrite(STEPPER_RESET_PIN, HIGH);  // Keep out of reset
    disableDriver();                        // Start in sleep (low power)

    // Load saved calibration from NVS
    CalibrationData cal;
    if (loadCalibration(cal)) {
        StateLock lock;
        g_state.calibration = cal;
        g_state.calibrated  = true;
        DBG("motor", "Calibration loaded from NVS");
    } else {
        DBG("motor", "No calibration in NVS — run CAL:RUN");
    }

    DBG("motor", "Motor task ready");

    while (true) {
        MotorCommand cmd;
        // Block until a command arrives
        if (xQueueReceive(g_motorCmdQueue, &cmd, portMAX_DELAY) != pdTRUE) continue;

        uint32_t speed;
        { StateLock lock; speed = g_state.motorSpeedStepsS; }

        switch (cmd.type) {
            case MotorCommand::Type::MOVE_TO_PCT: {
                bool cal;
                long calMin, calMax;
                { StateLock lock;
                  cal    = g_state.calibrated;
                  calMin = g_state.calibration.encoderMin;
                  calMax = g_state.calibration.encoderMax;
                }
                if (!cal) {
                    pushError(ErrorSeverity::WARNING, "Move attempted without calibration");
                    break;
                }
                float pct = constrain(cmd.floatArg, 0.0f, 100.0f);
                long  target = calMin + (long)((pct / 100.0f) * (calMax - calMin));
                DBG("motor", "MOVE_TO_PCT %.1f%% -> encoder %ld", pct, target);
                moveToEncoder(target, speed);
                break;
            }

            case MotorCommand::Type::JOG_STEPS: {
                long current;
                { StateLock lock; current = g_state.encoderCount; }
                long target = current + cmd.longArg;
                DBG("motor", "JOG %ld steps -> target %ld", cmd.longArg, target);
                moveToEncoder(target, speed);
                break;
            }

            case MotorCommand::Type::STOP: {
                DBG("motor", "STOP received");
                { StateLock lock; g_state.motionState = MotionState::IDLE; }
                disableDriver();
                break;
            }

            case MotorCommand::Type::CALIBRATE: {
                runCalibration();
                break;
            }

            case MotorCommand::Type::SET_SPEED: {
                uint32_t newSpeed = (uint32_t)cmd.floatArg;
                { StateLock lock; g_state.motorSpeedStepsS = newSpeed; }
                DBG("motor", "Speed set to %lu steps/s", (unsigned long)newSpeed);
                break;
            }

            default: break;
        }
    }
}

void taskMotorSelfTest() {
    Serial.printf("[TEST][motor   ] STEP=%d DIR=%d SLEEP=%d ENC_A=%d ENC_B=%d\n",
                  STEPPER_STEP_PIN, STEPPER_DIR_PIN, STEPPER_SLEEP_PIN,
                  ENCODER_PIN_A, ENCODER_PIN_B);
}

void taskMotorStart() {
    xTaskCreatePinnedToCore(taskMotor, "motor", STACK_MOTOR, nullptr, PRI_MOTOR, nullptr, CORE_0);
}
