#include "ScaleUi.h"
#include "fonts/Fonts.h"
#include "assets/QcmLogo.h"
#include "../app/App.h"
#include "../business/Service.h"
#include "../board/RgbFrameSync.h"
#include "lvgl.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#if __has_include("../../config.h")
#include "../../config.h"
#else
#include "../../config.example.h"
#endif
namespace {
constexpr int WIDTH=1024,HEIGHT=600,HEADER=108,SIDEBAR=244;
enum Page {About=0,System=1,Calibration=2,Data=3};
const lv_color_t navy=lv_color_hex(0x00213e),blue=lv_color_hex(0x0083b5),paper=lv_color_hex(0xf7f7f7),
    ink=lv_color_hex(0x444444),green=lv_color_hex(0x00ff00),muted=lv_color_hex(0x607487);
lv_obj_t *home,*settings,*content,*pages[4],*nav[4],*keyboard;
lv_obj_t *body,*weight_row,*weight_label,*unit_label,*signal_label,*wifi_button,*logo,*banner,*banner_label,*zero_button,*countdown_label;
lv_obj_t *size_buttons[4],*size_labels[4],*size_prev,*size_next,*size_page;
lv_obj_t *admin_label,*pin_input,*unlock_button,*lock_button,*ssid_input,*password_input,*url_input,*key_input,*open_wifi;
lv_obj_t *setup_box,*setup_pin_input,*setup_confirm_input,*save_button,*sync_button,*connection_hint,*device_label,*lcd_label,*connection_note;
lv_obj_t *about_values[5],*data_details,*data_more,*calibration_overlay,*calib_admin_label,*calib_status,*calib_zero,*calib_factor,*calib_weight,*calib_mode,*calib_adc,*known_input,*calibrate_button,*calib_zero_button;
lv_obj_t *hx711_overlay,*hx711_details;
lv_obj_t *program_label,*summary_weight,*summary_pending,*summary_time,*summary_totals,*products,*card_input,*send_button;
lv_obj_t *settings_toast,*settings_toast_label;
lv_obj_t *history_label,*history_number,*retry_button,*confirmed_button,*pause_overlay=nullptr;
qcm::Text product_text,selected_record,history_text;
qcm::List<qcm::Size> choices;
uint32_t choices_revision=UINT32_MAX,connection_revision=0,notice_serial=0,toast_until=0;
Notice toast_kind=Notice::Info;
unsigned history_index=0;size_t choice_offset=0;
Page active_page=About;
bool settings_open=false,initial_checked=false,pause_acknowledged=false,stable_display=false;
double displayed_weight=NAN;
int setup_layout=-1,last_size=-2,last_slots=-1;
size_t last_offset=SIZE_MAX;
void refresh(lv_timer_t*);
void activity(lv_event_t*) {Business::interacted();}
void text(lv_obj_t *o,const char *value) {if(strcmp(lv_label_get_text(o),value))lv_label_set_text(o,value);}
void color(lv_obj_t *o,lv_color_t value) {if(lv_obj_get_style_bg_color(o,LV_PART_MAIN).full!=value.full)lv_obj_set_style_bg_color(o,value,0);}
void enabled(lv_obj_t *o,bool on) {
    if ((!lv_obj_has_state(o,LV_STATE_DISABLED))==on)return;
    if(on)lv_obj_clear_state(o,LV_STATE_DISABLED);else lv_obj_add_state(o,LV_STATE_DISABLED);
}
void visible(lv_obj_t *o,bool on) {
    if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)==!on)return;
    if(on)lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
}
lv_obj_t *panel(lv_obj_t *parent,int x,int y,int w,int h,lv_color_t bg,bool scroll=false) {
    auto o=lv_obj_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,bg,0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(o,0,0);lv_obj_set_style_radius(o,0,0);lv_obj_set_style_pad_all(o,0,0);
    if(!scroll)lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
    return o;
}
lv_obj_t *label(lv_obj_t *parent,const char *caption,int x,int y,int w,const lv_font_t *font=&qcm_font_vi_18,lv_color_t fg=ink) {
    auto o=lv_label_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);lv_obj_set_style_text_font(o,font,0);
    lv_obj_set_style_text_color(o,fg,0);lv_label_set_text(o,caption);return o;
}
lv_obj_t *button(lv_obj_t *parent,const char *caption,int x,int y,int w,int h,lv_event_cb_t cb,lv_color_t bg=blue,const lv_font_t *font=&qcm_font_vi_18) {
    auto o=lv_btn_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,bg,0);lv_obj_set_style_bg_color(o,lv_color_hex(0x8997a4),LV_STATE_DISABLED);
    lv_obj_set_style_radius(o,6,0);lv_obj_set_style_shadow_width(o,0,0);lv_obj_set_style_pad_all(o,4,0);
    auto l=label(o,caption,0,0,w-12,font,lv_color_white());lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);
    if(cb)lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(o,activity,LV_EVENT_CLICKED,nullptr);return o;
}
void hide_keyboard(lv_event_t*) {
    lv_keyboard_set_textarea(keyboard,nullptr);visible(keyboard,false);
    lv_obj_set_height(settings,HEIGHT);lv_obj_set_height(content,HEIGHT);
    for(auto page:pages)lv_obj_set_height(page,HEIGHT);
}
void show_page(Page page) {
    hide_keyboard(nullptr);active_page=page;settings_open=true;visible(home,false);visible(settings,true);
    for(int i=0;i<4;++i){visible(pages[i],i==page);color(nav[i],i==page?blue:navy);}
    Business::interacted();
}
void show_home(lv_event_t*) {hide_keyboard(nullptr);settings_open=false;visible(settings,false);visible(home,true);Business::interacted();}
void focus(lv_event_t *event) {
    auto o=lv_event_get_target(event);lv_keyboard_set_textarea(keyboard,o);
    bool numeric=o==card_input||o==known_input||o==pin_input||o==setup_pin_input||o==setup_confirm_input;
    lv_keyboard_set_mode(keyboard,numeric?LV_KEYBOARD_MODE_NUMBER:LV_KEYBOARD_MODE_TEXT_LOWER);
    visible(keyboard,true);lv_obj_move_foreground(keyboard);lv_obj_set_height(settings,340);lv_obj_set_height(content,340);
    for(auto page:pages)lv_obj_set_height(page,340);
    lv_obj_scroll_to_view(o,LV_ANIM_OFF);Business::interacted();
}
lv_obj_t *input(lv_obj_t *parent,const char *hint,const char *value,int x,int y,int w,int max,bool secret=false,const char *allowed=nullptr) {
    auto o=lv_textarea_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,48);
    lv_textarea_set_one_line(o,true);lv_textarea_set_max_length(o,max);lv_textarea_set_placeholder_text(o,hint);lv_textarea_set_text(o,value);
    if(allowed)lv_textarea_set_accepted_chars(o,allowed);lv_textarea_set_password_mode(o,secret);
    if(secret)lv_textarea_set_password_show_time(o,0);
    lv_obj_set_style_text_font(o,&qcm_font_vi_20,0);lv_obj_set_style_bg_color(o,lv_color_white(),0);lv_obj_set_style_text_color(o,ink,0);
    lv_obj_add_event_cb(o,focus,LV_EVENT_FOCUSED,nullptr);lv_obj_add_event_cb(o,focus,LV_EVENT_CLICKED,nullptr);return o;
}
lv_color_t size_color(const qcm::Size &s,size_t index) {
    if(s.color.size()==7 && s.color[0]=='#') {
        char *end=nullptr;auto value=strtoul(s.color.c_str()+1,&end,16);
        if(end && !*end)return lv_color_hex(value);
    }
    static const uint32_t palette[]={0x00ff00,0x358b9b,0x705252,0x262626};
    return lv_color_hex(s.input?0x262626:palette[index%4]);
}
void refresh_sizes(const Business::View &state) {
    if(choices_revision!=state.revision){choices_revision=state.revision;choices=Business::size_choices();}
    if(choice_offset>=choices.size())choice_offset=0;
    if(state.size!=last_size && state.size>=0 && size_t(state.size)<choices.size() &&
       (size_t(state.size)<choice_offset || size_t(state.size)>=choice_offset+4)) choice_offset=(size_t(state.size)/4)*4;
    last_size=state.size;
    size_t count=std::min(size_t(4),choices.size()-std::min(choice_offset,choices.size()));
    for(int i=0;i<4;++i){
        bool show=size_t(i)<count || (choices.empty()&&i==0);visible(size_buttons[i],show);if(!show)continue;
        unsigned slots=count?unsigned(count):1;
        if(last_slots!=int(slots)||last_offset!=choice_offset){
            lv_obj_set_pos(size_buttons[i],i*WIDTH/slots,446);lv_obj_set_size(size_buttons[i],WIDTH/slots,154);
            lv_obj_set_width(size_labels[i],WIDTH/slots-16);lv_obj_center(size_labels[i]);
        }
        if(choices.empty()){text(size_labels[i],"Chưa đồng bộ size");color(size_buttons[i],navy);enabled(size_buttons[i],false);}
        else {const auto &s=choices[choice_offset+i];text(size_labels[i],s.name.empty()?(s.input?"Đầu Vào":s.code.c_str()):s.name.c_str());
            color(size_buttons[i],size_color(s,choice_offset+i));enabled(size_buttons[i],true);
            int border=state.size==int(choice_offset+i)?0:2;
            if(lv_obj_get_style_border_width(size_buttons[i],0)!=border)lv_obj_set_style_border_width(size_buttons[i],border,0);}
    }
    last_slots=count?int(count):1;last_offset=choice_offset;
    visible(size_prev,choices.size()>4);visible(size_next,choices.size()>4);visible(size_page,choices.size()>4);
    enabled(size_prev,choice_offset>0);enabled(size_next,choice_offset+4<choices.size());
    char page[40];snprintf(page,sizeof(page),"%u/%u",unsigned(choice_offset/4+1),unsigned((choices.size()+3)/4));text(size_page,page);
}

enum class Icon {Book,Chip,Gear,Database,Back,Wifi};
void icon(lv_obj_t *parent,Icon type,int x,int y,lv_color_t fg) {
    auto o=panel(parent,x,y,type==Icon::Wifi?32:20,type==Icon::Wifi?32:20,fg);
    lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE);
    auto line=[&](const lv_point_t *points,int count,int width=1){auto l=lv_line_create(o);lv_line_set_points(l,points,count);
        lv_obj_set_style_line_color(l,fg,0);lv_obj_set_style_line_width(l,width,0);lv_obj_set_style_line_rounded(l,true,0);};
    static const lv_point_t book[]={{16,18},{4,18},{3,16},{3,3},{16,3},{16,14},{4,14}},book_mark[]={{6,6},{12,6}};
    static const lv_point_t chip[]={{5,5},{15,5},{15,15},{5,15},{5,5}},chip_inside[]={{8,8},{12,8},{12,12},{8,12},{8,8}};
    static const lv_point_t pin1[]={{7,2},{7,5}},pin2[]={{13,2},{13,5}},pin3[]={{7,15},{7,18}},pin4[]={{13,15},{13,18}},
        pin5[]={{2,7},{5,7}},pin6[]={{2,13},{5,13}},pin7[]={{15,7},{18,7}},pin8[]={{15,13},{18,13}};
    static const lv_point_t gear[]={{8,2},{12,2},{13,5},{16,4},{18,8},{16,10},{18,13},{16,16},{13,15},{12,18},{8,18},{7,15},{4,16},{2,13},{4,10},{2,8},{4,4},{7,5},{8,2}},
        ring[]={{10,7},{12,8},{13,10},{12,12},{10,13},{8,12},{7,10},{8,8},{10,7}};
    static const lv_point_t db[]={{4,5},{4,15},{6,17},{10,18},{14,17},{16,15},{16,5}},dbtop[]={{4,5},{6,3},{10,2},{14,3},{16,5},{14,7},{10,8},{6,7},{4,5}},
        dbmiddle[]={{4,10},{6,12},{10,13},{14,12},{16,10}};
    static const lv_point_t back[]={{7,4},{3,8},{7,12}},backcurve[]={{3,8},{13,8},{16,10},{16,14},{14,16},{7,16}};
    static const lv_point_t wifi1[]={{3,10},{7,7},{11,6},{16,5},{21,6},{25,7},{29,10}},
        wifi2[]={{7,15},{11,12},{16,11},{21,12},{25,15}},wifi3[]={{12,20},{16,18},{20,20}},wifidot[]={{16,25},{16,26}};
    switch(type){
    case Icon::Book:line(book,7);line(book_mark,2);break;
    case Icon::Chip:line(chip,5);line(chip_inside,5);for(auto pin:{pin1,pin2,pin3,pin4,pin5,pin6,pin7,pin8})line(pin,2);break;
    case Icon::Gear:line(gear,19);line(ring,9);break;
    case Icon::Database:line(db,7);line(dbtop,9);line(dbmiddle,5);break;
    case Icon::Back:line(back,3);line(backcurve,6);break;
    case Icon::Wifi:line(wifi1,7,3);line(wifi2,5,3);line(wifi3,3,3);line(wifidot,2,3);break;
    }
}
void data_detail(bool open){visible(data_details,open);visible(data_more,!open);lv_obj_scroll_to_y(pages[Data],0,LV_ANIM_OFF);}
void local_record_time(const char *iso,char *out,size_t length){
    int y,m,d,h,n,sec;
    if(!iso[0]){strlcpy(out,"Chưa có bản ghi",length);return;}
    if(!strchr(iso,'Z')||sscanf(iso,"%d-%d-%dT%d:%d:%d",&y,&m,&d,&h,&n,&sec)!=6||m<1||m>12||d<1||d>31||h<0||h>23||n<0||n>59||sec<0||sec>59){strlcpy(out,"Chưa đồng bộ giờ",length);return;}
    h+=7;if(h>=24){h-=24;++d;int days[]={31,28+int(y%4==0&&(y%100!=0||y%400==0)),31,30,31,30,31,31,30,31,30,31};
        if(d>days[m-1]){d=1;if(++m>12){m=1;++y;}}}
    snprintf(out,length,"%02d:%02d:%02d-%02d/%02d/%04d",h,n,sec,d,m,y);
}

void confirm_record(lv_event_t *event) {
    bool sent=lv_event_get_user_data(event)!=nullptr;
    if(!Business::admin()||selected_record.empty()){App::notify("Mở quản trị trước khi đối soát.",Notice::Warning);return;}
    static const char *buttons[]={"Hủy","Xác nhận",""};
    auto box=lv_msgbox_create(nullptr,"ĐỐI SOÁT CSV",sent?"Chỉ xác nhận sau khi đã thấy lần cân này trên scale-web.":
        "Chỉ gửi lại khi đã kiểm tra scale-web chưa có bản ghi. Có thể tạo bản ghi trùng nếu xác nhận sai.",buttons,true);
    lv_obj_set_width(box,660);lv_obj_center(box);lv_obj_set_style_text_font(box,&qcm_font_vi_20,0);
    lv_obj_set_style_text_font(lv_msgbox_get_text(box),&qcm_font_vi_20,0);lv_obj_set_style_text_font(lv_msgbox_get_btns(box),&qcm_font_vi_20,0);
    lv_obj_set_size(lv_msgbox_get_btns(box),600,58);
    struct Decision{qcm::Text id;bool sent;};auto decision=new Decision{selected_record,sent};
    lv_obj_add_event_cb(box,[](lv_event_t *e){auto o=lv_event_get_current_target(e);auto d=static_cast<Decision*>(lv_event_get_user_data(e));
        if(lv_msgbox_get_active_btn(o)==1)Business::reconcile(d->id.c_str(),d->sent);lv_msgbox_close(o);},LV_EVENT_VALUE_CHANGED,decision);
    lv_obj_add_event_cb(box,[](lv_event_t *e){delete static_cast<Decision*>(lv_event_get_user_data(e));},LV_EVENT_DELETE,decision);
}
void pause_notice() {
    if(pause_overlay)return;
    pause_overlay=panel(lv_layer_top(),0,0,WIDTH,HEIGHT,lv_color_black());lv_obj_set_style_bg_opa(pause_overlay,LV_OPA_TRANSP,0);
    auto box=panel(pause_overlay,207,110,610,340,lv_color_hex(0xff8500));lv_obj_set_style_radius(box,16,0);
    lv_obj_set_style_bg_grad_color(box,lv_color_hex(0xff9b00),0);lv_obj_set_style_bg_grad_dir(box,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_shadow_width(box,38,0);lv_obj_set_style_shadow_opa(box,LV_OPA_30,0);lv_obj_set_style_shadow_ofs_y(box,10,0);
    auto title=label(box,"Thông báo",148,18,250,&qcm_font_vi_bold_32,lv_color_white());lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    auto warning=panel(box,378,22,38,38,lv_color_hex(0xffe500));lv_obj_set_style_bg_opa(warning,LV_OPA_TRANSP,0);
    lv_obj_add_event_cb(warning,[](lv_event_t *e){auto ctx=lv_event_get_draw_ctx(e);lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
        lv_point_t triangle[]={{lv_coord_t(a.x1+19),lv_coord_t(a.y1+2)},{lv_coord_t(a.x1+2),lv_coord_t(a.y1+36)},{lv_coord_t(a.x1+36),lv_coord_t(a.y1+36)}};
        lv_draw_rect_dsc_t fill;lv_draw_rect_dsc_init(&fill);fill.bg_color=lv_color_hex(0xffeb00);lv_draw_triangle(ctx,&fill,triangle);
        lv_draw_line_dsc_t edge;lv_draw_line_dsc_init(&edge);edge.color=lv_color_black();edge.width=2;
        for(int i=0;i<3;++i)lv_draw_line(ctx,&edge,&triangle[i],&triangle[(i+1)%3]);},LV_EVENT_DRAW_MAIN,nullptr);
    auto mark=label(warning,"!",0,6,38,&qcm_font_vi_bold_24,lv_color_black());lv_obj_set_style_text_align(mark,LV_TEXT_ALIGN_CENTER,0);
    button(box,LV_SYMBOL_CLOSE,530,4,50,48,[](lv_event_t*){lv_obj_del(pause_overlay);pause_overlay=nullptr;pause_acknowledged=true;},lv_color_hex(0xff8500));
    auto message=label(box,"Quy trình đã tạm dừng!",18,155,574,&qcm_font_vi_bold_32,lv_color_white());lv_obj_set_style_text_align(message,LV_TEXT_ALIGN_CENTER,0);
    time_t local=time(nullptr)+7*3600;char stamp[64]="Chưa đồng bộ giờ";
    if(local>=1735689600){struct tm tm{};
#ifdef _WIN32
        gmtime_s(&tm,&local);
#else
        gmtime_r(&local,&tm);
#endif
        strftime(stamp,sizeof(stamp),"%d/%m/%Y, %H:%M:%S",&tm);
    }
    auto date=label(box,stamp,20,315,570,&qcm_font_vi_bold_20,lv_color_white());lv_obj_set_style_text_align(date,LV_TEXT_ALIGN_CENTER,0);
}
void refresh(lv_timer_t*) {
    auto scale=App::snapshot();auto state=Business::snapshot();bool fresh=scale.has_sample&&uint32_t(millis()-scale.sample_ms)<Config::SENSOR_TIMEOUT_MS;
    bool valid=fresh&&scale.calibrated&&std::isfinite(scale.weight);bool busy=scale.collecting||scale.sending;
    char b[640];
    refresh_sizes(state);
    lv_color_t bg=green;
    if(state.size>=0&&size_t(state.size)<choices.size())bg=size_color(choices[state.size],state.size);
    bool paused=!strcmp(state.status,"Paused");if(paused)bg=lv_color_hex(0x705252);color(body,bg);
    visible(weight_row,valid);visible(signal_label,!valid);
    if(valid){if(!stable_display||scale.stable||!std::isfinite(displayed_weight))displayed_weight=scale.weight;
        snprintf(b,sizeof(b),"%.2f",displayed_weight);text(weight_label,b);
        const lv_font_t *font=strlen(b)>6?&qcm_font_weight_128:&qcm_font_weight_224;
        if(lv_obj_get_style_text_font(weight_label,0)!=font)lv_obj_set_style_text_font(weight_label,font,0);
    }else {displayed_weight=NAN;text(signal_label,!fresh?"KHÔNG CÓ TÍN HIỆU CÂN":"CẦN HIỆU CHUẨN CÂN");}
    color(wifi_button,scale.network_ready?lv_color_hex(0x00b74a):lv_color_hex(0x8896a4));enabled(zero_button,fresh&&!busy);
    if(scale.notice_serial!=notice_serial){notice_serial=scale.notice_serial;toast_until=millis()+6500;toast_kind=scale.notice;
        lv_point_t measured;const lv_font_t *font=&qcm_font_vi_bold_24;
        lv_txt_get_size(&measured,scale.message,font,0,0,714,LV_TEXT_FLAG_NONE);
        if(measured.y>96){font=&qcm_font_vi_bold_20;lv_txt_get_size(&measured,scale.message,font,0,0,714,LV_TEXT_FLAG_NONE);}
        lv_obj_set_style_text_font(banner_label,font,0);lv_obj_set_height(banner_label,std::min(96,std::max(int(font->line_height),int(measured.y))));
        // LONG_DOT must see the new height before it shortens the new message.
        lv_obj_update_layout(banner_label);lv_label_set_text(banner_label,scale.message);text(settings_toast_label,scale.message);
    }
    bool toast=toast_until&&int32_t(toast_until-millis())>0;visible(banner,toast);visible(logo,!toast);
    visible(settings_toast,toast&&settings_open&&lv_obj_has_flag(keyboard,LV_OBJ_FLAG_HIDDEN));
    if(toast){color(banner,toast_kind==Notice::Success?lv_color_hex(0x00b74a):toast_kind==Notice::Error?lv_color_hex(0xffd1d1):
        toast_kind==Notice::Warning?lv_color_hex(0xff8500):blue);
        color(settings_toast,lv_obj_get_style_bg_color(banner,0));
        auto fg=lv_color_white();
        if(lv_obj_get_style_text_color(banner_label,0).full!=fg.full)lv_obj_set_style_text_color(banner_label,fg,0);
        if(lv_obj_get_style_text_color(settings_toast_label,0).full!=fg.full)lv_obj_set_style_text_color(settings_toast_label,fg,0);
    }
    if(state.pause_seconds)snprintf(b,sizeof(b),"Tự tạm dừng sau %u giây. Chạm để tiếp tục.",state.pause_seconds);else b[0]=0;
    text(countdown_label,b);
    if(!paused){pause_acknowledged=false;if(pause_overlay){lv_obj_del(pause_overlay);pause_overlay=nullptr;}}
    if(!settings_open&&paused&&!pause_acknowledged)pause_notice();
    if(connection_revision!=state.connection_revision){connection_revision=state.connection_revision;
        for(auto o:{password_input,key_input,setup_pin_input,setup_confirm_input})lv_textarea_set_text(o,"");}
    if(setup_layout!=int(state.setup_required)){
        setup_layout=int(state.setup_required);visible(setup_box,state.setup_required);
        for(auto o:{pin_input,unlock_button,lock_button})visible(o,!state.setup_required);
        int y=state.setup_required?758:604;lv_obj_set_y(save_button,y);lv_obj_set_y(sync_button,y);
        lv_obj_set_y(connection_hint,y+64);lv_obj_set_y(device_label,y+122);lv_obj_set_y(lcd_label,y+190);lv_obj_set_y(connection_note,y+286);
    }
    text(admin_label,state.setup_required?"Thiết lập lần đầu: đặt PIN ở cuối trang rồi lưu kết nối.":
        state.admin?"ĐÃ MỞ QUẢN TRỊ (5 phút)":"Nhập PIN hoặc quét thẻ quản trị để thay đổi cấu hình.");
    const char *calibration_hint=!state.admin?"Cần mở quản trị trong Hệ thống để hiệu chuẩn.":
        !fresh?"Chưa có ADC hợp lệ. Kiểm tra tín hiệu HX711 trước.":
        scale.collecting?"Đang lấy mẫu. Giữ yên cân và đợi hoàn tất.":
        scale.sending?"Đang ghi lần cân. Đợi xử lý xong để hiệu chuẩn.":
        !scale.zeroed?"Lấy hết tải, bấm ĐẶT ZERO và đợi thông báo ZERO thành công.":
        "Đã ZERO. Đặt quả cân chuẩn rồi bấm BẮT ĐẦU HIỆU CHUẨN.";
    visible(calib_admin_label,true);text(calib_admin_label,calibration_hint);
    enabled(save_button,state.settings_ready&&!state.connection_saving&&(state.setup_required||state.admin));
    for(auto o:{ssid_input,url_input,key_input,open_wifi,setup_pin_input,setup_confirm_input})enabled(o,!state.connection_saving);
    enabled(password_input,!state.connection_saving&&!lv_obj_has_state(open_wifi,LV_STATE_CHECKED));
    text(connection_hint,state.connection_saving?"Đang lưu cấu hình...":
        "Mật khẩu/key trống: giữ cũ. Chọn Wi-Fi không mật khẩu để xóa mật khẩu cũ.");
    snprintf(b,sizeof(b),"ID thiết bị: %s\nKết nối: %s",scale.device_id,scale.network);text(device_label,b);
    if(settings_open&&active_page==System){auto m=RgbFrameSync::snapshot();
        snprintf(b,sizeof(b),"LCD 12 MHz | VSYNC: %lu | Đã vẽ: %lu\nChờ đổi hình: %lu ms | Lâu nhất: %lu ms\nThời gian chạy: %llu giây | Khởi động: %s",
            (unsigned long)m.vsyncs,(unsigned long)m.presented,(unsigned long)(m.last_wait_us/1000),(unsigned long)(m.max_wait_us/1000),
            (unsigned long long)(m.uptime_ms/1000),m.reset_reason);text(lcd_label,b);
    }
    static char build_stamp[40]{};
    if(!build_stamp[0]){char month[4];int day,year;sscanf(__DATE__,"%3s %d %d",month,&day,&year);
        const char *months="JanFebMarAprMayJunJulAugSepOctNovDec";const char *position=strstr(months,month);
        snprintf(build_stamp,sizeof(build_stamp),"%04d-%02d-%02d " __TIME__,year,position?int((position-months)/3)+1:1,day);}
    text(about_values[0],"ESP32-S3-Touch-LCD-7B");text(about_values[1],"QCM ESP32 / 2026.12");
    text(about_values[2],build_stamp);text(about_values[3],"Tiếng Việt");text(about_values[4],scale.device_id);
    const auto &sensor=scale.sensor;
    const bool recent_frame=sensor.has_frame&&uint32_t(millis()-sensor.frame_ms)<Config::SENSOR_TIMEOUT_MS;
    const bool saturated=recent_frame&&(sensor.last_raw<=-8388608||sensor.last_raw>=8388607);
    const char *sensor_status=sensor.result==Hx711Result::GpioError?"LỖI GPIO":
        sensor.result==Hx711Result::NoAcknowledge?"LỖI CLOCK/DOUT":saturated?"ADC BÃO HÒA":"MẤT TÍN HIỆU";
    text(calib_status,!fresh?sensor_status:scale.collecting?"ĐANG LẤY MẪU":scale.calibrated?"SẴN SÀNG":"CHƯA HIỆU CHUẨN");
    int status_width=fresh&&scale.calibrated&&!scale.collecting?136:210;
    if(lv_obj_get_width(lv_obj_get_parent(calib_status))!=status_width){lv_obj_set_width(lv_obj_get_parent(calib_status),status_width);lv_obj_set_width(calib_status,status_width-8);}
    color(lv_obj_get_parent(calib_status),!fresh?lv_color_hex(0xd84a45):scale.collecting?lv_color_hex(0xff9800):scale.calibrated?lv_color_hex(0x4caf50):lv_color_hex(0x757575));
    snprintf(b,sizeof(b),"%.0f",scale.zero_offset);text(calib_zero,b);snprintf(b,sizeof(b),"%.0f",scale.factor);text(calib_factor,b);
    if(valid)snprintf(b,sizeof(b),"%.2f kg",scale.weight);else strlcpy(b,"---",sizeof(b));text(calib_weight,b);
    text(calib_mode,stable_display?"ỔN ĐỊNH":"LIÊN TỤC");
    if(fresh)snprintf(b,sizeof(b),"%ld",(long)scale.raw);
    else if(saturated)snprintf(b,sizeof(b),"%ld (bão hòa)",(long)sensor.last_raw);
    else strlcpy(b,"--",sizeof(b));text(calib_adc,b);
    if(!lv_obj_has_flag(hx711_overlay,LV_OBJ_FLAG_HIDDEN)){
        char raw_text[72];
        if(sensor.has_frame)snprintf(raw_text,sizeof(raw_text),"%ld%s",(long)sensor.last_raw,
            sensor.last_raw<=-8388608||sensor.last_raw>=8388607?" (bão hòa)":"");
        else strlcpy(raw_text,"Chưa nhận được khung ADC",sizeof(raw_text));
        const char *observation=!sensor.initialized?"Chưa khởi tạo được GPIO":
            sensor.result==Hx711Result::NoAcknowledge?"DOUT không lên HIGH sau xung thứ 25":
            fresh?"Đang nhận mẫu ADC hợp lệ":saturated?"Có khung ADC nhưng giá trị bão hòa":
            "Đang chờ DOUT xuống LOW để đọc";
        snprintf(b,sizeof(b),"DOUT: GPIO%d | SCK: GPIO%d | Công tắc: UART2\n"
            "Khởi tạo GPIO: %s | DOUT hiện: %s\n%s\n"
            "ADC gần nhất: %s\nKhung đọc: %lu | Bão hòa: %lu | Lỗi phản hồi: %lu\n\n"
            "Nếu chưa có dữ liệu: kiểm tra nguồn HX711, GND,\nDOUT vào GP6 và SCK vào TX của UART2.\n"
            "Thông tin này không đo được điện áp hoặc vị trí công tắc.",
            Config::HX711_DOUT,Config::HX711_SCK,sensor.initialized?"OK":"Lỗi",sensor.dout_high?"HIGH":"LOW",
            observation,raw_text,(unsigned long)sensor.frames,(unsigned long)sensor.rejected,(unsigned long)sensor.no_ack);
        text(hx711_details,b);
    }
    enabled(calibrate_button,state.admin&&fresh&&scale.zeroed&&!busy);enabled(calib_zero_button,fresh&&!busy);
    if(valid)snprintf(b,sizeof(b),"%.2f",scale.weight);else strlcpy(b,"---",sizeof(b));text(summary_weight,b);
    snprintf(b,sizeof(b),"%u",unsigned(state.pending+state.uncertain+state.rejected));text(summary_pending,b);
    local_record_time(state.last_time,b,sizeof(b));text(summary_time,b);
    snprintf(b,sizeof(b),"%s | %s",state.program,state.status);text(program_label,b);
    snprintf(b,sizeof(b),"Số lần: %u | Nhập: %.3f kg | Xuất: %.3f kg\nChờ gửi: %u | Chưa rõ: %u | Từ chối: %u",unsigned(state.count),state.input,state.output,unsigned(state.pending),unsigned(state.uncertain),unsigned(state.rejected));text(summary_totals,b);
    auto p=Business::product_options();if(p!=product_text){product_text=p;lv_dropdown_set_options(products,p.c_str());}
    if(state.product>=0&&lv_dropdown_get_selected(products)!=state.product)lv_dropdown_set_selected(products,state.product);
    enabled(send_button,valid&&scale.stable&&scale.weight>0&&!busy&&state.ready&&lv_textarea_get_text(card_input)[0]);
    if(settings_open&&active_page==Data){qcm::Text id,h=Business::history(history_index,&id);selected_record=id;
        if(h!=history_text){history_text=h;text(history_label,h.c_str());}
        snprintf(b,sizeof(b),"LỊCH SỬ CSV #%u",history_index+1);text(history_number,b);}
    enabled(retry_button,state.admin&&!selected_record.empty());enabled(confirmed_button,state.admin&&!selected_record.empty());
    if(!initial_checked&&state.settings_ready){initial_checked=true;if(state.setup_required||state.connection_missing)show_page(System);}
}
}
namespace ScaleUi {
void create() {
    auto screen=lv_scr_act();lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_text_font(screen,&qcm_font_vi_20,0);
    home=panel(screen,0,0,WIDTH,HEIGHT,lv_color_white());body=panel(home,0,HEADER,WIDTH,HEIGHT-HEADER,green);
    auto header=panel(home,0,0,WIDTH,HEADER,lv_color_white());
    wifi_button=button(header,"",0,4,122,48,[](lv_event_t*){show_page(System);},lv_color_hex(0x00b74a));icon(wifi_button,Icon::Wifi,45,7,lv_color_white());
    button(header,"Cài đặt",0,56,122,48,[](lv_event_t*){show_page(About);},blue,&qcm_font_vi_bold_24);
    zero_button=button(header,"ZERO",864,4,160,100,[](lv_event_t*){App::zero();},navy,&qcm_font_vi_bold_32);
    lv_obj_set_style_bg_color(zero_button,navy,LV_STATE_DISABLED);lv_obj_set_style_color_filter_opa(zero_button,LV_OPA_TRANSP,LV_STATE_DISABLED);
    logo=lv_img_create(header);lv_img_set_src(logo,&qcm_logo);lv_obj_align(logo,LV_ALIGN_CENTER,0,0);
    banner=panel(header,124,4,738,100,blue);lv_obj_set_style_radius(banner,4,0);
    banner_label=label(banner,"",12,5,714,&qcm_font_vi_bold_24,lv_color_white());lv_obj_set_style_text_align(banner_label,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(banner_label);lv_obj_set_height(banner_label,qcm_font_vi_bold_24.line_height);lv_label_set_long_mode(banner_label,LV_LABEL_LONG_DOT);
    weight_row=panel(body,0,38,WIDTH,282,green);lv_obj_set_style_bg_opa(weight_row,LV_OPA_TRANSP,0);
    lv_obj_set_layout(weight_row,LV_LAYOUT_FLEX);lv_obj_set_flex_flow(weight_row,LV_FLEX_FLOW_ROW);lv_obj_set_flex_align(weight_row,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_END,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_bottom(weight_row,21,0);lv_obj_set_style_pad_column(weight_row,40,0);
    weight_label=label(weight_row,"0.00",0,0,LV_SIZE_CONTENT,&qcm_font_weight_224,lv_color_white());
    unit_label=label(weight_row,"Kg",0,0,LV_SIZE_CONTENT,&qcm_font_unit_88,lv_color_white());
    signal_label=label(body,"KHÔNG CÓ TÍN HIỆU CÂN",16,138,992,&qcm_font_vi_bold_52,lv_color_white());lv_obj_set_style_text_align(signal_label,LV_TEXT_ALIGN_CENTER,0);
    countdown_label=label(body,"",12,310,1000,&qcm_font_vi_20,lv_color_white());lv_obj_set_style_text_align(countdown_label,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_add_flag(countdown_label,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(countdown_label,activity,LV_EVENT_CLICKED,nullptr);
    for(int i=0;i<4;++i){
        size_buttons[i]=button(home,"",i*256,446,256,154,nullptr,green,&qcm_font_vi_bold_32);
        lv_obj_add_event_cb(size_buttons[i],[](lv_event_t *e){size_t slot=size_t(lv_event_get_user_data(e));
            if(choice_offset+slot<choices.size())Business::select_size(int(choice_offset+slot));Business::interacted();},LV_EVENT_CLICKED,reinterpret_cast<void*>(size_t(i)));
        lv_obj_set_style_border_color(size_buttons[i],lv_color_white(),0);lv_obj_set_style_border_width(size_buttons[i],2,0);
        size_labels[i]=lv_obj_get_child(size_buttons[i],0);
    }
    size_prev=button(home,LV_SYMBOL_LEFT,4,556,42,40,[](lv_event_t*){if(choice_offset>=4){choice_offset-=4;choices_revision=UINT32_MAX;}},navy);
    size_next=button(home,LV_SYMBOL_RIGHT,978,556,42,40,[](lv_event_t*){if(choice_offset+4<choices.size()){choice_offset+=4;choices_revision=UINT32_MAX;}},navy);
    size_page=label(home,"",462,566,100,&qcm_font_vi_20,lv_color_white());lv_obj_set_style_text_align(size_page,LV_TEXT_ALIGN_CENTER,0);
    settings=panel(screen,0,0,WIDTH,HEIGHT,paper);auto sidebar=panel(settings,0,0,SIDEBAR,HEIGHT,navy);
    content=panel(settings,SIDEBAR,0,WIDTH-SIDEBAR,HEIGHT,paper);
    const char *names[]={"Giới thiệu","Hệ thống","Hiệu chuẩn","Dữ liệu"};
    const Icon symbols[]={Icon::Book,Icon::Chip,Icon::Gear,Icon::Database};
    for(int i=0;i<4;++i){
        nav[i]=button(sidebar,names[i],8,16+62*i,228,60,nullptr,navy);
        auto caption=lv_obj_get_child(nav[i],0);lv_obj_set_width(caption,164);lv_obj_align(caption,LV_ALIGN_LEFT_MID,40,0);lv_obj_set_style_text_align(caption,LV_TEXT_ALIGN_LEFT,0);
        icon(nav[i],symbols[i],14,20,lv_color_hex(0xb7ccdf));
        lv_obj_add_event_cb(nav[i],[](lv_event_t *e){show_page(Page(size_t(lv_event_get_user_data(e))));},LV_EVENT_CLICKED,reinterpret_cast<void*>(size_t(i)));
        pages[i]=panel(content,0,0,WIDTH-SIDEBAR,HEIGHT,paper,true);lv_obj_set_style_pad_all(pages[i],24,0);visible(pages[i],false);
    }
    auto back=button(sidebar,"Trở về",8,264,228,60,show_home,navy);auto back_text=lv_obj_get_child(back,0);
    lv_obj_set_width(back_text,164);lv_obj_align(back_text,LV_ALIGN_LEFT_MID,40,0);lv_obj_set_style_text_align(back_text,LV_TEXT_ALIGN_LEFT,0);icon(back,Icon::Back,14,20,lv_color_hex(0xb7ccdf));
    label(pages[About],"Thông tin thiết bị:",0,10,710,&qcm_font_vi_bold_20);
    auto info=panel(pages[About],0,40,730,232,paper);lv_obj_set_style_border_width(info,1,0);lv_obj_set_style_border_color(info,lv_color_hex(0xe2e5e9),0);lv_obj_set_style_radius(info,10,0);
    const char *keys[]={"Mẫu thiết bị:","Phiên bản:","Thời gian cập nhật:","Ngôn ngữ:","Số seri:"};
    for(int i=0;i<5;++i){
        label(info,keys[i],20,25+38*i,166,&qcm_font_vi_bold_16);about_values[i]=label(info,"",184,25+38*i,524,&qcm_font_vi_16);
        if(i<4)panel(info,20,54+38*i,688,1,lv_color_hex(0xeeeeee));
    }
    auto sys=pages[System];
    button(sys,"THOÁT",0,4,326,66,show_home,lv_color_hex(0xff0000),&qcm_font_vi_32);
    auto restart_button=button(sys,"KHỞI ĐỘNG LẠI",360,4,326,66,[](lv_event_t*){
        if(!Business::admin()){App::notify("Mở quản trị trước khi khởi động lại.",Notice::Warning);return;}
        static const char *actions[]={"Hủy","Khởi động lại",""};
        auto box=lv_msgbox_create(nullptr,"KHỞI ĐỘNG LẠI","Thiết bị sẽ khởi động lại và kết nối bằng cấu hình đã lưu.",actions,true);
        lv_obj_set_width(box,660);lv_obj_center(box);lv_obj_set_style_text_font(box,&qcm_font_vi_20,0);lv_obj_set_style_text_font(lv_msgbox_get_btns(box),&qcm_font_vi_20,0);lv_obj_set_size(lv_msgbox_get_btns(box),600,58);
        lv_obj_add_event_cb(box,[](lv_event_t *e){auto o=lv_event_get_current_target(e);if(lv_msgbox_get_active_btn(o)==1)Business::request_restart();lv_msgbox_close(o);},LV_EVENT_VALUE_CHANGED,nullptr);
    },lv_color_hex(0xf0e500),&qcm_font_vi_32);
    lv_obj_set_style_text_color(lv_obj_get_child(restart_button,0),ink,0);
    button(sys,"CHẨN ĐOÁN LCD",450,86,258,46,[](lv_event_t*){lv_obj_scroll_to_view(lcd_label,LV_ANIM_OFF);},navy);
    label(sys,"KẾT NỐI THIẾT BỊ",0,94,420,&qcm_font_vi_24);admin_label=label(sys,"",0,136,720);
    pin_input=input(sys,"PIN quản trị","",0,188,230,32,true);
    unlock_button=button(sys,"MỞ QUẢN TRỊ",246,188,282,48,[](lv_event_t*){bool ok=Business::unlock(lv_textarea_get_text(pin_input));lv_textarea_set_text(pin_input,"");hide_keyboard(nullptr);App::notify(ok?"Đã mở quyền quản trị.":"PIN chưa đúng hoặc đang tạm khóa.",ok?Notice::Success:Notice::Error);});
    lock_button=button(sys,"KHÓA",544,188,164,48,[](lv_event_t*){Business::lock();});
    auto c=Business::connection();label(sys,"Wi-Fi SSID (2.4 GHz)",0,264,340);label(sys,"Mật khẩu Wi-Fi",366,264,342);
    ssid_input=input(sys,"Tên Wi-Fi",c.ssid,0,292,342,32);password_input=input(sys,"Mật khẩu Wi-Fi","",366,292,342,64,true);
    label(sys,"URL API HTTPS",0,356,708);url_input=input(sys,"URL API",c.url,0,384,708,192);
    label(sys,"Access key",0,448,708);key_input=input(sys,"Access key","",0,476,708,192,true);
    open_wifi=lv_checkbox_create(sys);lv_obj_set_pos(open_wifi,0,542);lv_checkbox_set_text(open_wifi,"Wi-Fi không mật khẩu");lv_obj_set_style_text_font(open_wifi,&qcm_font_vi_20,0);lv_obj_set_style_text_color(open_wifi,ink,0);
    if(c.ssid[0]&&!c.password[0])lv_obj_add_state(open_wifi,LV_STATE_CHECKED);
    setup_box=panel(sys,0,596,708,140,lv_color_hex(0xe9f1f7));lv_obj_set_style_radius(setup_box,8,0);
    label(setup_box,"PIN ban đầu (6-12 số)",12,10,330);label(setup_box,"Nhập lại PIN",368,10,330);
    setup_pin_input=input(setup_box,"PIN ban đầu","",12,42,330,12,true,"0123456789");setup_confirm_input=input(setup_box,"Nhập lại PIN","",368,42,328,12,true,"0123456789");
    label(setup_box,"Ghi nhớ PIN để hiệu chuẩn và đổi kết nối trước khi web cấp PIN.",12,100,684);
    save_button=button(sys,"LƯU KẾT NỐI",0,758,342,50,[](lv_event_t*){
        hide_keyboard(nullptr);auto state=Business::snapshot();const char *pin=lv_textarea_get_text(setup_pin_input);
        if(state.setup_required&&strcmp(pin,lv_textarea_get_text(setup_confirm_input))){App::notify("Hai ô PIN chưa giống nhau.",Notice::Error);return;}
        Business::Connection next{};
        if(strlen(lv_textarea_get_text(ssid_input))>=sizeof(next.ssid)||strlen(lv_textarea_get_text(password_input))>=sizeof(next.password)||
           strlen(lv_textarea_get_text(url_input))>=sizeof(next.url)||strlen(lv_textarea_get_text(key_input))>=sizeof(next.key)){
            App::notify("Thông số quá dài. SSID tối đa 32 byte; mật khẩu tối đa 64 byte.",Notice::Error);return;}
        strlcpy(next.ssid,lv_textarea_get_text(ssid_input),sizeof(next.ssid));strlcpy(next.password,lv_textarea_get_text(password_input),sizeof(next.password));
        strlcpy(next.url,lv_textarea_get_text(url_input),sizeof(next.url));strlcpy(next.key,lv_textarea_get_text(key_input),sizeof(next.key));
        if(Business::save_connection(next,lv_obj_has_state(open_wifi,LV_STATE_CHECKED),pin))hide_keyboard(nullptr);
    },lv_color_hex(0x4caf50));
    sync_button=button(sys,"ĐỒNG BỘ LẠI CSV",366,758,342,50,[](lv_event_t*){Business::request_sync();});
    connection_hint=label(sys,"",0,822,708);device_label=label(sys,"",0,880,708);lcd_label=label(sys,"",0,918,708);
    connection_note=label(sys,"Cấu hình giữ qua tắt nguồn. Nếu màn hình chớp và thời gian chạy về 0, kiểm tra nguồn/cáp; xem nguyên nhân khởi động bên trên.",0,1014,708);
    auto cal=pages[Calibration];label(cal,"HIỆU CHUẨN CÂN",0,10,730,&qcm_font_vi_bold_20);
    auto metrics=panel(cal,20,48,690,252,lv_color_hex(0xeeeeee));lv_obj_set_style_radius(metrics,8,0);
    label(metrics,"TRẠNG THÁI HIỆU CHUẨN",20,28,250,&qcm_font_vi_bold_20);
    auto pill=panel(metrics,278,17,136,42,lv_color_hex(0x4caf50));lv_obj_set_style_radius(pill,22,0);
    calib_status=label(pill,"",4,9,128,&qcm_font_vi_bold_20,lv_color_white());lv_obj_set_style_text_align(calib_status,LV_TEXT_ALIGN_CENTER,0);
    auto metric=[&](const char *name,int x,int y,int w,int key_width){
        auto box=panel(metrics,x,y,w,44,lv_color_white());lv_obj_set_style_border_width(box,1,0);lv_obj_set_style_border_color(box,lv_color_hex(0xdddddd),0);lv_obj_set_style_radius(box,5,0);
        label(box,name,10,12,key_width,&qcm_font_vi_bold_18,lv_color_hex(0x555555));
        auto v=label(box,"",key_width+12,12,w-key_width-24,&qcm_font_vi_bold_18,lv_color_hex(0x2196f3));lv_obj_set_style_text_align(v,LV_TEXT_ALIGN_RIGHT,0);return v;
    };
    calib_zero=metric("HỆ SỐ ZERO",20,74,318,190);calib_factor=metric("HỆ SỐ KHỐI LƯỢNG",354,74,316,202);
    calib_weight=metric("KHỐI LƯỢNG HIỆN TẠI",20,128,318,202);calib_mode=metric("CHẾ ĐỘ",354,128,316,166);calib_adc=metric("ADC THÔ REALTIME",20,182,650,350);
    calibrate_button=button(cal,"BẮT ĐẦU HIỆU CHUẨN",20,318,690,48,[](lv_event_t*){visible(calibration_overlay,true);lv_obj_move_foreground(calibration_overlay);},lv_color_hex(0x4caf50),&qcm_font_vi_bold_20);
    calib_zero_button=button(cal,"ĐẶT ZERO",20,376,338,44,[](lv_event_t*){App::zero();},lv_color_hex(0x2196f3),&qcm_font_vi_bold_18);
    button(cal,"CHUYỂN ĐỔI CHẾ ĐỘ",374,376,336,44,[](lv_event_t*){stable_display=!stable_display;displayed_weight=NAN;
        App::notify(stable_display?"Chỉ cập nhật số cân khi ổn định. Áp dụng trong phiên hiện tại.":"Cập nhật số cân liên tục. Áp dụng trong phiên hiện tại.");},lv_color_hex(0x2196f3),&qcm_font_vi_bold_18);
    button(cal,"LÀM MỚI",20,430,338,44,[](lv_event_t*){refresh(nullptr);},lv_color_hex(0x757575),&qcm_font_vi_bold_18);
    button(cal,"KIỂM TRA HX711",374,430,336,44,[](lv_event_t*){visible(hx711_overlay,true);lv_obj_move_foreground(hx711_overlay);refresh(nullptr);},navy);
    calib_admin_label=label(cal,"",20,490,690);
    auto data=pages[Data];label(data,"Thông tin dữ liệu cân:",0,10,730,&qcm_font_vi_bold_20);
    auto row=[&](const char *name,int y){auto box=panel(data,0,y,730,50,lv_color_white());lv_obj_set_style_radius(box,11,0);
        lv_obj_set_style_border_width(box,1,0);lv_obj_set_style_border_color(box,lv_color_hex(0xe0e0e0),0);
        lv_obj_set_style_shadow_width(box,4,0);lv_obj_set_style_shadow_opa(box,LV_OPA_10,0);lv_obj_set_style_shadow_ofs_y(box,2,0);
        label(box,name,20,16,374,&qcm_font_vi_bold_16);return label(box,"",410,16,296,&qcm_font_vi_16);};
    summary_weight=row("Tổng khối lượng hiện tại (Kg):",44);summary_pending=row("Số lần cân đang lưu ngoại tuyến (mất mạng):",104);summary_time=row("Lần cân cuối cùng (Giờ/Ngày):",164);
    data_more=button(data,"CHI TIẾT DỮ LIỆU",0,244,260,44,[](lv_event_t*){data_detail(true);},blue);
    data_details=panel(data,0,0,730,1060,paper);visible(data_details,false);
    button(data_details,LV_SYMBOL_LEFT "  Tổng quan dữ liệu",0,0,270,44,[](lv_event_t*){data_detail(false);},navy);
    program_label=label(data_details,"",0,62,730,&qcm_font_vi_bold_20);summary_totals=label(data_details,"",0,96,730);
    label(data_details,"Sản phẩm / công đoạn",0,166,730);products=lv_dropdown_create(data_details);lv_obj_set_pos(products,0,196);lv_obj_set_size(products,730,48);lv_obj_set_style_text_font(products,&qcm_font_vi_20,0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(products),&qcm_font_vi_20,0);lv_obj_set_style_max_height(lv_dropdown_get_list(products),250,0);
    lv_obj_add_event_cb(products,[](lv_event_t*){Business::select_product(lv_dropdown_get_selected(products));},LV_EVENT_VALUE_CHANGED,nullptr);
    label(data_details,"Quét RDM6300 hoặc nhập mã thẻ:",0,270,730);card_input=input(data_details,"Mã thẻ RFID","",0,300,310,32,false,"0123456789");
    send_button=button(data_details,"GHI LẦN CÂN",330,300,400,48,[](lv_event_t*){App::send(lv_textarea_get_text(card_input));hide_keyboard(nullptr);});
    history_number=label(data_details,"",0,380,330,&qcm_font_vi_bold_20);
    button(data_details,"Mới hơn",350,368,180,48,[](lv_event_t*){if(history_index)--history_index;});button(data_details,"Cũ hơn",550,368,180,48,[](lv_event_t*){if(history_index<1999)++history_index;});
    history_label=label(data_details,"",0,434,730);
    retry_button=button(data_details,"GỬI LẠI",0,686,342,50,confirm_record);confirmed_button=button(data_details,"ĐÃ CÓ TRÊN WEB",366,686,342,50,nullptr);
    lv_obj_add_event_cb(confirmed_button,confirm_record,LV_EVENT_CLICKED,reinterpret_cast<void*>(1));
    label(data_details,"Chỉ đối soát hoặc gửi lại sau khi đã kiểm tra bản ghi trên scale-web.",0,758,730);
    calibration_overlay=panel(screen,0,0,WIDTH,HEIGHT,lv_color_black());lv_obj_set_style_bg_opa(calibration_overlay,LV_OPA_40,0);visible(calibration_overlay,false);
    auto calibration_box=panel(calibration_overlay,242,80,540,250,lv_color_white());lv_obj_set_style_radius(calibration_box,12,0);
    label(calibration_box,"KHỐI LƯỢNG QUẢ CÂN CHUẨN (kg)",20,20,500,&qcm_font_vi_bold_20);
    known_input=input(calibration_box,"Quả cân chuẩn","1.000",20,66,500,10,false,"0123456789.");
    label(calibration_box,"Lấy hết tải và ZERO trước; đặt quả cân chuẩn lên cân.",20,126,500);
    button(calibration_box,"XÁC NHẬN HIỆU CHUẨN",20,184,340,46,[](lv_event_t*){const char *v=lv_textarea_get_text(known_input);char *end=nullptr;double kg=strtod(v,&end);
        App::calibrate(end&&end!=v&&!*end?kg:NAN);visible(calibration_overlay,false);hide_keyboard(nullptr);},lv_color_hex(0x4caf50));
    button(calibration_box,"HỦY",380,184,140,46,[](lv_event_t*){visible(calibration_overlay,false);hide_keyboard(nullptr);},muted);
    hx711_overlay=panel(screen,0,0,WIDTH,HEIGHT,lv_color_black());lv_obj_set_style_bg_opa(hx711_overlay,LV_OPA_40,0);visible(hx711_overlay,false);
    auto hx711_box=panel(hx711_overlay,120,70,784,460,lv_color_white());lv_obj_set_style_radius(hx711_box,12,0);
    label(hx711_box,"KIỂM TRA TÍN HIỆU HX711",24,24,570,&qcm_font_vi_bold_24);
    button(hx711_box,"ĐÓNG",654,16,106,44,[](lv_event_t*){visible(hx711_overlay,false);},navy);
    hx711_details=label(hx711_box,"",24,84,736,&qcm_font_vi_20);lv_obj_set_style_text_line_space(hx711_details,5,0);
    settings_toast=panel(screen,SIDEBAR+10,542,WIDTH-SIDEBAR-20,56,blue);
    lv_obj_set_style_radius(settings_toast,8,0);settings_toast_label=label(settings_toast,"",10,5,WIDTH-SIDEBAR-40,&qcm_font_vi_20,lv_color_white());
    lv_obj_set_height(settings_toast_label,46);lv_label_set_long_mode(settings_toast_label,LV_LABEL_LONG_DOT);visible(settings_toast,false);
    keyboard=lv_keyboard_create(screen);lv_obj_set_size(keyboard,WIDTH,260);lv_obj_align(keyboard,LV_ALIGN_BOTTOM_MID,0,0);visible(keyboard,false);
    lv_obj_add_event_cb(keyboard,hide_keyboard,LV_EVENT_READY,nullptr);lv_obj_add_event_cb(keyboard,hide_keyboard,LV_EVENT_CANCEL,nullptr);lv_obj_add_event_cb(keyboard,activity,LV_EVENT_VALUE_CHANGED,nullptr);
    lv_obj_move_foreground(calibration_overlay);visible(settings,false);notice_serial=App::snapshot().notice_serial;
    lv_timer_create(refresh,200,nullptr);refresh(nullptr);
}
}
