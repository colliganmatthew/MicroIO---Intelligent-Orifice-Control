// =============================================================================
// task_encoder.cpp — Reads quadrature encoder, updates shared position.
//
// Position percentage is computed from calibration endpoints stored in NVS.
// If not calibrated, positionPct is reported as 0 and orificeAreaMm2 = 0.
//
// The open area of a circular orifice partially covered by a sliding block is
// computed as the circular segment formula:
//
//   A(h) = R² * arccos((R-h)/R) - (R-h)*sqrt(2Rh - h²)
//
// where h is the exposed height and R is the orifice radius. For simplicity
// the linear travel maps 0→100% to the full diameter, so the computation is
// straightforward from the percentage value.
// =============================================================================

#include "task_encoder.h"
#include "../core/shared_state.h"
#include "../core/debug.h"
#include "../config.h"
#include <ESP32Encoder.h>
#include <math.h>

static ESP32Encoder s_encoder;

// ---------------------------------------------------------------------------
// Compute open area of a circle exposed by h mm from one edge.
// h ranges 0 (fully closed) to D (fully open = full circle area).
// ---------------------------------------------------------------------------
static float computeAreaMm2(float positionPct) {
    const float D = ORIFICE_DIAMETER_MM;
    const float R = D / 2.0f;
    // Full area as reference
    const float fullArea = M_PI * R * R;
    if (positionPct <= 0.0f) return 0.0f;
    if (positionPct >= 100.0f) return fullArea;

    float h = (positionPct / 100.0f) * D;   // exposed height in mm
    if (h > D) h = D;

    // Circular segment: A = R²·arccos((R-h)/R) - (R-h)·√(2Rh - h²)
    float cosArg = (R - h) / R;
    cosArg = constrain(cosArg, -1.0f, 1.0f);
    float area = (R * R) * acosf(cosArg) - (R - h) * sqrtf(fmaxf(0.0f, 2.0f * R * h - h * h));
    return fmaxf(0.0f, area);
}

static void taskEncoder(void*) {
    s_encoder.attachFullQuad(ENCODER_PIN_A, ENCODER_PIN_B);
    s_encoder.clearCount();
    DBG("encoder", "Attached A=%d B=%d", ENCODER_PIN_A, ENCODER_PIN_B);

    const float fullArea = M_PI * (ORIFICE_DIAMETER_MM / 2.0f) * (ORIFICE_DIAMETER_MM / 2.0f);
    { StateLock lock; g_state.orificeFullAreaMm2 = fullArea; }

    while (true) {
        long count = s_encoder.getCount();

        long   calMin, calMax;
        bool   calibrated;
        {
            StateLock lock;
            calMin     = g_state.calibration.encoderMin;
            calMax     = g_state.calibration.encoderMax;
            calibrated = g_state.calibrated;
            g_state.encoderCount = count;
        }

        float pct  = 0.0f;
        float area = 0.0f;

        if (calibrated && calMax != calMin) {
            pct = ((float)(count - calMin) / (float)(calMax - calMin)) * 100.0f;
            pct = constrain(pct, 0.0f, 100.0f);
            area = computeAreaMm2(pct);
        }

        { StateLock lock;
          g_state.positionPct    = pct;
          g_state.orificeAreaMm2 = area;
        }

        DBG("encoder", "count=%ld  pos=%.1f%%  area=%.2fmm2", count, pct, area);
        vTaskDelay(pdMS_TO_TICKS(50));   // 20 Hz update
    }
}

void taskEncoderSelfTest() {
    Serial.printf("[TEST][encoder ] pins A=%d B=%d\n", ENCODER_PIN_A, ENCODER_PIN_B);
}

void taskEncoderStart() {
    xTaskCreatePinnedToCore(taskEncoder, "encoder", STACK_ENCODER, nullptr, PRI_ENCODER, nullptr, CORE_0);
}
