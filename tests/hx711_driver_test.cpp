#include "../QcmScale/src/scale/Hx711.h"
#include <cassert>
#include <cstdio>
#include <vector>
struct Fake {
    uint32_t bits=0;bool ready=true,ack=true,reading=false,critical=false;
    unsigned pulses=0,high=0,config_step=0,fail_step=0;uint32_t us=0,rise=0;
    std::vector<unsigned> high_times;
} f;
static esp_err_t config_result(){return ++f.config_step==f.fail_step?-1:ESP_OK;}
esp_err_t gpio_reset_pin(gpio_num_t pin){assert(pin==6||pin==43);return config_result();}
esp_err_t gpio_set_direction(gpio_num_t pin,int mode){assert((pin==6&&mode==GPIO_MODE_INPUT)||(pin==43&&mode==GPIO_MODE_OUTPUT));return config_result();}
esp_err_t gpio_set_pull_mode(gpio_num_t pin,int mode){assert(pin==6&&mode==GPIO_PULLUP_ONLY);return config_result();}
esp_err_t gpio_set_level(gpio_num_t pin,int level){
    assert(pin==43);
    if(f.reading){assert(f.critical);if(level&&!f.high){++f.pulses;f.rise=f.us;}if(!level&&f.high)f.high_times.push_back(f.us-f.rise);}
    f.high=level;return config_result();
}
int gpio_get_level(gpio_num_t pin){
    assert(pin==6);
    if(!f.pulses)return f.ready?0:1;
    if(f.pulses<=24)return (f.bits>>(24-f.pulses))&1;
    assert(f.pulses==25);return f.ack?1:0;
}
void test_enter_critical(){assert(!f.critical);f.critical=true;}
void test_exit_critical(){assert(f.critical);f.critical=false;}
void delayMicroseconds(uint32_t us){f.us+=us;}
void esp_rom_delay_us(uint32_t us){f.us+=us;}
static void prepare(Hx711 &adc,uint32_t bits,bool ready=true,bool ack=true){
    f=Fake{};adc.begin();assert(f.high==0&&f.us>=80);f.bits=bits;f.ready=ready;f.ack=ack;f.reading=true;
}
int main(){
    Hx711 adc(6,43);int32_t raw=12345;
    prepare(adc,0,false);assert(!adc.read(raw)&&raw==12345&&f.pulses==0&&!f.critical);
    for(uint32_t bits:{0u,1u,0x123456u,0x7fffffu,0x800000u,0xffffffu}){
        prepare(adc,bits);assert(adc.read(raw));assert(raw==scale_decode24(bits));assert(f.pulses==25&&f.high==0&&!f.critical);
        assert(f.high_times.size()==25);for(auto us:f.high_times)assert(us>=1&&us<=50);
    }
    prepare(adc,0,true,false);raw=12345;
    assert(!adc.read(raw)&&"DOUT stuck low / missing SCK must not become a valid zero reading");
    assert(raw==12345&&f.pulses==25&&f.high==0&&!f.critical);
    assert(adc.result()==Hx711Result::NoAcknowledge);
    prepare(adc,0,false);assert(!adc.read(raw)&&adc.result()==Hx711Result::Waiting);
    prepare(adc,0);assert(adc.read(raw)&&adc.result()==Hx711Result::Sample&&raw==0);
    for(unsigned failure=1;failure<=8;++failure){
        f=Fake{};f.fail_step=failure;assert(!adc.begin());raw=12345;
        assert(!adc.initialized()&&!adc.read(raw)&&adc.result()==Hx711Result::GpioError&&raw==12345);
    }
    puts("PASS: actual HX711 driver, ready gate, signed 24-bit/zero, 25 pulses, critical section, SCK low, missing clock acknowledgement and all 8 GPIO init failure paths");
}
