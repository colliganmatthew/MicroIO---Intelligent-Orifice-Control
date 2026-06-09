// =============================================================================
// main.cpp — Intelligent Orifice Controller entry point.
//
// Boot sequence:
//   1. Serial init + banner
//   2. Create all FreeRTOS primitives (mutex, queues)
//   3. Optionally run self-tests (RUN_SELF_TESTS in config.h)
//   4. Launch all tasks in priority order
//
// Based on MicroIO FreeRTOS template + environment monitor patterns.
// =============================================================================

#include <Arduino.h>
#include "config.h"
#include "core/shared_state.h"
#include "core/debug.h"

// Task headers
#include "tasks/task_wifi.h"
#include "tasks/task_dht.h"
#include "tasks/task_encoder.h"
#include "tasks/task_motor.h"
#include "tasks/task_button.h"
#include "tasks/task_serial.h"
#include "tasks/task_scpi.h"
#include "tasks/task_mqtt.h"
#include "tasks/task_display.h"
#include "tasks/task_error.h"

// ---------------------------------------------------------------------------
// Arduino setup — runs on Core 1, before scheduler starts
// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(300);   // Let USB enumerate on S3/C3

    Serial.println("\n================================================");
    Serial.println("  MicroIO Intelligent Orifice Controller");
    Serial.printf( "  Version : %s\n", DEVICE_VERSION);
    Serial.printf( "  Board   : %s\n", DEVICE_NAME);
    Serial.printf( "  Heap    : %u bytes free\n", (unsigned)esp_get_free_heap_size());
    Serial.println("================================================\n");

    // ---- Create FreeRTOS primitives ----------------------------------------
    g_stateMutex    = xSemaphoreCreateMutex();
    g_serialQueue   = xQueueCreate(16,  sizeof(char[128]));
    g_errorQueue    = xQueueCreate(8,   sizeof(ErrorEvent));
    g_buttonQueue   = xQueueCreate(8,   sizeof(ButtonEvent));
    g_motorCmdQueue = xQueueCreate(4,   sizeof(MotorCommand));

    configASSERT(g_stateMutex);
    configASSERT(g_serialQueue);
    configASSERT(g_errorQueue);
    configASSERT(g_buttonQueue);
    configASSERT(g_motorCmdQueue);

    // ---- Self-tests ---------------------------------------------------------
#if RUN_SELF_TESTS
    Serial.println("-- Self-tests --");
    taskWifiSelfTest();
    taskDhtSelfTest();
    taskEncoderSelfTest();
    taskMotorSelfTest();
    taskButtonSelfTest();
    taskSerialSelfTest();
    taskScpiSelfTest();
    taskMqttSelfTest();
    taskDisplaySelfTest();
    taskErrorSelfTest();
    Serial.println("-- Self-tests complete --\n");
#endif

    // ---- Launch tasks -------------------------------------------------------
    // Error handler first — it must be ready to receive from any other task
    taskErrorStart();

    // Core 0: comms + sensor + motor
    taskWifiStart();
    taskSerialStart();
    taskScpiStart();
    taskDhtStart();
    taskEncoderStart();
    taskMotorStart();
    taskMqttStart();

    // Core 1: UI
    taskButtonStart();
    taskDisplayStart();

    Serial.println("All tasks launched. Send SYST:HELP? for SCPI commands.\n");
}

// ---------------------------------------------------------------------------
// loop() — idle, watchdog fed by FreeRTOS
// ---------------------------------------------------------------------------
void loop() {
    vTaskDelay(pdMS_TO_TICKS(10000));
}
