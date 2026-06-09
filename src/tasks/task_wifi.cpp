// =============================================================================
// task_wifi.cpp — WiFi connect and reconnect task.
// Mirrors environment monitor pattern exactly.
// =============================================================================

#include "task_wifi.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <WiFi.h>

static void taskWifi(void*) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    DBG("wifi", "Connecting to %s", WIFI_SSID);

    while (true) {
        bool connected = (WiFi.status() == WL_CONNECTED);
        { StateLock lock; g_state.wifiConnected = connected; }

        if (!connected) {
            DBG("wifi", "Not connected — retrying");
            WiFi.disconnect();
            WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
            vTaskDelay(pdMS_TO_TICKS(WIFI_RECONNECT_MS));
        } else {
            DBG("wifi", "Connected: %s", WiFi.localIP().toString().c_str());
            // Check every 30 s while connected
            vTaskDelay(pdMS_TO_TICKS(30000));
        }
    }
}

void taskWifiSelfTest() {
    Serial.println("[TEST][wifi    ] WiFi credentials defined: " WIFI_SSID);
}

void taskWifiStart() {
    xTaskCreatePinnedToCore(taskWifi, "wifi", STACK_WIFI, nullptr, PRI_WIFI, nullptr, CORE_0);
}
