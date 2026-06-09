// =============================================================================
// task_display.cpp — SSD1306 OLED display manager.
//
// Screens (cycled with NEXT/BACK buttons):
//   0 STATUS   — position bar, % open, area mm², speed
//   1 AMBIENT  — temperature + humidity
//   2 NETWORK  — WiFi + MQTT status, IP
//   3 MOTOR    — encoder raw count, motion state, steps/s
//   4 CALIBRATE— calibration status + instructions
//
// Button events are consumed here to change screen.
// CONFIRM on screen 4 triggers a calibration run.
// =============================================================================

#include "task_display.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <WiFi.h>

static Adafruit_SSD1306 p_display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

// ---------------------------------------------------------------------------
// Screen renderers — all take a snapshot of state and render from that.
// NEVER hold a StateLock while calling display methods (I2C is slow).
// ---------------------------------------------------------------------------

static void renderStatus(float pct, float area, float fullArea, uint32_t speed, MotionState ms) {
    p_display.clearDisplay();

    // Header
    p_display.setTextSize(1);
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 0);
    p_display.print("ORIFICE CTRL");

    // Motion state indicator (top right)
    const char* msShort = "IDLE";
    switch (ms) {
        case MotionState::MOVING_OPEN:  msShort = "OPEN>"; break;
        case MotionState::MOVING_CLOSE: msShort = "<CLOS"; break;
        case MotionState::CALIBRATING:  msShort = " CAL "; break;
        case MotionState::STALLED:      msShort = "STALL"; break;
        case MotionState::FAULT:        msShort = "FAULT"; break;
        default: break;
    }
    p_display.setCursor(84, 0);
    p_display.print(msShort);

    // Separator
    p_display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    // Progress bar (0–100%)
    int barW = (int)((pct / 100.0f) * (OLED_WIDTH - 2));
    p_display.drawRect(0, 13, OLED_WIDTH, 10, SSD1306_WHITE);
    if (barW > 0) p_display.fillRect(1, 14, barW, 8, SSD1306_WHITE);

    // Percentage large
    p_display.setTextSize(2);
    p_display.setCursor(0, 27);
    char buf[16];
    snprintf(buf, sizeof(buf), "%5.1f%%", pct);
    p_display.print(buf);

    // Area mm²
    p_display.setTextSize(1);
    p_display.setCursor(0, 47);
    snprintf(buf, sizeof(buf), "%.1f/%.1f mm2", area, fullArea);
    p_display.print(buf);

    // Speed
    p_display.setCursor(0, 57);
    snprintf(buf, sizeof(buf), "Spd:%4lu sps", (unsigned long)speed);
    p_display.print(buf);

    p_display.display();
}

static void renderAmbient(float temp, float hum, bool dhtOk) {
    p_display.clearDisplay();
    p_display.setTextSize(1);
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 0);
    p_display.print("AMBIENT");
    p_display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    if (!dhtOk) {
        p_display.setCursor(0, 25);
        p_display.print("Sensor error");
        p_display.display();
        return;
    }

    p_display.setTextSize(2);
    p_display.setCursor(0, 15);
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1fC", temp);
    p_display.print(buf);

    p_display.setCursor(0, 38);
    snprintf(buf, sizeof(buf), "%.1f%%RH", hum);
    p_display.print(buf);

    p_display.display();
}

static void renderNetwork(bool wifiOk, bool mqttOk, bool mqttEn) {
    p_display.clearDisplay();
    p_display.setTextSize(1);
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 0);
    p_display.print("NETWORK");
    p_display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    p_display.setCursor(0, 14);
    p_display.printf("WiFi: %s", wifiOk ? "OK" : "OFFLINE");

    if (wifiOk) {
        p_display.setCursor(0, 24);
        p_display.print(WiFi.localIP().toString().c_str());
    }

    p_display.setCursor(0, 36);
    p_display.printf("MQTT: %s", mqttEn ? (mqttOk ? "OK" : "OFF") : "DISABLED");

    p_display.display();
}

static void renderMotor(long encCount, MotionState ms, uint32_t speed, bool cal) {
    p_display.clearDisplay();
    p_display.setTextSize(1);
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 0);
    p_display.print("MOTOR");
    p_display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    p_display.setCursor(0, 14);
    p_display.printf("Enc: %ld", encCount);

    p_display.setCursor(0, 24);
    const char* msStr = "IDLE";
    switch (ms) {
        case MotionState::MOVING_OPEN:  msStr = "MOVING OPEN";  break;
        case MotionState::MOVING_CLOSE: msStr = "MOVING CLOSE"; break;
        case MotionState::CALIBRATING:  msStr = "CALIBRATING";  break;
        case MotionState::STALLED:      msStr = "STALLED";      break;
        case MotionState::FAULT:        msStr = "FAULT";        break;
        default: break;
    }
    p_display.print(msStr);

    p_display.setCursor(0, 36);
    p_display.printf("Spd: %lu sps", (unsigned long)speed);

    p_display.setCursor(0, 48);
    p_display.printf("Cal: %s", cal ? "OK" : "NEEDED");

    p_display.display();
}

static void renderCalibrate(CalibrationPhase ph, bool cal) {
    p_display.clearDisplay();
    p_display.setTextSize(1);
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 0);
    p_display.print("CALIBRATION");
    p_display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

    const char* statusStr = "NOT CALIBRATED";
    switch (ph) {
        case CalibrationPhase::MOVING_TO_MIN:  statusStr = "MOVING->MIN"; break;
        case CalibrationPhase::CONFIRMING_MIN: statusStr = "CONFIRM MIN"; break;
        case CalibrationPhase::MOVING_TO_MAX:  statusStr = "MOVING->MAX"; break;
        case CalibrationPhase::CONFIRMING_MAX: statusStr = "CONFIRM MAX"; break;
        case CalibrationPhase::SAVING:         statusStr = "SAVING...";   break;
        case CalibrationPhase::COMPLETE:       statusStr = "COMPLETE";    break;
        case CalibrationPhase::FAILED:         statusStr = "FAILED";      break;
        default: statusStr = cal ? "CALIBRATED" : "NOT CALIBRATED"; break;
    }
    p_display.setCursor(0, 16);
    p_display.print(statusStr);

    if (ph == CalibrationPhase::IDLE || ph == CalibrationPhase::FAILED) {
        p_display.setCursor(0, 36);
        p_display.print("[OK] to calibrate");
        p_display.setCursor(0, 48);
        p_display.print("or SCPI: CAL:RUN");
    }

    p_display.display();
}

// ---------------------------------------------------------------------------
// Main display task
// ---------------------------------------------------------------------------
static void taskDisplay(void*) {
    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
    if (!p_display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
        pushError(ErrorSeverity::ERROR, "OLED init failed");
        DBG("display", "SSD1306 init failed");
        vTaskDelete(nullptr);
        return;
    }
    p_display.clearDisplay();
    p_display.setTextColor(SSD1306_WHITE);
    p_display.setCursor(0, 24);
    p_display.setTextSize(1);
    p_display.print("MicroIO Orifice Ctrl");
    p_display.display();
    vTaskDelay(pdMS_TO_TICKS(1500));

    DBG("display", "OLED ready");

    while (true) {
        // Process button events (non-blocking drain)
        ButtonEvent btn;
        while (xQueueReceive(g_buttonQueue, &btn, 0) == pdTRUE) {
            StateLock lock;
            ScreenId cur = g_state.currentScreen;
            int total = (int)ScreenId::SCREEN_COUNT;
            switch (btn) {
                case ButtonEvent::NEXT:
                    cur = (ScreenId)(((int)cur + 1) % total);
                    g_state.currentScreen = cur;
                    break;
                case ButtonEvent::BACK:
                    cur = (ScreenId)(((int)cur + total - 1) % total);
                    g_state.currentScreen = cur;
                    break;
                case ButtonEvent::CONFIRM:
                    if (cur == ScreenId::CALIBRATE) {
                        MotorCommand mc{ MotorCommand::Type::CALIBRATE, 0, 0 };
                        xQueueSend(g_motorCmdQueue, &mc, 0);
                    }
                    break;
            }
        }

        // Snapshot state
        ScreenId screen;
        float    pct, area, fullArea, temp, hum;
        uint32_t speed;
        MotionState ms;
        CalibrationPhase calPhase;
        bool cal, dhtOk, wifi, mqttOk, mqttEn;
        long encCount;
        {
            StateLock lock;
            screen    = g_state.currentScreen;
            pct       = g_state.positionPct;
            area      = g_state.orificeAreaMm2;
            fullArea  = g_state.orificeFullAreaMm2;
            temp      = g_state.temperature;
            hum       = g_state.humidity;
            speed     = g_state.motorSpeedStepsS;
            ms        = g_state.motionState;
            calPhase  = g_state.calPhase;
            cal       = g_state.calibrated;
            dhtOk     = g_state.dhtOk;
            wifi      = g_state.wifiConnected;
            mqttOk    = g_state.mqttConnected;
            mqttEn    = g_state.mqttEnabled;
            encCount  = g_state.encoderCount;
        }

        switch (screen) {
            case ScreenId::STATUS:    renderStatus(pct, area, fullArea, speed, ms); break;
            case ScreenId::AMBIENT:   renderAmbient(temp, hum, dhtOk); break;
            case ScreenId::NETWORK:   renderNetwork(wifi, mqttOk, mqttEn); break;
            case ScreenId::MOTOR:     renderMotor(encCount, ms, speed, cal); break;
            case ScreenId::CALIBRATE: renderCalibrate(calPhase, cal); break;
            default: break;
        }

        vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS));
    }
}

void taskDisplaySelfTest() {
    Serial.printf("[TEST][display ] SDA=%d SCL=%d addr=0x%02X\n",
                  OLED_SDA_PIN, OLED_SCL_PIN, OLED_I2C_ADDR);
}

void taskDisplayStart() {
    xTaskCreatePinnedToCore(taskDisplay, "display", STACK_DISPLAY, nullptr, PRI_DISPLAY, nullptr, CORE_1);
}
