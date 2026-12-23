#pragma once

// Copy to config.h. Credentials and the real production identifiers stay local.
// Optional fallback only. Leave Wi-Fi/key blank and enter them on the touch screen.
// Saved NVS settings override these values after reboot.
namespace Config {
constexpr char WIFI_SSID[] = "";
constexpr char WIFI_PASSWORD[] = "";
constexpr char API_BASE_URL[] = "https://connect-dev.qcm.com.vn";
constexpr char ACCESS_KEY[] = "";
// Leave blank to use this board's Wi-Fi MAC (uppercase, without colons).
// Register that ID on the server; do not reuse a Raspberry Pi's identity.
constexpr char DEVICE_ID[] = "";
constexpr char PROGRAM_ID[] = "";
constexpr char PRODUCT_CODE[] = "";
constexpr char SIZE_CODE[] = "";
constexpr char STAGE_ID[] = "";

// PEM root CA that validates API_BASE_URL. HTTPS is refused if blank.
// Example syntax: R"PEM(-----BEGIN CERTIFICATE----- ... )PEM"
constexpr char ROOT_CA[] = "";

// J8 Sensor GP6 -> HX711 DOUT; H3 external UART TX -> HX711 SCK.
// H3 is a physical GPIO connection, not a UART protocol. SW1 must select H3.
constexpr int HX711_DOUT = 6;
constexpr int HX711_SCK = 43;
constexpr unsigned SENSOR_TIMEOUT_MS = 2000;
constexpr double STABLE_RANGE_KG = 0.01;
// Raw spread allowed across calibration samples; tune after observing your HX711.
constexpr int CALIBRATION_MAX_SPREAD = 2000;
}
