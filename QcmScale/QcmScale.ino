#include <Arduino.h>
#include "src/board/esp_lv_adapter_arduino.h"
#include "src/app/App.h"
#include "src/ui/ScaleUi.h"

void setup() {
    // UART0 TX (GPIO43) is the HX711 clock. Never start Serial/UART0 here.
    // USB CDC remains available for flashing; runtime UART logs are disabled.
    esp_log_level_set("*", ESP_LOG_NONE);
    auto touch = touch_gt911_init();
    auto display = waveshare_esp32_s3_rgb_lcd_init();
    ESP_ERROR_CHECK(esp_lv_adapter_init(display, touch));
    App::begin();
    if (esp_lv_adapter_lock(-1)) {
        // USB and CAN share pins: select native USB, preserving USB flashing.
        IO_EXTENSION_Output(IO_EXTENSION_IO_5, 0);
        IO_EXTENSION_Output(IO_EXTENSION_IO_6, 1);
        IO_EXTENSION_Output(IO_EXTENSION_IO_2, 1);
        ScaleUi::create();
        esp_lv_adapter_unlock();
    }
}

void loop() { delay(1000); }
