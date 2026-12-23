// Compile the real driver functions extracted by prepare_rgb_driver_test.py.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IRAM_ATTR
#define RGB_LCD_NEEDS_SEPARATE_RESTART_LINK 1
#define CONFIG_LCD_RGB_RESTART_IN_VSYNC 1
#define LCD_FIFO_PRESERVE_SIZE_PX 17
#define LCD_GDMA_DESCRIPTOR_ALIGN 4
#define LCD_DMA_DESCRIPTOR_BUFFER_MAX_SIZE 4095
#define RGB_LCD_PANEL_BOUNCE_BUF_NUM 2
#define ESP_OK 0
#define ESP_ERR_NOT_SUPPORTED -1
#define ESP_CACHE_MSYNC_FLAG_DIR_C2M 1
#define ESP_CACHE_MSYNC_FLAG_UNALIGNED 2
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define __containerof(ptr,type,member) ((type*)((char*)(ptr)-offsetof(type,member)))
#define ESP_LOGV(...)
#define ESP_RETURN_ON_ERROR(expr,...) do{int e=(expr);if(e)return e;}while(0)
#define ESP_RETURN_ON_FALSE(cond,err,...) do{if(!(cond))return err;}while(0)
#define __attribute__(x)
#include "rgb_lcd_rotation_sw.h"
typedef int esp_err_t;
typedef struct {int unused;} esp_lcd_panel_t;
typedef bool (*esp_lcd_rgb_panel_draw_buf_complete_cb_t)(esp_lcd_panel_t*,void*,void*);
typedef struct Link {const uint8_t *buffer;size_t length;struct Link *next;int next_index;} Link;
typedef Link *gdma_link_list_handle_t;
typedef struct {size_t item_alignment,num_items;struct {bool check_owner;} flags;} gdma_link_list_config_t;
typedef struct {const uint8_t *buffer;size_t buffer_alignment,length;struct {bool mark_final,mark_eof,bypass_buffer_align_check;} flags;} gdma_buffer_mount_config_t;
typedef struct {
 esp_lcd_panel_t base;int num_fbs,fb_bits_per_pixel,x_gap,y_gap,rotate_mask,cur_fb_index;
 struct {int h_res,v_res;} timings;
 struct {bool fb_in_psram,stream_mode,fb_behind_cache;} flags;
 struct {void *dev;} hal;
 size_t fb_size,bb_size,int_mem_align,ext_mem_align,bounce_pos_px;
 uint8_t *fbs[3],*bounce_buffer[2];
 gdma_link_list_handle_t dma_fb_links[3],dma_bb_link;
#ifdef QCM_UPSTREAM
 gdma_link_list_handle_t dma_restart_link;
#else
 gdma_link_list_handle_t dma_restart_links[3];
#endif
 void *dma_chan,*user_ctx;
 esp_lcd_rgb_panel_draw_buf_complete_cb_t on_color_trans_done;
} esp_rgb_panel_t;
static Link links[32],*active;
static unsigned allocations,cache_interrupts;
static esp_rgb_panel_t *cache_panel;
static int expected_cache_front;
static size_t esp_dma_calculate_node_count(size_t len,size_t align,size_t max){(void)align;return (len+max-1)/max;}
static int gdma_new_link_list(const gdma_link_list_config_t *cfg,Link **out){assert(cfg->num_items);assert(allocations<32);*out=&links[allocations++];return 0;}
static int gdma_link_mount_buffers(Link *link,int idx,const gdma_buffer_mount_config_t *cfg,int count,void *unused){(void)unused;assert(idx==0&&count>0);link->buffer=cfg->buffer;link->length=cfg->length;return 0;}
static void gdma_link_concat(Link *a,int ai,Link *b,int bi){(void)ai;a->next=b;a->next_index=bi;}
static Link *gdma_link_get_head_addr(Link *a){return a;}
static void gdma_start(void *chan,Link *head){(void)chan;assert(head);active=head;}
static void gdma_reset(void *chan){(void)chan;}
static void lcd_ll_fifo_reset(void *dev){(void)dev;}
static bool lcd_rgb_panel_fill_bounce_buffer(esp_rgb_panel_t *p,uint8_t *b){(void)b;p->bounce_pos_px+=p->bb_size/(p->fb_bits_per_pixel/8);return false;}
static void lcd_rgb_panel_try_restart_transmission(esp_rgb_panel_t *panel);
static int esp_cache_msync(void *start,size_t len,unsigned flags){
 assert(cache_panel&&len==cache_panel->fb_size&&flags==3);
 assert(start==cache_panel->fbs[1]);
 // A real VSYNC is allowed to interrupt the slow cache writeback.
 assert(cache_panel->cur_fb_index==expected_cache_front);
 lcd_rgb_panel_try_restart_transmission(cache_panel);++cache_interrupts;
 assert(active->buffer==cache_panel->fbs[expected_cache_front]+34);
 return 0;
}
#include "driver_functions.inc"
int main(void){
 static uint8_t fbs[3][1024*600*2],bounce[2][1024*10*2];
 esp_rgb_panel_t p={0};p.fb_bits_per_pixel=16;p.fb_size=sizeof(fbs[0]);p.num_fbs=3;
 p.timings.h_res=1024;p.timings.v_res=600;p.flags.fb_in_psram=p.flags.stream_mode=true;
 p.int_mem_align=4;p.ext_mem_align=64;
 for(int i=0;i<3;i++){p.fbs[i]=fbs[i];memset(fbs[i],0x30+i,sizeof(fbs[i]));}
 assert(lcd_rgb_panel_init_trans_link(&p)==0);
 for(int n=0;n<100;n++){
  int i=n%3;p.cur_fb_index=i;lcd_rgb_panel_try_restart_transmission(&p);
  if(active->buffer!=fbs[i]+34||active->next!=p.dma_fb_links[i]||active->next_index!=1){
   printf("FAIL reproduced: selected FB%d, VSYNC restarted another framebuffer at cycle %d.\n",i,n);return 7;
  }
 }
 assert(allocations==6);
 p.cur_fb_index=0;p.flags.fb_behind_cache=true;cache_panel=&p;expected_cache_front=0;
 assert(rgb_panel_draw_bitmap(&p.base,0,0,1024,600,fbs[1])==0);
 assert(cache_interrupts==1&&p.cur_fb_index==1);
 lcd_rgb_panel_try_restart_transmission(&p);assert(active->buffer==fbs[1]+34);
 // The non-selected framebuffer can now be cleared without affecting the scan.
 memset(fbs[0],0,sizeof(fbs[0]));assert(active->buffer[0]==0x31&&active->next->buffer[1024*599*2]==0x31);
 esp_rgb_panel_t b={0};b.fb_bits_per_pixel=16;b.bb_size=sizeof(bounce[0]);b.int_mem_align=4;b.cur_fb_index=2;
 b.bounce_buffer[0]=bounce[0];b.bounce_buffer[1]=bounce[1];
 assert(lcd_rgb_panel_init_trans_link(&b)==0);lcd_rgb_panel_try_restart_transmission(&b);
 assert(active->buffer==bounce[0]+34&&active->next==b.dma_bb_link);
 puts("PASS: actual IDF driver functions: 100 alternating VSYNCs, FB0/1/2 restart prefix and chain, cache-writeback IRQ, front-buffer isolation, bounce fallback.");
 return 0;
}