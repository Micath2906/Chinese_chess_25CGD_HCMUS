# Phong cách Tam Quốc — quy tắc giao diện

Cảm hứng: Tam Quốc diễn nghĩa. Toàn bộ giao diện vẽ bằng **màu phẳng**:
không gradient, không đổi màu theo đỉnh (vertex), không vầng sáng nhiều lớp.
Bóng đổ là một khối màu đen trong suốt lệch 2–4px.

Mã nguồn: `include/TamQuocTheme.h` (bảng màu `TQ::` và các hàm vẽ).
Ảnh kiểm tra: `production/qa/evidence/tam-quoc/`.

## Bảng màu

| Tên | RGB | Dùng cho |
|---|---|---|
| `INK` | 27,21,18 | nền panel sơn mài |
| `INK_DEEP` | 17,13,11 | khay, ô chìm |
| `BRONZE` / `BRONZE_DIM` | 196,154,72 / 122,94,46 | viền, góc hoa văn, đường kẻ |
| `GOLD` | 232,196,108 | tiêu đề, viền khi chọn |
| `CINNABAR` (+`_HI`, `_LO`) | 138,28,18 | nút chính, phe Đỏ (Thục) |
| `INDIGO` (+`_HI`) | 30,44,72 | phe Đen (Ngụy) |
| `SILK` / `INK_TEXT` | 233,218,184 / 46,28,16 | giấy lụa (hướng dẫn, ô nhập tên) |
| `IVORY`, `MUTED` | 240,228,200 / 176,156,120 | chữ trên nền tối |

Phe Đỏ = đỏ son (Thục), phe Đen = chàm (Ngụy), khớp với tướng áo đỏ và quân
cờ xanh trong tranh nền.

## Thành phần

- **Panel sơn mài** (`lacquerPanel`): nền `INK`, viền đồng 2px, viền trong mảnh
  cách 5px, góc hoa văn 回 bằng đồng.
- **Bảng hiệu treo** (`hangingPlaque`): tiêu đề mỗi màn hình (Tiêu đề, Thông tin,
  Bốc thăm). Viền đồng dày, dải đỏ son, hai dây treo.
- **Nút** (`flatButton`): khối màu phẳng + viền. `PRIMARY` (đỏ son) cho hành động
  chính của mỗi màn: Bắt đầu, Vào trận đấu, Tiếp tục chơi, Chơi lại, Áp dụng & Lưu,
  Tung đồng xu. `SECONDARY` (sơn mài) cho phần còn lại. Khi rê chuột/chọn: màu
  sáng hơn, viền vàng, thêm góc hoa văn.
- **Dải cờ hiệu** (`bannerStrip`): tiêu đề thẻ người chơi và banner lượt đi.
- **Ấn triện vuông** (`sealButton`): nút Cài đặt / Âm thanh / Thông tin ở góc.
- **Thanh trượt**: phần đã chọn đỏ son, núm hình thoi bằng đồng.
- **Ô nhập tên**: giấy lụa, viền đỏ son khi đang gõ.

## Không làm

- Không gradient, không viền "phát sáng" nhiều vòng.
- Không dùng màu ngọc lục/teal cho nút (bộ sprite cũ `xiangqi_oriental_sheet.png`
  không còn được dùng để vẽ panel và nút).

## Menu tạm dừng, menu con màn hình chính, Thiết lập (v2)

Ảnh: `pause_v2.jpg`, `title_orders.jpg`, `title_mode.jpg`, `settings_*_v2.jpg`.

- **Bỏ "Xin hòa"**: không còn nút xin hòa ở hai bảng bên và trong menu tạm dừng;
  mỗi bên chỉ còn nút **Đầu hàng** rộng hết thẻ.
- **Menu tạm dừng**: panel sơn mài, bên trái là cờ hiệu đỏ son dọc (lượt đi,
  nước thứ mấy), bên phải tiêu đề "TẠM DỪNG TRẬN ĐẤU" và 5 nút. "Tiếp tục chơi"
  là nút `PRIMARY`, "Về Menu" là `DANGER`, còn lại `SECONDARY`.
- **Menu con màn hình chính** ("QUÂN LỆNH": Chơi / Tải ván đấu / Quay lại và
  "CHỌN THẾ TRẬN": PvP / AI / Quay lại): panel sơn mài với dải tiêu đề đỏ son,
  **không có chữ Hán**, cả ba nút cùng màu đỏ son như "Chơi"; mục đang chọn có
  viền vàng và góc hoa văn.
- **Thiết lập**:
  - Cột trái chỉ có chữ (bỏ icon). Mục đang mở = khối đỏ son phẳng + viền vàng
    + góc hoa văn; mục khác = sơn mài `INK` + viền đồng mờ.
  - Bảng phải: dải tiêu đề `bannerStrip` đỏ son tối; nội dung gồm các **thẻ**
    (nền `INK_DEEP`, viền 1px `BRONZE_DIM`, góc hoa văn nhỏ). Toạ độ dùng chung
    cho vẽ và vùng nhấp nằm trong `namespace SettingsLayout` (`GameManager.cpp`).
  - Âm thanh: mỗi kênh (Tổng, Hiệu ứng, Nhạc nền) là một thẻ — tên + % ở hàng
    trên, thanh trượt ở hàng dưới; Hiệu ứng và Nhạc nền có nút **BẬT/TẮT** nhỏ
    cạnh thanh (bật = đỏ son, tắt = sơn mài, thanh trượt chuyển màu tối).
    Thẻ "Nghe thử âm thanh" chứa 6 nút thử.
  - Lối chơi: 2 cột × 3 thẻ, tên mục bên trái, nút giá trị bên phải
    (đang bật = đỏ son). Thẻ hướng dẫn bên dưới tự xuống dòng.
  - Ngôn ngữ: hai thẻ (đỏ son = Tiếng Việt, chàm = English); cả thẻ là vùng nhấp.
  - Điều khiển: thẻ bộ phím sẵn có (WASD / Arrows / IJKL), thẻ 7 ô đổi phím
    (2 cột), thẻ hướng dẫn hoặc khối đỏ son "ĐANG CHỜ PHÍM MỚI".
  - Đường kẻ đồng phía trên hai nút "Áp dụng & Lưu" (`PRIMARY`) và
    "Khôi phục mặc định". Giá trị vẫn lưu vào `config.cfg` như cũ.
