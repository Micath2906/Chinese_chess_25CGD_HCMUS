#pragma once
// ============================================================================
// TamQuocTheme — bảng màu và nét vẽ dùng chung cho toàn bộ giao diện.
//
// Cảm hứng: Tam Quốc diễn nghĩa — sơn mài đen, đỏ son quân Thục/Hán,
// chàm quân Ngụy, đồng thau viền giáp, giấy lụa thẻ tre, góc hoa văn 回.
//
// Quy tắc: CHỈ dùng màu phẳng. Không gradient, không vertex màu khác nhau
// trên cùng một hình. Bóng đổ (nếu có) là một khối màu phẳng lệch 2–3px.
// Xem design/ux/tam-quoc-style.md.
// ============================================================================
#include <SFML/Graphics.hpp>
#include <algorithm>

namespace TQ {

// ---- Bảng màu --------------------------------------------------------------
// Sơn mài (nền panel)
inline const sf::Color INK          (27, 21, 18);     // nền panel chính
inline const sf::Color INK_DEEP     (17, 13, 11);     // lớp lót bên trong
inline const sf::Color INK_RAISED   (40, 31, 25);     // hàng xen kẽ / ô nổi
// Đồng thau (viền, hoa văn)
inline const sf::Color BRONZE       (196, 154, 72);   // viền chính
inline const sf::Color BRONZE_DIM   (122, 94, 46);    // viền trong, đường kẻ
inline const sf::Color GOLD         (232, 196, 108);  // chữ tiêu đề, nhấn
// Đỏ son (Thục / quân Đỏ / nút chính)
inline const sf::Color CINNABAR     (138, 28, 18);
inline const sf::Color CINNABAR_HI  (170, 38, 24);    // hover
inline const sf::Color CINNABAR_LO  (96, 20, 14);     // nhấn / không hoạt động
// Chàm (Ngụy / quân Đen)
inline const sf::Color INDIGO       (30, 44, 72);
inline const sf::Color INDIGO_HI    (44, 64, 102);
inline const sf::Color INDIGO_TEXT  (150, 182, 222);
// Giấy lụa / thẻ tre
inline const sf::Color SILK         (233, 218, 184);
inline const sf::Color SILK_LINE    (196, 172, 128);
inline const sf::Color INK_TEXT     (46, 28, 16);
// Chữ trên nền tối
inline const sf::Color IVORY        (240, 228, 200);
inline const sf::Color MUTED        (176, 156, 120);
inline const sf::Color RED_TEXT     (236, 124, 108);
// Trạng thái
inline const sf::Color PINE         (126, 170, 104);  // bình thường / đồng ý
inline const sf::Color ALARM        (226, 64, 48);    // chiếu tướng / hết giờ
// Bóng khối phẳng
inline const sf::Color SHADOW       (0, 0, 0, 150);

inline sf::Color withAlpha(sf::Color c, sf::Uint8 a) { c.a = a; return c; }

// ---- Nét vẽ ----------------------------------------------------------------
inline void fillRect(sf::RenderTarget& t, float x, float y, float w, float h, sf::Color c) {
    sf::RectangleShape r(sf::Vector2f(w, h));
    r.setPosition(x, y);
    r.setFillColor(c);
    t.draw(r);
}

inline void strokeRect(sf::RenderTarget& t, float x, float y, float w, float h,
                       float th, sf::Color c) {
    // Viền vẽ vào phía trong hình chữ nhật
    fillRect(t, x, y, w, th, c);
    fillRect(t, x, y + h - th, w, th, c);
    fillRect(t, x, y + th, th, h - 2 * th, c);
    fillRect(t, x + w - th, y + th, th, h - 2 * th, c);
}

// Góc hoa văn 回 (móc vuông hai bậc) ở 4 góc của hình chữ nhật.
inline void fretCorners(sf::RenderTarget& t, float x, float y, float w, float h,
                        float s, sf::Color c) {
    if (w < 4 * s || h < 4 * s) s = std::max(3.0f, std::min(w, h) / 4.0f);
    const float th = std::max(2.0f, s / 3.0f);
    struct Corner { float cx, cy, dx, dy; };
    const Corner cs[4] = {
        { x,         y,         1.0f,  1.0f },
        { x + w,     y,        -1.0f,  1.0f },
        { x,         y + h,     1.0f, -1.0f },
        { x + w,     y + h,    -1.0f, -1.0f },
    };
    for (const auto& k : cs) {
        // nét ngoài: chữ L dài 2s
        float lx = (k.dx > 0) ? k.cx : k.cx - 2 * s;
        float ly = (k.dy > 0) ? k.cy : k.cy - th;
        fillRect(t, lx, ly, 2 * s, th, c);
        lx = (k.dx > 0) ? k.cx : k.cx - th;
        ly = (k.dy > 0) ? k.cy : k.cy - 2 * s;
        fillRect(t, lx, ly, th, 2 * s, c);
        // nét trong: móc vuông nhỏ
        float ix = k.cx + k.dx * s;
        float iy = k.cy + k.dy * s;
        lx = (k.dx > 0) ? ix : ix - s;
        ly = (k.dy > 0) ? iy : iy - th;
        fillRect(t, lx, ly, s, th, c);
        lx = (k.dx > 0) ? ix : ix - th;
        ly = (k.dy > 0) ? iy : iy - s;
        fillRect(t, lx, ly, th, s, c);
    }
}

// Panel sơn mài: nền đen, viền đồng 2px, viền trong mảnh, góc hoa văn.
inline void lacquerPanel(sf::RenderTarget& t, sf::FloatRect r, sf::Color fill = INK,
                         bool ornate = true) {
    fillRect(t, r.left + 3, r.top + 4, r.width, r.height, SHADOW);
    fillRect(t, r.left, r.top, r.width, r.height, fill);
    strokeRect(t, r.left, r.top, r.width, r.height, 2.0f, BRONZE);
    if (r.width > 24 && r.height > 24) {
        strokeRect(t, r.left + 5, r.top + 5, r.width - 10, r.height - 10, 1.0f, BRONZE_DIM);
        if (ornate) fretCorners(t, r.left + 5, r.top + 5, r.width - 10, r.height - 10,
                                std::min(7.0f, std::min(r.width, r.height) / 8.0f), BRONZE);
    }
}

// Ô chìm (khay, ô thời gian): nền sâu hơn, viền đồng mờ 1px.
inline void insetSlot(sf::RenderTarget& t, sf::FloatRect r) {
    fillRect(t, r.left, r.top, r.width, r.height, INK_DEEP);
    strokeRect(t, r.left, r.top, r.width, r.height, 1.0f, BRONZE_DIM);
}

// Giấy lụa: nền kem phẳng, viền mực nâu, đường kẻ trong.
inline void silkPanel(sf::RenderTarget& t, sf::FloatRect r) {
    fillRect(t, r.left + 3, r.top + 4, r.width, r.height, SHADOW);
    fillRect(t, r.left, r.top, r.width, r.height, SILK);
    strokeRect(t, r.left, r.top, r.width, r.height, 2.0f, INK_TEXT);
    if (r.width > 16 && r.height > 16)
        strokeRect(t, r.left + 4, r.top + 4, r.width - 8, r.height - 8, 1.0f, SILK_LINE);
}

// Dải cờ hiệu (tiêu đề thẻ): khối màu phẳng, hai thanh đồng ở hai đầu.
inline void bannerStrip(sf::RenderTarget& t, sf::FloatRect r, sf::Color fill, bool active = true) {
    fillRect(t, r.left, r.top, r.width, r.height, fill);
    sf::Color edge = active ? BRONZE : BRONZE_DIM;
    fillRect(t, r.left, r.top, r.width, 1.0f, edge);
    fillRect(t, r.left, r.top + r.height - 1.0f, r.width, 1.0f, edge);
    fillRect(t, r.left, r.top - 2, 4, r.height + 4, edge);
    fillRect(t, r.left + r.width - 4, r.top - 2, 4, r.height + 4, edge);
}

enum class ButtonKind { PRIMARY, SECONDARY, DANGER, BLUE };

struct ButtonColors { sf::Color fill, border, text; };

inline ButtonColors buttonColors(ButtonKind kind, bool highlighted, bool enabled) {
    if (!enabled) return { sf::Color(36, 30, 26), sf::Color(80, 68, 56), sf::Color(120, 108, 94) };
    switch (kind) {
        case ButtonKind::PRIMARY:
            return highlighted ? ButtonColors{ CINNABAR_HI, GOLD, sf::Color(255, 244, 214) }
                               : ButtonColors{ CINNABAR, BRONZE, IVORY };
        case ButtonKind::DANGER:
            return highlighted ? ButtonColors{ sf::Color(120, 30, 22), GOLD, sf::Color(255, 220, 200) }
                               : ButtonColors{ sf::Color(70, 22, 18), BRONZE_DIM, sf::Color(240, 190, 170) };
        case ButtonKind::BLUE:
            return highlighted ? ButtonColors{ INDIGO_HI, GOLD, sf::Color(230, 240, 255) }
                               : ButtonColors{ INDIGO, BRONZE_DIM, sf::Color(205, 220, 240) };
        case ButtonKind::SECONDARY:
        default:
            return highlighted ? ButtonColors{ sf::Color(58, 44, 34), GOLD, sf::Color(255, 238, 190) }
                               : ButtonColors{ INK_RAISED, BRONZE_DIM, GOLD };
    }
}

// Nút phẳng: khối màu + viền + bóng khối; khi chọn thêm góc hoa văn.
inline void flatButton(sf::RenderTarget& t, sf::FloatRect r, ButtonKind kind,
                       bool highlighted, bool enabled, bool pressed = false) {
    ButtonColors c = buttonColors(kind, highlighted, enabled);
    float off = pressed ? 1.0f : 0.0f;
    if (!pressed) fillRect(t, r.left + 2, r.top + 3, r.width, r.height, SHADOW);
    fillRect(t, r.left + off, r.top + off, r.width, r.height, c.fill);
    strokeRect(t, r.left + off, r.top + off, r.width, r.height, highlighted ? 2.0f : 1.5f, c.border);
    if (highlighted && r.width > 30 && r.height > 20)
        fretCorners(t, r.left + off + 3, r.top + off + 3, r.width - 6, r.height - 6, 4.0f, c.border);
}

} // namespace TQ

namespace TQ {

// Bảng hiệu treo (匾额) cho tiêu đề màn hình: sơn mài đen, viền đồng dày,
// dải đỏ son bên trong, hai dây treo lên trên. Toàn bộ màu phẳng.
inline void hangingPlaque(sf::RenderTarget& t, sf::FloatRect r, bool cords = true) {
    if (cords) {
        float cy = std::max(0.0f, r.top - 60.0f);
        fillRect(t, r.left + r.width * 0.18f, cy, 3.0f, r.top - cy, BRONZE_DIM);
        fillRect(t, r.left + r.width * 0.82f - 3.0f, cy, 3.0f, r.top - cy, BRONZE_DIM);
        // khoen đồng
        fillRect(t, r.left + r.width * 0.18f - 4.0f, r.top - 6.0f, 11.0f, 8.0f, BRONZE);
        fillRect(t, r.left + r.width * 0.82f - 7.0f, r.top - 6.0f, 11.0f, 8.0f, BRONZE);
    }
    fillRect(t, r.left + 4, r.top + 6, r.width, r.height, SHADOW);
    fillRect(t, r.left, r.top, r.width, r.height, INK);
    strokeRect(t, r.left, r.top, r.width, r.height, 4.0f, BRONZE);
    strokeRect(t, r.left + 9, r.top + 9, r.width - 18, r.height - 18, 3.0f, CINNABAR);
    strokeRect(t, r.left + 14, r.top + 14, r.width - 28, r.height - 28, 1.0f, BRONZE_DIM);
    fretCorners(t, r.left + 14, r.top + 14, r.width - 28, r.height - 28, 7.0f, BRONZE);
}

// Nút ấn triện vuông (thay cho nút tròn ở góc màn hình).
inline void sealButton(sf::RenderTarget& t, sf::Vector2f c, float half, bool hovered) {
    sf::FloatRect r(c.x - half, c.y - half, half * 2, half * 2);
    fillRect(t, r.left + 2, r.top + 3, r.width, r.height, SHADOW);
    fillRect(t, r.left, r.top, r.width, r.height, hovered ? CINNABAR_HI : CINNABAR);
    strokeRect(t, r.left, r.top, r.width, r.height, 2.0f, hovered ? GOLD : BRONZE);
    strokeRect(t, r.left + 4, r.top + 4, r.width - 8, r.height - 8, 1.0f,
               hovered ? GOLD : withAlpha(BRONZE, 150));
}

} // namespace TQ
