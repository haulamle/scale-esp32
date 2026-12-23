#pragma once
#include <cstdint>
using BaseType_t=int;using TickType_t=uint32_t;using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define pdTRUE 1
#define pdFALSE 0
#define portMAX_DELAY UINT32_MAX
void fake_enter();void fake_exit();
#define portENTER_CRITICAL(x) fake_enter()
#define portEXIT_CRITICAL(x) fake_exit()
#define portENTER_CRITICAL_ISR(x) fake_enter()
#define portEXIT_CRITICAL_ISR(x) fake_exit()
