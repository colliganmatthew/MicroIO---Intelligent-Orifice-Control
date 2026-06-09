#pragma once
// =============================================================================
// debug.h — DBG() macro: compile-time toggle, zero cost when disabled.
// Usage: DBG("motor", "target=%ld speed=%u", target, speed);
// Output: [DBG][motor    ] target=1024 speed=400
// =============================================================================

#include "config.h"

#if DEBUG_ENABLED
  #include <Arduino.h>
  #define DBG(tag, fmt, ...) \
      Serial.printf("[DBG][%-8s] " fmt "\n", (tag), ##__VA_ARGS__)
#else
  #define DBG(tag, fmt, ...) do {} while(0)
#endif
