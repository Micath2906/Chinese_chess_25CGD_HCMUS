#include "FantasyUI.h"
#include "AssetManager.h"
#include "Menu.h"
#include "TamQuocTheme.h"
#include <algorithm>
#include <cmath>

FantasyUI& FantasyUI::get() {
    static FantasyUI instance;
    if (!instance.loaded) {
        instance.init();
    }
    return instance;
}

FantasyUI::FantasyUI() {
    rcPanelEbony   = UIAtlas::PanelEbony.toIntRect();
    rcParchment    = UIAtlas::Parchment.toIntRect();
    rcRibbonHeader = UIAtlas::RibbonHeader.toIntRect();
    rcBtnNormal    = UIAtlas::ButtonNormal.toIntRect();
    rcBtnHover     = UIAtlas::ButtonHover.toIntRect();
    rcBtnPressed   = UIAtlas::ButtonPressed.toIntRect();
    rcIconUndo     = UIAtlas::IconUndo.toIntRect();
    rcIconRedo     = UIAtlas::IconRedo.toIntRect();
    rcIconDraw     = UIAtlas::IconDraw.toIntRect();
    rcIconResign   = UIAtlas::IconResign.toIntRect();
    rcIncenseStick = UIAtlas::IncenseStick.toIntRect();
}

bool FantasyUI::init() {
    const sf::Texture& sheet = AssetManager::get().texture(TextureId::ORIENTAL_SHEET);
    if (sheet.getSize().x > 0) {
        texFantasy = sheet;
        texFantasy.setSmooth(false);
        texMasterSpritesheet = texFantasy;
        texMedieval = texFantasy;
        loaded = true;
    }

    rcPanelEbony   = UIAtlas::PanelEbony.toIntRect();
    rcParchment    = UIAtlas::Parchment.toIntRect();
    rcRibbonHeader = UIAtlas::RibbonHeader.toIntRect();
    rcBtnNormal    = UIAtlas::ButtonNormal.toIntRect();
    rcBtnHover     = UIAtlas::ButtonHover.toIntRect();
    rcBtnPressed   = UIAtlas::ButtonPressed.toIntRect();
    rcIconUndo     = UIAtlas::IconUndo.toIntRect();
    rcIconRedo     = UIAtlas::IconRedo.toIntRect();
    rcIconDraw     = UIAtlas::IconDraw.toIntRect();
    rcIconResign   = UIAtlas::IconResign.toIntRect();
    rcIncenseStick = UIAtlas::IncenseStick.toIntRect();

    return loaded;
}

void FantasyUI::draw9Slice(sf::RenderWindow& window,
                           const sf::Texture& texture,
                           const sf::IntRect& srcRect,
                           int inLeft, int inTop, int inRight, int inBottom,
                           const sf::FloatRect& dstRect,
                           const sf::Color& tint) {
    if (dstRect.width <= 0.0f || dstRect.height <= 0.0f) return;

    float minW = static_cast<float>(inLeft + inRight);
    float minH = static_cast<float>(inTop + inBottom);
    float scaleX = (dstRect.width < minW && minW > 0.0f) ? (dstRect.width / minW) : 1.0f;
    float scaleY = (dstRect.height < minH && minH > 0.0f) ? (dstRect.height / minH) : 1.0f;

    float actInL = static_cast<float>(inLeft) * scaleX;
    float actInR = static_cast<float>(inRight) * scaleX;
    float actInT = static_cast<float>(inTop) * scaleY;
    float actInB = static_cast<float>(inBottom) * scaleY;

    float x[4] = {
        dstRect.left,
        dstRect.left + actInL,
        dstRect.left + dstRect.width - actInR,
        dstRect.left + dstRect.width
    };

    float y[4] = {
        dstRect.top,
        dstRect.top + actInT,
        dstRect.top + dstRect.height - actInB,
        dstRect.top + dstRect.height
    };

    float u[4] = {
        static_cast<float>(srcRect.left),
        static_cast<float>(srcRect.left + inLeft),
        static_cast<float>(srcRect.left + srcRect.width - inRight),
        static_cast<float>(srcRect.left + srcRect.width)
    };

    float v[4] = {
        static_cast<float>(srcRect.top),
        static_cast<float>(srcRect.top + inTop),
        static_cast<float>(srcRect.top + srcRect.height - inBottom),
        static_cast<float>(srcRect.top + srcRect.height)
    };

    sf::VertexArray va(sf::Quads, 36);
    int vIdx = 0;

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            float x0 = x[col];
            float x1 = x[col + 1];
            float y0 = y[row];
            float y1 = y[row + 1];

            float u0 = u[col];
            float u1 = u[col + 1];
            float v0 = v[row];
            float v1 = v[row + 1];

            va[vIdx + 0] = sf::Vertex(sf::Vector2f(x0, y0), tint, sf::Vector2f(u0, v0));
            va[vIdx + 1] = sf::Vertex(sf::Vector2f(x1, y0), tint, sf::Vector2f(u1, v0));
            va[vIdx + 2] = sf::Vertex(sf::Vector2f(x1, y1), tint, sf::Vector2f(u1, v1));
            va[vIdx + 3] = sf::Vertex(sf::Vector2f(x0, y1), tint, sf::Vector2f(u0, v1));
            vIdx += 4;
        }
    }

    window.draw(va, &texture);
}

void FantasyUI::drawPanel(sf::RenderWindow& window,
                          const sf::FloatRect& dstRect,
                          OrientalPanelStyle style,
                          const sf::Color& tint) {
    if (dstRect.width <= 0.0f || dstRect.height <= 0.0f) return;
    // Phong cách Tam Quốc: vẽ thủ tục bằng màu phẳng (bộ sprite cũ có gradient).
    switch (style) {
        case OrientalPanelStyle::PARCHMENT_SCROLL:
            TQ::silkPanel(window, dstRect);
            return;
        case OrientalPanelStyle::JADE_INSET:
            TQ::insetSlot(window, dstRect);
            return;
        case OrientalPanelStyle::EBONY_WOOD:
        default: {
            // tint != trắng: nhuộm nhẹ nền theo phe (đỏ / chàm) nhưng vẫn phẳng
            sf::Color fill = TQ::INK;
            if (tint != sf::Color::White) {
                if (tint.r > tint.b + 20) fill = sf::Color(40, 20, 16);
                else if (tint.b > tint.r + 20) fill = sf::Color(20, 24, 34);
            }
            TQ::lacquerPanel(window, dstRect, fill, dstRect.width > 60.0f && dstRect.height > 60.0f);
            return;
        }
    }
}

void FantasyUI::drawButton(sf::RenderWindow& window,
                           const sf::FloatRect& dstRect,
                           const std::string& label,
                           const sf::Font& font,
                           unsigned int charSize,
                           bool isHovered,
                           bool isSelected,
                           bool isEnabled,
                           const sf::Texture* icon,
                           FantasyButtonStyle style) {
    (void)style;
    bool highlighted = (isHovered || isSelected) && isEnabled;
    TQ::flatButton(window, dstRect, TQ::ButtonKind::SECONDARY, highlighted, isEnabled);

    float textOffsetLeft = 0.0f;
    if (icon && icon->getSize().x > 0 && isEnabled) {
        sf::Sprite spIcon(*icon);
        sf::Vector2u isz = icon->getSize();
        float targetH = dstRect.height * 0.52f;
        float sc = targetH / static_cast<float>(isz.y);
        spIcon.setScale(sc, sc);
        float iconW = static_cast<float>(isz.x) * sc;
        float iconH = static_cast<float>(isz.y) * sc;

        spIcon.setPosition(dstRect.left + 12.0f, dstRect.top + (dstRect.height - iconH) / 2.0f);
        spIcon.setColor(highlighted ? TQ::GOLD : TQ::MUTED);
        window.draw(spIcon);
        textOffsetLeft = iconW + 8.0f;
    }

    if (!label.empty()) {
        sf::Text txt;
        txt.setFont(font);
        txt.setString(sf::String::fromUtf8(label.begin(), label.end()));
        txt.setCharacterSize(charSize);
        txt.setStyle(sf::Text::Bold);

        sf::FloatRect tb = txt.getLocalBounds();
        float tx = dstRect.left + textOffsetLeft + (dstRect.width - textOffsetLeft) / 2.0f;
        float ty = dstRect.top + dstRect.height / 2.0f;

        txt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        txt.setPosition(std::round(tx), std::round(ty));

        sf::Text shadow = txt;
        shadow.setPosition(std::round(tx + 1.0f), std::round(ty + 1.0f));
        shadow.setFillColor(sf::Color(0, 0, 0, 170));
        window.draw(shadow);

        txt.setFillColor(TQ::buttonColors(TQ::ButtonKind::SECONDARY, highlighted, isEnabled).text);
        window.draw(txt);
    }
}

void FantasyUI::drawIncenseTimer(sf::RenderWindow& window,
                                const sf::FloatRect& rect,
                                float remainingSeconds,
                                float totalSeconds) {
    if (rect.width <= 0.0f || rect.height <= 0.0f) return;
    if (totalSeconds <= 0.0f) totalSeconds = 1.0f;
    float ratio = std::clamp(remainingSeconds / totalSeconds, 0.0f, 1.0f);

    // 1. Đế cắm nhang / Rãnh đồng đỡ tàn nhang
    sf::RectangleShape tray(sf::Vector2f(rect.width, 6.0f));
    tray.setPosition(rect.left, rect.top + rect.height / 2.0f - 3.0f);
    tray.setFillColor(sf::Color(45, 30, 20));
    tray.setOutlineThickness(1.0f);
    tray.setOutlineColor(sf::Color(140, 100, 50));
    window.draw(tray);

    // 2. Thân que nhang đang cháy dần (ngắn lại theo tỉ lệ ratio)
    float currentLength = rect.width * ratio;
    if (currentLength > 0.0f) {
        sf::RectangleShape incense(sf::Vector2f(currentLength, 4.0f));
        incense.setPosition(rect.left, rect.top + rect.height / 2.0f - 2.0f);
        incense.setFillColor(sf::Color(180, 80, 50)); // Màu bột nhang truyền thống
        window.draw(incense);

        // 3. Đốm than đỏ rực ở đầu ngọn nhang
        static float emberTick = 0.0f;
        emberTick += 0.08f;
        float pulse = 0.85f + 0.15f * std::sin(emberTick);
        sf::CircleShape ember(3.5f * pulse);
        ember.setOrigin(3.5f * pulse, 3.5f * pulse);
        ember.setPosition(rect.left + currentLength, rect.top + rect.height / 2.0f);
        ember.setFillColor(sf::Color(255, 80, 20));
        window.draw(ember);

        // Khói mờ bốc lên
        for (int p = 0; p < 3; ++p) {
            float age = std::fmod(emberTick * 8.0f + p * 15.0f, 30.0f);
            float smokeY = (rect.top + rect.height / 2.0f) - age * 0.45f;
            float smokeX = (rect.left + currentLength) + std::sin(age * 0.18f + p * 1.5f) * (age * 0.2f);
            float alpha = std::clamp(100.0f * (1.0f - age / 30.0f), 0.0f, 100.0f);
            sf::CircleShape puff(1.2f + age * 0.05f);
            puff.setOrigin(puff.getRadius(), puff.getRadius());
            puff.setPosition(smokeX, smokeY);
            puff.setFillColor(sf::Color(200, 200, 200, static_cast<sf::Uint8>(alpha)));
            window.draw(puff);
        }
    }
}

void FantasyUI::drawRibbonTitle(sf::RenderWindow& window,
                                float centerX, float topY, float width, float height,
                                const std::string& title,
                                const sf::Font& font,
                                unsigned int charSize,
                                const sf::Color& textColor,
                                const sf::Color& tint) {
    float left = centerX - width / 2.0f;
    sf::FloatRect dstRect(left, topY, width, height);

    (void)tint;
    TQ::fillRect(window, left + 2.0f, topY + 3.0f, width, height, TQ::SHADOW);
    TQ::bannerStrip(window, dstRect, TQ::CINNABAR, true);

    if (!title.empty()) {
        sf::Text txt;
        txt.setFont(font);
        txt.setString(sf::String::fromUtf8(title.begin(), title.end()));
        txt.setCharacterSize(charSize);
        txt.setStyle(sf::Text::Bold);

        sf::FloatRect tb = txt.getLocalBounds();
        txt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        txt.setPosition(std::round(centerX), std::round(topY + height / 2.0f - 1.0f));

        sf::Text shadow = txt;
        shadow.setPosition(std::round(centerX + 1.0f), std::round(topY + height / 2.0f));
        shadow.setFillColor(sf::Color(0, 0, 0, 170));
        window.draw(shadow);

        txt.setFillColor(textColor);
        window.draw(txt);
    }
}

void FantasyUI::drawFullDimOverlay(sf::RenderWindow& window, const sf::Color& color) {
    sf::View currentView = window.getView();
    sf::Vector2u winSize = window.getSize();
    sf::View pixelView(sf::FloatRect(
        0.0f, 0.0f,
        static_cast<float>(winSize.x),
        static_cast<float>(winSize.y)));
    window.setView(pixelView);

    sf::RectangleShape fullDimOverlay(sf::Vector2f(
        static_cast<float>(winSize.x),
        static_cast<float>(winSize.y)));
    fullDimOverlay.setFillColor(color);
    window.draw(fullDimOverlay);

    window.setView(currentView);
}
