// =============================================================================
// shared_state.cpp — Global definitions for shared state, mutex, and queues.
// =============================================================================

#include "shared_state.h"
#include <cstdarg>

OrificeState        g_state;
SemaphoreHandle_t   g_stateMutex    = nullptr;
QueueHandle_t       g_serialQueue   = nullptr;
QueueHandle_t       g_errorQueue    = nullptr;
QueueHandle_t       g_buttonQueue   = nullptr;
QueueHandle_t       g_motorCmdQueue = nullptr;

void pushError(ErrorSeverity severity, const char* fmt, ...) {
    ErrorEvent ev;
    ev.severity = severity;
    va_list args;
    va_start(args, fmt);
    vsnprintf(ev.message, sizeof(ev.message), fmt, args);
    va_end(args);
    // Non-blocking: drop if queue full (error handler will catch next one)
    xQueueSend(g_errorQueue, &ev, 0);
}
