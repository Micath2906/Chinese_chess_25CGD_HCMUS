#pragma once
// Dựng sf::Text chuẩn UTF-8 và ép chữ vừa khung (co cỡ chữ, rồi xuống dòng).
// Dùng cho nhãn nút, tiêu đề, mô tả... để chuyển Việt/Anh không bị tràn khung.
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "Localization.h"

namespace TextFit {

// sf::Text từ chuỗi UTF-8 (không bao giờ đưa std::string thẳng vào sf::Text).
inline sf::Text make(const std::string& utf8, const sf::Font& font, unsigned size,
                     sf::Color color, sf::Uint32 style = sf::Text::Regular) {
    sf::Text t(toUtf8(utf8), font, size);
    t.setFillColor(color);
    t.setStyle(style);
    return t;
}

inline float widthOf(const sf::String& s, const sf::Font& font, unsigned size, sf::Uint32 style) {
    sf::Text t(s, font, size);
    t.setStyle(style);
    return t.getLocalBounds().width;
}

// Ngắt dòng theo khoảng trắng để mỗi dòng không vượt maxW. Từ dài hơn maxW đứng riêng một dòng.
inline sf::String wrapToWidth(const sf::String& s, const sf::Font& font, unsigned size,
                              sf::Uint32 style, float maxW) {
    sf::String out, line, word;
    auto flushWord = [&]() {
        if (word.isEmpty()) return;
        sf::String candidate = line.isEmpty() ? word : line + sf::String(" ") + word;
        if (!line.isEmpty() && widthOf(candidate, font, size, style) > maxW) {
            out += line + sf::String("\n");
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (std::size_t i = 0; i < s.getSize(); ++i) {
        sf::Uint32 c = s[i];
        if (c == ' ' || c == '\t') { flushWord(); }
        else if (c == '\n') { flushWord(); out += line + sf::String("\n"); line.clear(); }
        else { word += c; }
    }
    flushWord();
    out += line;
    return out;
}

inline int lineCount(const sf::String& s) {
    int n = 1;
    for (std::size_t i = 0; i < s.getSize(); ++i) if (s[i] == '\n') ++n;
    return n;
}

// Đặt chuỗi s vào t sao cho vừa khung maxW x maxH. Thứ tự ưu tiên:
//  1) một dòng, co dần từ base xuống ~3/4 base;
//  2) xuống dòng (tối đa maxLines), co dần từ base xuống minSize;
//  3) một dòng ở minSize (chấp nhận tràn nhẹ). Trả về cỡ chữ đã chọn.
inline unsigned fitToBox(sf::Text& t, const sf::String& s, float maxW, float maxH,
                         unsigned base, unsigned minSize = 10, int maxLines = 2) {
    if (minSize > base) minSize = base;
    const sf::Font* font = t.getFont();
    auto fits = [&]() { sf::FloatRect b = t.getLocalBounds(); return b.width <= maxW && b.height <= maxH; };

    const unsigned floorSize = std::max(minSize, base * 3u / 4u);
    for (unsigned size = base; size >= floorSize && size > 0; --size) {
        t.setCharacterSize(size);
        t.setString(s);
        if (fits()) return size;
    }
    if (font && maxLines > 1) {
        for (unsigned size = base; size >= minSize && size > 0; --size) {
            sf::String wrapped = wrapToWidth(s, *font, size, t.getStyle(), maxW);
            if (lineCount(wrapped) > maxLines) continue;
            t.setCharacterSize(size);
            t.setString(wrapped);
            if (fits()) return size;
        }
    }
    t.setCharacterSize(minSize);
    t.setString(s);
    return minSize;
}

// Căn giữa t trong box (làm tròn để chữ pixel không bị nhoè).
inline void centerIn(sf::Text& t, const sf::FloatRect& box) {
    sf::FloatRect b = t.getLocalBounds();
    t.setOrigin(std::round(b.left + b.width / 2.0f), std::round(b.top + b.height / 2.0f));
    t.setPosition(std::round(box.left + box.width / 2.0f), std::round(box.top + box.height / 2.0f));
}

} // namespace TextFit
