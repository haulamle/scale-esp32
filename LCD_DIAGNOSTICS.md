# Kiểm tra LCD chớp toàn màn hình

Hiện tượng người dùng xác nhận: **toàn màn hình sáng/tắt**, không chỉ chữ cân. Chưa có đo nguồn, log reset hoặc video của bản mới, nên chưa thể xác nhận một nguyên nhân duy nhất trên bo.

## Những điểm xác nhận được trong mã

- RGB 1024×600, RGB565, hai framebuffer PSRAM, direct mode LVGL 8.4, bounce=0.
- Timing ngang: 1024+162+152+48=1386 pixel; dọc: 600+45+13+3=661 dòng. Tần số quét tính từ cấu hình: PCLK/(1386×661), tức 12 MHz ≈13,10 Hz và 20 MHz ≈21,83 Hz. Đây là giá trị tính từ cấu hình, không phải số đo bằng máy hiện sóng.
- Mã cũ chỉ gọi draw_bitmap cho vùng vẽ cuối, dù LVGL direct mode có thể vẽ nhiều vùng và đồng bộ vùng bẩn từ framebuffer trước. Driver chỉ cache writeback các dòng nằm trong hình chữ nhật được truyền vào. Các vùng khác có thể còn trong cache.
- Driver ghi rõ GDMA prefetch có thể khiến framebuffer cũ được gửi thêm một lần. Không nên trả framebuffer cũ cho LVGL chỉ dựa vào một tín hiệu không xác định thuộc lần submit nào.
- Driver khởi đầu quét FB0; LVGL trước đây cũng khởi đầu vẽ FB0, có thể ảnh hưởng khung đầu tiên.

Đã sửa: khởi đầu LVGL trên FB1; submit toàn khung để cache writeback bao phủ mọi vùng; lấy số thứ tự VSYNC sau submit và chỉ dùng lại buffer cũ sau **hai VSYNC mới**. Notification cũ không được tính. Giữ PCLK 12 MHz để không đồng thời thay cả timing lẫn luồng buffer.

Nguồn đối chiếu đúng IDF commit của toolchain:
[esp_lcd_panel_rgb.c, 9bb7aa84](https://github.com/espressif/esp-idf/blob/9bb7aa84/components/esp_lcd/rgb/esp_lcd_panel_rgb.c#L631).
LVGL 8.4 đang cài có refr_sync_areas() trong src/core/lv_refr.c; không bổ sung copy buffer trùng với cơ chế đó.

## Giới hạn còn lại

PSRAM và flash chính dùng chung bus. Ghi CSV/LittleFS hoặc NVS vẫn có thể ảnh hưởng luồng RGB khi cache/flash đang bận. SDK hiện có PSRAM 80 MHz, nhưng không bật CONFIG_SPIRAM_FETCH_INSTRUCTIONS/CONFIG_SPIRAM_RODATA. Không bật bounce hoặc giả định PSRAM XIP chỉ bằng macro của sketch. Muốn đổi sang phương án đó cần toolchain/SDK được cấu hình và kiểm tra phù hợp.

[Hướng dẫn RGB của Espressif](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html#single-frame-buffer-in-psram) mô tả việc chia sẻ băng thông và ảnh hưởng của flash/file system.
Giảm PCLK chỉ giảm tải, không xử lý sụt nguồn, reset, backlight hoặc mọi lỗi bus.

## Thử trên bo

1. Nạp bản mới; vào **Cài đặt → Hệ thống → CHẨN ĐOÁN LCD**.
2. Quan sát **Thời gian chạy** qua lúc chớp. Nếu về 0, bo đã reset. `Brownout / sụt nguồn` là bằng chứng brownout; mất nguồn hoàn toàn có thể chỉ hiện `Bật nguồn`. `panic`/`Watchdog` cần điều tra phần mềm/stack.
3. Nếu thời gian chạy liên tục, thử màn đứng yên, số cân thay đổi, đổi trang, lưu kết nối và ghi cân/CSV. Ghi lại thời điểm chớp so với thao tác.
4. Kiểm tra nguồn/cáp đúng yêu cầu của bo, giắc nguồn và cáp LCD; thử nguồn/cáp tốt khác. Không kết luận nguồn tốt chỉ từ việc đèn POWER sáng.
5. Chưa kết luận hết lỗi cho đến khi thử khi Wi-Fi, HX711, RFID, CSV và API cùng hoạt động.

## Kiểm tra trên host

`tools/TestDisplay.ps1` biên dịch chính RgbFrameSync.cpp với mô phỏng driver/IRQ: toàn khung và nhiều hàng thay đổi, notification cũ, IRQ xảy ra trong submit, hai VSYNC mới, IRQ trước khi có task, lỗi driver và thông tin brownout.
`tools/TestUi.ps1` kiểm tra render các trạng thái và không vẽ lại liên tục khi màn cân đứng yên. Host không mô phỏng sụt nguồn, bus PSRAM, panel hoặc nhiễu điện.

## Video và bản vá driver ngày 23/12/2026

Video `1798007492817_2232232856606127801_3287568003317489884.mp4`, dài 12,93 giây: khoảng 10,7 giây, trong thao tác chuyển từ màn cân sang Cài đặt, vùng số cân trắng đi trong khi header vẫn còn; trang Giới thiệu xuất hiện theo từng phần. Các frame được xem không cho thấy màn khởi động lại. Đây là quan sát hình ảnh, chưa loại trừ mọi lỗi nguồn hoặc panel. Thời gian build trong video là 2026-12-22 15:51:45.

Đã tái hiện một lỗi phần mềm trong driver đúng phiên bản SDK đang dùng: `CONFIG_LCD_RGB_RESTART_IN_VSYNC=y` và nhánh riêng ESP32-S3 luôn khởi động DMA từ restart link nối với FB0. Khi `cur_fb_index=1`, VSYNC vẫn chọn FB0. LVGL cho rằng FB0 đã rảnh và có thể vẽ vào đó; DMA vẫn đọc FB0, gây rách/khung hình chưa hoàn chỉnh. Chỉ đợi thêm VSYNC hoặc giảm PCLK không sửa được việc chọn sai buffer này.

Bản vá cục bộ nằm tại [idf_rgb](QcmScale/src/board/idf_rgb/README.md): mỗi framebuffer có restart link riêng; VSYNC chọn đúng link hiện tại; cache writeback hoàn tất trước khi công bố buffer mới. Không sửa thư viện SDK đã cài. PCLK vẫn 12 MHz, bounce vẫn 0, giữ cơ chế đợi hai VSYNC trước khi trả buffer cũ.

Kiểm tra đối chứng các hàm driver thực: bản upstream sai ngay lần chuyển FB1; bản vá đạt 100 chu kỳ FB0/FB1/FB2, kiểm tra cả đoạn đầu và liên kết DMA còn lại, ngắt trong lúc ghi cache, bảo vệ buffer đang quét và nhánh bounce. Test RgbFrameSync và các luồng giao diện LVGL ở chế độ partial lẫn hai-buffer direct đều đạt. Biên dịch riêng driver với compiler/SDK ESP32 thật đã đạt; xem VALIDATION.md cho kết quả build firmware cuối cùng.

Chưa xác nhận bản vá hết nhấp nháy trên bo thật. Sau khi nạp, thử đổi trang nhiều lần, ADC cập nhật, mở bàn phím, Wi-Fi/API và ghi CSV. Nếu vẫn chớp toàn màn hình, xem thời gian chạy/reset trong Hệ thống để tiếp tục phân biệt nguồn/reset với luồng quét. Giới hạn PSRAM/flash ở phần trên vẫn áp dụng.
