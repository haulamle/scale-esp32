#pragma once
#include <Arduino.h>
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "scale_core.h"
#include "Hx711Diagnostics.h"

// Poll ready without blocking the UI/network tasks. One task owns both pins.
class Hx711 {
public:
    Hx711(int dout, int clock) : dout_(gpio_num_t(dout)), clock_(gpio_num_t(clock)) {}
    bool begin() {
        initialized_ = false;
        result_ = Hx711Result::GpioError;
        if (gpio_reset_pin(dout_) != ESP_OK ||
            gpio_set_direction(dout_, GPIO_MODE_INPUT) != ESP_OK ||
            gpio_set_pull_mode(dout_, GPIO_PULLUP_ONLY) != ESP_OK ||
            gpio_reset_pin(clock_) != ESP_OK ||
            gpio_set_level(clock_, 0) != ESP_OK ||
            gpio_set_direction(clock_, GPIO_MODE_OUTPUT) != ESP_OK ||
            gpio_set_level(clock_, 1) != ESP_OK) return false;
        delayMicroseconds(80); // Reset after ROM/UART activity on GPIO43.
        if (gpio_set_level(clock_, 0) != ESP_OK) return false;
        initialized_ = true;
        result_ = Hx711Result::Waiting;
        return true;
    }
    bool read(int32_t &raw) {
        if (!initialized_) { result_ = Hx711Result::GpioError; return false; }
        if (gpio_get_level(dout_)) { result_ = Hx711Result::Waiting; return false; }
        uint32_t bits = 0;
        // Preemption with SCK high for >60 us would power down the HX711.
        portENTER_CRITICAL(&mux_);
        esp_rom_delay_us(1); // DOUT ready -> first clock setup time >=0.1 us.
        for (int i = 0; i < 24; i++) {
            gpio_set_level(clock_, 1);
            esp_rom_delay_us(1);
            bits = (bits << 1) | gpio_get_level(dout_);
            gpio_set_level(clock_, 0);
            esp_rom_delay_us(1);
        }
        gpio_set_level(clock_, 1); // Pulse 25 selects channel A, gain 128.
        esp_rom_delay_us(1);
        gpio_set_level(clock_, 0);
        esp_rom_delay_us(1);
        // The HX711 must raise DOUT on pulse 25 (datasheet Fig. 2).
        // A stuck-low DOUT or an SCK not reaching HX711 otherwise looks like 0 kg.
        const bool acknowledged = gpio_get_level(dout_) != 0;
        portEXIT_CRITICAL(&mux_);
        if (!acknowledged) { result_ = Hx711Result::NoAcknowledge; return false; }
        raw = scale_decode24(bits);
        result_ = Hx711Result::Sample;
        return true;
    }
    Hx711Result result() const { return result_; }
    bool initialized() const { return initialized_; }
    bool dout_high() const { return gpio_get_level(dout_) != 0; }
private:
    gpio_num_t dout_, clock_;
    bool initialized_ = false;
    Hx711Result result_ = Hx711Result::Waiting;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};
