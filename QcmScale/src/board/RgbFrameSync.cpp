#include "RgbFrameSync.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"
#include "esp_lcd_panel_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
namespace {
portMUX_TYPE frame_mux=portMUX_INITIALIZER_UNLOCKED;
uint32_t frame_sequence=0,presented=0,last_wait_us=0,max_wait_us=0;
uint32_t sequence() {
    portENTER_CRITICAL(&frame_mux);uint32_t value=frame_sequence;portEXIT_CRITICAL(&frame_mux);return value;
}
const char *reset_text() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:return "Bật nguồn";
        case ESP_RST_BROWNOUT:return "Brownout / sụt nguồn";
        case ESP_RST_PANIC:return "Lỗi chương trình (panic)";
        case ESP_RST_TASK_WDT:case ESP_RST_INT_WDT:case ESP_RST_WDT:return "Watchdog";
        case ESP_RST_SW:return "Khởi động bằng phần mềm";
        default:return "Khác";
    }
}
}
namespace RgbFrameSync {
bool IRAM_ATTR notify_vsync(void *task) {
    portENTER_CRITICAL_ISR(&frame_mux);++frame_sequence;portEXIT_CRITICAL_ISR(&frame_mux);
    BaseType_t wake=pdFALSE;
    if (task) vTaskNotifyGiveFromISR(static_cast<TaskHandle_t>(task),&wake);
    return wake==pdTRUE;
}
void present(void *panel,const void *pixels,int width,int height) {
    // IDF only writes back cache lines within the rectangle passed to draw_bitmap.
    // LVGL direct mode renders multiple areas and also copies previous dirty areas.
    // Submit the full framebuffer so DMA sees all those writes, not just the last area.
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(static_cast<esp_lcd_panel_handle_t>(panel),0,0,width,height,pixels));
    uint32_t submitted=sequence();int64_t start=esp_timer_get_time();
    // With direct PSRAM EDMA, IDF documents that an already-prefetched old frame can
    // be transmitted once more. Wait TWO fresh VSYNCs after submission before LVGL
    // is allowed to render into that old buffer again. Stale notifications do not count.
    while (uint32_t(sequence()-submitted)<2) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    uint32_t waited=uint32_t(esp_timer_get_time()-start);
    portENTER_CRITICAL(&frame_mux);++presented;last_wait_us=waited;
    if (waited>max_wait_us) max_wait_us=waited;portEXIT_CRITICAL(&frame_mux);
}
Metrics snapshot() {
    portENTER_CRITICAL(&frame_mux);
    Metrics result{frame_sequence,presented,last_wait_us,max_wait_us,0,nullptr};
    portEXIT_CRITICAL(&frame_mux);
    result.uptime_ms=uint64_t(esp_timer_get_time()/1000);result.reset_reason=reset_text();return result;
}
}
