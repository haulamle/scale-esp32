#pragma once
#include <Arduino.h>
#include "../scale/Hx711Diagnostics.h"

enum class Notice : uint8_t { Info, Success, Warning, Error };

struct ScaleView {
    double weight;
    double factor;
    double zero_offset;
    int32_t raw;
    uint32_t sample_ms;
    Hx711Diagnostics sensor;
    bool has_sample;
    bool calibrated;
    bool zeroed;
    bool stable;
    bool collecting;
    bool sending;
    bool network_ready;
    char device_id[40];
    uint32_t notice_serial;
    Notice notice;
    char message[320];
    char network[160];
};

namespace App {
void begin();
void busy(bool value);
void network(bool ready, const char *message, const char *device);
ScaleView snapshot();
void notify(const char *message,Notice kind=Notice::Info);
void zero();
void calibrate(double known_kg);
void send(const char *card_number);
}
