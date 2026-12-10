#pragma once
#include <SFML/System/String.hpp>
#include <string>
#include <vector>
#include <initializer_list>
#include "UiText.h"

inline sf::String toUtf8(const std::string& str) {
    return sf::String::fromUtf8(str.begin(), str.end());
}

inline sf::String toUtf8(const char* str) {
    std::string s(str ? str : "");
    return sf::String::fromUtf8(s.begin(), s.end());
}

enum class Language {
    TIENG_VIET,
    ENGLISH
};

enum class LocKey {
    // App Header
    APP_TITLE,
    APP_SUBTITLE,

    // Main Menu
    MENU_PLAY,
    MENU_LOAD,
    MENU_SETTINGS,
    MENU_INTRO,
    MENU_EXIT,

    // Play Submenu
    PLAY_SUB_TITLE,
    PLAY_PVP,
    PLAY_PVAI,
    PLAY_DEMO,
    BACK,

    // Match Setup
    SETUP_PVP_TITLE,
    SETUP_PVAI_TITLE,
    P1_LABEL,
    P2_LABEL,
    PLAYER_LABEL,
    AI_LABEL,
    ENTER_NAME_P1,
    ENTER_NAME_P2,
    ENTER_NAME_PLAYER,
    CHOOSE_CHAR,
    MATCH_TIMER_LABEL,
    TIME_5M,
    TIME_10M,
    TIME_15M,
    TIME_UNLIMITED,
    TOSS_COIN,
    FIRST_MOVE_INFO,
    START_GAME,

    // AI options
    AI_DIFFICULTY,
    DIFF_EASY,
    DIFF_MED,
    DIFF_HARD,
    WHO_GOES_FIRST,
    PLAYER_FIRST,
    AI_FIRST,
    RANDOM_FIRST,

    // Load Menu
    LOAD_TITLE,
    SAVED_GAMES,
    SLOT_LABEL,
    EMPTY_SLOT,
    LOAD_BUTTON,
    DELETE_BUTTON,

    // Settings Menu Commercial Dashboard
    SETTINGS_TITLE,
    TAB_AUDIO,
    TAB_GRAPHICS,
    TAB_GAMEPLAY,
    TAB_LANGUAGE,
    TAB_CONTROLS,

    // Audio Settings
    SETTING_MASTER_VOL,
    SETTING_SFX_TOGGLE,
    SETTING_SFX_VOL,
    SETTING_BGM_TOGGLE,
    SETTING_BGM_VOL,
    SETTING_TEST_AUDIO,

    // Graphics Settings
    SETTING_BOARD_THEME,
    THEME_WOOD,
    THEME_JADE,
    THEME_DARK,
    THEME_BAMBOO,
    SETTING_PIECE_STYLE,
    PIECE_REALISTIC,
    PIECE_VIETNAMESE,
    PIECE_SHORT,
    PIECE_INTL,
    SETTING_MOVE_HINTS,
    SETTING_LAST_MOVE,
    SETTING_COORDINATES,
    SETTING_WINDOW_MODE,
    MODE_WINDOWED,
    MODE_FULLSCREEN,
    SETTING_ATMOSPHERE_STYLE,
    SETTING_ATMOSPHERE_DENSITY,
    ATMOSPHERE_LEAVES,
    ATMOSPHERE_PETALS,
    ATMOSPHERE_SPARKS,

    // Gameplay Settings
    SETTING_LANG,
    SETTING_AI_THINK,
    AI_THINK_REALISTIC,
    AI_THINK_INSTANT,
    SETTING_CHECK_ALARM,

    // Common & Actions
    ON,
    OFF,
    BTN_APPLY_SAVE,
    BTN_RESTORE_DEFAULTS,

    // Keybindings Menu
    KEYBINDING_TITLE,
    KEYBINDING_SUBTITLE,
    KEY_ACTION_UP,
    KEY_ACTION_DOWN,
    KEY_ACTION_LEFT,
    KEY_ACTION_RIGHT,
    KEY_ACTION_SELECT,
    KEY_ACTION_DESELECT,
    KEY_ACTION_QUIT,
    KEY_PRESS_PROMPT,
    KEY_RESET_DEFAULT,
    PRESET_WASD_BTN,
    PRESET_ARROWS_BTN,

    // Introduction Menu
    INTRO_TITLE,

    // In Game UI
    TURN_RED,
    TURN_BLACK,
    CHECK_ALERT,
    MOVE_HISTORY,
    NO_MOVES_YET,
    TIME_RED,
    TIME_BLACK,
    UNDO,
    REDO,
    NEW_GAME,
    DRAW_OFFER,
    SURRENDER,
    SAVE_GAME,
    LOAD_GAME,
    BACK_MENU,

    // In Game Pause Popup Menu
    PAUSE_MENU_TITLE,
    MATCH_PAUSED_SUBTITLE,
    RESUME,
    BTN_GAME_MENU,

    // End Game Popup
    GAME_OVER,
    RED_WINS,
    BLACK_WINS,
    DRAW_MATCH,
    PLAY_AGAIN,

    // Random Scene & Alerts
    PROCEED_TO_ROLL,
    RANDOM_TITLE,
    RANDOM_SUBTITLE,
    RANDOM_BTN_ROLL,
    RANDOM_BTN_START,
    RANDOM_BTN_REROLL,
    CHECKMATE_ALERT,
    DRAW_ALERT,
    ILLEGAL_MOVE,
    PVP_BTN_NEXT_P2,
    PVP_BTN_BACK_P1
};

class Loc {
private:
    static Language currentLang;

public:
    static void setLanguage(Language lang) { currentLang = lang; }
    static Language getLanguage() { return currentLang; }
    static void toggleLanguage() {
        currentLang = (currentLang == Language::TIENG_VIET) ? Language::ENGLISH : Language::TIENG_VIET;
    }

    static std::string get(LocKey key);
    static sf::String getUtf8(LocKey key) {
        std::string s = get(key);
        return sf::String::fromUtf8(s.begin(), s.end());
    }
    // Chuỗi giao diện trong bảng UiText (include/UiText.h), theo ngôn ngữ hiện tại.
    static const char* tr(UiText id) {
        const UiTextEntry& e = kUiText[static_cast<std::size_t>(id)];
        return (currentLang == Language::TIENG_VIET) ? e.vi : e.en;
    }
    static sf::String trUtf8(UiText id) { return toUtf8(tr(id)); }
    // Chuỗi có tham số: "{0}", "{1}"... được thay lần lượt bằng args.
    static std::string fmt(UiText id, std::initializer_list<std::string> args) {
        std::string s = tr(id);
        std::size_t i = 0;
        for (const auto& a : args) {
            const std::string tag = "{" + std::to_string(i++) + "}";
            for (std::size_t pos = s.find(tag); pos != std::string::npos; pos = s.find(tag, pos + a.size()))
                s.replace(pos, tag.size(), a);
        }
        return s;
    }
    static std::string getCharName(int index);
    static std::string getCharDesc(int index);
    static int getCharCount() { return 5; }
};
