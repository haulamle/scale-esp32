#pragma once
#include "Domain.h"
#include "cJSON.h"
namespace qcm {
enum class SyncResult { Applied, NoProgram, NeedFull, Invalid };
SyncResult apply_sync(const Catalog &old, const cJSON *json, Catalog &next, bool full);
bool apply_device(Catalog&, const cJSON*);
Text transaction_json(const Record&);
enum class SocketKind { Ignore, Open, Ping, Connected, Sync, Pause, Update, Disconnect };
struct SocketPacket { SocketKind kind = SocketKind::Ignore; unsigned seconds = 0, heartbeat_ms = 45000; Text reply; };
SocketPacket socket_packet(const Text&);
Text interaction_packet(const Text &device, const Text &program);
}