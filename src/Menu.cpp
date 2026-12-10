#include "Menu.h"
#include "FantasyUI.h"
#include "AssetManager.h"
#include "TextFit.h"
#include <iostream>
#include <vector>
#include <cmath>
#include <iomanip>
#include <sstream>

sf::Font& getMenuFont(bool tiengViet, bool bold) {
    return const_cast<sf::Font&>(AssetManager::get().getFont(tiengViet, bold));
}

void veNenMenuGiaoDien(sf::RenderWindow& window) {
    auto& assetMgr = AssetManager::get();
    if (assetMgr.texture(TextureId::BACKGROUND_PAVILION).getSize().x > 0) {
        sf::Sprite sp(assetMgr.texture(TextureId::BACKGROUND_PAVILION));
        sf::Vector2f viewSz = window.getView().getSize();
        sf::Vector2u texSz = assetMgr.texture(TextureId::BACKGROUND_PAVILION).getSize();
        float coverScale = std::max(viewSz.x / static_cast<float>(texSz.x),
                                    viewSz.y / static_cast<float>(texSz.y));
        sp.setOrigin(static_cast<float>(texSz.x) / 2.0f, static_cast<float>(texSz.y) / 2.0f);
        sp.setPosition(viewSz.x / 2.0f, viewSz.y / 2.0f);
        sp.setScale(coverScale, coverScale);
        window.draw(sp);
    }
}

void ve4GocLuaChon(sf::RenderWindow& window, sf::Vector2f pos, sf::Vector2f sz, float pad, float scale) {
    // Góc hoa văn 回 bằng đồng thau, màu phẳng (thay cho sprite góc cũ)
    float s = std::max(3.0f, 3.0f * scale);
    TQ::fretCorners(window, pos.x - pad, pos.y - pad, sz.x + 2.0f * pad, sz.y + 2.0f * pad, s, TQ::GOLD);
}

// Button
void Button::canGiuaText() {
    // Luôn đo ở kiểu chữ đậm (kiểu dùng khi vẽ), luôn bắt đầu lại từ cỡ gốc để nhãn
    // ngắn hơn (vd sau khi đổi ngôn ngữ) trở về cỡ chuẩn; nhãn dài thì co rồi xuống dòng.
    text.setStyle(sf::Text::Bold);
    const sf::Vector2f sz = shape.getSize();
    TextFit::fitToBox(text, labelText, sz.x - 14.0f, sz.y - 6.0f, baseCharSize, 10, 2);
    TextFit::centerIn(text, sf::FloatRect(shape.getPosition(), sz));
}

Button::Button(float x, float y, float width, float height,
    const std::string& label, sf::Font& font,
    std::function<void()> onClick)
    : callback(onClick), hovered(false), enabled(true), selected(false), texIcon(nullptr) {

    auto& assetMgr = AssetManager::get();
    texNormal = (assetMgr.texture(TextureId::TB_FRAME_01A).getSize().x > 0) ? &assetMgr.texture(TextureId::TB_FRAME_01A) : nullptr;
    texHover = (assetMgr.texture(TextureId::TB_FRAME_SELECT_01A).getSize().x > 0) ? &assetMgr.texture(TextureId::TB_FRAME_SELECT_01A) : nullptr;

    shape.setSize(sf::Vector2f(width, height));
    shape.setPosition(x, y);

    // Button colors
    colorNormal = sf::Color(55, 30, 15);
    colorHover = sf::Color(185, 25, 20);
    colorPressed = sf::Color(130, 20, 15);
    colorDisabled = sf::Color(130, 120, 110);

    shape.setFillColor(sf::Color(238, 226, 210, 230));
    shape.setOutlineThickness(1.2f);
    shape.setOutlineColor(sf::Color(175, 140, 100, 180));

    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    text.setFont(getMenuFont(tiengViet, true));
    labelText = toUtf8(label);
    text.setString(labelText);
    text.setCharacterSize(baseCharSize);
    text.setStyle(sf::Text::Bold);
    text.setFillColor(colorNormal);

    canGiuaText();
}

void Button::setPosition(float x, float y) {
    if (shape.getPosition().x == x && shape.getPosition().y == y) return;
    shape.setPosition(x, y);
    canGiuaText();
}

void Button::setSize(float w, float h) {
    if (shape.getSize().x == w && shape.getSize().y == h) return;
    shape.setSize(sf::Vector2f(w, h));
    canGiuaText();
}

void Button::setFont(const sf::Font& f) {
    text.setFont(f);
    canGiuaText();
}

void Button::setLabel(const std::string& label) {
    sf::String newStr = toUtf8(label);
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    const sf::Font* f = &getMenuFont(tiengViet, true);
    if (labelText == newStr && text.getFont() == f) return;
    text.setFont(*f);
    labelText = newStr;
    canGiuaText();
}

void Button::setCharacterSize(unsigned int size) {
    if (baseCharSize == size) return;
    baseCharSize = size;
    canGiuaText();
}

void Button::setColors(sf::Color normal, sf::Color hover, sf::Color pressed) {
    if (!kindExplicit) {
        // Suy ra kiểu nút từ màu nền cũ: chỉ màu tối, đậm mới mang nghĩa
        int mx = std::max({ (int)normal.r, (int)normal.g, (int)normal.b });
        if (mx < 140) {
            if (normal.r > normal.b + 20 && normal.r > normal.g + 20) kind = TQ::ButtonKind::DANGER;
            else if (normal.b > normal.r + 25) kind = TQ::ButtonKind::BLUE;
            else kind = TQ::ButtonKind::SECONDARY;
        }
    }
    colorNormal = normal;
    colorHover = hover;
    colorPressed = pressed;
    if (enabled) {
        text.setFillColor(hovered ? colorHover : (selected ? colorPressed : colorNormal));
    }
}

void Button::setIcon(const sf::Texture* icon) {
    texIcon = icon;
    canGiuaText();
}

void Button::update(const sf::Vector2i& mousePos) {
    if (!enabled) {
        text.setFillColor(colorDisabled);
        hovered = false;
        return;
    }
    bool wasHovered = hovered;
    hovered = contains(mousePos);
    if (hovered || selected) {
        text.setFillColor(colorHover);
        text.setStyle(sf::Text::Bold);
    } else {
        text.setFillColor(colorNormal);
        text.setStyle(sf::Text::Bold);
    }
    if (wasHovered != hovered) {
        canGiuaText();
    }
}

void Button::handleClick(const sf::Vector2i& mousePos) {
    if (!enabled) return;
    if (contains(mousePos) && callback) {
        text.setFillColor(colorPressed);
        callback();
    }
}

void Button::draw(sf::RenderWindow& window) {
    bool isHighlighted = (hovered || selected) && enabled;
    sf::Vector2f pos = shape.getPosition();
    sf::Vector2f sz = shape.getSize();
    bool pressed = isHighlighted && sf::Mouse::isButtonPressed(sf::Mouse::Left) && hovered;

    // 1-2. Nút phẳng Tam Quốc (khối màu + viền đồng + góc hoa văn khi chọn)
    TQ::flatButton(window, sf::FloatRect(pos.x, pos.y, sz.x, sz.y), kind, isHighlighted, enabled, pressed);

    // 3. Draw icon if attached
    if (texIcon && texIcon->getSize().x > 0 && enabled) {
        sf::Sprite iconSp(*texIcon);
        sf::Vector2u iSz = texIcon->getSize();
        float targetH = sz.y * 0.52f;
        float iconScale = targetH / static_cast<float>(iSz.y);
        iconSp.setScale(iconScale, iconScale);
        float iconH = static_cast<float>(iSz.y) * iconScale;

        iconSp.setPosition(pos.x + 12.0f, pos.y + (sz.y - iconH) / 2.0f);
        if (isHighlighted) {
            iconSp.setColor(TQ::GOLD);
        } else {
            iconSp.setColor(TQ::MUTED);
        }
        window.draw(iconSp);
    }

    // 4. Draw text with geometric std::round centering
    sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(std::round(bounds.left + bounds.width / 2.0f),
                   std::round(bounds.top + bounds.height / 2.0f));
    text.setPosition(std::round(pos.x + sz.x / 2.0f),
                     std::round(pos.y + sz.y / 2.0f));

    sf::Text drawText = text;
    drawText.setFillColor(TQ::buttonColors(kind, isHighlighted, enabled).text);
    drawText.setStyle(sf::Text::Bold);
    if (pressed) drawText.move(1.0f, 1.0f);

    // Bóng chữ khối phẳng
    sf::Text shadow = drawText;
    shadow.move(1.0f, 1.0f);
    shadow.setFillColor(sf::Color(0, 0, 0, 170));
    window.draw(shadow);
    window.draw(drawText);
}

bool Button::contains(const sf::Vector2i& point) const {
    return shape.getGlobalBounds().contains(static_cast<float>(point.x), static_cast<float>(point.y));
}

// Menu
Menu::Menu()
    : activeSection(MenuSection::NONE),
      pendingSection(MenuSection::PLAY),
      bookProgress(0.0f),
      isBookOpening(false),
      isBookClosing(false),
      isBookClosed(true),
      settingsSubTab(0),
      infoSubTab(0),
      currentSlot(0),
      draggingSlider(-1) {

    font = getMenuFont(true, false);

    title.setFont(font);
    title.setCharacterSize(44);
    title.setFillColor(sf::Color::White);
    title.setStyle(sf::Text::Bold);
    animClock.restart();
}

bool Menu::loadFont(const std::string& fontPath) {
    if (font.loadFromFile(fontPath)) return true;
    return font.loadFromFile(AssetManager::get().resolvePath(fontPath));
}

void Menu::setFont(const sf::Font& f) {
    font = f;
    title.setFont(font);
}

void Menu::setTitle(const std::string& t) {
    title.setString(toUtf8(t));
}

void Menu::themButton(float x, float y, float width, float height,
    const std::string& label, std::function<void()> onClick) {
    buttons.emplace_back(x, y, width, height, label, font, onClick);
}

void Menu::setSection(MenuSection sec) {
    activeSection = sec;
    rightPageIndex = 0;
    capNhatNutTrangPhai();
}

void Menu::triggerOpenAnimation(MenuSection targetSection) {
    pendingSection = targetSection;
    activeSection = targetSection;
    bookProgress = 0.0f;
    isBookOpening = true;
    isBookClosing = false;
    isBookClosed = false;
    animClock.restart();
    currentFocus = MenuFocus::MAIN_MENU;
    rightPageIndex = 0;
    capNhatNutTrangPhai();
}

void Menu::triggerCloseAnimation() {
    isBookClosing = true;
    isBookOpening = false;
    animClock.restart();
}

namespace {
int timNutGanNhatTheoHuong(int curIdx, int dirX, int dirY, const std::vector<Button>& btns) {
    if (btns.empty()) return -1;
    if (curIdx < 0 || curIdx >= static_cast<int>(btns.size())) curIdx = 0;

    sf::Vector2f curPos = btns[curIdx].getPosition();
    sf::Vector2f curSz = btns[curIdx].getSize();
    float curCx = curPos.x + curSz.x / 2.0f;
    float curCy = curPos.y + curSz.y / 2.0f;

    int bestIdx = -1;
    float bestScore = 1e9f;

    for (int i = 0; i < static_cast<int>(btns.size()); ++i) {
        if (i == curIdx) continue;
        if (!btns[i].isEnabled()) continue;

        sf::Vector2f pos = btns[i].getPosition();
        sf::Vector2f sz = btns[i].getSize();
        float cx = pos.x + sz.x / 2.0f;
        float cy = pos.y + sz.y / 2.0f;

        float dx = cx - curCx;
        float dy = cy - curCy;

        if (dirX > 0 && dx > 25.0f) { // Sang phải
            float score = dx + std::abs(dy) * 2.5f;
            if (score < bestScore) { bestScore = score; bestIdx = i; }
        } else if (dirX < 0 && dx < -25.0f) { // Sang trái
            float score = -dx + std::abs(dy) * 2.5f;
            if (score < bestScore) { bestScore = score; bestIdx = i; }
        } else if (dirY > 0 && dy > 18.0f) { // Xuống dưới
            float score = dy + std::abs(dx) * 1.5f;
            if (score < bestScore) { bestScore = score; bestIdx = i; }
        } else if (dirY < 0 && dy < -18.0f) { // Lên trên
            float score = -dy + std::abs(dx) * 1.5f;
            if (score < bestScore) { bestScore = score; bestIdx = i; }
        }
    }
    return bestIdx;
}
} // namespace

void Menu::navigateLeft() {
    keyboardNavActive = true;
    if (isBookClosed || bookProgress <= 0.0f) return;
    if (!isFullyOpen()) return;

    if (currentFocus == MenuFocus::SUB_MENU) {
        int nextIdx = timNutGanNhatTheoHuong(rightPageIndex, -1, 0, rightPageButtons);
        if (nextIdx != -1) {
            rightPageIndex = nextIdx;
        } else {
            // Return to main menu
            currentFocus = MenuFocus::MAIN_MENU;
        }
    }
}

void Menu::navigateRight() {
    keyboardNavActive = true;
    if (isBookClosed || bookProgress <= 0.0f) return;
    if (!isFullyOpen()) return;

    if (currentFocus == MenuFocus::MAIN_MENU) {
        currentFocus = MenuFocus::SUB_MENU;
        if (rightPageIndex < 0 || rightPageIndex >= static_cast<int>(rightPageButtons.size())) {
            rightPageIndex = 0;
        }
    } else {
        int nextIdx = timNutGanNhatTheoHuong(rightPageIndex, 1, 0, rightPageButtons);
        if (nextIdx != -1) {
            rightPageIndex = nextIdx;
        }
    }
}

void Menu::navigateUp() {
    keyboardNavActive = true;
    // Navigate up
    if (isBookClosed || bookProgress <= 0.0f) {
        coverIndex = (coverIndex - 1 + 5) % 5;
        return;
    }
    if (!isFullyOpen()) return;

    if (currentFocus == MenuFocus::MAIN_MENU) {
        int cur = static_cast<int>(activeSection);
        setSection(static_cast<MenuSection>((cur - 1 + 5) % 5));
    } else {
        int nextIdx = timNutGanNhatTheoHuong(rightPageIndex, 0, -1, rightPageButtons);
        if (nextIdx != -1) {
            rightPageIndex = nextIdx;
        }
    }
}

void Menu::navigateDown() {
    keyboardNavActive = true;
    // Navigate down
    if (isBookClosed || bookProgress <= 0.0f) {
        coverIndex = (coverIndex + 1) % 5;
        return;
    }
    if (!isFullyOpen()) return;

    if (currentFocus == MenuFocus::MAIN_MENU) {
        int cur = static_cast<int>(activeSection);
        setSection(static_cast<MenuSection>((cur + 1) % 5));
    } else {
        int nextIdx = timNutGanNhatTheoHuong(rightPageIndex, 0, 1, rightPageButtons);
        if (nextIdx != -1) {
            rightPageIndex = nextIdx;
        }
    }
}

void Menu::activateCurrent() {
    keyboardNavActive = true;
    // Open section
    if (isBookClosed || bookProgress <= 0.0f) {
        triggerOpenAnimation(static_cast<MenuSection>(coverIndex));
        return;
    }
    if (!isFullyOpen()) {
        triggerOpenAnimation(MenuSection::PLAY);
        return;
    }
    if (currentFocus == MenuFocus::MAIN_MENU) {
        currentFocus = MenuFocus::SUB_MENU;
        rightPageIndex = 0;
    } else {
        if (rightPageIndex >= 0 && rightPageIndex < static_cast<int>(rightPageButtons.size())) {
            rightPageButtons[rightPageIndex].triggerClick();
        }
    }
}

void Menu::capNhatNutTrangPhai() {
    rightPageButtons.clear();
    auto& assetMgr = AssetManager::get();
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& f = getMenuFont(tiengViet, true);

    // Symmetrical Right Panel at (625, 148, 360, 540) -> inner (rx = 645, rw = 320)
    const float rx = 645.0f;
    const float rw = 320.0f;

    // Play section
    if (activeSection == MenuSection::PLAY) {
        const float playX = 657.0f;
        const float playW = 296.0f;
        const float playH = 42.0f;
        const float playY = 246.0f;
        const float stepY = 49.0f;

        rightPageButtons.emplace_back(playX, playY, playW, playH,
            Loc::tr(UiText::TWO_PLAYERS_PVP_2), f, [this]() {
            if (onPlayPvp) onPlayPvp();
        });
        rightPageButtons.back().setIcon(&assetMgr.texture(TextureId::TB_ICON_PLAY_01A));
        rightPageButtons.back().setCharacterSize(15);

        rightPageButtons.emplace_back(playX, playY + stepY, playW, playH,
            Loc::tr(UiText::PLAYER_VS_AI), f, [this]() {
            if (onPlayPvai) onPlayPvai();
        });
        rightPageButtons.back().setIcon(&assetMgr.texture(TextureId::TB_ICON_RESTART_01A));
        rightPageButtons.back().setCharacterSize(15);

        rightPageButtons.emplace_back(playX, playY + stepY * 2.0f, playW, playH,
            Loc::tr(UiText::DEMO_MATCH), f, [this]() {
            if (onPlayDemo) onPlayDemo();
        });
        rightPageButtons.back().setIcon(&assetMgr.texture(TextureId::TB_ICON_STAR_01A));
        rightPageButtons.back().setCharacterSize(15);

        rightPageButtons.emplace_back(playX, playY + stepY * 3.0f, playW, playH,
            Loc::tr(UiText::SETTINGS_3), f, [this]() {
            if (onOpenSettings) onOpenSettings();
            else setSection(MenuSection::SETTINGS);
        });
        rightPageButtons.back().setIcon(&assetMgr.texture(TextureId::TB_ICON_GEAR_01A));
        rightPageButtons.back().setCharacterSize(15);
    }
    // Load section
    else if (activeSection == MenuSection::LOAD) {
        for (int i = 0; i < 3; ++i) {
            float slotY = 252.0f + static_cast<float>(i) * 82.0f;
            rightPageButtons.emplace_back(rx, slotY, rw, 72.0f, "", f, [this, i]() {
                currentSlot = i;
                if (onSelectSlot) onSelectSlot(i);
                capNhatNutTrangPhai();
            });
            if (currentSlot == i) {
                rightPageButtons.back().setSelected(true);
            }
        }

        rightPageButtons.emplace_back(rx, 512.0f, 152.0f, 46.0f, Loc::tr(UiText::LOAD_GAME_3), f, [this]() {
            if (onLoadSlot) onLoadSlot(currentSlot);
        });
        rightPageButtons.back().setCharacterSize(15);

        rightPageButtons.emplace_back(rx + 168.0f, 512.0f, 152.0f, 46.0f, Loc::tr(UiText::DELETE), f, [this]() {
            if (onDeleteSlot) onDeleteSlot(currentSlot);
            capNhatNutTrangPhai();
        });
        rightPageButtons.back().setCharacterSize(15);
    }
    // Settings section
    else if (activeSection == MenuSection::SETTINGS) {
        const std::vector<std::string> tabNames = tiengViet
            ? std::vector<std::string>{ "Âm thanh", "Đồ họa", "Trò chơi", "Phím" }
            : std::vector<std::string>{ "Audio", "Graphics", "Game", "Keys" };
        for (int i = 0; i < 4; ++i) {
            float tx = 645.0f + static_cast<float>(i) * 81.0f;
            rightPageButtons.emplace_back(tx, 250.0f, 76.0f, 34.0f, tabNames[i], f, [this, i]() {
                settingsSubTab = i;
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(13);
            if (settingsSubTab == i) {
                rightPageButtons.back().setSelected(true);
            }
        }

        if (settingsSubTab == 0) { // Audio
            rightPageButtons.emplace_back(657.0f, 524.0f, 296.0f, 40.0f,
                Loc::tr(UiText::TEST_CHESS_SOUND), f, [this]() {
                if (onTestSound) onTestSound();
            });
            rightPageButtons.back().setCharacterSize(14);
        } else if (settingsSubTab == 1) { // Graphics
            std::string themeStr = getSettingStatusStr ? getSettingStatusStr(3) : (Loc::tr(UiText::CLASSIC));
            rightPageButtons.emplace_back(657.0f, 312.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::BOARD)) + themeStr, f, [this]() {
                if (onToggleBoardTheme) onToggleBoardTheme();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);

            std::string atmStr = getSettingStatusStr ? getSettingStatusStr(5) : (Loc::tr(UiText::BAMBOO));
            rightPageButtons.emplace_back(657.0f, 370.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::FX)) + atmStr, f, [this]() {
                if (onToggleAtmosphere) onToggleAtmosphere();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);

            std::string winStr = getSettingStatusStr ? getSettingStatusStr(6) : (Loc::tr(UiText::FULL));
            rightPageButtons.emplace_back(657.0f, 428.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::MODE_2)) + winStr, f, [this]() {
                if (onToggleWindowMode) onToggleWindowMode();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);
        } else if (settingsSubTab == 2) { // Gameplay
            std::string langStr = getSettingStatusStr ? getSettingStatusStr(7) : (Loc::tr(UiText::ENGLISH));
            rightPageButtons.emplace_back(657.0f, 312.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::LANG)) + langStr, f, [this]() {
                if (onToggleLang) onToggleLang();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);

            std::string aiStr = getSettingStatusStr ? getSettingStatusStr(8) : (Loc::tr(UiText::T_450MS));
            rightPageButtons.emplace_back(657.0f, 370.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::AI_DELAY)) + aiStr, f, [this]() {
                if (onToggleAiDelay) onToggleAiDelay();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);

            std::string chkStr = getSettingStatusStr ? getSettingStatusStr(9) : (Loc::tr(UiText::ON));
            rightPageButtons.emplace_back(657.0f, 428.0f, 296.0f, 44.0f,
                (Loc::tr(UiText::CHECK_3)) + chkStr, f, [this]() {
                if (onToggleCheckAlarm) onToggleCheckAlarm();
                capNhatNutTrangPhai();
            });
            rightPageButtons.back().setCharacterSize(14);
        } else if (settingsSubTab == 3) { // Controls
            rightPageButtons.emplace_back(657.0f, 508.0f, 142.0f, 40.0f, Loc::tr(UiText::WASD_KEYS), f, [this]() {
                if (onPresetWasd) onPresetWasd();
            });
            rightPageButtons.back().setCharacterSize(13);
            rightPageButtons.emplace_back(811.0f, 508.0f, 142.0f, 40.0f, Loc::tr(UiText::ARROW_KEYS), f, [this]() {
                if (onPresetArrows) onPresetArrows();
            });
            rightPageButtons.back().setCharacterSize(13);
        }

        rightPageButtons.emplace_back(rx, 590.0f, 152.0f, 46.0f, Loc::tr(UiText::APPLY), f, [this]() {
            if (onApplySettings) onApplySettings();
        });
        rightPageButtons.back().setCharacterSize(14);

        rightPageButtons.emplace_back(rx + 168.0f, 590.0f, 152.0f, 46.0f, Loc::tr(UiText::RESTORE), f, [this]() {
            if (onRestoreDefaults) onRestoreDefaults();
            capNhatNutTrangPhai();
        });
        rightPageButtons.back().setCharacterSize(14);
    }
    // Info section
    else if (activeSection == MenuSection::INFO) {
        rightPageButtons.emplace_back(rx, 250.0f, 152.0f, 36.0f, Loc::tr(UiText::OOP_DESIGN), f, [this]() {
            infoSubTab = 0;
            capNhatNutTrangPhai();
        });
        rightPageButtons.back().setCharacterSize(14);
        if (infoSubTab == 0) rightPageButtons.back().setSelected(true);

        rightPageButtons.emplace_back(rx + 168.0f, 250.0f, 152.0f, 36.0f, Loc::tr(UiText::PIECE_RULES), f, [this]() {
            infoSubTab = 1;
            capNhatNutTrangPhai();
        });
        rightPageButtons.back().setCharacterSize(14);
        if (infoSubTab == 1) rightPageButtons.back().setSelected(true);
    }
    // Exit section
    else if (activeSection == MenuSection::EXIT) {
        rightPageButtons.emplace_back(rx, 532.0f, 152.0f, 48.0f, Loc::tr(UiText::EXIT), f, [this]() {
            if (onConfirmExit) onConfirmExit();
        });
        rightPageButtons.back().setCharacterSize(15);

        rightPageButtons.emplace_back(rx + 168.0f, 532.0f, 152.0f, 48.0f, Loc::tr(UiText::STAY), f, [this]() {
            if (onReturnToGame) onReturnToGame();
            else setSection(MenuSection::PLAY);
        });
        rightPageButtons.back().setCharacterSize(15);
    }
}

void Menu::update(const sf::Vector2i& mousePos) {
    bool mouseMoved = (mousePos != mousePosCache);
    mousePosCache = mousePos;

    // Drag slider inside 1200x800 right panel (barX = 657, barW = 170)
    if (draggingSlider != -1 && isFullyOpen() && activeSection == MenuSection::SETTINGS && settingsSubTab == 0) {
        float val = std::clamp((static_cast<float>(mousePos.x) - 657.0f) / 170.0f * 100.0f, 0.0f, 100.0f);
        if (draggingSlider == 0 && onSetMasterVolume) onSetMasterVolume(val);
        else if (draggingSlider == 1 && onSetBgmVolume) onSetBgmVolume(val);
        else if (draggingSlider == 2 && onSetSfxVolume) onSetSfxVolume(val);
    }

    if (laMenuChinh) {
        float dt = animClock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        if (isBookOpening) {
            bookProgress += dt * 3.2f; // Smooth twin-panel unfold animation
            if (bookProgress >= 1.0f) {
                bookProgress = 1.0f;
                isBookOpening = false;
                isBookClosed = false;
            }
        } else if (isBookClosing) {
            bookProgress -= dt * 3.2f; // Smooth twin-panel collapse animation
            if (bookProgress <= 0.0f) {
                bookProgress = 0.0f;
                isBookClosing = false;
                isBookClosed = true;
            }
        }
    }

    if (!laMenuChinh) {
        for (auto& button : buttons) button.update(mousePos);
        return;
    }

    // Update centered panel buttons
    if (isBookClosed) {
        for (size_t i = 0; i < buttons.size() && i < 5; ++i) {
            buttons[i].update(mousePos);
            if (buttons[i].isHovered()) {
                coverIndex = static_cast<int>(i);
                keyboardNavActive = false;
            }
            buttons[i].setSelected(keyboardNavActive && static_cast<int>(i) == coverIndex);
        }
    }
    // Update twin open panels
    else if (bookProgress >= 0.7f) {
        for (size_t i = 0; i < buttons.size() && i < 5; ++i) {
            buttons[i].update(mousePos);
            if (buttons[i].isHovered()) {
                currentFocus = MenuFocus::MAIN_MENU;
                keyboardNavActive = false;
            }
            bool isActiveSec = (static_cast<int>(activeSection) == static_cast<int>(i));
            buttons[i].setSelected(isActiveSec && (currentFocus == MenuFocus::MAIN_MENU || keyboardNavActive));
        }

        int hoveredSubIdx = -1;
        for (size_t i = 0; i < rightPageButtons.size(); ++i) {
            rightPageButtons[i].update(mousePos);
            if (rightPageButtons[i].isHovered()) {
                hoveredSubIdx = static_cast<int>(i);
            }
        }

        if (hoveredSubIdx != -1) {
            currentFocus = MenuFocus::SUB_MENU;
            rightPageIndex = hoveredSubIdx;
            keyboardNavActive = false;
        } else if (mouseMoved) {
            keyboardNavActive = false;
        }

        for (size_t i = 0; i < rightPageButtons.size(); ++i) {
            bool isTabSelected =
                (activeSection == MenuSection::SETTINGS && static_cast<int>(i) == settingsSubTab) ||
                (activeSection == MenuSection::INFO && static_cast<int>(i) == infoSubTab) ||
                (activeSection == MenuSection::LOAD && static_cast<int>(i) == currentSlot);
            bool isKbd = (keyboardNavActive && currentFocus == MenuFocus::SUB_MENU && static_cast<int>(i) == rightPageIndex);
            rightPageButtons[i].setSelected(isTabSelected || isKbd);
        }
    }
}

void Menu::handleMouseDown(const sf::Vector2i& mousePos) {
    if (!isFullyOpen()) return;
    if (activeSection == MenuSection::SETTINGS && settingsSubTab == 0) {
        for (int i = 0; i < 3; ++i) {
            float rowY = 308.0f + static_cast<float>(i) * 54.0f;
            if (mousePos.x >= 650 && mousePos.x <= 835 &&
                mousePos.y >= static_cast<int>(rowY + 18.0f) &&
                mousePos.y <= static_cast<int>(rowY + 44.0f)) {
                draggingSlider = i;
                float val = std::clamp((static_cast<float>(mousePos.x) - 657.0f) / 170.0f * 100.0f, 0.0f, 100.0f);
                if (i == 0 && onSetMasterVolume) onSetMasterVolume(val);
                else if (i == 1 && onSetBgmVolume) onSetBgmVolume(val);
                else if (i == 2 && onSetSfxVolume) onSetSfxVolume(val);
                return;
            }
        }
    }
}

void Menu::handleMouseUp(const sf::Vector2i& /*mousePos*/) {
    draggingSlider = -1;
}

void Menu::handleClick(const sf::Vector2i& mousePos) {
    keyboardNavActive = false;
    if (laMenuChinh) {
        if (isBookOpening) {
            bookProgress = 1.0f;
            isBookOpening = false;
            isBookClosed = false;
            return;
        }
        if (isBookClosing) {
            bookProgress = 0.0f;
            isBookClosing = false;
            isBookClosed = true;
            return;
        }

        // Single centered panel click (420, 148, 360, 540)
        if (isBookClosed) {
            for (size_t i = 0; i < buttons.size() && i < 5; ++i) {
                if (buttons[i].contains(mousePos)) {
                    triggerOpenAnimation(static_cast<MenuSection>(i));
                    return;
                }
            }

            sf::FloatRect closedRect(420.0f, 148.0f, 360.0f, 540.0f);
            if (closedRect.contains(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y))) {
                triggerOpenAnimation(MenuSection::PLAY);
                return;
            }
            return;
        }

        // Twin panels open: collapse/back button top-left of left panel (215, 148, 360, 540)
        sf::FloatRect backBtnRect(231.0f, 164.0f, 32.0f, 32.0f);
        if (backBtnRect.contains(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y))) {
            if (onReturnToGame) {
                onReturnToGame();
                return;
            }
            triggerCloseAnimation();
            return;
        }

        // Left panel menu buttons
        for (size_t i = 0; i < buttons.size() && i < 5; ++i) {
            if (buttons[i].contains(mousePos)) {
                currentFocus = MenuFocus::MAIN_MENU;
                setSection(static_cast<MenuSection>(i));
                return;
            }
        }

        // Audio controls inside right panel
        if (activeSection == MenuSection::SETTINGS && settingsSubTab == 0) {
            currentFocus = MenuFocus::SUB_MENU;
            for (int i = 0; i < 3; ++i) {
                float rowY = 308.0f + static_cast<float>(i) * 54.0f;
                if (sf::FloatRect(890.0f, rowY - 2.0f, 56.0f, 30.0f).contains(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y))) {
                    if (i == 0 && onToggleMasterSound) onToggleMasterSound();
                    else if (i == 1 && onToggleBgm) onToggleBgm();
                    else if (i == 2 && onToggleSfx) onToggleSfx();
                    return;
                }
                if (sf::FloatRect(655.0f, rowY + 18.0f, 180.0f, 26.0f).contains(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y))) {
                    float val = std::clamp((static_cast<float>(mousePos.x) - 657.0f) / 170.0f * 100.0f, 0.0f, 100.0f);
                    if (i == 0 && onSetMasterVolume) onSetMasterVolume(val);
                    else if (i == 1 && onSetBgmVolume) onSetBgmVolume(val);
                    else if (i == 2 && onSetSfxVolume) onSetSfxVolume(val);
                    return;
                }
            }
            if (sf::FloatRect(890.0f, 474.0f, 56.0f, 30.0f).contains(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y))) {
                if (onToggleCheckAlarm) onToggleCheckAlarm();
                return;
            }
        }

        // Right panel buttons
        for (size_t i = 0; i < rightPageButtons.size(); ++i) {
            if (rightPageButtons[i].contains(mousePos)) {
                currentFocus = MenuFocus::SUB_MENU;
                rightPageIndex = static_cast<int>(i);
                rightPageButtons[i].handleClick(mousePos);
                break;
            }
        }
        return;
    }

    for (auto& button : buttons) {
        button.handleClick(mousePos);
    }
}

void Menu::draw(sf::RenderWindow& window, bool tiengViet) {
    auto& assetMgr = AssetManager::get();
    sf::Font& f = getMenuFont(tiengViet, true);
    sf::Font& fBold = f;
    auto& fui = FantasyUI::get();

    if (!laMenuChinh) {
        for (auto& button : buttons) {
            button.draw(window);
        }
        return;
    }

    // Dusk atmospheric vignette covering 100% of physical window pixels
    fui.drawFullDimOverlay(window, sf::Color(10, 8, 14, 48));

    // 1. Hanging Oriental Signboard Header: X = 370, Y = 46, W = 460, H = 64
    const float titleX = 370.0f;
    const float titleY = 46.0f;
    const float titleW = 460.0f;
    const float titleH = 64.0f;

    // Brass hanging chains suspending signboard from top beam
    const sf::Color brassChainCol(175, 138, 62, 225);
    const sf::Color chainShadowCol(20, 12, 6, 180);
    for (float cxChain : { 416.0f, 784.0f }) {
        sf::RectangleShape chainShadow(sf::Vector2f(4.0f, titleY + 4.0f));
        chainShadow.setPosition(cxChain - 1.0f, 0.0f);
        chainShadow.setFillColor(chainShadowCol);
        window.draw(chainShadow);

        sf::RectangleShape chain(sf::Vector2f(2.5f, titleY + 4.0f));
        chain.setPosition(cxChain, 0.0f);
        chain.setFillColor(brassChainCol);
        window.draw(chain);

        sf::CircleShape stud(4.0f);
        stud.setOrigin(4.0f, 4.0f);
        stud.setPosition(cxChain + 1.25f, titleY + 6.0f);
        stud.setFillColor(sf::Color(225, 185, 95));
        window.draw(stud);
    }

    // Signboard shadow + frame
    sf::RectangleShape signShadow(sf::Vector2f(titleW, titleH));
    signShadow.setPosition(titleX + 6.0f, titleY + 6.0f);
    signShadow.setFillColor(sf::Color(0, 0, 0, 115));
    window.draw(signShadow);

    if (fui.isLoaded()) {
        fui.drawPanel(window, sf::FloatRect(titleX, titleY, titleW, titleH), OrientalPanelStyle::EBONY_WOOD);
    } else {
        sf::RectangleShape tPlate(sf::Vector2f(titleW, titleH));
        tPlate.setPosition(titleX, titleY);
        tPlate.setFillColor(sf::Color(28, 20, 14, 240));
        tPlate.setOutlineThickness(2.0f);
        tPlate.setOutlineColor(sf::Color(201, 154, 62));
        window.draw(tPlate);
    }

    // Signboard centered gold calligraphy title
    std::string mainTitleStr = Loc::tr(UiText::CHINESE_CHESS);
    sf::Text gameTitleShadow;
    gameTitleShadow.setFont(fBold);
    gameTitleShadow.setString(toUtf8(mainTitleStr));
    gameTitleShadow.setCharacterSize(32);
    gameTitleShadow.setStyle(sf::Text::Bold);
    gameTitleShadow.setFillColor(sf::Color(12, 6, 4, 230));
    sf::FloatRect gtsb = gameTitleShadow.getLocalBounds();
    gameTitleShadow.setOrigin(std::round(gtsb.left + gtsb.width / 2.0f), std::round(gtsb.top + gtsb.height / 2.0f));
    gameTitleShadow.setPosition(std::round(titleX + titleW / 2.0f + 1.5f), std::round(titleY + titleH / 2.0f + 1.5f));
    window.draw(gameTitleShadow);

    sf::Text gameTitle;
    gameTitle.setFont(fBold);
    gameTitle.setString(toUtf8(mainTitleStr));
    gameTitle.setCharacterSize(32);
    gameTitle.setStyle(sf::Text::Bold);
    gameTitle.setFillColor(sf::Color(255, 222, 105));
    sf::FloatRect gtb = gameTitle.getLocalBounds();
    gameTitle.setOrigin(std::round(gtb.left + gtb.width / 2.0f), std::round(gtb.top + gtb.height / 2.0f));
    gameTitle.setPosition(std::round(titleX + titleW / 2.0f), std::round(titleY + titleH / 2.0f));
    window.draw(gameTitle);

    // Subtle dynasty subtitle below signboard (above Y=148 panels)
    std::string subTitleStr = Loc::tr(UiText::ANCIENT_XIANGQI_SCROLL_PAVILION);
    sf::Text gameSubShadow;
    gameSubShadow.setFont(f);
    gameSubShadow.setString(toUtf8(subTitleStr));
    gameSubShadow.setCharacterSize(13);
    gameSubShadow.setStyle(sf::Text::Bold);
    gameSubShadow.setFillColor(sf::Color(10, 6, 4, 230));
    sf::FloatRect gssb = gameSubShadow.getLocalBounds();
    gameSubShadow.setOrigin(std::round(gssb.left + gssb.width / 2.0f), std::round(gssb.top + gssb.height / 2.0f));
    gameSubShadow.setPosition(601.0f, 124.0f);
    window.draw(gameSubShadow);

    sf::Text gameSub = gameSubShadow;
    gameSub.setFillColor(sf::Color(242, 214, 155));
    gameSub.setPosition(600.0f, 123.0f);
    window.draw(gameSub);

    const float panelY = 148.0f;
    const float panelW = 360.0f;
    const float panelH = 540.0f;
    const float btnW = 296.0f;
    const float btnH = 48.0f;
    const float startBtnY = 256.0f;
    const float btnSpacing = 62.0f;

    const std::vector<std::string> mainBtnLabels = {
        Loc::tr(UiText::PLAY),
        Loc::tr(UiText::LOAD_GAME),
        Loc::tr(UiText::SETTINGS_4),
        Loc::tr(UiText::INFO_RULES),
        Loc::tr(UiText::EXIT_2)
    };

    auto drawEbonyOrFallback = [&](sf::FloatRect rect, OrientalPanelStyle style) {
        if (fui.isLoaded() || style == OrientalPanelStyle::PARCHMENT_SCROLL) {
            fui.drawPanel(window, rect, style);
        } else {
            sf::RectangleShape fallback(sf::Vector2f(rect.width, rect.height));
            fallback.setPosition(rect.left, rect.top);
            fallback.setFillColor(sf::Color(28, 20, 14, 242));
            fallback.setOutlineThickness(2.0f);
            fallback.setOutlineColor(sf::Color(201, 154, 62));
            window.draw(fallback);
        }
    };

    auto drawParchmentHeader = [&](const std::string& headerStr, float x, float y, unsigned int size, bool centered) {
        sf::Text txt;
        txt.setFont(fBold);
        txt.setString(toUtf8(headerStr));
        txt.setCharacterSize(size);
        txt.setStyle(sf::Text::Bold);
        if (centered) {
            sf::FloatRect tb = txt.getLocalBounds();
            txt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        }

        sf::Text shadow = txt;
        shadow.setPosition(std::round(x + 1.0f), std::round(y + 1.0f));
        shadow.setFillColor(sf::Color(0, 0, 0, 100));
        window.draw(shadow);

        txt.setPosition(std::round(x), std::round(y));
        txt.setFillColor(sf::Color(175, 25, 20));
        window.draw(txt);
    };

    auto drawLeftPanelContents = [&](float px, bool activeState) {
        if (fui.isLoaded()) {
            fui.drawRibbonTitle(window, px + panelW / 2.0f + (activeState ? 6.0f : 0.0f), panelY + 28.0f,
                                activeState ? 240.0f : 260.0f, 46.0f,
                                Loc::tr(UiText::MAIN_MENU),
                                fBold, 18, sf::Color(255, 235, 140), sf::Color(190, 50, 35));
        } else {
            sf::Text hdr;
            hdr.setFont(fBold);
            hdr.setString(toUtf8(Loc::tr(UiText::MAIN_MENU)));
            hdr.setCharacterSize(18);
            hdr.setStyle(sf::Text::Bold);
            hdr.setFillColor(sf::Color(255, 222, 120));
            sf::FloatRect hb = hdr.getLocalBounds();
            hdr.setOrigin(std::round(hb.left + hb.width / 2.0f), std::round(hb.top + hb.height / 2.0f));
            hdr.setPosition(std::round(px + panelW / 2.0f), panelY + 50.0f);
            window.draw(hdr);
        }

        sf::RectangleShape sepTop(sf::Vector2f(300.0f, 1.5f));
        sepTop.setPosition(px + 30.0f, panelY + 92.0f);
        sepTop.setFillColor(sf::Color(190, 150, 75, 160));
        window.draw(sepTop);

        float btnX = px + (panelW - btnW) / 2.0f;
        for (size_t i = 0; i < buttons.size() && i < 5; ++i) {
            buttons[i].setSize(btnW, btnH);
            buttons[i].setPosition(btnX, startBtnY + static_cast<float>(i) * btnSpacing);
            buttons[i].setLabel(mainBtnLabels[i]);
            buttons[i].setCharacterSize(18);
            if (!activeState) {
                buttons[i].setSelected(keyboardNavActive && static_cast<int>(i) == coverIndex);
            } else {
                bool isActiveSec = (static_cast<int>(activeSection) == static_cast<int>(i));
                buttons[i].setSelected(isActiveSec && (currentFocus == MenuFocus::MAIN_MENU || keyboardNavActive));
            }
            buttons[i].draw(window);
        }

        sf::RectangleShape sepBot(sf::Vector2f(300.0f, 1.5f));
        sepBot.setPosition(px + 30.0f, 576.0f);
        sepBot.setFillColor(sf::Color(190, 150, 75, 140));
        window.draw(sepBot);

        sf::Text hintTxt;
        hintTxt.setFont(fBold);
        hintTxt.setString(toUtf8(activeState
            ? (Loc::tr(UiText::A_D_SWITCH_PANEL))
            : (Loc::tr(UiText::ENTER_UNFOLD_MENU))));
        hintTxt.setCharacterSize(15);
        hintTxt.setStyle(sf::Text::Bold);
        hintTxt.setFillColor(sf::Color(245, 215, 160));
        sf::FloatRect htb = hintTxt.getLocalBounds();
        hintTxt.setOrigin(std::round(htb.left + htb.width / 2.0f), std::round(htb.top + htb.height / 2.0f));
        hintTxt.setPosition(std::round(px + panelW / 2.0f), 608.0f);
        window.draw(hintTxt);
    };

    // 2. Closed State: Single Vertical Panel Centered (X = 420, Y = 148, W = 360, H = 540)
    if (isBookClosed && bookProgress <= 0.0f) {
        const float centerX = 420.0f;

        sf::RectangleShape shadow(sf::Vector2f(panelW, panelH));
        shadow.setPosition(centerX + 8.0f, panelY + 8.0f);
        shadow.setFillColor(sf::Color(0, 0, 0, 110));
        window.draw(shadow);

        drawEbonyOrFallback(sf::FloatRect(centerX, panelY, panelW, panelH), OrientalPanelStyle::EBONY_WOOD);
        drawLeftPanelContents(centerX, false);
    }
    // 3. Animating Twin Panels Unfold / Collapse (420 -> 215 & 625)
    else if (isBookOpening || isBookClosing || bookProgress < 0.7f) {
        float t = 1.0f - std::pow(1.0f - std::clamp(bookProgress, 0.0f, 1.0f), 3.0f);
        float leftX = 420.0f - 205.0f * t;
        float rightX = 420.0f + 205.0f * t;

        // Right panel unfolds symmetrically from behind
        sf::RectangleShape shadowR(sf::Vector2f(panelW, panelH));
        shadowR.setPosition(rightX + 8.0f, panelY + 8.0f);
        shadowR.setFillColor(sf::Color(0, 0, 0, 105));
        window.draw(shadowR);
        drawEbonyOrFallback(sf::FloatRect(rightX, panelY, panelW, panelH), OrientalPanelStyle::EBONY_WOOD);

        // Left panel slides to X = 215
        sf::RectangleShape shadowL(sf::Vector2f(panelW, panelH));
        shadowL.setPosition(leftX + 8.0f, panelY + 8.0f);
        shadowL.setFillColor(sf::Color(0, 0, 0, 110));
        window.draw(shadowL);
        drawEbonyOrFallback(sf::FloatRect(leftX, panelY, panelW, panelH), OrientalPanelStyle::EBONY_WOOD);
        drawLeftPanelContents(leftX, false);
    }
    // 4. Expanded Symmetrical Twin Panels:
    //    Left  = (215, 148, 360, 540)
    //    Right = (625, 148, 360, 540)
    else {
        const float leftX = 215.0f;
        const float rightX = 625.0f;

        // Shadows
        sf::RectangleShape shadowL(sf::Vector2f(panelW, panelH));
        shadowL.setPosition(leftX + 8.0f, panelY + 8.0f);
        shadowL.setFillColor(sf::Color(0, 0, 0, 110));
        window.draw(shadowL);

        sf::RectangleShape shadowR(sf::Vector2f(panelW, panelH));
        shadowR.setPosition(rightX + 8.0f, panelY + 8.0f);
        shadowR.setFillColor(sf::Color(0, 0, 0, 110));
        window.draw(shadowR);

        // Twin ornate ebony wood panels
        drawEbonyOrFallback(sf::FloatRect(leftX, panelY, panelW, panelH), OrientalPanelStyle::EBONY_WOOD);
        drawEbonyOrFallback(sf::FloatRect(rightX, panelY, panelW, panelH), OrientalPanelStyle::EBONY_WOOD);

        // Left Panel Back/Collapse icon at (231, 164, 32, 32)
        sf::FloatRect backBtnRect(231.0f, 164.0f, 32.0f, 32.0f);
        bool hoverBack = backBtnRect.contains(static_cast<float>(mousePosCache.x), static_cast<float>(mousePosCache.y));
        sf::RectangleShape backBox(sf::Vector2f(32.0f, 32.0f));
        backBox.setPosition(231.0f, 164.0f);
        backBox.setFillColor(hoverBack ? sf::Color(70, 46, 26, 240) : sf::Color(38, 25, 16, 220));
        backBox.setOutlineThickness(1.5f);
        backBox.setOutlineColor(hoverBack ? sf::Color(255, 215, 100) : sf::Color(180, 140, 65));
        window.draw(backBox);

        if (assetMgr.texture(TextureId::TB_ICON_ARROW_01A).getSize().x > 0) {
            sf::Sprite spArrow(assetMgr.texture(TextureId::TB_ICON_ARROW_01A));
            sf::Vector2u asz = assetMgr.texture(TextureId::TB_ICON_ARROW_01A).getSize();
            spArrow.setOrigin(asz.x / 2.0f, asz.y / 2.0f);
            spArrow.setPosition(247.0f, 180.0f);
            spArrow.setScale(-1.3f, 1.3f);
            spArrow.setColor(hoverBack ? sf::Color(255, 225, 110) : sf::Color(225, 190, 130));
            window.draw(spArrow);
        } else {
            sf::Text backGlyph;
            backGlyph.setFont(fBold);
            backGlyph.setString(toUtf8("<"));
            backGlyph.setCharacterSize(18);
            backGlyph.setFillColor(hoverBack ? sf::Color(255, 225, 110) : sf::Color(225, 190, 130));
            sf::FloatRect bgb = backGlyph.getLocalBounds();
            backGlyph.setOrigin(std::round(bgb.left + bgb.width / 2.0f), std::round(bgb.top + bgb.height / 2.0f));
            backGlyph.setPosition(247.0f, 180.0f);
            window.draw(backGlyph);
        }

        if (hoverBack) {
            sf::RectangleShape tipBg(sf::Vector2f(130.0f, 26.0f));
            tipBg.setPosition(220.0f, 126.0f);
            tipBg.setFillColor(sf::Color(22, 15, 10, 235));
            tipBg.setOutlineThickness(1.0f);
            tipBg.setOutlineColor(sf::Color(210, 170, 75));
            window.draw(tipBg);

            sf::Text tipTxt;
            tipTxt.setFont(fBold);
            tipTxt.setString(toUtf8(Loc::tr(UiText::BACK_ESC)));
            tipTxt.setCharacterSize(13);
            tipTxt.setFillColor(sf::Color(255, 228, 125));
            sf::FloatRect ttb = tipTxt.getLocalBounds();
            tipTxt.setOrigin(std::round(ttb.left + ttb.width / 2.0f), std::round(ttb.top + ttb.height / 2.0f));
            tipTxt.setPosition(285.0f, 139.0f);
            window.draw(tipTxt);
        }

        // Render Left Panel buttons
        drawLeftPanelContents(leftX, true);

        // Right Panel Title Ribbon
        std::string rightTitleStr;
        if (activeSection == MenuSection::PLAY) rightTitleStr = Loc::tr(UiText::GAME_MODES);
        else if (activeSection == MenuSection::LOAD) rightTitleStr = Loc::tr(UiText::SAVED_GAMES);
        else if (activeSection == MenuSection::SETTINGS) rightTitleStr = Loc::tr(UiText::SETTINGS_4);
        else if (activeSection == MenuSection::INFO) rightTitleStr = Loc::tr(UiText::INFO_RULES);
        else if (activeSection == MenuSection::EXIT) rightTitleStr = Loc::tr(UiText::EXIT_GAME);

        if (fui.isLoaded()) {
            fui.drawRibbonTitle(window, rightX + panelW / 2.0f, panelY + 28.0f, 260.0f, 46.0f,
                                rightTitleStr, fBold, 18, sf::Color(255, 235, 140), sf::Color(190, 50, 35));
        } else {
            sf::Text rTitle;
            rTitle.setFont(fBold);
            rTitle.setString(toUtf8(rightTitleStr));
            rTitle.setCharacterSize(18);
            rTitle.setStyle(sf::Text::Bold);
            rTitle.setFillColor(sf::Color(255, 235, 10));
            sf::FloatRect rtb = rTitle.getLocalBounds();
            rTitle.setOrigin(std::round(rtb.left + rtb.width / 2.0f), std::round(rtb.top + rtb.height / 2.0f));
            rTitle.setPosition(std::round(rightX + panelW / 2.0f), panelY + 50.0f);
            window.draw(rTitle);
        }

        const float rx = 645.0f;
        const float rw = 320.0f;
        const float rightCenterX = rightX + panelW / 2.0f; // 805.0f

        if (activeSection == MenuSection::PLAY) {
            sf::RectangleShape sepR(sf::Vector2f(300.0f, 1.5f));
            sepR.setPosition(rightX + 30.0f, panelY + 92.0f);
            sepR.setFillColor(sf::Color(190, 150, 75, 160));
            window.draw(sepR);

            for (auto& btn : rightPageButtons) {
                btn.draw(window);
            }

            // Mode preview card below the 4 buttons (eliminates dead space)
            drawEbonyOrFallback(sf::FloatRect(645.0f, 446.0f, 320.0f, 218.0f), OrientalPanelStyle::PARCHMENT_SCROLL);

            int previewMode = 0;
            for (size_t i = 0; i < rightPageButtons.size() && i < 4; ++i) {
                if (rightPageButtons[i].isHovered() || (keyboardNavActive && currentFocus == MenuFocus::SUB_MENU && static_cast<int>(i) == rightPageIndex)) {
                    previewMode = static_cast<int>(i);
                    break;
                }
            }

            std::string mHead, mDesc;
            if (previewMode == 0) {
                mHead = Loc::tr(UiText::TWO_PLAYERS_PVP_3);
                mDesc = Loc::tr(UiText::CHALLENGE_A_FRIEND_LOCALLY_ON_RED_AND);
            } else if (previewMode == 1) {
                mHead = Loc::tr(UiText::PLAYER_VS_AI_2);
                mDesc = Loc::tr(UiText::BATTLE_OUR_MINIMAX_ENGINE_CHOOSE_YOUR);
            } else if (previewMode == 2) {
                mHead = Loc::tr(UiText::DEMO_MATCH_2);
                mDesc = Loc::tr(UiText::WATCH_TWO_AI_ENGINES_PLAY_AUTONOMOUSLY);
            } else {
                mHead = Loc::tr(UiText::GAME_SETTINGS);
                mDesc = Loc::tr(UiText::CONFIGURE_SOUND_BGM_VOLUME_BOARD_THEME);
            }

            drawParchmentHeader(mHead, rightCenterX, 474.0f, 20, true);

            sf::RectangleShape pLine(sf::Vector2f(270.0f, 2.0f));
            pLine.setPosition(rightCenterX - 135.0f, 498.0f);
            pLine.setFillColor(sf::Color(45, 25, 15, 160));
            window.draw(pLine);

            sf::Text mdTxt;
            mdTxt.setFont(fBold);
            mdTxt.setString(toUtf8(mDesc));
            mdTxt.setCharacterSize(15);
            mdTxt.setStyle(sf::Text::Bold);
            mdTxt.setFillColor(sf::Color(35, 18, 10));
            mdTxt.setLineSpacing(1.2f);
            sf::FloatRect mdb = mdTxt.getLocalBounds();
            mdTxt.setOrigin(std::round(mdb.left + mdb.width / 2.0f), std::round(mdb.top + mdb.height / 2.0f));
            mdTxt.setPosition(rightCenterX, 564.0f);
            window.draw(mdTxt);
        }
        else if (activeSection == MenuSection::LOAD) {
            // Draw Jade card buttons first, then overlay bright gold/ivory slot text
            for (auto& btn : rightPageButtons) {
                btn.draw(window);
            }

            float centerX = std::round(rx + rw / 2.0f);

            for (int i = 0; i < 3; ++i) {
                float slotY = 252.0f + static_cast<float>(i) * 82.0f;
                std::string headerStr = (Loc::tr(UiText::SAVE_SLOT)) + std::to_string(i + 1);
                std::string descStr = getSlotInfoStr ? getSlotInfoStr(i, 0) : (Loc::tr(UiText::EMPTY_SLOT));
                std::string subStr = getSlotInfoStr ? getSlotInfoStr(i, 1) : "";
                bool hasSub = !subStr.empty();

                sf::Text sHeader;
                sHeader.setFont(fBold);
                sHeader.setString(toUtf8(headerStr));
                sHeader.setCharacterSize(16);
                sHeader.setStyle(sf::Text::Bold);
                sHeader.setFillColor(currentSlot == i ? sf::Color(255, 225, 105) : sf::Color(235, 200, 125));
                sf::FloatRect hb = sHeader.getLocalBounds();
                sHeader.setOrigin(std::round(hb.left + hb.width / 2.0f), std::round(hb.top + hb.height / 2.0f));
                sHeader.setPosition(centerX, std::round(slotY + (hasSub ? 17.0f : 23.0f)));
                window.draw(sHeader);

                sf::Text sDesc;
                sDesc.setFont(fBold);
                sDesc.setString(toUtf8(descStr));
                sDesc.setCharacterSize(15);
                sDesc.setStyle(sf::Text::Bold);
                sDesc.setFillColor(sf::Color(235, 200, 110)); 
                sf::FloatRect db = sDesc.getLocalBounds();
                sDesc.setOrigin(std::round(db.left + db.width / 2.0f), std::round(db.top + db.height / 2.0f));
                sDesc.setPosition(centerX, std::round(slotY + (hasSub ? 38.0f : 48.0f)));
                window.draw(sDesc);

                if (hasSub) {
                    sf::Text sSub;
                    sSub.setFont(fBold);
                    sSub.setString(toUtf8(subStr));
                    sSub.setCharacterSize(14);
                    sSub.setStyle(sf::Text::Bold);
                    sSub.setFillColor(sf::Color(205, 225, 205));
                    sf::FloatRect sb = sSub.getLocalBounds();
                    sSub.setOrigin(std::round(sb.left + sb.width / 2.0f), std::round(sb.top + sb.height / 2.0f));
                    sSub.setPosition(centerX, std::round(slotY + 57.0f));
                    window.draw(sSub);
                }
            }

            sf::Text lHint;
            lHint.setFont(fBold);
            lHint.setString(toUtf8(Loc::tr(UiText::PICK_A_SLOT_THEN_CLICK_LOAD)));
            lHint.setCharacterSize(14);
            lHint.setStyle(sf::Text::Bold);
            lHint.setFillColor(sf::Color(235, 210, 160));
            sf::FloatRect lhb = lHint.getLocalBounds();
            lHint.setOrigin(std::round(lhb.left + lhb.width / 2.0f), std::round(lhb.top + lhb.height / 2.0f));
            lHint.setPosition(rightCenterX, 592.0f);
            window.draw(lHint);
        }
        else if (activeSection == MenuSection::SETTINGS) {
            // Aged Xuan Parchment inset for active settings tab content
            drawEbonyOrFallback(sf::FloatRect(645.0f, 294.0f, 320.0f, 282.0f), OrientalPanelStyle::PARCHMENT_SCROLL);

            if (settingsSubTab == 0) { // Audio
                const std::vector<std::string> audioLabels = {
                    Loc::tr(UiText::MASTER_VOL),
                    Loc::tr(UiText::MUSIC_BGM),
                    Loc::tr(UiText::SOUND_FX)
                };

                float curVols[3] = {
                    getMasterVolume ? getMasterVolume() : 80.0f,
                    getBgmVolume ? getBgmVolume() : 50.0f,
                    getSfxVolume ? getSfxVolume() : 80.0f
                };

                bool curToggles[3] = {
                    (getMasterBat ? getMasterBat() : true) && curVols[0] > 0.0f,
                    getBgmBat ? getBgmBat() : true,
                    getSfxBat ? getSfxBat() : true
                };

                for (int i = 0; i < 3; ++i) {
                    float rowY = 308.0f + static_cast<float>(i) * 54.0f;

                    sf::Text aLabel;
                    aLabel.setFont(fBold);
                    aLabel.setString(toUtf8(audioLabels[i]));
                    aLabel.setCharacterSize(16);
                    aLabel.setStyle(sf::Text::Bold);
                    aLabel.setFillColor(sf::Color(35, 18, 10));
                    aLabel.setPosition(657.0f, rowY - 1.0f);
                    window.draw(aLabel);

                    // Value Badge
                    float badgeX = 840.0f;
                    float badgeY = rowY;
                    float badgeW = 42.0f;
                    float badgeH = 24.0f;
                    sf::RectangleShape rBadge(sf::Vector2f(badgeW, badgeH));
                    rBadge.setPosition(badgeX, badgeY);
                    rBadge.setFillColor(sf::Color(246, 236, 215));
                    rBadge.setOutlineThickness(1.5f);
                    rBadge.setOutlineColor(sf::Color(45, 25, 15));
                    window.draw(rBadge);

                    sf::Text valText;
                    valText.setFont(fBold);
                    valText.setString(std::to_string(static_cast<int>(curVols[i])));
                    valText.setCharacterSize(14);
                    valText.setStyle(sf::Text::Bold);
                    valText.setFillColor(sf::Color(35, 18, 10));
                    sf::FloatRect vtb = valText.getLocalBounds();
                    valText.setOrigin(std::round(vtb.left + vtb.width / 2.0f), std::round(vtb.top + vtb.height / 2.0f));
                    valText.setPosition(badgeX + badgeW / 2.0f, badgeY + badgeH / 2.0f);
                    window.draw(valText);

                    // Toggle Switch
                    float toggleX = 896.0f;
                    float toggleY = rowY;
                    float toggleW = 46.0f;
                    float toggleH = 24.0f;
                    const sf::Texture& tTex = curToggles[i] ? assetMgr.texture(TextureId::TB_TOGGLE_03A) : assetMgr.texture(TextureId::TB_TOGGLE_03B);
                    if (tTex.getSize().x > 0) {
                        sf::Sprite spToggle(tTex);
                        spToggle.setPosition(toggleX, toggleY);
                        spToggle.setScale(toggleW / static_cast<float>(tTex.getSize().x),
                                          toggleH / static_cast<float>(tTex.getSize().y));
                        window.draw(spToggle);
                    } else {
                        sf::RectangleShape rToggle(sf::Vector2f(toggleW, toggleH));
                        rToggle.setPosition(toggleX, toggleY);
                        rToggle.setFillColor(curToggles[i] ? sf::Color(70, 155, 65) : sf::Color(135, 120, 105));
                        window.draw(rToggle);
                    }

                    // Slider Bar Track cleanly beneath label
                    float barX = 657.0f;
                    float barY = rowY + 28.0f;
                    float barW = 170.0f;
                    float barH = 10.0f;
                    if (assetMgr.texture(TextureId::TB_BAR_01A).getSize().x > 0) {
                        sf::Sprite spBar(assetMgr.texture(TextureId::TB_BAR_01A));
                        spBar.setPosition(barX, barY);
                        spBar.setScale(barW / static_cast<float>(assetMgr.texture(TextureId::TB_BAR_01A).getSize().x),
                                       barH / static_cast<float>(assetMgr.texture(TextureId::TB_BAR_01A).getSize().y));
                        window.draw(spBar);
                    } else {
                        sf::RectangleShape rBar(sf::Vector2f(barW, barH));
                        rBar.setPosition(barX, barY);
                        rBar.setFillColor(sf::Color(140, 100, 65));
                        window.draw(rBar);
                    }

                    float fillW = std::max(0.0f, (barW - 4.0f) * (curVols[i] / 100.0f));
                    if (fillW > 2.0f) {
                        if (assetMgr.texture(TextureId::TB_FILL_01A).getSize().x > 0) {
                            sf::Sprite spFill(assetMgr.texture(TextureId::TB_FILL_01A));
                            spFill.setPosition(barX + 2.0f, barY + 2.0f);
                            spFill.setScale(fillW / static_cast<float>(assetMgr.texture(TextureId::TB_FILL_01A).getSize().x),
                                           (barH - 4.0f) / static_cast<float>(assetMgr.texture(TextureId::TB_FILL_01A).getSize().y));
                            window.draw(spFill);
                        } else {
                            sf::RectangleShape rFill(sf::Vector2f(fillW, barH - 4.0f));
                            rFill.setPosition(barX + 2.0f, barY + 2.0f);
                            rFill.setFillColor(sf::Color(175, 25, 20));
                            window.draw(rFill);
                        }
                    }

                    float handleX = barX + barW * (curVols[i] / 100.0f) - 7.0f;
                    float handleY = barY - 5.0f;
                    if (assetMgr.texture(TextureId::TB_HANDLE_03A).getSize().x > 0) {
                        sf::Sprite spHandle(assetMgr.texture(TextureId::TB_HANDLE_03A));
                        spHandle.setPosition(handleX, handleY);
                        spHandle.setScale(14.0f / static_cast<float>(assetMgr.texture(TextureId::TB_HANDLE_03A).getSize().x),
                                          20.0f / static_cast<float>(assetMgr.texture(TextureId::TB_HANDLE_03A).getSize().y));
                        window.draw(spHandle);
                    } else {
                        sf::CircleShape cHandle(7.0f);
                        cHandle.setPosition(handleX, handleY);
                        cHandle.setFillColor(sf::Color(230, 205, 140));
                        cHandle.setOutlineThickness(1.5f);
                        cHandle.setOutlineColor(sf::Color(45, 25, 15));
                        window.draw(cHandle);
                    }
                }

                // Check alarm row
                float chkRowY = 478.0f;
                sf::Text chkLabel;
                chkLabel.setFont(fBold);
                chkLabel.setString(toUtf8(Loc::tr(UiText::CHECK_ALERT)));
                chkLabel.setCharacterSize(16);
                chkLabel.setStyle(sf::Text::Bold);
                chkLabel.setFillColor(sf::Color(35, 18, 10));
                chkLabel.setPosition(657.0f, chkRowY);
                window.draw(chkLabel);

                std::string chkStr = getSettingStatusStr ? getSettingStatusStr(9) : (Loc::tr(UiText::ON));
                bool chkOn = (chkStr == "BẬT" || chkStr == "ON");

                sf::RectangleShape rChkBadge(sf::Vector2f(44.0f, 24.0f));
                rChkBadge.setPosition(840.0f, chkRowY);
                rChkBadge.setFillColor(sf::Color(246, 236, 215));
                rChkBadge.setOutlineThickness(1.5f);
                rChkBadge.setOutlineColor(sf::Color(45, 25, 15));
                window.draw(rChkBadge);

                sf::Text chkValText;
                chkValText.setFont(fBold);
                chkValText.setString(toUtf8(chkStr));
                chkValText.setCharacterSize(14);
                chkValText.setStyle(sf::Text::Bold);
                chkValText.setFillColor(chkOn ? sf::Color(175, 25, 20) : sf::Color(35, 18, 10));
                sf::FloatRect ctb = chkValText.getLocalBounds();
                chkValText.setOrigin(std::round(ctb.left + ctb.width / 2.0f), std::round(ctb.top + ctb.height / 2.0f));
                chkValText.setPosition(862.0f, chkRowY + 12.0f);
                window.draw(chkValText);

                const sf::Texture& chkTex = chkOn ? assetMgr.texture(TextureId::TB_TOGGLE_03A) : assetMgr.texture(TextureId::TB_TOGGLE_03B);
                if (chkTex.getSize().x > 0) {
                    sf::Sprite spToggle(chkTex);
                    spToggle.setPosition(896.0f, chkRowY);
                    spToggle.setScale(46.0f / static_cast<float>(chkTex.getSize().x),
                                      24.0f / static_cast<float>(chkTex.getSize().y));
                    window.draw(spToggle);
                }
            }
            else if (settingsSubTab == 1) { // Graphics
                sf::Text gNote;
                gNote.setFont(fBold);
                gNote.setString(toUtf8(Loc::tr(UiText::T_16_BIT_ORIENTAL_PAVILION_AESTHETIC)));
                gNote.setCharacterSize(16);
                gNote.setStyle(sf::Text::Bold);
                gNote.setFillColor(sf::Color(35, 18, 10));
                gNote.setLineSpacing(1.25f);
                sf::FloatRect gnb = gNote.getLocalBounds();
                gNote.setOrigin(std::round(gnb.left + gnb.width / 2.0f), std::round(gnb.top + gnb.height / 2.0f));
                gNote.setPosition(rightCenterX, 518.0f);
                window.draw(gNote);
            }
            else if (settingsSubTab == 3) { // Controls
                drawParchmentHeader(Loc::tr(UiText::BOARD_CONTROLS), 657.0f, 308.0f, 20, false);

                sf::RectangleShape div(sf::Vector2f(296.0f, 2.0f));
                div.setPosition(657.0f, 336.0f);
                div.setFillColor(sf::Color(45, 25, 15, 150));
                window.draw(div);

                const std::vector<std::string> ctrlItems = {
                    Loc::tr(UiText::CTRL_HELP_MOVE), Loc::tr(UiText::CTRL_HELP_SELECT),
                    Loc::tr(UiText::CTRL_HELP_BACK), Loc::tr(UiText::CTRL_HELP_UNDO)
                };

                for (size_t i = 0; i < ctrlItems.size(); ++i) {
                    sf::Text cTxt;
                    cTxt.setFont(fBold);
                    cTxt.setString(toUtf8(ctrlItems[i]));
                    cTxt.setCharacterSize(16);
                    cTxt.setStyle(sf::Text::Bold);
                    cTxt.setFillColor(sf::Color(35, 18, 10));
                    cTxt.setPosition(657.0f, 348.0f + static_cast<float>(i) * 30.0f);
                    window.draw(cTxt);
                }

                sf::Text promptTxt;
                promptTxt.setFont(fBold);
                promptTxt.setString(toUtf8(Loc::tr(UiText::SELECT_KEY_PRESET)));
                promptTxt.setCharacterSize(16);
                promptTxt.setStyle(sf::Text::Bold);
                promptTxt.setFillColor(sf::Color(175, 25, 20));
                promptTxt.setPosition(657.0f, 474.0f);
                window.draw(promptTxt);
            }

            for (auto& btn : rightPageButtons) {
                btn.draw(window);
            }
        }
        else if (activeSection == MenuSection::INFO) {
            drawEbonyOrFallback(sf::FloatRect(645.0f, 296.0f, 320.0f, 370.0f), OrientalPanelStyle::PARCHMENT_SCROLL);

            if (infoSubTab == 0) {
                drawParchmentHeader(Loc::tr(UiText::OOP_PROJECT_2026), 657.0f, 308.0f, 20, false);

                sf::Text h2;
                h2.setFont(fBold);
                h2.setString(toUtf8(Loc::tr(UiText::HCMUS_VNUHCM)));
                h2.setCharacterSize(16);
                h2.setStyle(sf::Text::Bold);
                h2.setFillColor(sf::Color(35, 18, 10));
                h2.setPosition(657.0f, 334.0f);
                window.draw(h2);

                sf::RectangleShape div(sf::Vector2f(296.0f, 2.0f));
                div.setPosition(657.0f, 362.0f);
                div.setFillColor(sf::Color(45, 25, 15, 150));
                window.draw(div);

                drawParchmentHeader(Loc::tr(UiText::DESIGN_PATTERNS), 657.0f, 372.0f, 18, false);

                const std::vector<std::string> patterns = {
                    Loc::tr(UiText::PATTERN_STATE), Loc::tr(UiText::PATTERN_COMMAND), Loc::tr(UiText::PATTERN_STRATEGY),
                    Loc::tr(UiText::PATTERN_FACTORY), Loc::tr(UiText::PATTERN_SINGLETON)
                };

                for (size_t i = 0; i < patterns.size(); ++i) {
                    sf::Text pTxt;
                    pTxt.setFont(fBold);
                    pTxt.setString(toUtf8(patterns[i]));
                    pTxt.setCharacterSize(16);
                    pTxt.setStyle(sf::Text::Bold);
                    pTxt.setFillColor(sf::Color(35, 18, 10));
                    pTxt.setPosition(657.0f, 402.0f + static_cast<float>(i) * 33.0f);
                    window.draw(pTxt);
                }

                sf::Text techTxt;
                techTxt.setFont(fBold);
                techTxt.setString(toUtf8("C++17  •  SFML 2.6  •  OOP"));
                techTxt.setCharacterSize(15);
                techTxt.setStyle(sf::Text::Bold);
                techTxt.setFillColor(sf::Color(115, 45, 20));
                sf::FloatRect tb = techTxt.getLocalBounds();
                techTxt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
                techTxt.setPosition(rightCenterX, 616.0f);
                window.draw(techTxt);
            } else {
                drawParchmentHeader(Loc::tr(UiText::XIANGQI_RULES), 657.0f, 308.0f, 20, false);

                sf::RectangleShape div(sf::Vector2f(296.0f, 2.0f));
                div.setPosition(657.0f, 336.0f);
                div.setFillColor(sf::Color(45, 25, 15, 150));
                window.draw(div);

                const std::vector<std::string> rules = {
                    Loc::tr(UiText::RULE_KING), Loc::tr(UiText::RULE_ADVISOR), Loc::tr(UiText::RULE_ELEPHANT),
                    Loc::tr(UiText::RULE_CHARIOT), Loc::tr(UiText::RULE_CANNON), Loc::tr(UiText::RULE_HORSE),
                    Loc::tr(UiText::RULE_SOLDIER)
                };

                for (size_t i = 0; i < rules.size(); ++i) {
                    sf::Text rTxt;
                    rTxt.setFont(fBold);
                    rTxt.setString(toUtf8(rules[i]));
                    rTxt.setCharacterSize(16);
                    rTxt.setStyle(sf::Text::Bold);
                    rTxt.setFillColor(sf::Color(35, 18, 10));
                    rTxt.setPosition(657.0f, 348.0f + static_cast<float>(i) * 36.0f);
                    window.draw(rTxt);
                }
            }

            for (auto& btn : rightPageButtons) {
                btn.draw(window);
            }
        }
        else if (activeSection == MenuSection::EXIT) {
            drawEbonyOrFallback(sf::FloatRect(645.0f, 254.0f, 320.0f, 260.0f), OrientalPanelStyle::PARCHMENT_SCROLL);

            sf::CircleShape exitRing(34.0f);
            exitRing.setFillColor(sf::Color(225, 198, 158));
            exitRing.setOutlineThickness(2.5f);
            exitRing.setOutlineColor(sf::Color(175, 25, 20));
            exitRing.setOrigin(34.0f, 34.0f);
            exitRing.setPosition(rightCenterX, 320.0f);
            window.draw(exitRing);

            if (assetMgr.texture(TextureId::TB_ICON_CROSS_01A).getSize().x > 0) {
                sf::Sprite ic(assetMgr.texture(TextureId::TB_ICON_CROSS_01A));
                sf::Vector2u isz = assetMgr.texture(TextureId::TB_ICON_CROSS_01A).getSize();
                ic.setOrigin(isz.x / 2.0f, isz.y / 2.0f);
                ic.setPosition(rightCenterX, 320.0f);
                ic.setScale(1.4f, 1.4f);
                window.draw(ic);
            }

            sf::Text eTxt;
            eTxt.setFont(fBold);
            std::string q = Loc::tr(UiText::ARE_YOU_SURE_YOU_WANT_TO_EXIT_SAVED);
            eTxt.setString(toUtf8(q));
            eTxt.setCharacterSize(17);
            eTxt.setStyle(sf::Text::Bold);
            eTxt.setFillColor(sf::Color(35, 18, 10));
            eTxt.setLineSpacing(1.28f);
            sf::FloatRect etb = eTxt.getLocalBounds();
            eTxt.setOrigin(std::round(etb.left + etb.width / 2.0f), std::round(etb.top + etb.height / 2.0f));
            eTxt.setPosition(rightCenterX, 428.0f);
            window.draw(eTxt);

            for (auto& btn : rightPageButtons) {
                btn.draw(window);
            }
        }
    }

    // 5. Minimalist Dark Footer Strip (1200x800)
    sf::RectangleShape footerBar(sf::Vector2f(1200.0f, 40.0f));
    footerBar.setPosition(0.0f, 760.0f);
    footerBar.setFillColor(sf::Color(12, 8, 6, 205));
    window.draw(footerBar);

    sf::RectangleShape footerLine(sf::Vector2f(1200.0f, 1.5f));
    footerLine.setPosition(0.0f, 760.0f);
    footerLine.setFillColor(sf::Color(185, 145, 65, 180));
    window.draw(footerLine);

    sf::Text footerTxt;
    footerTxt.setFont(fBold);
    std::string footerPrompt = (isBookClosed || bookProgress < 0.7f)
        ? (Loc::tr(UiText::W_S_NAVIGATE_ENTER_SELECT_ESC_BACK))
        : (Loc::tr(UiText::W_S_NAVIGATE_A_D_SWITCH_PANEL_ENTER));
    footerTxt.setString(toUtf8(footerPrompt));
    footerTxt.setCharacterSize(14);
    footerTxt.setStyle(sf::Text::Bold);
    footerTxt.setFillColor(sf::Color(240, 215, 155));
    sf::FloatRect ftb = footerTxt.getLocalBounds();
    footerTxt.setOrigin(std::round(ftb.left + ftb.width / 2.0f), std::round(ftb.top + ftb.height / 2.0f));
    footerTxt.setPosition(600.0f, 780.0f);
    window.draw(footerTxt);
}

