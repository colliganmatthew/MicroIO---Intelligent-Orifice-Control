// =============================================================================
// task_button.cpp — Debounced polling for NEXT, BACK, CONFIRM buttons.
// Active LOW with internal pull-up. Posts ButtonEvent to g_buttonQueue.
// =============================================================================

#include "task_button.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <Arduino.h>

struct ButtonState {
    uint8_t     pin;
    ButtonEvent event;
    bool        lastState;
    uint32_t    lastChangeMs;
};

static ButtonState s_buttons[] = {
    { BTN_NEXT_PIN,    ButtonEvent::NEXT,    true, 0 },
    { BTN_BACK_PIN,    ButtonEvent::BACK,    true, 0 },
    { BTN_CONFIRM_PIN, ButtonEvent::CONFIRM, true, 0 },
};

static void taskButton(void*) {
    for (auto& b : s_buttons) {
        pinMode(b.pin, INPUT_PULLUP);
    }
    DBG("button", "Button task started");

    while (true) {
        uint32_t now = millis();
        for (auto& b : s_buttons) {
            bool current = (digitalRead(b.pin) == HIGH);   // HIGH = not pressed (pull-up)
            if (current != b.lastState && (now - b.lastChangeMs) > BTN_DEBOUNCE_MS) {
                b.lastState    = current;
                b.lastChangeMs = now;
                if (!current) {    // Falling edge = button pressed
                    xQueueSend(g_buttonQueue, &b.event, 0);
                    DBG("button", "Event=%d", (int)b.event);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));   // 100 Hz poll
    }
}

void taskButtonSelfTest() {
    Serial.printf("[TEST][button  ] NEXT=%d BACK=%d CONFIRM=%d\n",
                  BTN_NEXT_PIN, BTN_BACK_PIN, BTN_CONFIRM_PIN);
}

void taskButtonStart() {
    xTaskCreatePinnedToCore(taskButton, "button", STACK_BUTTON, nullptr, PRI_BUTTON, nullptr, CORE_1);
}
