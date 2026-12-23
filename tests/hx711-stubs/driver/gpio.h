#pragma once
using gpio_num_t = int;
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
constexpr int GPIO_MODE_INPUT=1, GPIO_MODE_OUTPUT=2, GPIO_PULLUP_ONLY=1;
esp_err_t gpio_reset_pin(gpio_num_t);
esp_err_t gpio_set_direction(gpio_num_t,int);
esp_err_t gpio_set_pull_mode(gpio_num_t,int);
esp_err_t gpio_set_level(gpio_num_t,int);
int gpio_get_level(gpio_num_t);
