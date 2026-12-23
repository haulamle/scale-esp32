#include "../QcmScale/src/board/RgbFrameSync.h"
#include "freertos/task.h"
#include "esp_system.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <stdexcept>
static unsigned lock_depth=0,pending=0,waits=0,draws=0;
static int64_t time_us=100000;
static bool interrupt_during_draw=false,fail_draw=false;
static esp_reset_reason_t reset_reason=ESP_RST_POWERON;
static std::vector<uint16_t> frame(1024*600),dma;
static void *task=reinterpret_cast<void*>(1);
void fake_enter(){++lock_depth;}
void fake_exit(){assert(lock_depth>0);--lock_depth;}
void vTaskNotifyGiveFromISR(TaskHandle_t handle,BaseType_t *wake){assert(handle==task);++pending;*wake=pdTRUE;}
uint32_t ulTaskNotifyTake(BaseType_t clear,TickType_t timeout){
    assert(lock_depth==0&&clear==pdTRUE&&timeout==portMAX_DELAY);++waits;
    if(!pending){time_us+=77000;assert(RgbFrameSync::notify_vsync(task));}
    uint32_t value=pending;pending=0;return value;
}
int64_t esp_timer_get_time(){return time_us;}
esp_reset_reason_t esp_reset_reason(){return reset_reason;}
int esp_lcd_panel_draw_bitmap(void *panel,int x0,int y0,int x1,int y1,const void *pixels){
    assert(panel==reinterpret_cast<void*>(2));assert(x0==0&&y0==0&&x1==1024&&y1==600);assert(pixels==frame.data());++draws;
    if(fail_draw)return -1;
    dma=frame;
    if(interrupt_during_draw){time_us+=77000;assert(RgbFrameSync::notify_vsync(task));}
    return 0;
}
int main(){
    // IRQs may begin before LVGL's task has been created.
    assert(!RgbFrameSync::notify_vsync(nullptr));assert(pending==0);
    frame[50]=0xf800;frame[1024*599+50]=0x07e0;
    pending=50;interrupt_during_draw=true;unsigned previous_waits=waits;
    uint32_t sequence=RgbFrameSync::snapshot().vsyncs;
    RgbFrameSync::present(reinterpret_cast<void*>(2),frame.data(),1024,600);
    auto m=RgbFrameSync::snapshot();
    // One pre-submit IRQ and 50 stale notifications must not release the old buffer.
    assert(m.vsyncs-sequence==3&&waits-previous_waits==3&&m.presented==1);
    assert(dma[50]==0xf800&&dma[1024*599+50]==0x07e0);
    assert(m.last_wait_us==154000&&m.max_wait_us==154000);
    interrupt_during_draw=false;previous_waits=waits;sequence=m.vsyncs;
    frame[100]=0x001f;RgbFrameSync::present(reinterpret_cast<void*>(2),frame.data(),1024,600);
    m=RgbFrameSync::snapshot();assert(m.vsyncs-sequence==2&&waits-previous_waits==2&&m.presented==2);
    assert(dma[50]==0xf800&&dma[100]==0x001f&&dma[1024*599+50]==0x07e0);
    fail_draw=true;bool rejected=false;previous_waits=waits;
    try{RgbFrameSync::present(reinterpret_cast<void*>(2),frame.data(),1024,600);}catch(const std::runtime_error&){rejected=true;}
    assert(rejected&&waits==previous_waits&&RgbFrameSync::snapshot().presented==2);
    reset_reason=ESP_RST_BROWNOUT;assert(std::string(RgbFrameSync::snapshot().reset_reason).find("Brownout")!=std::string::npos);
    assert(lock_depth==0&&draws==3);
    puts("PASS: full-frame DMA/cache range, multiple dirty rows, stale notifications, IRQ during submit, two fresh VSYNCs, startup IRQ, driver failure and brownout diagnostics.");
}
