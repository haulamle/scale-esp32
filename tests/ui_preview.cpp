#include "../QcmScale/src/ui/ScaleUi.h"
#include "../QcmScale/src/business/Service.h"
#include "lvgl.h"
#include "../QcmScale/src/ui/fonts/Fonts.h"
#include "../QcmScale/src/ui/assets/QcmLogo.h"
#include <cstdio>
#include <fstream>
#include <vector>
#include <filesystem>
#include <cassert>
static Business::View business{};
static ScaleView scale_state{};
static lv_color_t pixels[1024*600];
static bool direct_mode=false;
static size_t flushed=0;
static unsigned reconciled=0,saved=0,zeroed=0,restarted=0,calibrated=0;
static double calibration_kg=0;
static qcm::Text manual_card;
static Business::Connection submitted{};
static qcm::List<qcm::Size> fixture_sizes={
    {"20","20g","","#00FF00","","",false},{"120","120g","","#358B9B","","",false},
    {"485","485g","","#705252","","",false},{"IN","Đầu Vào","","#262626","","",true}};
uint32_t millis(){return lv_tick_get();}
namespace App {
void begin(){}void busy(bool){}void network(bool,const char*,const char*){}
ScaleView snapshot(){auto v=scale_state;v.sample_ms=millis();return v;}
void notify(const char *s,Notice kind){strlcpy(scale_state.message,s,sizeof(scale_state.message));scale_state.notice=kind;++scale_state.notice_serial;}
void zero(){++zeroed;}void calibrate(double kg){++calibrated;calibration_kg=kg;}void send(const char *s){manual_card=s;}
}
#include "../QcmScale/src/board/RgbFrameSync.h"
namespace RgbFrameSync {
Metrics snapshot(){return {millis()/77,42,150000,160000,millis(),"Bật nguồn"};}
}
namespace Business {
void begin(){}View snapshot(){return business;}
qcm::Text product_options(){return "Cá hồi / Sơ chế\nCá hồi / Đóng gói";}
qcm::Text size_options(){return "Chọn size\n20g\n120g\n485g\nĐầu Vào";}
qcm::List<qcm::Size> size_choices(){return fixture_sizes;}
qcm::Text history(unsigned page,qcm::Text *id){
    if(id)*id=page?"other-record":"14C19F2BE3FC-1797912000123";
    return "2026-12-22T04:00:00.123Z | Nguyễn Thị Ánh | 120g\nSP: CA-HOI | Công đoạn: stage-uuid\nThẻ quét: 123456 | Thẻ chính: 102030\n10.080 kg | uncertain | Hợp lệ\nID: 14C19F2BE3FC-1797912000123\nWeb ID: ";
}
void select_product(int p){business.product=p;business.size=-1;++business.revision;}
void select_size(int s){business.size=s;++business.revision;}
void scan(const char*,const ScaleView&){}void request_sync(){}void interacted(){}
void request_restart(){++restarted;}
bool unlock(const char *pin){business.admin=pin&&!strcmp(pin,"654321");return business.admin;}
void lock(){business.admin=false;}bool admin(){return business.admin;}
void reconcile(const char *id,bool sent){assert(!strcmp(id,"14C19F2BE3FC-1797912000123"));assert(!sent);++reconciled;}
Connection connection(){Connection c{};strlcpy(c.url,"https://connect-dev.qcm.com.vn",sizeof(c.url));return c;}
bool save_connection(const Connection &c,bool open_wifi,const char *pin){
    assert(!open_wifi);assert(business.setup_required||business.admin);assert(pin&&!strcmp(pin,"654321"));
    submitted=c;++saved;business.connection_saving=true;return true;
}
}
static void flush(lv_disp_drv_t *d,const lv_area_t *a,lv_color_t *data) {
    if(direct_mode){
        if(lv_disp_flush_is_last(d)){std::copy(data,data+1024*600,pixels);flushed+=1024*600;}
        lv_disp_flush_ready(d);return;
    }
    for(int y=a->y1;y<=a->y2;++y) for(int x=a->x1;x<=a->x2;++x) pixels[y*1024+x]=*data++;
    flushed+=size_t(a->x2-a->x1+1)*size_t(a->y2-a->y1+1);lv_disp_flush_ready(d);
}
static void settle() {for(int i=0;i<12;++i){lv_tick_inc(50);lv_timer_handler();}}
static lv_obj_t *find(lv_obj_t *o,const char *caption) {
    if(lv_obj_check_type(o,&lv_label_class) && !strcmp(lv_label_get_text(o),caption))return o;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(o);++i)if(auto found=find(lv_obj_get_child(o,i),caption))return found;
    return nullptr;
}
static lv_obj_t *find_type(lv_obj_t *o,const lv_obj_class_t *type) {
    if(lv_obj_check_type(o,type))return o;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(o);++i)if(auto found=find_type(lv_obj_get_child(o,i),type))return found;
    return nullptr;
}
static void collect_inputs(lv_obj_t *o,std::vector<lv_obj_t*> &out) {
    if (lv_obj_check_type(o,&lv_textarea_class)) {out.push_back(o);return;}
    for(uint32_t i=0;i<lv_obj_get_child_cnt(o);++i)collect_inputs(lv_obj_get_child(o,i),out);
}
static void save(const std::filesystem::path &p) {
    std::ofstream f(p,std::ios::binary);
    uint8_t h[54]={0x42,0x4d};
    auto put32=[&](int offset,int32_t v){for(int n=0;n<4;++n)h[offset+n]=uint8_t(uint32_t(v)>>(n*8));};
    put32(2,54+1024*600*3);put32(10,54);put32(14,40);put32(18,1024);put32(22,-600);h[26]=1;h[28]=24;
    f.write((char*)h,54);
    for(auto px:pixels){lv_color32_t c;c.full=lv_color_to32(px);uint8_t b[3]={c.ch.blue,c.ch.green,c.ch.red};f.write((char*)b,3);}
}
static lv_obj_t *field(lv_obj_t *o,const char *hint) {
    if(lv_obj_check_type(o,&lv_textarea_class)){
        auto placeholder=lv_textarea_get_placeholder_text(o);if(placeholder&&!strcmp(placeholder,hint))return o;
    }
    for(uint32_t i=0;i<lv_obj_get_child_cnt(o);++i)if(auto f=field(lv_obj_get_child(o,i),hint))return f;
    return nullptr;
}
static lv_obj_t *field(const char *hint){auto f=field(lv_scr_act(),hint);assert(f);return f;}
static lv_obj_t *control(const char *caption){auto l=find(lv_scr_act(),caption);assert(l);return lv_obj_get_parent(l);}
static void click(const char *caption){auto o=control(caption);lv_obj_scroll_to_view(o,LV_ANIM_OFF);settle();assert(!lv_obj_has_state(o,LV_STATE_DISABLED));lv_event_send(o,LV_EVENT_CLICKED,nullptr);settle();}
static void single_line(const char *caption){
    auto o=find(lv_scr_act(),caption);assert(o);auto font=lv_obj_get_style_text_font(o,0);
    assert(lv_obj_get_height(o)<=font->line_height+2);
}
static void quiet(){for(int i=0;i<160;++i){lv_tick_inc(50);lv_timer_handler();}}
int main(int argc,char **argv) {
    assert(argc==2||argc==3);direct_mode=argc==3&&!strcmp(argv[2],"--direct");std::filesystem::create_directories(argv[1]);
    auto capture=[&](const char *name){save(std::filesystem::path(argv[1])/(std::string(name)+".bmp"));};
    business.settings_ready=business.setup_required=business.connection_missing=true;
    business.ready=business.storage=business.socket=true;business.product=0;business.size=0;business.count=145;
    business.input=1600.125;business.output=1240.5;business.pending=2;business.uncertain=1;
    strlcpy(business.program,"Ca sản xuất ngày 22/12",sizeof(business.program));strlcpy(business.status,"Running",sizeof(business.status));
    strlcpy(business.last_time,"2026-12-22T04:00:00.123Z",sizeof(business.last_time));
    scale_state.weight=10.08;scale_state.factor=44617;scale_state.zero_offset=80866;scale_state.raw=530000;
    scale_state.has_sample=scale_state.calibrated=scale_state.zeroed=scale_state.stable=scale_state.network_ready=true;
    scale_state.sensor.initialized=scale_state.sensor.has_frame=true;scale_state.sensor.frames=42;
    scale_state.sensor.last_raw=530000;scale_state.sensor.result=Hx711Result::Sample;
    strlcpy(scale_state.device_id,"14C19F2BE3FC",sizeof(scale_state.device_id));
    strlcpy(scale_state.network,"192.168.1.50 | Giờ OK | Socket.IO OK",sizeof(scale_state.network));
    lv_init();
    for(const lv_font_t *font:{&qcm_font_vi_16,&qcm_font_vi_18,&qcm_font_vi_20,&qcm_font_vi_24,&qcm_font_vi_32,
            &qcm_font_vi_bold_16,&qcm_font_vi_bold_18,&qcm_font_vi_bold_20,&qcm_font_vi_bold_24,&qcm_font_vi_bold_32,&qcm_font_vi_bold_52}){
        for(uint32_t cp=0x1ea0;cp<=0x1ef9;++cp){lv_font_glyph_dsc_t glyph{};assert(lv_font_get_glyph_dsc(font,&glyph,cp,0));assert(glyph.resolved_font==font);}
        for(uint32_t cp:{0x110,0x111,0x1a0,0x1a1,0x1af,0x1b0}){lv_font_glyph_dsc_t glyph{};assert(lv_font_get_glyph_dsc(font,&glyph,cp,0));assert(glyph.resolved_font==font);}
    }
    assert(lv_img_buf_get_px_color(&qcm_logo,0,0,lv_color_black()).full==lv_color_white().full);
    static lv_color_t buffer[1024*600],buffer2[1024*600];static lv_disp_draw_buf_t draw;
    lv_disp_draw_buf_init(&draw,buffer,direct_mode?buffer2:nullptr,direct_mode?1024*600:1024*30);
    static lv_disp_drv_t driver;lv_disp_drv_init(&driver);driver.hor_res=1024;driver.ver_res=600;driver.draw_buf=&draw;driver.flush_cb=flush;driver.direct_mode=direct_mode;
    lv_disp_drv_register(&driver);ScaleUi::create();settle();capture("first-setup");
    auto ssid=field("Tên Wi-Fi"),password=field("Mật khẩu Wi-Fi"),key=field("Access key"),pin=field("PIN ban đầu"),repeat=field("Nhập lại PIN");
    auto keyboard=find_type(lv_scr_act(),&lv_keyboard_class);assert(keyboard);
    lv_event_send(ssid,LV_EVENT_FOCUSED,nullptr);settle();assert(lv_keyboard_get_textarea(keyboard)==ssid);
    assert(!lv_obj_has_flag(keyboard,LV_OBJ_FLAG_HIDDEN)&&lv_keyboard_get_mode(keyboard)==LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_event_send(keyboard,LV_EVENT_READY,nullptr);settle();
    lv_textarea_set_text(ssid,"QCM-WIFI");lv_textarea_set_text(password,"example-pass");lv_textarea_set_text(key,"test-device-key");
    lv_textarea_set_text(pin,"654321");lv_textarea_set_text(repeat,"654320");
    assert(lv_textarea_get_password_mode(password)&&lv_textarea_get_password_mode(key)&&lv_textarea_get_password_mode(pin));
    click("LƯU KẾT NỐI");assert(saved==0);assert(!strcmp(lv_textarea_get_text(key),"test-device-key"));
    lv_textarea_set_text(repeat,"654321");lv_event_send(repeat,LV_EVENT_FOCUSED,nullptr);settle();
    assert(lv_keyboard_get_mode(keyboard)==LV_KEYBOARD_MODE_NUMBER);capture("first-setup-keyboard");
    lv_event_send(keyboard,LV_EVENT_READY,nullptr);settle();click("LƯU KẾT NỐI");assert(saved==1);
    assert(!strcmp(submitted.ssid,"QCM-WIFI")&&!strcmp(submitted.key,"test-device-key"));assert(lv_obj_has_state(control("LƯU KẾT NỐI"),LV_STATE_DISABLED));
    business.connection_saving=false;settle();assert(!strcmp(lv_textarea_get_text(password),"example-pass"));click("LƯU KẾT NỐI");assert(saved==2);
    business.connection_saving=false;business.setup_required=business.connection_missing=false;++business.connection_revision;settle();
    assert(!lv_textarea_get_text(password)[0]&&!lv_textarea_get_text(key)[0]&&!lv_textarea_get_text(pin)[0]);
    assert(lv_obj_has_state(control("LƯU KẾT NỐI"),LV_STATE_DISABLED));
    click("Trở về");quiet();capture("home");
    flushed=0;settle();assert(flushed==0);
    click("ZERO");assert(zeroed==1);
    click("120g");assert(business.size==1);capture("home-size-120");
    click("20g");assert(business.size==0);
    // More than four synced sizes use pages and retain their absolute service index.
    fixture_sizes.push_back({"NEW","Size khác","","#007fb5","","",false});++business.revision;settle();
    click(LV_SYMBOL_RIGHT);click("Size khác");assert(business.size==4);
    click(LV_SYMBOL_LEFT);click("20g");assert(business.size==0);
    fixture_sizes.pop_back();++business.revision;settle();
    scale_state.has_sample=false;settle();assert(find(lv_scr_act(),"KHÔNG CÓ TÍN HIỆU CÂN"));capture("home-no-signal");flushed=0;settle();assert(flushed==0);
    scale_state.has_sample=true;settle();
    App::notify("RFID không tồn tại!",Notice::Error);settle();capture("home-rfid-error");
    scale_state.weight=13.07;App::notify("11914786 - QCM TEST\nTrường Giang - MIX 1 - Đầu ra: 13.07 kg\nĐã ghi nhận khối lượng",Notice::Success);settle();capture("home-saved");
    auto receipt=find(lv_scr_act(),scale_state.message);assert(receipt);assert(lv_obj_get_height(receipt)>60&&lv_obj_get_height(receipt)<=96);
    App::notify("11914786 - QCM TEST\nTên nhân viên và sản phẩm dài dùng để kiểm tra phần thông báo không tràn header của màn cân khi nội dung được đồng bộ qua API.\nĐã ghi nhận khối lượng",Notice::Success);settle();
    auto reference_banner=find(lv_scr_act(),"ZERO");assert(reference_banner);
    // The visible banner is the last child of the header.
    auto header=lv_obj_get_parent(lv_obj_get_parent(reference_banner));auto banner=lv_obj_get_child(header,-1);
    auto long_banner=lv_obj_get_child(banner,0);assert(lv_obj_get_height(long_banner)<=96);capture("home-long-notice");
    quiet();strlcpy(business.status,"Paused",sizeof(business.status));++business.revision;settle();assert(find(lv_layer_top(),"Quy trình đã tạm dừng!"));capture("paused");
    auto close=find(lv_layer_top(),LV_SYMBOL_CLOSE);assert(close);lv_event_send(lv_obj_get_parent(close),LV_EVENT_CLICKED,nullptr);settle();
    strlcpy(business.status,"Running",sizeof(business.status));++business.revision;settle();
    quiet();click("Cài đặt");capture("settings-about");single_line("Thời gian cập nhật:");
    click("Hệ thống");lv_textarea_set_text(field("PIN quản trị"),"654321");click("MỞ QUẢN TRỊ");assert(business.admin);quiet();
    auto system_field=field("Tên Wi-Fi");lv_obj_scroll_to_y(lv_obj_get_parent(system_field),0,LV_ANIM_OFF);settle();capture("settings-system");
    lv_obj_scroll_to_view(system_field,LV_ANIM_OFF);settle();capture("settings-connections");
    click("Hiệu chuẩn");
    scale_state.zeroed=false;scale_state.calibrated=false;settle();assert(lv_obj_has_state(control("BẮT ĐẦU HIỆU CHUẨN"),LV_STATE_DISABLED));
    assert(find(lv_scr_act(),"Lấy hết tải, bấm ĐẶT ZERO và đợi thông báo ZERO thành công."));capture("calibration-needs-zero");
    scale_state.zeroed=true;scale_state.calibrated=true;settle();assert(!lv_obj_has_state(control("BẮT ĐẦU HIỆU CHUẨN"),LV_STATE_DISABLED));
    scale_state.collecting=true;settle();assert(lv_obj_has_state(control("BẮT ĐẦU HIỆU CHUẨN"),LV_STATE_DISABLED));
    assert(find(lv_scr_act(),"Đang lấy mẫu. Giữ yên cân và đợi hoàn tất."));scale_state.collecting=false;
    scale_state.sending=true;settle();assert(lv_obj_has_state(control("BẮT ĐẦU HIỆU CHUẨN"),LV_STATE_DISABLED));
    assert(find(lv_scr_act(),"Đang ghi lần cân. Đợi xử lý xong để hiệu chuẩn."));scale_state.sending=false;
    business.admin=false;settle();assert(lv_obj_has_state(control("BẮT ĐẦU HIỆU CHUẨN"),LV_STATE_DISABLED));
    assert(find(lv_scr_act(),"Cần mở quản trị trong Hệ thống để hiệu chuẩn."));business.admin=true;settle();
    click("CHUYỂN ĐỔI CHẾ ĐỘ");quiet();capture("settings-calibration");assert(pixels[310*1024+300].full!=pixels[310*1024+1000].full);assert(find(lv_scr_act(),"ỔN ĐỊNH"));
    // Display mode can hold the visible reading; business still sees the current sample.
    scale_state.stable=false;scale_state.weight=14;settle();assert(find(lv_scr_act(),"13.07"));assert(find(lv_scr_act(),"14.00 kg"));
    scale_state.stable=true;settle();assert(find(lv_scr_act(),"14.00"));scale_state.weight=13.07;settle();
    scale_state.has_sample=false;scale_state.sensor.result=Hx711Result::Waiting;scale_state.sensor.has_frame=false;scale_state.sensor.frames=0;settle();
    assert(find(lv_scr_act(),"MẤT TÍN HIỆU"));assert(lv_obj_has_state(control("ĐẶT ZERO"),LV_STATE_DISABLED));
    click("KIỂM TRA HX711");capture("hx711-waiting");assert(find(lv_scr_act(),"KIỂM TRA TÍN HIỆU HX711"));click("ĐÓNG");
    scale_state.sensor.result=Hx711Result::NoAcknowledge;scale_state.sensor.dout_high=false;scale_state.sensor.no_ack=7;settle();assert(find(lv_scr_act(),"LỖI CLOCK/DOUT"));
    click("KIỂM TRA HX711");capture("hx711-no-ack");click("ĐÓNG");
    scale_state.sensor.result=Hx711Result::Sample;scale_state.sensor.has_frame=true;scale_state.sensor.last_raw=8388607;
    scale_state.sensor.frame_ms=millis();settle();assert(find(lv_scr_act(),"ADC BÃO HÒA"));single_line("8388607 (bão hòa)");capture("hx711-saturated");
    scale_state.sensor.last_raw=-8388608;scale_state.sensor.frame_ms=millis();settle();single_line("-8388608 (bão hòa)");
    scale_state.sensor.result=Hx711Result::GpioError;settle();assert(find(lv_scr_act(),"LỖI GPIO"));
    scale_state.sensor.result=Hx711Result::Sample;scale_state.sensor.last_raw=530000;scale_state.has_sample=true;settle();
    click("BẮT ĐẦU HIỆU CHUẨN");assert(calibrated==0);capture("calibration-entry");click("XÁC NHẬN HIỆU CHUẨN");assert(calibrated==1&&calibration_kg==1.0);
    click("Dữ liệu");capture("settings-data");single_line("Số lần cân đang lưu ngoại tuyến (mất mạng):");
    strlcpy(business.last_time,"2026-12-31T23:59:58.000Z",sizeof(business.last_time));settle();assert(find(lv_scr_act(),"06:59:58-01/01/2027"));
    strlcpy(business.last_time,"2026-12-22T04:00:00.123Z",sizeof(business.last_time));settle();assert(find(lv_scr_act(),"11:00:00-22/12/2026"));click("CHI TIẾT DỮ LIỆU");capture("data-details");lv_textarea_set_text(field("Mã thẻ RFID"),"123456");settle();click("GHI LẦN CÂN");assert(manual_card=="123456");
    click("GỬI LẠI");auto modal=find_type(lv_layer_top(),&lv_msgbox_class);assert(modal);capture("reconcile");
    auto buttons=lv_msgbox_get_btns(modal);lv_btnmatrix_set_selected_btn(buttons,1);lv_event_send(buttons,LV_EVENT_VALUE_CHANGED,nullptr);settle();assert(reconciled==1);
    click("Hệ thống");click("KHỞI ĐỘNG LẠI");modal=find_type(lv_layer_top(),&lv_msgbox_class);assert(modal);
    buttons=lv_msgbox_get_btns(modal);lv_btnmatrix_set_selected_btn(buttons,1);lv_event_send(buttons,LV_EVENT_VALUE_CHANGED,nullptr);settle();assert(restarted==1);
    click("Trở về");quiet();flushed=0;settle();assert(flushed==0);
    puts("PASS: reference-layout home, missing signal, notices, pause modal, dynamic size pagination, settings sidebar, Wi-Fi/PIN form, keyboard, persistence acknowledgements, calibration, HX711 waiting/acknowledgement/positive-negative saturation/GPIO errors, manual RFID, reconciliation, restart confirmation and zero idle redraw.");
}
