#include "App.h"
#include "../business/Service.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <math.h>
#include "cJSON.h"
#include "../scale/Hx711.h"
#if __has_include("../../config.h")
#include "../../config.h"
#else
#include "../../config.example.h"
#endif

// Only exposed GPIOs that do not overlap RGB, touch, SD, USB or RS485.
static_assert(Config::HX711_DOUT == 6 || Config::HX711_DOUT == 43 || Config::HX711_DOUT == 44,
              "Use the exposed Sensor/UART GPIOs; check the 7B schematic before changing pins");
static_assert(Config::HX711_SCK == 6 || Config::HX711_SCK == 43 || Config::HX711_SCK == 44,
              "Use the exposed Sensor/UART GPIOs");
static_assert(Config::HX711_DOUT != Config::HX711_SCK, "HX711 pins must differ");

namespace {
SemaphoreHandle_t state_mutex;
ScaleView view{};
Preferences preferences;
bool storage_ready;
scale_core_t core;
QueueHandle_t commands;

enum class Operation { Zero, Calibrate };
struct Command { Operation operation; double known_kg; };

struct StoredCalibration {
    uint32_t version;
    uint32_t calibrated;
    uint32_t zeroed;
    uint32_t reserved;
    double offset;
    double factor;
};

bool save_calibration() {
    StoredCalibration stored{1, core.calibration.calibrated, core.calibration.zeroed, 0,
                             core.calibration.zero_offset, core.calibration.factor};
    return storage_ready && preferences.putBytes("calibration", &stored, sizeof(stored)) == sizeof(stored);
}

void publish_scale(bool collecting, const Hx711Diagnostics &sensor) {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    view.weight = core.weight;
    view.factor = core.calibration.factor;
    view.zero_offset = core.calibration.zero_offset;
    view.raw = core.raw;
    view.sample_ms = core.last_sample_ms;
    view.sensor = sensor;
    view.has_sample = core.has_sample;
    view.calibrated = core.calibration.calibrated;
    view.zeroed = core.calibration.zeroed;
    view.stable = core.stable;
    view.collecting = collecting;
    xSemaphoreGive(state_mutex);
}

void sensor_task(void *) {
    Hx711 adc(Config::HX711_DOUT, Config::HX711_SCK);
    Hx711Diagnostics sensor{};
    sensor.initialized = adc.begin();
    // HX711 can require 400 ms to settle at 10 samples/s after power-up.
    vTaskDelay(pdMS_TO_TICKS(500));
    Command command{};
    bool collecting = false;
    int32_t samples[24];
    size_t count = 0;
    uint32_t collection_start = 0;
    for (;;) {
        if (!collecting && xQueueReceive(commands, &command, 0) == pdTRUE) {
            if (!scale_fresh(&core, millis(), Config::SENSOR_TIMEOUT_MS)) {
                App::notify("Không có dữ liệu HX711. Kiểm tra dây và công tắc UART.");
            } else if (command.operation == Operation::Calibrate && !core.calibration.zeroed) {
                App::notify("Hãy lấy hết tải và bấm ZERO trước khi hiệu chuẩn.");
            } else {
                collecting = true;
                count = 0;
                collection_start = millis();
                App::notify("Đang lấy 24 mẫu ADC. Giữ yên mặt cân...");
            }
        }
        int32_t raw;
        const bool received = adc.read(raw);
        sensor.result = adc.result();
        sensor.dout_high = adc.dout_high();
        if (received) {
            sensor.has_frame = true;
            sensor.last_raw = raw;
            sensor.frame_ms = millis();
            ++sensor.frames;
            if (!scale_fresh(&core, millis(), Config::SENSOR_TIMEOUT_MS)) scale_reset_window(&core);
            if (scale_push(&core, raw, millis())) {
                if (collecting) {
                    samples[count++] = raw;
                    if (count == 24) {
                        scale_calibration_t previous = core.calibration;
                        bool ok = command.operation == Operation::Zero ?
                            scale_tare(&core, samples, count, Config::CALIBRATION_MAX_SPREAD) :
                            scale_calibrate(&core, samples, count, command.known_kg, Config::CALIBRATION_MAX_SPREAD);
                        if (ok && !save_calibration()) {
                            core.calibration = previous;
                            scale_reset_window(&core);
                            App::notify("Không lưu được hiệu chuẩn. Cấu hình cũ được giữ lại.");
                        } else if (ok) {
                            App::notify(command.operation == Operation::Zero ?
                                "ZERO thành công. Đặt quả cân chuẩn, nhập kg và bấm HIỆU CHUẨN." :
                                "Đã lưu hiệu chuẩn. Lấy quả cân ra và kiểm tra lại.");
                        } else {
                            App::notify("Hiệu chuẩn thất bại: tải dao động, chưa ZERO hoặc chưa đặt quả cân chuẩn.");
                        }
                        collecting = false;
                    }
                }
            } else {
                ++sensor.rejected;
                if (collecting) {
                    collecting = false;
                    App::notify("ADC quá tải/bất thường. Kiểm tra load cell và nguồn HX711.");
                }
            }
        } else if (sensor.result == Hx711Result::NoAcknowledge || sensor.result == Hx711Result::GpioError) {
            if (sensor.result == Hx711Result::NoAcknowledge) ++sensor.no_ack;
            core.has_sample = false;
            scale_reset_window(&core);
            if (collecting) {
                collecting = false;
                App::notify("Mất phản hồi HX711. Kiểm tra DOUT, SCK và công tắc UART2.");
            }
        }
        if (collecting && (uint32_t)(millis() - collection_start) >= 8000) {
            collecting = false;
            App::notify("Không nhận đủ mẫu HX711 trong 8 giây. Hiệu chuẩn chưa thay đổi.");
        }
        if (!scale_fresh(&core, millis(), Config::SENSOR_TIMEOUT_MS)) scale_reset_window(&core);
        publish_scale(collecting, sensor);
        vTaskDelay(pdMS_TO_TICKS(5) ? pdMS_TO_TICKS(5) : 1);
    }
}

void enqueue(Command command) {
    ScaleView current = App::snapshot();
    if (current.collecting || current.sending || uxQueueMessagesWaiting(commands)) {
        App::notify("Đang xử lý. Vui lòng đợi..."); return;
    }
    if (xQueueSend(commands, &command, 0) != pdTRUE) App::notify("Đang có lệnh chờ xử lý.");
}
}

namespace App {
void begin() {
    state_mutex = xSemaphoreCreateMutex();
    commands = xQueueCreate(1, sizeof(Command));

    configASSERT(state_mutex && commands);
    storage_ready = preferences.begin("qcm-scale", false);
    StoredCalibration stored{};
    scale_calibration_t calibration{};
    if (storage_ready && preferences.getBytesLength("calibration") == sizeof(stored) &&
        preferences.getBytes("calibration", &stored, sizeof(stored)) == sizeof(stored) && stored.version == 1 &&
        stored.calibrated <= 1 && stored.zeroed <= 1) {
        scale_calibration_t candidate{stored.offset, stored.factor, bool(stored.calibrated), bool(stored.zeroed)};
        if (scale_valid_calibration(&candidate)) calibration = candidate;
    }
    scale_init(&core, calibration, Config::STABLE_RANGE_KG);
    view.weight = NAN;
    notify(storage_ready ? "Lấy hết tải, bấm ZERO. Sau đó đặt quả cân chuẩn để hiệu chuẩn." :
                         "Lỗi NVS: không lưu được hiệu chuẩn.");
    configASSERT(xTaskCreatePinnedToCore(sensor_task, "hx711", 6144, nullptr, 3, nullptr, 0) == pdPASS);
    Business::begin();
}

ScaleView snapshot() {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    ScaleView result = view;
    xSemaphoreGive(state_mutex);
    return result;
}

void notify(const char *message,Notice kind) {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    strlcpy(view.message, message, sizeof(view.message));
    view.notice=kind;++view.notice_serial;
    xSemaphoreGive(state_mutex);
}

void zero() { enqueue({Operation::Zero, 0}); }
void calibrate(double known_kg) {
    if (!Business::admin()) { notify("Nhập PIN/thẻ quản trị trước khi hiệu chuẩn."); return; }
    if (!isfinite(known_kg) || known_kg <= 0 || known_kg > 10000) {
        notify("Nhập khối lượng chuẩn > 0 và <= 10000 kg."); return;
    }
    enqueue({Operation::Calibrate, known_kg});
}

void busy(bool value) {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    view.sending = value;
    xSemaphoreGive(state_mutex);
}
void network(bool ready, const char *message, const char *device) {
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    view.network_ready = ready;
    strlcpy(view.network, message, sizeof(view.network));
    strlcpy(view.device_id, device, sizeof(view.device_id));
    xSemaphoreGive(state_mutex);
}
void send(const char *card_number) { Business::scan(card_number, snapshot()); }
}