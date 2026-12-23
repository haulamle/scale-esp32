#include "../QcmScale/src/app/App.h"
#include "../QcmScale/src/business/Service.h"
#include "driver/gpio.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <deque>
#include <vector>
#include <functional>
bool test_save_ok=true;unsigned test_saved=0;
struct FakeQueue {size_t size;std::deque<std::vector<unsigned char>> values;};
static std::vector<FakeQueue*> queues;
static uint32_t now_ms=0,bits=1000;
static bool ready=true,ack=true,reading=false,critical=false,gpio_ok=true;
static unsigned pulses=0,level=0,calls=0;
static void(*sensor_task)(void*);
static std::function<void()> tick;
struct Stop {};
uint32_t millis(){return now_ms;}
void delayMicroseconds(uint32_t){}void esp_rom_delay_us(uint32_t){}
void test_enter_critical(){assert(!critical);critical=true;}void test_exit_critical(){assert(critical);critical=false;}
esp_err_t gpio_reset_pin(gpio_num_t){return gpio_ok?ESP_OK:-1;}
esp_err_t gpio_set_direction(gpio_num_t,int){return ESP_OK;}
esp_err_t gpio_set_pull_mode(gpio_num_t,int){return ESP_OK;}
esp_err_t gpio_set_level(gpio_num_t pin,int high){assert(pin==43);if(reading&&high&&!level)++pulses;level=high;return ESP_OK;}
int gpio_get_level(gpio_num_t pin){assert(pin==6);if(!pulses)return ready?0:1;if(pulses<=24)return (bits>>(24-pulses))&1;assert(pulses==25);return ack?1:0;}
SemaphoreHandle_t xSemaphoreCreateMutex(){return reinterpret_cast<void*>(1);}
int xSemaphoreTake(SemaphoreHandle_t,int){return 1;}int xSemaphoreGive(SemaphoreHandle_t){return 1;}
QueueHandle_t xQueueCreate(unsigned,unsigned size){auto q=new FakeQueue{size,{}};queues.push_back(q);return q;}
int xQueueReceive(QueueHandle_t q,void* out,int){if(q->values.empty())return 0;memcpy(out,q->values.front().data(),q->size);q->values.pop_front();return 1;}
int xQueueSend(QueueHandle_t q,const void* in,int){if(!q->values.empty())return 0;auto p=static_cast<const unsigned char*>(in);q->values.emplace_back(p,p+q->size);return 1;}
unsigned uxQueueMessagesWaiting(QueueHandle_t q){return unsigned(q->values.size());}
int xTaskCreatePinnedToCore(void(*fn)(void*),const char* name,unsigned,void*,unsigned,void*,int){assert(!strcmp(name,"hx711"));sensor_task=fn;return pdPASS;}
void vTaskDelay(uint32_t ms){now_ms+=ms;tick();++calls;pulses=0;reading=true;}
namespace Business {void begin(){}bool admin(){return true;}void scan(const char*,const ScaleView&) {}}
static void reset(){
    for(auto q:queues)delete q;queues.clear();now_ms=0;bits=1000;ready=ack=gpio_ok=true;reading=critical=false;
    pulses=level=calls=0;test_saved=0;test_save_ok=true;sensor_task=nullptr;
}
static void run(){App::begin();assert(sensor_task);try{sensor_task(nullptr);}catch(const Stop&){}assert(!critical&&level==0);}
int main(){
    reset();ready=false;tick=[](){if(!calls)return;if(calls==8){auto v=App::snapshot();assert(!v.has_sample&&!v.calibrated&&!v.collecting);assert(v.sensor.initialized&&v.sensor.result==Hx711Result::Waiting&&!v.sensor.has_frame);throw Stop{};}};run();
    reset();gpio_ok=false;tick=[](){if(calls==2){auto v=App::snapshot();assert(!v.has_sample&&!v.sensor.initialized&&v.sensor.result==Hx711Result::GpioError);throw Stop{};}};run();
    reset();ack=false;tick=[](){if(calls==3){auto v=App::snapshot();assert(!v.has_sample&&!v.sensor.has_frame&&v.sensor.no_ack==3&&v.sensor.result==Hx711Result::NoAcknowledge);throw Stop{};}};run();
    reset();bits=0x7fffff;tick=[](){if(calls==2){auto v=App::snapshot();assert(!v.has_sample&&v.sensor.has_frame&&v.sensor.last_raw==8388607&&v.sensor.rejected==2&&v.sensor.frames==2);throw Stop{};}};run();
    reset();int stage=0;unsigned stage_at=0;
    tick=[&](){if(!calls)return;auto v=App::snapshot();
        if(stage==0){assert(v.has_sample&&!v.calibrated&&std::isnan(v.weight));App::zero();stage=1;}
        else if(stage==1&&v.zeroed&&!v.collecting){assert(v.zero_offset==1000&&!v.calibrated&&test_saved==1);bits=21000;App::calibrate(1);stage=2;}
        else if(stage==2&&v.calibrated&&!v.collecting){assert(v.factor==20000&&test_saved==2);stage=3;stage_at=calls;}
        else if(stage==3&&calls>=stage_at+5){assert(v.stable&&v.weight==1);ack=false;stage=4;}
        else if(stage==4){assert(!v.has_sample&&!v.stable&&!v.collecting&&std::isnan(v.weight)&&v.sensor.no_ack==1);throw Stop{};}
        assert(calls<80);
    };run();assert(stage==4);
    reset();stage=0;tick=[&](){if(!calls)return;auto v=App::snapshot();
        if(stage==0){App::zero();stage=1;}
        else if(stage==1&&v.collecting){ack=false;stage=2;}
        else if(stage==2){assert(!v.collecting&&!v.has_sample&&!v.zeroed&&test_saved==0);assert(strstr(v.message,"HX711"));throw Stop{};}
        assert(calls<10);
    };run();assert(stage==2);
    reset();test_save_ok=false;stage=0;tick=[&](){if(!calls)return;auto v=App::snapshot();
        if(stage==0){App::zero();stage=1;}
        else if(stage==1&&v.collecting)stage=2;
        else if(stage==2&&!v.collecting){assert(!v.zeroed&&!v.calibrated&&test_saved==0);assert(strstr(v.message,"NVS")==nullptr);assert(strstr(v.message,"Không lưu"));throw Stop{};}
        assert(calls<40);
    };run();assert(stage==2);
    reset();stage=0;stage_at=0;tick=[&](){if(!calls)return;auto v=App::snapshot();
        if(stage==0){assert(v.has_sample);ready=false;stage=1;stage_at=now_ms;}
        else if(now_ms-stage_at>=2100){assert(!v.stable&&std::isnan(v.weight));assert(uint32_t(now_ms-v.sample_ms)>=2000);assert(v.sensor.result==Hx711Result::Waiting&&v.sensor.frames==1);throw Stop{};}
        assert(calls<450);
    };run();
    puts("PASS: actual App sensor task: waiting, GPIO failure, no acknowledgement, saturated ADC, ZERO/calibrate/stable weight, immediate invalidation, calibration abort, NVS rollback and timeout");
}
