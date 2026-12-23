#include "scale_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int32_t scale_decode24(uint32_t bits) {
    bits &= 0xffffffu;
    return (bits & 0x800000u) ? (int32_t)bits - 0x1000000 : (int32_t)bits;
}

bool scale_valid_calibration(const scale_calibration_t *calibration) {
    return calibration && isfinite(calibration->zero_offset) &&
        fabs(calibration->zero_offset) <= 8388607 && isfinite(calibration->factor) &&
        (!calibration->calibrated || (calibration->zeroed && fabs(calibration->factor) > 0.000001));
}

void scale_reset_window(scale_core_t *scale) {
    scale->count = scale->cursor = 0;
    scale->stable = false;
    scale->weight = NAN;
}

void scale_init(scale_core_t *scale, scale_calibration_t calibration, double stable_range) {
    memset(scale, 0, sizeof(*scale));
    if (scale_valid_calibration(&calibration)) scale->calibration = calibration;
    scale->stable_range = stable_range > 0 && isfinite(stable_range) ? stable_range : 0.01;
    scale_reset_window(scale);
}

bool scale_push(scale_core_t *scale, int32_t raw, uint32_t now_ms) {
    // ADC rail values indicate overload/disconnected analogue input.
    if (raw <= -8388608 || raw >= 8388607) {
        scale->has_sample = false;
        scale_reset_window(scale);
        return false;
    }
    scale->raw = raw;
    scale->last_sample_ms = now_ms;
    scale->has_sample = true;
    if (!scale->calibration.calibrated) return true;
    double weight = (raw - scale->calibration.zero_offset) / scale->calibration.factor;
    if (!isfinite(weight)) {
        scale_reset_window(scale);
        return false;
    }
    // Match the Pi display's near-zero dead band; test stability BEFORE rounding.
    scale->weight = fabs(weight) < 0.005 ? 0 : weight;
    scale->window[scale->cursor] = weight;
    scale->cursor = (scale->cursor + 1) % SCALE_WINDOW;
    if (scale->count < SCALE_WINDOW) scale->count++;
    double low = weight, high = weight;
    for (unsigned i = 0; i < scale->count; i++) {
        if (scale->window[i] < low) low = scale->window[i];
        if (scale->window[i] > high) high = scale->window[i];
    }
    scale->stable = scale->count == SCALE_WINDOW && high - low < scale->stable_range;
    return true;
}

bool scale_fresh(const scale_core_t *scale, uint32_t now_ms, uint32_t timeout_ms) {
    // Unsigned subtraction also works when millis() wraps.
    return scale->has_sample && (uint32_t)(now_ms - scale->last_sample_ms) < timeout_ms;
}

static int compare_raw(const void *left, const void *right) {
    int32_t a = *(const int32_t *)left, b = *(const int32_t *)right;
    return (a > b) - (a < b);
}

static bool sorted_samples(const int32_t *input, size_t count, int32_t max_spread,
                           int32_t output[SCALE_MAX_SAMPLES]) {
    if (!input || count < 5 || count > SCALE_MAX_SAMPLES || max_spread < 0) return false;
    for (size_t i = 0; i < count; i++) {
        if (input[i] <= -8388608 || input[i] >= 8388607) return false;
        output[i] = input[i];
    }
    qsort(output, count, sizeof(*output), compare_raw);
    return (int64_t)output[count - 1] - output[0] <= max_spread;
}

bool scale_tare(scale_core_t *scale, const int32_t *samples, size_t count, int32_t max_spread) {
    int32_t sorted[SCALE_MAX_SAMPLES];
    if (!sorted_samples(samples, count, max_spread, sorted)) return false;
    scale->calibration.zero_offset = count % 2 ? sorted[count / 2] :
        ((double)sorted[count / 2 - 1] + sorted[count / 2]) / 2;
    scale->calibration.zeroed = true;
    scale_reset_window(scale);
    return true;
}

bool scale_calibrate(scale_core_t *scale, const int32_t *samples, size_t count,
                     double known_kg, int32_t max_spread) {
    int32_t sorted[SCALE_MAX_SAMPLES];
    if (!scale->calibration.zeroed || !isfinite(known_kg) || known_kg <= 0 ||
        !sorted_samples(samples, count, max_spread, sorted)) return false;
    double sum = 0;
    for (size_t i = 1; i + 1 < count; i++) sum += sorted[i];
    double difference = sum / (count - 2) - scale->calibration.zero_offset;
    // Reject missing test weights and changes too close to ADC noise.
    if (fabs(difference) < 100) return false;
    double factor = difference / known_kg;
    if (!isfinite(factor) || fabs(factor) <= 0.000001) return false;
    scale->calibration.factor = factor; // Negative load-cell polarity is supported.
    scale->calibration.calibrated = true;
    scale_reset_window(scale);
    return true;
}
