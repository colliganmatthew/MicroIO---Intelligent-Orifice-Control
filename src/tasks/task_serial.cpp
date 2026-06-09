// =============================================================================
// task_serial.cpp — Reads UART line by line, pushes to g_serialQueue.
// SCPI task consumes. Same pattern as environment monitor.
// =============================================================================

#include "task_serial.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <Arduino.h>

static char s_line[128];
static uint8_t s_idx = 0;

static void taskSerial(void*) {
    DBG("serial", "Serial task started at %d baud", 115200);
    while (true) {
        while (Serial.available()) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (s_idx > 0) {
                    s_line[s_idx] = '\0';
                    char copy[128];
                    strncpy(copy, s_line, sizeof(copy));
                    xQueueSend(g_serialQueue, copy, pdMS_TO_TICKS(10));
                    s_idx = 0;
                }
            } else if (s_idx < sizeof(s_line) - 1) {
                s_line[s_idx++] = c;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void taskSerialSelfTest() {
    Serial.println("[TEST][serial  ] Serial RX task ready");
}

void taskSerialStart() {
    xTaskCreatePinnedToCore(taskSerial, "serial", STACK_SERIAL, nullptr, PRI_SERIAL, nullptr, CORE_0);
}
