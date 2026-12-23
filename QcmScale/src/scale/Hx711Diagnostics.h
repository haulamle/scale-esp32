#pragma once
#include <stdint.h>

enum class Hx711Result : uint8_t { Waiting, Sample, NoAcknowledge, GpioError };

// Observations, not an inferred hardware diagnosis. GPIO levels are digital only.
struct Hx711Diagnostics {
    Hx711Result result = Hx711Result::Waiting;
    bool initialized = false;
    bool dout_high = true;
    bool has_frame = false;
    int32_t last_raw = 0;
    uint32_t frame_ms = 0;
    uint32_t frames = 0;
    uint32_t rejected = 0;
    uint32_t no_ack = 0;
};
