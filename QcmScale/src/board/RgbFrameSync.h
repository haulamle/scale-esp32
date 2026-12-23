#pragma once
#include <cstdint>
namespace RgbFrameSync {
struct Metrics {
    uint32_t vsyncs, presented, last_wait_us, max_wait_us;
    uint64_t uptime_ms;
    const char *reset_reason;
};
// Called only by the LVGL task after the last dirty area has been rendered.
void present(void *panel,const void *pixels,int width,int height);
// ISR entry: updates the frame sequence even before the LVGL task exists.
bool notify_vsync(void *task);
Metrics snapshot();
}
