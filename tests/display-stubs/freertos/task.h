#pragma once
#include "FreeRTOS.h"
using TaskHandle_t=void*;
void vTaskNotifyGiveFromISR(TaskHandle_t,BaseType_t*);
uint32_t ulTaskNotifyTake(BaseType_t,TickType_t);
