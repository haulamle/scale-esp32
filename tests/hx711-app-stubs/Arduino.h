#pragma once
#include "../ui-stubs/Arduino.h"
#include <cassert>
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
void test_enter_critical();void test_exit_critical();
#define portENTER_CRITICAL(mux) test_enter_critical()
#define portEXIT_CRITICAL(mux) test_exit_critical()
void delayMicroseconds(uint32_t);
using SemaphoreHandle_t=void*;
struct FakeQueue;
using QueueHandle_t=FakeQueue*;
constexpr int portMAX_DELAY=-1,pdTRUE=1,pdPASS=1;
#define pdMS_TO_TICKS(ms) (ms)
#define configASSERT(value) assert(value)
SemaphoreHandle_t xSemaphoreCreateMutex();
int xSemaphoreTake(SemaphoreHandle_t,int);int xSemaphoreGive(SemaphoreHandle_t);
QueueHandle_t xQueueCreate(unsigned,unsigned);
int xQueueReceive(QueueHandle_t,void*,int);int xQueueSend(QueueHandle_t,const void*,int);
unsigned uxQueueMessagesWaiting(QueueHandle_t);
int xTaskCreatePinnedToCore(void(*)(void*),const char*,unsigned,void*,unsigned,void*,int);
void vTaskDelay(uint32_t);
