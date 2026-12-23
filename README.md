# QCM Scale ESP32 — API, Socket.IO và CSV

Project **riêng** cho Waveshare **ESP32-S3-Touch-LCD-7B**, màn hình 1024 × 600.
Luồng: **load cell → HX711 → ESP32-S3 → CSV cục bộ + scale-web**. Không cần Pi hoặc STM32.
HX711 vẫn là ADC bắt buộc, không nối load cell trực tiếp vào ESP32.

## Luồng vận hành

1. Kết nối Wi-Fi/NTP, xác thực API bằng device ID/access key.
2. Đồng bộ chương trình, sản phẩm/công đoạn, size, nhân viên/thẻ phụ và luật kiểm tra cân.
3. Ghi **catalog.csv**, giữ danh mục khi mất mạng hoặc khởi động lại.
4. Chọn sản phẩm/công đoạn và size, quét RDM6300 hoặc nhập mã thẻ để ghi cân.
5. Thẻ phụ tự chọn size qua `size_link_code`; gửi thẻ chính của nhân viên như Pi.
6. Kiểm tra dải cân và chống trùng; bản nghi vấn vẫn lưu với `approval_required=true`.
7. **Lưu CSV trước khi gửi API.** Bản chưa thử gửi tự gửi khi có mạng trở lại.
8. Socket.IO nhận `sync-request`, `pause-request`, gửi `iot-interacted`; polling 30 giây dự phòng.
9. Đồng bộ Running/Paused/Stopped; chỉ ACK bắt đầu/xóa reload sau khi đã lưu danh mục.
10. Xem tổng nhập/xuất, lịch sử CSV và đối soát kết quả gửi trên cảm ứng.

Giao diện tiếng Việt có dấu. Âm thanh bổ sung sau theo yêu cầu.
Phiên bản này chuyển luồng API/Socket.IO, không chuyển chế độ FTP và bộ ngôn ngữ Anh/Nhật của Pi.
Gói AppImage/update-version của Pi không cài lên ESP32; firmware hiện cập nhật qua USB.

## Đấu dây

Tắt nguồn trước khi đấu. Xem [sơ đồ Waveshare](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7B/ESP32-S3-Touch-LCD-7B-Schematic.pdf).

| Thiết bị | Bo 7B |
|---|---|
| HX711 DOUT/DT | J8 Sensor GP6 / GPIO6 |
| HX711 SCK/CLK | H3 UART TX / GPIO43 |
| HX711 GND | GND |
| HX711 VCC/logic | 3V3 với module hỗ trợ 3.3 V |
| RDM6300 TX | H3 UART RX / GPIO44, chuyển mức nếu TX là 5 V |
| RDM6300 GND | GND chung |
| RDM6300 VCC | Theo datasheet module, thường nguồn 5 V |

**SW1 chọn H3 / UART2** khi chạy. GPIO43 làm clock HX711; GPIO44 là UART RX
9600 baud 8N1, chỉ nhận, không dùng UART TX. Không đưa tín hiệu 5 V vào GPIO.
Không đấu nhầm RS485 A/B hoặc CAN H/L. Kiểm tra nhãn TX/RX trên PCB.
Bộ đọc kiểm tra STX/ETX và XOR; đổi **6 ký tự hex cuối** sang thập phân giống Pi.
Giữ một thẻ trước đầu đọc không tạo liên tục nhiều lần cân.

Không bật Serial/UART0 hoặc log runtime vì GPIO43 là clock HX711.
Nạp bằng USB TO UART: tháo HX711/RDM6300 khỏi H3, chọn UART1; nạp xong tắt nguồn,
chọn UART2 rồi đấu lại. Ưu tiên **USB native** khi firmware đã chạy.

## Nút BẮT ĐẦU HIỆU CHUẨN bị khóa

Nút chỉ bật khi đồng thời: quyền quản trị còn hiệu lực, ADC hợp lệ cập nhật trong 2 giây, đã ZERO thành công, không đang lấy mẫu và không đang ghi cân. Chỉ mở quản trị chưa đủ.

Lấy hết tải → bấm **ĐẶT ZERO** → giữ yên khoảng 3–5 giây, chờ **ZERO thành công** → đặt quả cân chuẩn → bấm **BẮT ĐẦU HIỆU CHUẨN** → nhập kg → xác nhận. Nếu ZERO thất bại vì dao động, thiếu mẫu hoặc không lưu được NVS thì nút vẫn khóa; đọc thông báo lỗi trước khi thử lại. Hướng dẫn dưới các nút hiển thị điều kiện đang thiếu.

## Khi HX711 chưa có dữ liệu

Vào **Cài đặt → Hiệu chuẩn → KIỂM TRA HX711**. Trang này xem được ngay cả khi chưa có Wi-Fi, API hoặc hiệu chuẩn.

- **Đang chờ DOUT xuống LOW:** chip chưa báo sẵn sàng tại GPIO6; kiểm tra VCC/GND, dây DOUT và module.
- **LỖI CLOCK/DOUT:** sau 25 xung, DOUT không lên HIGH như giao thức yêu cầu; kiểm tra SCK → H3 TX/GPIO43, SW1 → UART2 và DOUT có bị chập GND không. Đây là quan sát giao thức, chưa xác định được linh kiện nào hỏng.
- **ADC BÃO HÒA:** đã đọc được khung `8388607` hoặc `-8388608`; kiểm tra nguồn cầu E+/E−, A+/A− và tải/cơ khí. Các mẫu này không dùng để ZERO, hiệu chuẩn hoặc ghi cân.
- **LỖI GPIO:** khởi tạo GPIO không thành công; kiểm tra cấu hình/bản firmware.

Màn chẩn đoán ghi lại ADC gần nhất, số khung, số mẫu bão hòa và số lần không phản hồi. Mức HIGH/LOW chỉ là mức logic tại GPIO, không đo điện áp hoặc tự nhận vị trí công tắc. Không chấp nhận giá trị 0 khi DOUT bị kẹt LOW; mất phản hồi hủy lấy mẫu hiệu chuẩn và giữ hệ số cũ.

HX711 VCC chỉ dùng 3V3 khi module hỗ trợ; không cấp thử 5 V rồi nối DOUT trực tiếp vào ESP32. Dùng đồng hồ kiểm tra nguồn nếu vẫn không đọc được.

## Cấu hình lần đầu

Mở đúng thư mục **scale-esp32** trong IDE. Chạy tại thư mục này:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\Setup.ps1
if (!(Test-Path .\QcmScale\config.h)) { Copy-Item .\QcmScale\config.example.h .\QcmScale\config.h }
if (!(Test-Path .\QcmScale\business_config.h)) { Copy-Item .\QcmScale\business_config.example.h .\QcmScale\business_config.h }
```

Trong **QcmScale/config.h**:

- `WIFI_SSID`, `WIFI_PASSWORD`, `ACCESS_KEY`: có thể để trống; nhập trên cảm ứng sau khi nạp. Đây chỉ là giá trị dự phòng nếu chưa có cấu hình đã lưu.
- `API_BASE_URL`: mặc định `https://connect-dev.qcm.com.vn`; `ROOT_CA`: PEM root CA xác thực máy chủ. Giữ CA đã cấu hình cho host này.
- `DEVICE_ID`: trống để dùng MAC Wi-Fi viết hoa, bỏ `:`. Không dùng lại ID Pi.
- `PROGRAM_ID/PRODUCT_CODE/SIZE_CODE/STAGE_ID` của MVP **không còn dùng**; lấy qua API.
- Giữ đúng chân HX711; chỉnh ngưỡng ổn định/hiệu chuẩn theo cân thực tế.

Trong **QcmScale/business_config.h**:

- `ADMIN_PIN`: tùy chọn dự phòng; có thể để trống để tự đặt PIN ban đầu trên màn hình. Không có PIN công khai mặc định.
- `SOCKET_HOST`: trống để dùng host của API; điền host riêng nếu khác máy chủ.
- `SOCKET_PORT=443`, `RFID_RX=44`, `RFID_ENABLED=true`.
- PIN/thẻ quản trị và thẻ ZERO từ device-info được áp dụng sau đồng bộ.

Đăng ký MAC ESP32 trên scale-web, cấp key, chọn model **type_scale=true**, gán chương trình.
Không gán gói AppImage SMART-SCALE-P4 cho ESP32.

### Nhập Wi-Fi và access key trên màn hình

1. Build và nạp firmware mới một lần theo lệnh bên dưới, rồi nhấn RESET.
2. Khi chưa có PIN/thẻ quản trị, máy tự mở trang **Cài đặt → Hệ thống** để thiết lập lần đầu.
3. Chạm **Wi-Fi SSID**, nhập đúng tên mạng **2.4 GHz** bằng bàn phím cảm ứng.
4. Nhập mật khẩu Wi-Fi. Nếu mạng mở, đánh dấu **Wi-Fi không mật khẩu**.
5. Giữ API `https://connect-dev.qcm.com.vn`, nhập **Access key** của đúng ID ESP32 đã đăng ký trên scale-web.
6. Cuộn xuống, đặt **PIN quản trị ban đầu gồm 6-12 chữ số**, nhập lại PIN rồi bấm **LƯU KẾT NỐI**.
7. Đợi báo **Đã lưu kết nối**. ESP32 tự kết nối lại Wi-Fi, lấy giờ và đồng bộ API/Socket.IO.
8. Lần sau đổi Wi-Fi/key: vào **Cài đặt → Hệ thống → MỞ QUẢN TRỊ** bằng PIN hoặc quét thẻ quản trị, sau đó sửa thông số kết nối trong **Hệ thống** và lưu.

Nếu máy đã có PIN/thẻ quản trị từ CSV hoặc `ADMIN_PIN` cũ, cần mở quản trị bằng thông tin đó; không hiện bước tạo PIN mới.
PIN scale-web được ưu tiên khi đã đồng bộ; khi chưa được web cấp PIN thì dùng PIN ban đầu đã lưu, rồi đến `ADMIN_PIN` dự phòng.
Mật khẩu/key không hiển thị lại. Để trống là giữ giá trị đã lưu; muốn xóa mật khẩu mạng cũ phải chọn **Wi-Fi không mật khẩu**.
Đổi URL API phải nhập access key cho máy chủ mới. Nếu lưu lỗi, nội dung đang nhập được giữ để thử lại.
Thông tin kết nối và PIN ban đầu được lưu chung một bản NVS, giữ qua mất nguồn và nạp firmware thông thường; ưu tiên hơn config.h.
Cấu hình NVS cũ được đọc tương thích. ROOT_CA và host Socket.IO riêng hiện chỉnh bằng file.
Nếu đổi máy chủ phải dùng CA phù hợp. File cấu hình và backup đã được gitignore.

## Build và nạp

Toolchain cục bộ: Arduino CLI 1.6.1, ESP32 **3.3.5**, LVGL **8.4.0**, WebSockets **2.7.2**.
Flash 16 MB, PSRAM OPI, partition `app3M_fat9M_16MB`. Công cụ nằm trong `.tools/`.

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\Build.ps1
powershell -ExecutionPolicy Bypass -File .\tools\Upload.ps1 -Port COM8 -BaudRate 115200 -NoStub
```

Chỉ Upload sau khi Build thành công; đổi COM8 theo đúng cổng bo.
Nếu kẹt Connecting: giữ BOOT, nhấn/thả RESET rồi thả BOOT; đóng Serial Monitor.
Nạp xong nhấn RESET. Script không xóa phân vùng CSV/NVS; không erase-flash khi còn dữ liệu chưa sao lưu.
Build xuất `build/release/`, backup firmware cũ trong `.firmware-backups/`.
Source trước nâng cấp cũng nằm trong thư mục backup này.

LCD giữ PCLK **12 MHz**, hai framebuffer PSRAM. Đã sửa đồng bộ cache toàn khung và đợi hai VSYNC mới trước khi LVGL dùng lại framebuffer cũ. Không bật bounce trên stock SDK chưa có PSRAM XIP.

### Nếu toàn màn hình chớp sáng/tắt

Vào **Cài đặt → Hệ thống → CHẨN ĐOÁN LCD**. Xem **Thời gian chạy** và **Khởi động**:

- Thời gian chạy về 0 mỗi lần chớp: bo đang khởi động lại. `Brownout / sụt nguồn` chỉ ra brownout; mất nguồn hoàn toàn cũng có thể hiện `Bật nguồn`. Thử bộ nguồn/cáp cấp đúng chuẩn bo, cáp ngắn và chắc, kiểm tra nguồn khi Wi-Fi phát và HX711/RFID cùng chạy.
- `Watchdog` hoặc `panic`: cần kiểm tra lỗi phần mềm/stack; không kết luận chỉ do nguồn.
- Thời gian chạy tăng liên tục nhưng hình chớp: đối chiếu lúc đứng yên, khi số cân đổi, khi đổi trang và khi lưu CSV/NVS. Cần kiểm tra cả luồng RGB/PSRAM và nguồn/backlight/cáp LCD.

Với timing hiện tại, 12 MHz tương ứng khoảng **13,1 khung/giây**; 20 MHz khoảng **21,8 khung/giây**. Giảm xung chỉ giảm tải bus, không sửa lỗi nguồn hoặc mọi lỗi đồng bộ. Không tiếp tục hạ xung một cách tùy ý.

Ghi CSV/NVS vẫn có thể ảnh hưởng RGB do flash/PSRAM chung bus trên SDK hiện tại. Phân tích chi tiết trong [LCD_DIAGNOSTICS.md](LCD_DIAGNOSTICS.md).

Phần sửa phần mềm đã được kiểm tra trên host; cần thử bo thực tế, đặc biệt khi ghi CSV/HTTPS/NVS hoạt động. Không coi kết quả host là xác nhận đã hết chớp trên phần cứng.

## Giao diện theo mẫu

Màn cân dùng bố cục 1024×600 theo các ảnh tham chiếu: Wi-Fi/Cài đặt bên trái, logo QCM hoặc thông báo ở giữa, ZERO bên phải, số kg lớn và các ô size bên dưới.

- **Size:** lấy từ chương trình API, gồm màu/tên và loại nhập/xuất; không gắn cố định 20g/120g/485g. Nếu nhiều hơn bốn size, dùng mũi tên để chuyển nhóm.
- **Thông báo:** thanh đầu trang cho kết quả quét thẻ/ghi cân, lỗi RFID và cảnh báo; trạng thái Paused hiện hộp thông báo màu cam.
- **Cài đặt → Giới thiệu:** model ESP32 thực tế, phiên bản/build, ngôn ngữ và ID bo.
- **Cài đặt → Hệ thống:** Wi-Fi, mật khẩu, URL API, access key, PIN ban đầu, mở/khóa quản trị, đồng bộ CSV, chẩn đoán LCD và xác nhận khởi động lại. THOÁT hoặc Trở về quay lại màn cân.
- **Cài đặt → Hiệu chuẩn:** các ô ZERO/hệ số/kg/ADC, trạng thái và nút ZERO. Bấm **BẮT ĐẦU HIỆU CHUẨN**, nhập kg của quả cân chuẩn trong hộp thoại, rồi xác nhận; dùng quyền quản trị đã mở trong Hệ thống. **CHUYỂN ĐỔI CHẾ ĐỘ** đổi hiển thị liên tục/giữ số đến khi ổn định trong phiên hiện tại; dữ liệu gửi vẫn qua kiểm tra ổn định của nghiệp vụ.
- **Cài đặt → Dữ liệu:** ba dòng tổng quan như ảnh thiết kế: kg hiện tại, số bản chưa gửi xong và giờ lần cân cuối (giờ Việt Nam UTC+7). Bấm **CHI TIẾT DỮ LIỆU** để xem tổng nhập/xuất, sản phẩm/công đoạn, nhập RFID thủ công, lịch sử CSV và đối soát. CSV/API vẫn dùng UTC.

Quyền quản trị hết hạn sau 5 phút, khóa lại sau khi lưu kết nối. Mật khẩu/key/PIN đều được che. Không xóa ô đã nhập khi NVS báo lưu lỗi.
Font và logo đã chuyển sang tài nguyên LVGL; build bình thường không cần chạy công cụ tạo ảnh/font. `tools/GenerateUiAssets.ps1` dùng để tái tạo các tài nguyên bổ sung từ Arimo Regular/Bold (OFL) và logo QCM có sẵn.

Chỉ nhận cân dương, ổn định, đã hiệu chuẩn, HX711 còn mới và chương trình Running.
`FORCE_SELECT_SIZE` yêu cầu chọn lại sau mỗi lần cân; thẻ phụ vẫn tự chọn qua liên kết.
`ALLOW_SELECT_STAGE=false` chặn đổi công đoạn. Link code trùng nhiều công đoạn sẽ báo lỗi để sửa trên web.

Sau mỗi lần bật nguồn cần **NTP một lần** để có giờ UTC đúng; sau đó cân bằng CSV khi mất mạng.
Bo chưa có đồng hồ có pin: khởi động hoàn toàn ngoại tuyến khi chưa có giờ sẽ chặn ghi cân.
Hiệu chuẩn lưu riêng trong NVS, giữ khi cập nhật firmware cùng layout flash.
Thử nhiều mức quả cân, tải âm, mất DOUT, tắt/bật nguồn trước khi vận hành.

## CSV và đối soát

Phân vùng `ffat` tại 0x610000, 0x9E0000 byte được dùng làm **LittleFS**; giữ nhãn/layout cũ.
Chỉ format nếu **toàn bộ còn 0xFF**; không tự format khi mount lỗi mà có dữ liệu.

- **catalog.csv:** dòng program/device/product/size/worker/rule, UTF-8, escape chuẩn CSV; file tạm + flush/fsync + rename nguyên tử.
- **records.csv:** journal nối tiếp; mỗi thay đổi trạng thái là dòng cùng ID, giữ payload cân gốc.
- **archive-NNNNNN.csv:** bản đã xác nhận; tự chuyển theo đợt khi danh sách gần nhất đạt 2.000; giữ tổng và không tự xóa archive. UI xem danh sách gần nhất, backup lấy toàn bộ.
- Danh mục tối đa: **64 sản phẩm/công đoạn, 512 size, 1.024 thẻ gồm thẻ phụ**, JSON mỗi lần đồng bộ 256 KiB. Quá giới hạn sẽ báo lỗi, không cắt ngầm.
- Tối đa 2.000 bản chưa lưu archive. Nếu toàn bộ chưa xác nhận hoặc flash thiếu chỗ, dừng nhận cân mới; không tự xóa bản chưa gửi.

| state | Xử lý |
|---|---|
| pending | Đã lưu CSV, chưa thử gửi; tự gửi khi có mạng |
| sending | Đánh dấu trước khi POST |
| sent | HTTP 2xx + ID, hoặc quản trị xác nhận đã có trên web |
| uncertain | Timeout/phản hồi không rõ hoặc reset khi sending; đối soát thủ công |
| rejected | API 4xx từ chối; giữ để kiểm tra |

Backend chưa có idempotency bền vững: uncertain/rejected không tự gửi lại.
Quản trị kiểm tra đúng thời gian/thẻ/kg trên web rồi chọn **ĐÃ CÓ TRÊN WEB** hoặc **GỬI LẠI** và xác nhận.
Mỗi bản giữ chương trình/size/stage/thời gian lúc cân dù đã đổi chương trình.
Mất điện giữa append chỉ phục hồi đuôi chưa hoàn tất; CSV hỏng giữa file sẽ khóa ghi để giữ dữ liệu.

## Sao lưu về máy tính

Dừng cân, đóng Serial Monitor, đưa bo vào BOOT download mode. Lệnh sau **chỉ đọc flash**:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\BackupCsv.ps1 -Port COM8 -NoStub
```

Khoảng 10 MB nên có thể mất nhiều phút. Ảnh flash và dữ liệu unpack nằm trong `csv-backups/`.
Nhấn RESET để chạy lại. Công cụ xuất staff.csv, size.csv, validation.csv, products.csv, process.csv,
data.csv (trạng thái cuối từng ID), offline.csv. Chạy riêng trên bản sao CSV:

```powershell
.\tools\ExportCsv.ps1 -CsvFolder .\csv-backups\<backup>\files
```

Backup chứa thông tin nhân viên và PIN cấu hình; giữ trong thư mục riêng được gitignore.
Đọc/unpack phân vùng thật cần thử trên bo; không chạy trong test phần mềm.

## Kiểm thử

```powershell
.\tools\Test.ps1          # GCC host: ADC, ZERO, hiệu chuẩn, ổn định, timeout
.\tools\TestHx711.ps1     # MSVC: driver GPIO thực + tác vụ App.cpp + lõi cân, mô phỏng phần cứng
.\tools\TestFonts.ps1     # GCC host: glyph tiếng Việt, fallback LVGL
.\tools\TestBusiness.ps1  # MSVC C++ + Node: so sánh Pi, CSV, mất điện, archive
.\tools\TestSocket.ps1    # Socket.IO cục bộ từ scale-web/backend/node_modules
.\tools\TestUi.ps1        # LVGL partial và hai-buffer direct; ảnh tại artifacts/ui/
.\tools\TestDisplay.ps1   # Đồng bộ/cache toàn khung và hai VSYNC mới
.\tools\TestRgbDriver.ps1 # Hàm driver thật: chọn buffer khi VSYNC, DMA/cache
.\tools\TestRgbDriver.ps1 -Upstream # Đối chứng phải tái hiện lỗi driver gốc
```

TestBusiness lấy cJSON 1.7.19 cục bộ nếu thiếu; đọc ValidationService Pi tạo 2.160 kết quả kỳ vọng,
không sửa Pi. Test dùng dữ liệu giả, không gửi giao dịch lên server thật.
Cần thử môi trường kiểm thử: đăng ký ID, full sync, start/pause/stop, thẻ chính/phụ, mất/nối Wi-Fi,
đối soát timeout, reboot và LCD khi ghi flash.

## Mã nguồn

- `src/scale/`: HX711 và lõi cân C.
- `src/app/`: sensor task, hiệu chuẩn NVS, trạng thái cân.
- `src/business/Domain.*`: CSV, main/sub card, luật cân, khung RDM6300.
- `src/business/Protocol.*`: API, merge full/status-only, Engine.IO 4 / Socket.IO.
- `src/business/CsvStore.*`: CSV nguyên tử, journal, archive và phục hồi.
- `src/business/Service.*`: Wi-Fi/NTP/HTTPS/Socket.IO, lifecycle, queue, PIN, RFID.
- `src/ui/`: bốn trang LVGL, font tiếng Việt, cập nhật khi nội dung thay đổi.

Tham khảo: [Waveshare](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7B),
[Engine.IO](https://socket.io/docs/v4/engine-io-protocol/), [giấy phép](THIRD_PARTY.md).
Kết quả build và kiểm thử: [VALIDATION.md](VALIDATION.md).

## Sửa chớp hình LCD (23/12/2026)

Đã sửa driver RGB cục bộ để VSYNC khởi động DMA từ đúng framebuffer, sau khi ghi cache hoàn tất. Giữ PCLK 12 MHz. Chi tiết, bằng chứng đối chứng và cách thử trên bo: [LCD_DIAGNOSTICS.md](LCD_DIAGNOSTICS.md). Driver được ghim theo Arduino ESP32 3.3.5 / IDF 5.5.1; xem [ghi chú bản vá](QcmScale/src/board/idf_rgb/README.md) trước khi nâng toolchain.
