#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { SCALE_WINDOW = 4, SCALE_MAX_SAMPLES = 32 };
typedef struct {
    double zero_offset;
    double factor;
    bool calibrated;
    bool zeroed;
} scale_calibration_t;

typedef struct {
    scale_calibration_t calibration;
    double window[SCALE_WINDOW];
    double weight;
    double stable_range;
    unsigned count;
    unsigned cursor;
    int32_t raw;
    uint32_t last_sample_ms;
    bool has_sample;
    bool stable;
} scale_core_t;

int32_t scale_decode24(uint32_t bits);
bool scale_valid_calibration(const scale_calibration_t *calibration);
void scale_init(scale_core_t *scale, scale_calibration_t calibration, double stable_range);
void scale_reset_window(scale_core_t *scale);
bool scale_push(scale_core_t *scale, int32_t raw, uint32_t now_ms);
bool scale_fresh(const scale_core_t *scale, uint32_t now_ms, uint32_t timeout_ms);
bool scale_tare(scale_core_t *scale, const int32_t *samples, size_t count, int32_t max_spread);
bool scale_calibrate(scale_core_t *scale, const int32_t *samples, size_t count,
                     double known_kg, int32_t max_spread);

#ifdef __cplusplus
}
#endif
