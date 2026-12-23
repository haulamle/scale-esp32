#pragma once
#include "Domain.h"
#include "ConnectionSettings.h"
#include "../app/App.h"
namespace Business {
struct View {
    uint32_t revision;
    int product, size;
    size_t count, pending, uncertain, rejected;
    double input, output;
    unsigned pause_seconds;
    bool ready, socket, admin, storage;
    bool settings_ready, setup_required, connection_missing, connection_saving;
    uint32_t connection_revision;
    char program[160], status[40], last[256], last_time[40];
};
void begin();
View snapshot();
qcm::Text product_options();
qcm::Text size_options();
qcm::List<qcm::Size> size_choices();
qcm::Text history(unsigned page, qcm::Text *record_id = nullptr);
void select_product(int);
void select_size(int);
void scan(const char*, const ScaleView&);
void request_sync();
void request_restart();
void interacted();
bool unlock(const char*);
void lock();
bool admin();
void reconcile(const char *id, bool mark_sent);
Connection connection(); // Credentials are never included in View/history/messages.
bool save_connection(const Connection&,bool open_wifi=false,const char *setup_pin=nullptr);
}