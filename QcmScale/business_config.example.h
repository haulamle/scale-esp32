#pragma once
namespace BusinessConfig {
// Blank: use the HTTPS API host for Socket.IO. Example: "connect-dev.qcm.com.vn".
constexpr char SOCKET_HOST[] = "";
constexpr unsigned SOCKET_PORT = 443;
constexpr int RFID_RX = 44; // H3 RX, receive-only UART1, no TX. SW1 -> H3/UART2.
constexpr bool RFID_ENABLED = true;
// Bootstrap PIN only if device-info has not provided a server administrator PIN.
// Optional fallback: leave blank to create a 6-12 digit PIN on the first-run touch form.
// Server PIN takes precedence, then the saved local PIN, then this fallback.
constexpr char ADMIN_PIN[] = "";
constexpr unsigned POLL_MS = 30000;
}