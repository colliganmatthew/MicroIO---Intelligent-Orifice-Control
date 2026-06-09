// =============================================================================
// task_error.cpp — Error event consumer and heap watchdog.
// Identical pattern to environment monitor.
// =============================================================================

#include "task_error.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <Arduino.h>

static const char* severityStr(ErrorSeverity s) {
    switch (s) {
        case ErrorSeverity::INFO:     return "INFO";
        case ErrorSeverity::WARNING:  return "WARN";
        case ErrorSeverity::ERROR:    return "ERROR";
        case ErrorSeverity::CRITICAL: return "CRIT";
        default:                      return "????";
    }
}

static void taskError(void*) {
    uint32_t lastHeapCheck = 0;
    ErrorEvent ev;

    while (true) {
        // Drain error queue
        while (xQueueReceive(g_errorQueue, &ev, 0) == pdTRUE) {
            Serial.printf("[%s] %s\n", severityStr(ev.severity), ev.message);
            { StateLock lock; strncpy(g_state.lastError, ev.message, sizeof(g_state.lastError)); }

            if (ev.severity == ErrorSeverity::CRITICAL) {
                Serial.println("!!! CRITICAL ERROR — halting motor !!!");
                MotorCommand mc{ MotorCommand::Type::STOP, 0, 0 };
                xQueueSend(g_motorCmdQueue, &mc, 0);
            }
        }

        // Heap watchdog
        uint32_t now = millis();
        if ((now - lastHeapCheck) >= ERROR_CHECK_MS) {
            lastHeapCheck = now;
            size_t free = esp_get_free_heap_size();
            { StateLock lock; g_state.freeHeap = free; g_state.uptimeMs = now; }

            if (free < HEAP_CRIT_BYTES) {
                pushError(ErrorSeverity::CRITICAL, "Heap critical: %u bytes", (unsigned)free);
            } else if (free < HEAP_WARN_BYTES) {
                pushError(ErrorSeverity::WARNING, "Heap low: %u bytes", (unsigned)free);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void taskErrorSelfTest() {
    Serial.printf("[TEST][error   ] warn=%u crit=%u\n", HEAP_WARN_BYTES, HEAP_CRIT_BYTES);
}

void taskErrorStart() {
    xTaskCreatePinnedToCore(taskError, "error", STACK_ERROR, nullptr, PRI_ERROR, nullptr, CORE_1);
}
