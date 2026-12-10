# Thiết kế lại giao diện — lưới bố cục và các lỗi hiển thị đã sửa

Tài liệu UX cho đợt sửa giao diện (theo quy trình `/ux-design` → `/ux-review`
của Claude Code Game Studios). Mọi số đo đều tính trong không gian logic
**1200x800**; `GameManager::capNhatViewManHinh()` co giãn không gian này ra
cửa sổ thật (1200x800 khi chạy cửa sổ, 1920x1080 khi toàn màn hình).

Ảnh trước/sau ở `production/qa/evidence/ui-redesign/` (chụp ở 1920x1080).

## Màn hình trận đấu

```
y=6   ┌──────── banner lượt đi (320–460 x 36–38) ────────┐
y=47           que nhang đếm giờ (450..750, cao 8)
y=58  ┌─ cột trái ─┐ ┌──────── viền gỗ bàn cờ ────────┐ ┌─ cột phải ─┐
      │ x 26..266  │ │ mặt bàn x 290..910, y 70..755   │ │ x 934..1174│
      │            │ │ ô 65px, lề 50px, quân r=29      │ │            │
y=768 └────────────┘ └─────────────────────────────────┘ └────────────┘
```

| Khối | Cột trái (Đỏ) | Cột phải (Đen) |
|---|---|---|
| Thẻ người chơi | y 58..250 | y 58..250 |
| Xin hòa / Đầu hàng | y 262..298 | y 262..298 (chỉ khi người chơi cầm bên này) |
| Khay quân đã bắt | y 310..450 | y 310..450 |
| Thông tin trận / Kỳ phổ | 462..718 | 462..768 |
| Nút `?` + Menu trận đấu | 730..768 | — |

Quy tắc:

- Lề bàn cờ (50px) lớn hơn bán kính quân (29px + viền) cộng chiều cao nhãn
  tọa độ, nên quân không tràn ra viền và không che chữ A–J / 1–9.
- Hai cột bên cách viền bàn cờ đúng 12px và thẳng hàng trên/dưới với viền.
- Mọi khay/panel dùng chung kiểu `EBONY_WOOD` + lớp lót tối, không còn khay
  "trơn" khác kiểu.
- Kỳ phổ ghi nước đi bằng đúng tọa độ in quanh bàn cờ (ví dụ `Pháo H2xA2`).
- Nhãn "ĐỐI THỦ MÁY" đi theo bên mà máy thực sự cầm quân.

## Menu tiêu đề

- Khung vàng khi rê chuột/chọn bằng phím ôm sát phần khung sơn đỏ của nút
  (đo vùng điểm ảnh đặc của texture một lần), vùng bấm trùng với vùng nhìn thấy.
- Mọi nút trong cùng một menu cùng tỉ lệ (1.18) và cách đều 80px.

## Màn chọn chế độ và bốc thăm

- Khung chính ôm sát nội dung (kết thúc ở y=670), không còn dải trống 80px.
- Thẻ người chơi ở màn bốc thăm kết thúc ngay dưới ô trạng thái; nền tối hơn
  để chữ ở giữa đọc được trên phong cảnh sáng.

## Nền khi toàn màn hình

Ảnh nền chỉ vẽ một lần, phủ cả cửa sổ. Trước đây nó được vẽ lần hai trong
khung 1200x800 với tỉ lệ khác, để lại đường cắt ở hai bên trên màn 16:9.
