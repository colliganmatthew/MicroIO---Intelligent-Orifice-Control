// =============================================================================
// task_mqtt.cpp — MQTT broker connection and telemetry publish.
// Publishes only when g_state.mqttEnabled == true.
//
// Topics (base = MQTT_TOPIC_BASE):
//   <base>/position      — position % (float string)
//   <base>/area          — open area mm² (float string)
//   <base>/temperature   — °C
//   <base>/humidity      — %RH
//   <base>/speed         — steps/s
//   <base>/motion        — motion state string
//   <base>/calibrated    — "1" or "0"
//   <base>/telemetry     — full JSON
//   <base>/status        — "online" / "offline" (LWT)
// =============================================================================

#include "task_mqtt.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <PubSubClient.h>
#include <WiFi.h>

static WiFiClient   s_wifiClient;
static PubSubClient s_mqtt(s_wifiClient);

static char s_topicBuf[128];
static char s_payloadBuf[256];

static void buildTopic(const char* suffix) {
    snprintf(s_topicBuf, sizeof(s_topicBuf), "%s/%s", MQTT_TOPIC_BASE, suffix);
}

static void publishStr(const char* suffix, const char* payload) {
    buildTopic(suffix);
    s_mqtt.publish(s_topicBuf, payload);
}

static void publishFloat(const char* suffix, float val, const char* fmt = "%.2f") {
    char buf[32];
    snprintf(buf, sizeof(buf), fmt, val);
    publishStr(suffix, buf);
}

static bool ensureConnected() {
    if (s_mqtt.connected()) return true;
    bool wifi; { StateLock lock; wifi = g_state.wifiConnected; }
    if (!wifi) return false;

    buildTopic("status");
    if (s_mqtt.connect(MQTT_CLIENT_ID, nullptr, nullptr, s_topicBuf, 0, true, "offline")) {
        s_mqtt.publish(s_topicBuf, "online", true);
        DBG("mqtt", "Connected to broker %s:%d", MQTT_BROKER_HOST, MQTT_BROKER_PORT);
        { StateLock lock; g_state.mqttConnected = true; }
        return true;
    }
    DBG("mqtt", "Connection failed rc=%d", s_mqtt.state());
    { StateLock lock; g_state.mqttConnected = false; }
    return false;
}

static void publishAll() {
    float pct, area, temp, hum;
    uint32_t spd;
    MotionState ms;
    bool cal;
    {
        StateLock lock;
        pct  = g_state.positionPct;
        area = g_state.orificeAreaMm2;
        temp = g_state.temperature;
        hum  = g_state.humidity;
        spd  = g_state.motorSpeedStepsS;
        ms   = g_state.motionState;
        cal  = g_state.calibrated;
    }

    publishFloat("position",    pct,  "%.2f");
    publishFloat("area",        area, "%.3f");
    if (!isnan(temp)) publishFloat("temperature", temp, "%.1f");
    if (!isnan(hum))  publishFloat("humidity",    hum,  "%.1f");

    char spd_s[16]; snprintf(spd_s, sizeof(spd_s), "%lu", (unsigned long)spd);
    publishStr("speed", spd_s);

    // Motion state string
    const char* msStr = "UNKNOWN";
    switch (ms) {
        case MotionState::IDLE:         msStr = "IDLE"; break;
        case MotionState::MOVING_OPEN:  msStr = "MOVING_OPEN"; break;
        case MotionState::MOVING_CLOSE: msStr = "MOVING_CLOSE"; break;
        case MotionState::CALIBRATING:  msStr = "CALIBRATING"; break;
        case MotionState::STALLED:      msStr = "STALLED"; break;
        case MotionState::FAULT:        msStr = "FAULT"; break;
        default: break;
    }
    publishStr("motion",     msStr);
    publishStr("calibrated", cal ? "1" : "0");

    // Full telemetry JSON
    snprintf(s_payloadBuf, sizeof(s_payloadBuf),
             "{\"pos\":%.2f,\"area\":%.3f,\"temp\":%.1f,\"hum\":%.1f,"
             "\"speed\":%lu,\"motion\":\"%s\",\"cal\":%d,\"ts\":%lu}",
             pct, area, temp, hum, (unsigned long)spd, msStr, (int)cal, (unsigned long)millis());
    publishStr("telemetry", s_payloadBuf);

    DBG("mqtt", "Published telemetry pos=%.1f%% area=%.2fmm2", pct, area);
}

static void taskMqtt(void*) {
    s_mqtt.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
    s_mqtt.setKeepAlive(30);
    DBG("mqtt", "MQTT task started, broker=%s:%d", MQTT_BROKER_HOST, MQTT_BROKER_PORT);

    uint32_t lastPublishMs = 0;

    while (true) {
        bool enabled; uint32_t interval;
        { StateLock lock; enabled = g_state.mqttEnabled; interval = g_state.mqttPublishIntervalMs; }

        if (enabled) {
            if (!ensureConnected()) {
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
            s_mqtt.loop();

            uint32_t now = millis();
            if ((now - lastPublishMs) >= interval) {
                publishAll();
                lastPublishMs = now;
            }
        } else {
            if (s_mqtt.connected()) {
                buildTopic("status");
                s_mqtt.publish(s_topicBuf, "offline", true);
                s_mqtt.disconnect();
                { StateLock lock; g_state.mqttConnected = false; }
                DBG("mqtt", "MQTT disabled — disconnected");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void taskMqttSelfTest() {
    Serial.printf("[TEST][mqtt    ] broker=%s:%d topic=%s\n",
                  MQTT_BROKER_HOST, MQTT_BROKER_PORT, MQTT_TOPIC_BASE);
}

void taskMqttStart() {
    xTaskCreatePinnedToCore(taskMqtt, "mqtt", STACK_MQTT, nullptr, PRI_MQTT, nullptr, CORE_0);
}
