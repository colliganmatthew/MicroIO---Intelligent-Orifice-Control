// =============================================================================
// task_dht.cpp — DHT11 / DHT22 temperature and humidity sampling.
// DHT_TYPE is set in config.h (DHT11 or DHT22).
// =============================================================================

#include "task_dht.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <DHT.h>

static DHT s_dht(DHT_PIN, DHT_TYPE);

static void taskDht(void*) {
    s_dht.begin();
    DBG("dht", "Sensor started (type=%d pin=%d)", DHT_TYPE, DHT_PIN);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(DHT_SAMPLE_INTERVAL_MS));

        float t = s_dht.readTemperature();
        float h = s_dht.readHumidity();
        bool  ok = !isnan(t) && !isnan(h);

        { StateLock lock;
          g_state.temperature = ok ? t : NAN;
          g_state.humidity    = ok ? h : NAN;
          g_state.dhtOk       = ok;
        }

        if (ok) {
            DBG("dht", "T=%.1f°C  H=%.1f%%", t, h);
        } else {
            DBG("dht", "Read failed");
            pushError(ErrorSeverity::WARNING, "DHT read failed");
        }
    }
}

void taskDhtSelfTest() {
    Serial.printf("[TEST][dht     ] DHT pin=%d type=%d\n", DHT_PIN, DHT_TYPE);
}

void taskDhtStart() {
    xTaskCreatePinnedToCore(taskDht, "dht", STACK_DHT, nullptr, PRI_DHT, nullptr, CORE_0);
}
