#pragma once
#include <cstdint>
#include <cstddef>
namespace Business {
struct Connection { char ssid[33], password[65], url[193], key[193]; };
}
namespace qcm {
// Keep the old Connection layout for migration; commit PIN and credentials together.
struct ConnectionSettings {
    uint32_t version=0x51434d31;
    Business::Connection connection{};
    char pin[33]{};
};
bool connection_terminated(const Business::Connection&);
bool decode_settings(const void*,size_t,ConnectionSettings&);
bool setup_pin_valid(const char*);
const char *prepare_connection(const ConnectionSettings&,const Business::Connection&,
    bool first_setup,bool open_wifi,const char *pin,ConnectionSettings &next);
}
