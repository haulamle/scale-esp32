#pragma once
#include <stdexcept>
using esp_lcd_panel_handle_t=void*;
int esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t,int,int,int,int,const void*);
#define ESP_ERROR_CHECK(expression) do{if((expression)!=0)throw std::runtime_error("driver error");}while(0)
