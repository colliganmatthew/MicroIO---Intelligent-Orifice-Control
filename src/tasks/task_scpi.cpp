// =============================================================================
// task_scpi.cpp — Reads lines from g_serialQueue, dispatches via registry.
// Identical dispatch pattern to environment monitor.
// =============================================================================

#include "task_scpi.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include "../scpi/scpi_commands.h"
#include <Arduino.h>

static char s_line[128];

static void dispatch(const char* raw) {
    // Trim leading whitespace and uppercase
    char cmd[128];
    const char* src = raw;
    while (*src == ' ') src++;
    int i = 0;
    while (*src && i < (int)sizeof(cmd) - 1) {
        cmd[i++] = toupper((unsigned char)*src++);
    }
    cmd[i] = '\0';
    if (cmd[0] == '\0') return;

    DBG("scpi", "dispatch: \"%s\"", cmd);

    for (int j = 0; j < g_scpiRegistrySize; j++) {
        const char* regCmd = g_scpiRegistry[j].command;
        // Match on base token (before '?' for queries, before ' ' for setters)
        size_t len = strlen(regCmd);
        // Strip trailing '?' from registry key for matching
        char regBase[64]; strncpy(regBase, regCmd, sizeof(regBase));
        char* qmark = strchr(regBase, '?'); if (qmark) *qmark = '\0';
        if (strncasecmp(cmd, regBase, strlen(regBase)) == 0) {
            const char* resp = g_scpiRegistry[j].handler(cmd);
            if (resp) {
                Serial.println(resp);
            }
            return;
        }
    }
    Serial.printf("ERROR: unknown command \"%s\"\n", cmd);
}

static void taskScpi(void*) {
    DBG("scpi", "SCPI task started");
    while (true) {
        if (xQueueReceive(g_serialQueue, s_line, portMAX_DELAY) == pdTRUE) {
            dispatch(s_line);
        }
    }
}

void taskScpiSelfTest() {
    Serial.printf("[TEST][scpi    ] %d commands registered\n", g_scpiRegistrySize);
}

void taskScpiStart() {
    xTaskCreatePinnedToCore(taskScpi, "scpi", STACK_SCPI, nullptr, PRI_SCPI, nullptr, CORE_0);
}
