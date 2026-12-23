# Rà soát giao diện theo ảnh người dùng — 22/12/2026

Đối chiếu 9 ảnh người dùng gửi với ảnh render LVGL 1024×600. Đây là rà soát bằng ảnh; chưa đọc được thuộc tính frame qua Figma API. Không khẳng định trùng font hay từng pixel của file Figma.

| Màn/trạng thái | Điểm đã sửa | Ảnh sau sửa |
| --- | --- | --- |
| Màn cân | Tăng số cân, dùng dấu chấm vuông, căn đơn vị, sửa khoảng cách số/đơn vị; màu nền và bốn ô size sát ảnh; ô đang chọn hòa với nền | [home](artifacts/ui/home.png) |
| Mất tín hiệu | Tăng cỡ chữ thông báo, căn giữa; giữ hình thức nút ZERO như ảnh, khóa thao tác khi chưa có mẫu mới | [mất tín hiệu](artifacts/ui/home-no-signal.png) |
| RFID lỗi | Banner hồng, chữ trắng và đậm, căn giữa header | [RFID lỗi](artifacts/ui/home-rfid-error.png) |
| Ghi cân thành công | Banner xanh với ba dòng đậm và cân lớn | [đã ghi](artifacts/ui/home-saved.png) |
| Quy trình tạm dừng | Modal cam/gradient, cảnh báo tam giác vàng/đen, góc đóng, đổ bóng; header và hàng size giữ sáng | [tạm dừng](artifacts/ui/paused.png) |
| Giới thiệu | Sidebar chữ căn trái, icon nét; bảng năm dòng, nhãn đậm và hàng phân cách, sửa chữ dài xuống dòng | [giới thiệu](artifacts/ui/settings-about.png) |
| Hệ thống | Hai nút đỏ/vàng đúng tỷ lệ; Wi-Fi/access key/PIN ở phía dưới theo yêu cầu bổ sung | [hệ thống](artifacts/ui/settings-system.png) |
| Hiệu chuẩn | Khung chỉ số, các ô trắng, pill SẴN SÀNG, nút xanh lá/xanh dương/xám và CHUYỂN ĐỔI CHẾ ĐỘ | [hiệu chuẩn](artifacts/ui/settings-calibration.png) |
| Dữ liệu | Ba dòng tổng quan, cột giá trị cố định; chữ dài nằm một dòng, giờ Việt Nam | [dữ liệu](artifacts/ui/settings-data.png) |

## Các hành vi cần giữ trên thiết bị

- Model, seri, phiên bản và thời gian build là thông tin ESP32 thực tế; các giá trị SMART-SCALE-P4/1970 trong ảnh không được dùng làm dữ liệu giả.
- Font Arimo Regular/Bold nguồn mở thay thế kiểu Arial. Hình dáng một vài glyph vẫn có khác biệt; font này không phải font gốc được trích từ Figma. Giấy phép và nguồn trong assets/fonts/README.md.
- Size/màu/tên chương trình trên bo lấy qua API. Bốn ô trong ảnh là fixture; có phân trang khi chương trình có hơn bốn size.
- BẮT ĐẦU HIỆU CHUẨN mở [hộp nhập kg](artifacts/ui/calibration-entry.png) rồi xác nhận. Không gắn cứng khối lượng quả cân chuẩn chỉ để khớp ảnh.
- CHUYỂN ĐỔI CHẾ ĐỘ đổi cách cập nhật số hiển thị liên tục/đợi ổn định trong phiên hiện tại, có thông báo trên màn hình. CSV vẫn lấy snapshot thật và áp dụng quy tắc ổn định hiện có.
- [Chi tiết dữ liệu](artifacts/ui/data-details.png) giữ chọn sản phẩm/công đoạn, nhập RFID, lịch sử và đối soát. Trang tổng quan tránh hiện toàn bộ thao tác này cùng lúc.
- CSV/API giữ UTC; ba dòng tổng quan hiển thị giờ Việt Nam UTC+7, có kiểm tra chuyển ngày/năm.

## Kiểm tra

`tools/TestUi.ps1` render chính ScaleUi.cpp bằng LVGL, chạy thao tác thực: PIN/Wi-Fi, bàn phím, lưu thất bại/thử lại/xác nhận lưu, size động/phân trang, hiệu chuẩn qua hộp thoại, chế độ giữ số, RFID thủ công, CSV/đối soát và xác nhận restart. Kiểm tra glyph tiếng Việt ở toàn bộ 11 cỡ/kiểu font UI, dòng dài không bị xuống dòng, và không redraw khi màn cân đứng yên.

Chưa thử cảm ứng/hiển thị trên bo thật trong đợt này. Không thay adapter RGB, PCLK hoặc lõi nghiệp vụ của đợt trước.

Font số cân kết hợp các glyph Arimo với chữ số `1` từ Noto Sans Bold để gần mẫu: thân số 1 không có chân ngang, dấu chấm thập phân vuông. Giấy phép của cả hai font có trong dự án.

Khung xám Hiệu chuẩn đã tăng độ chênh nhẹ để vẫn phân biệt được với nền khi lượng tử hóa RGB565. Banner dài tự giảm cỡ chữ và rút gọn trong 96 px; thông báo ghi cân bình thường vẫn giữ ba dòng.

Cập nhật 23/12/2026: trang Hiệu chuẩn có thêm nút **KIỂM TRA HX711** ở ô trống bên phải LÀM MỚI và hướng dẫn lý do khóa nút (quyền quản trị, ADC, ZERO, đang xử lý). Đây là bổ sung phục vụ đấu nối/hiệu chuẩn thực tế. Các ảnh `hx711-*.png` và `calibration-needs-zero.png` dùng fixture LVGL, không phải ảnh chụp bo.