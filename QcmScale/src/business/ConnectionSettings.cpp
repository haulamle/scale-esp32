#include "ConnectionSettings.h"
#include <cstring>
namespace qcm {
bool connection_terminated(const Business::Connection &c) {
    return memchr(c.ssid,0,sizeof(c.ssid)) && memchr(c.password,0,sizeof(c.password)) &&
        memchr(c.url,0,sizeof(c.url)) && memchr(c.key,0,sizeof(c.key));
}
bool setup_pin_valid(const char *pin) {
    if (!pin) return false;
    size_t n=strlen(pin);if (n<6 || n>12) return false;
    for (size_t i=0;i<n;++i) if (pin[i]<'0' || pin[i]>'9') return false;
    return true;
}
bool decode_settings(const void *bytes,size_t size,ConnectionSettings &out) {
    if (!bytes || size!=sizeof(ConnectionSettings)) return false;
    ConnectionSettings value;memcpy(&value,bytes,size);
    if (value.version!=0x51434d31 || !connection_terminated(value.connection) ||
        !memchr(value.pin,0,sizeof(value.pin)) || (value.pin[0] && !setup_pin_valid(value.pin))) return false;
    out=value;return true;
}
const char *prepare_connection(const ConnectionSettings &current,const Business::Connection &input,
    bool first_setup,bool open_wifi,const char *pin,ConnectionSettings &next) {
    if (!connection_terminated(input) || !connection_terminated(current.connection)) return "Thông số kết nối quá dài.";
    if (!input.ssid[0]) return "Vui lòng nhập tên Wi-Fi (SSID).";
    if (strncmp(input.url,"https://",8) || !input.url[8] || input.url[8]=='/') return "Vui lòng nhập URL API HTTPS hợp lệ.";
    for (const unsigned char *s=(const unsigned char*)input.url;*s;++s)
        if (*s<=32 || *s>=127 || *s=='@' || *s=='?' || *s=='#' || *s=='\\') return "URL API không hợp lệ.";
    if (strcmp(input.url,current.connection.url) && !input.key[0]) return "Đổi API cần nhập access key cho máy chủ mới.";
    ConnectionSettings candidate=current;candidate.connection=input;
    if (!input.key[0]) memcpy(candidate.connection.key,current.connection.key,sizeof(input.key));
    if (!candidate.connection.key[0]) return "Vui lòng nhập access key của thiết bị ESP32.";
    if (open_wifi) candidate.connection.password[0]=0;
    else if (!input.password[0]) memcpy(candidate.connection.password,current.connection.password,sizeof(input.password));
    const char *password=candidate.connection.password;size_t n=strlen(password);
    if (!open_wifi && !n) return "Nhập mật khẩu Wi-Fi hoặc chọn Wi-Fi không mật khẩu.";
    if (n && (n<8 || n>63)) {
        bool hex=n==64;
        for (size_t i=0;i<n && hex;++i) hex=(password[i]>='0'&&password[i]<='9') ||
            (password[i]>='a'&&password[i]<='f') || (password[i]>='A'&&password[i]<='F');
        if (!hex) return "Mật khẩu Wi-Fi cần 8-63 byte hoặc PSK 64 ký tự hex.";
    }
    if (first_setup) {
        if (!setup_pin_valid(pin)) return "Đặt PIN quản trị ban đầu gồm 6-12 chữ số.";
        strcpy(candidate.pin,pin);
    }
    next=candidate;return nullptr;
}
}
