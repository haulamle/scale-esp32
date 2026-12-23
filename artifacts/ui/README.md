# Ảnh render giao diện ESP32

Đây là ảnh mô phỏng LVGL thật ở 1024×600, không phải ảnh chụp từ bo.
Giá trị cân, thẻ và danh mục size trong ảnh là dữ liệu mẫu của tests/ui_preview.cpp.
Trên firmware, các size/tên/màu lấy từ chương trình đã đồng bộ qua API.

- home.png: màn cân và bốn size.
- home-no-signal.png: mất dữ liệu HX711.
- home-rfid-error.png, home-saved.png: thông báo lỗi hoặc ghi cân thành công.
- paused.png: thông báo quy trình tạm dừng.
- settings-about.png, settings-system.png, settings-connections.png: giới thiệu/hệ thống/kết nối.
- settings-calibration.png: chỉ số dạng ô và các nút theo thiết kế.
- calibration-entry.png: nhập quả cân chuẩn sau khi bấm bắt đầu.
- settings-data.png: ba dòng tổng quan; data-details.png: thao tác RFID/CSV/đối soát bổ sung.
- first-setup.png, first-setup-keyboard.png: cấu hình lần đầu và bàn phím.
- reconcile.png: xác nhận đối soát CSV.

Tạo lại bằng tools/TestUi.ps1. Ảnh page-1/page-2/page-3 và một số first-setup-* khác thuộc giao diện cũ, không phải bản mới.

Đợt rà soát 22/12/2026 đã đối chiếu từng màn với 9 ảnh người dùng cung cấp. Font Arimo nguồn mở gần Arial, không khẳng định trùng font gốc Figma. Thông số/model/giờ/số bản ghi trong firmware là dữ liệu thực, khác giá trị mẫu trong ảnh.

Ảnh chẩn đoán HX711 (fixture native LVGL): `hx711-waiting.png`, `hx711-no-ack.png`, `hx711-saturated.png`. Không phải ảnh chụp bo.
