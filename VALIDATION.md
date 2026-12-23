# Kiểm tra bản vá LCD — 23/12/2026

- Video dài 12,93 giây: thấy khung hình chuyển trang chưa hoàn chỉnh khoảng 10,7 giây; chưa thấy bằng chứng reboot trong các frame đã xem. Không suy ra mọi hiện tượng chớp đều do một nguyên nhân.
- Tái hiện bằng **các hàm driver thực** của IDF đang cài: chọn FB1 nhưng VSYNC vẫn restart từ FB0. Bản upstream lỗi tại lần đổi buffer thứ hai; bản vá chọn đúng restart link riêng cho từng buffer và chỉ công bố buffer sau cache writeback.
- Test driver bản vá: **PASS**, 100 chu kỳ FB0/1/2, prefix + liên kết còn lại, VSYNC giữa lúc ghi cache, bảo vệ buffer đang quét và nhánh bounce. Đối chứng upstream: **PASS** (bắt đúng lỗi gốc).
- Test RgbFrameSync: **PASS**. Test UI LVGL thật ở cả partial và hai-buffer direct: **PASS**, gồm các luồng hiện có, quyền quản trị/hiệu chuẩn, trạng thái HX711 và không vẽ khi màn cân đứng yên. **20 ảnh** giống từng byte giữa hai chế độ; ảnh thông báo tạm dừng không so pixel do có đồng hồ host thực.
- Build ESP32: **2,456,983 / 3,145,728 byte**, RAM tĩnh **50,764 byte**. **52 file source** và cấu hình cục bộ khớp snapshot build; binary export khớp.
- Map liên kết xác nhận dùng object driver cục bộ và marker `qcm_rgb_driver_revision`; **không liên kết object RGB stock**.
- Giữ PCLK **12 MHz**, bounce=0, chân HX711/RFID và luồng hiệu chuẩn. API/Socket.IO/CSV không thay đổi; 2.304 kiểm tra nghiệp vụ của đợt trước được giữ lại theo source không đổi, không chạy lại trong đợt này.
- Kiểm tra HX711/App ở đợt trước vẫn áp dụng cho source không thay đổi. Xem [LCD_DIAGNOSTICS.md](LCD_DIAGNOSTICS.md) và [nguồn gốc bản vá](QcmScale/src/board/idf_rgb/README.md).

Firmware: `build/release/QcmScale.ino.bin`. SHA-256: `5d4ee6e048e623cb810d1a3d1c52902157a32bb0bbc01a3e6cda61285c85faa1`.
Backup firmware: `.firmware-backups/lcd-driver-20261223T070628Z`.

**Chưa nạp hoặc thử bản này trên bo thật.** Cần thử chuyển trang, ADC, bàn phím, Wi-Fi/API và ghi CSV sau khi nạp. Giới hạn bus PSRAM/flash của SDK và khả năng nguồn/panel vẫn cần kiểm tra nếu hiện tượng còn xuất hiện.
