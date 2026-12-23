#include "../QcmScale/src/scale/scale_core.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static scale_core_t fresh_scale(void) {
    scale_core_t s;
    scale_init(&s, (scale_calibration_t){0}, .01);
    return s;
}

int main(void) {
    assert(scale_decode24(0) == 0);
    assert(scale_decode24(0x7fffff) == 8388607);
    assert(scale_decode24(0x800000) == -8388608);
    assert(scale_decode24(0xffffff) == -1);
    assert(scale_decode24(0xff000001) == 1);
    int32_t empty[] = {1000, 1001, 999, 1000, 1000};
    scale_core_t s = fresh_scale();
    assert(!s.calibration.calibrated);
    assert(!scale_calibrate(&s, empty, 5, 1, 2000));
    assert(scale_tare(&s, empty, 5, 2000));
    assert(s.calibration.zero_offset == 1000);
    assert(!s.calibration.calibrated);
    for (int kg = 1; kg <= 20; kg++) {
        int32_t loaded[20];
        for (int i = 0; i < 20; i++) loaded[i] = 1000 + 20000 * kg;
        assert(scale_calibrate(&s, loaded, 20, kg, 2000));
        assert(s.calibration.factor == 20000);
        for (int i = 0; i < 4; i++) assert(scale_push(&s, 66000, i * 100));
        assert(s.weight == 3.25 && s.stable);
    }
    assert(scale_push(&s, 1001, 500));
    assert(s.weight == 0 && !s.stable);
    assert(!scale_push(&s, 8388607, 600));
    assert(!s.has_sample && !s.stable && isnan(s.weight));
    assert(!scale_push(&s, -8388608, 600));
    scale_push(&s, 66000, UINT32_MAX - 10);
    assert(scale_fresh(&s, 20, 2000));
    assert(!scale_fresh(&s, 2500, 2000));
    int32_t moving[] = {1000, 9000, 1000, 1000, 1000};
    double old_offset = s.calibration.zero_offset;
    assert(!scale_tare(&s, moving, 5, 2000));
    assert(s.calibration.zero_offset == old_offset);
    assert(!scale_calibrate(&s, empty, 5, 1, 2000));
    assert(!scale_calibrate(&s, empty, 5, 0, 2000));
    assert(!scale_calibrate(&s, empty, 5, NAN, 2000));
    int32_t negative[] = {-19000, -19000, -19000, -19000, -19000};
    assert(scale_calibrate(&s, negative, 5, 1, 2000));
    assert(s.calibration.factor == -20000);
    scale_push(&s, -39000, 900);
    assert(s.weight == 2);
    scale_calibration_t invalid = {NAN, 1, true, true};
    assert(!scale_valid_calibration(&invalid));
    invalid = (scale_calibration_t){0, 0, true, true};
    assert(!scale_valid_calibration(&invalid));
    s = fresh_scale();
    assert(!scale_tare(&s, empty, 0, 2000));
    puts("PASS: signed ADC, zero, 1..20 kg calibration, negative polarity, stability, timeout, invalid samples");
}
