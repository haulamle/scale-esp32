#pragma once
#include <cstdint>
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
void test_enter_critical();
void test_exit_critical();
#define portENTER_CRITICAL(mux) test_enter_critical()
#define portEXIT_CRITICAL(mux) test_exit_critical()
void delayMicroseconds(uint32_t us);
