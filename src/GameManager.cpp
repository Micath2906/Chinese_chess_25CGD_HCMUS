#include "GameManager.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include "Localization.h"
#include "FantasyUI.h"
#include "AssetManager.h"
#include "TextFit.h"

namespace fs = std::filesystem;

// Menu tạm dừng (quân lệnh): một chỗ duy nhất cho khung vẽ và vùng click.
namespace PauseLayout {
    constexpr float W = 540.0f;
    constexpr float H = 412.0f;
    constexpr float X = (1200.0f - W) / 2.0f;   // 330
    constexpr float Y = (800.0f - H) / 2.0f;    // 194
    constexpr float FLAG_W = 112.0f;              // cờ hiệu đỏ bên trái
    constexpr float COL_X = X + FLAG_W + 34.0f;   // cột nút bên phải
    constexpr float COL_W = X + W - 28.0f - COL_X;
    constexpr float BTN_Y = Y + 104.0f;
    constexpr float BTN_H = 44.0f;
    constexpr float BTN_STEP = 54.0f;
    constexpr int   BTN_COUNT = 5;
    inline sf::FloatRect rect() { return sf::FloatRect(X, Y, W, H); }
}

static std::string layThoiGianHienTai() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm tm;
    localtime_s(&tm, &now_c);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

static inline float lerpVal(float a, float b, float t) {
    return a + t * (b - a);
}

// Bố cục bảng Thiết lập (dùng chung cho vẽ và vùng nhấp, tọa độ khi bảng đã mở)
namespace SettingsLayout {
    constexpr float CX = 405.0f, CW = 660.0f;          // vùng nội dung bảng phải
    // Âm thanh
    constexpr float AUDIO_Y0 = 160.0f, AUDIO_H = 80.0f, AUDIO_GAP = 10.0f;
    constexpr float AUDIO_TRACK_DY = 48.0f;           // thanh trượt cao 18px
    constexpr float TOGGLE_W = 96.0f, TOGGLE_H = 32.0f;
    constexpr float SB_Y = 436.0f, SB_H = 104.0f;      // thẻ nghe thử
    inline float audioCardY(int i) { return AUDIO_Y0 + i * (AUDIO_H + AUDIO_GAP); }
    // Lối chơi / Ngôn ngữ (2 cột)
    constexpr float GP_COL_W = 324.0f, GP_COL_GAP = 12.0f;
    constexpr float GP_HEAD_Y = 168.0f;
    constexpr float GP_Y0 = 186.0f, GP_H = 62.0f, GP_GAP = 10.0f;
    constexpr float GP_VAL_W = 140.0f, GP_VAL_H = 34.0f;
    constexpr float GP_GUIDE_Y = 410.0f, GP_GUIDE_H = 124.0f;
    inline float gpColX(int c) { return CX + c * (GP_COL_W + GP_COL_GAP); }
    inline float gpRowY(int r) { return GP_Y0 + r * (GP_H + GP_GAP); }
    constexpr float LANG_Y = 214.0f, LANG_H = 170.0f;
    // Điều khiển
    constexpr float CT_PRE_Y = 160.0f, CT_PRE_H = 60.0f;
    constexpr float CT_KEY_Y = 232.0f, CT_KEY_H = 232.0f;
    constexpr float CT_INFO_Y = 478.0f, CT_INFO_H = 96.0f;
    // Đường kẻ trên hai nút cuối
    constexpr float DIV_Y = 628.0f;

    // Cột danh mục bên trái (kiểu menu tạm dừng: cờ hiệu + cột nút).
    // t = 0: popup giữa màn hình; t = 1: đã trượt sang trái.
    struct LeftGeo { float px, py, pw, ph, fx, fy, fw, fh, colX, colW, tabY0, tabStep, tabH; };
    inline LeftGeo leftGeo(float t) {
        auto L = [t](float a, float b) { return a + t * (b - a); };
        LeftGeo g;
        g.px = L(340.0f, 70.0f);  g.py = L(150.0f, 85.0f);
        g.pw = L(520.0f, 295.0f); g.ph = L(440.0f, 635.0f);
        g.fx = g.px + 16.0f;      g.fy = g.py + 22.0f;
        g.fw = L(110.0f, 84.0f);  g.fh = g.ph - 44.0f;
        g.colX = g.fx + g.fw + L(24.0f, 14.0f);
        g.colW = g.px + g.pw - L(24.0f, 14.0f) - g.colX;
        g.tabY0 = L(g.py + 104.0f, 150.0f);
        g.tabStep = L(68.0f, 64.0f);
        g.tabH = L(54.0f, 52.0f);
        return g;
    }
}

GameManager::GameManager() 
    : window(sf::VideoMode(1200, 800), "Co Tuong - Chinese Chess (HCMUS OOP)", sf::Style::Default),
      trangThai(TrangThai::TITLE_SCREEN),
      cheDoChoi(CheDoChoi::HAI_NGUOI),
      rebindingAction(KeyAction::COUNT),
      activeSettingsTab(SettingsTab::SOUND),
      settingsDetailOpen(false),
      settingsSlideProgress(0.0f),
      boardTheme(BoardTheme::CLASSIC_WOOD),
      pieceStyle(PieceStyle::REALISTIC_WOOD),
      playSetupMode(0),
      daTaiTextures(false),
      daTaiAvatarTextures(false),
      hienGoiY(true),
      hienNuocDiCuoi(true),
      hienToaDo(true),
      fullscreenMode(false),
      atmosphere(1200.0f, 800.0f),
      aiThinkRealistic(true),
      checkAlarmSound(true),
      pvpSetupStep(1),
      p1CharIndex(0),
      p2CharIndex(1),
      pvpFirstPlayer(1),
      pvpRollBanner(""),
      aiPlayerCharIndex(0),
      aiDifficulty(DoKho::TRUNG_BINH),
      aiFirstChoice(0),
      aiPlayerSide(Mau::DO),
      aiRollBanner(""),
      tenNguoiChoiDo("Player 1"),
      tenNguoiChoiDen("Player 2"),
      nhanVatDo(0),
      nhanVatDen(1),
      selectedSlot(0),
      quanDangChon(nullptr),
      viTriConTro(9, 4),
      kichThuocO(65.0f),
      offsetX(340.0f),
      offsetY(120.0f),
      thoiGianVanDau(600.0f), // 10 minutes default
      thoiGianConDo(600.0f),
      thoiGianConDen(600.0f),
      aiDangSuyNghi(false),
      thoiGianChoAI(0.0f),
      aiSearchToken(0),
      aiActiveToken(0),
      toastTimer(0.0f),
      lyDoKetThuc(""),
      loaiKetThuc(KetThucLyDo::CHUA_KET_THUC),
      hienPopupXinHoa(false),
      nguoiXinHoa(Mau::DO),
      victoryParticlesActive(false),
      defeatParticlesActive(false),
      defeatVignetteTimer(0.0f),
      screenShakeTimer(0.0f),
      screenShakeIntensity(0.0f),
      isRandomRolling(false),
      rollFinished(false),
      rollTimer(0.0f),
      rollAngle(0.0f),
      rollWinner(0),
      viTriNuocDiSai(-1, -1),
      thoiGianNuocDiSai(0.0f),
      lyDoNuocDiSai(""),
      viTriQuanRung(-1, -1),
      thoiGianRungQuan(0.0f),
      hienMenuPopUp(false),
      trangThaiTruocSettings(TrangThai::MENU_CHINH),
      trangThaiTruocLoad(TrangThai::MENU_CHINH) {
    menuChinh.laMenuChinh = true;
    
    window.setFramerateLimit(60);
    khoiTao();
}

void GameManager::khoiTao() {
    window.setMouseCursorVisible(false);
    window.clear(sf::Color(14, 18, 26));
    window.display();

    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    if (desktop.width > window.getSize().x && desktop.height > window.getSize().y) {
        window.setPosition(sf::Vector2i(
            static_cast<int>((desktop.width - window.getSize().x) / 2),
            static_cast<int>((desktop.height - window.getSize().y) / 2)
        ));
    }

    // Load fonts via AssetManager
    auto& am = AssetManager::get();
    fontVnBold = am.getBoldFont(true);
    fontEnBold = am.getBoldFont(false);
    fontVn     = am.getFont(true, false);
    fontEn     = am.getFont(false, false);
    fontHan    = am.font(FontId::NOM_NA_TONG);

    taiTextures();
    soundManager.khoiTao();
    docCaiDat();
    if (fullscreenMode) {
        apDungCheDoManHinh();
    } else {
        capNhatViewManHinh();
    }
    capNhatFontTheoNgonNgu();
    
    // Create text inputs
    inputP1Name = std::make_unique<TextInput>(510.0f, 218.0f, 410.0f, 38.0f, font, "Player 1", 14);
    inputP1Name->setValue("Player 1");
    inputP1Name->setParchmentStyle(true);

    inputP2Name = std::make_unique<TextInput>(510.0f, 218.0f, 410.0f, 38.0f, font, "Player 2", 14);
    inputP2Name->setValue("Player 2");
    inputP2Name->setParchmentStyle(true);

    inputAiPlayerName = std::make_unique<TextInput>(150.0f, 192.0f, 320.0f, 38.0f, font, "Player", 14);
    inputAiPlayerName->setValue("Player");
    inputAiPlayerName->setParchmentStyle(true);

    inputOnlineName = std::make_unique<TextInput>(280.0f, 210.0f, 240.0f, 36.0f, font, "Player", 14);
    inputOnlineName->setValue("Player");
    inputOnlineName->setParchmentStyle(true);

    inputOnlineIp = std::make_unique<TextInput>(280.0f, 340.0f, 240.0f, 36.0f, font, "127.0.0.1", 22);
    inputOnlineIp->setValue("127.0.0.1");
    inputOnlineIp->setParchmentStyle(true);

    inputOnlinePort = std::make_unique<TextInput>(280.0f, 395.0f, 160.0f, 36.0f, font, "54000", 6);
    inputOnlinePort->setValue("54000");
    inputOnlinePort->setParchmentStyle(true);

    slotInfos.resize(3);
    capNhatThongTinSlots();

    khoiTaoTatCaMenu();
    khoiTaoDashboardSettings();
    khoiTaoNutTrongGame();
    khoiTaoNutPopup();
    khoiTaoNutReplay();
    khoiTaoOnlineSetupButtons();
}

void GameManager::capNhatFontTheoNgonNgu() {
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    font = vi ? fontVn : (fontEn.getInfo().family != "" ? fontEn : fontVn);
    fontBold = vi ? (fontVnBold.getInfo().family != "" ? fontVnBold : fontVn)
                  : (fontEnBold.getInfo().family != "" ? fontEnBold : font);

    khoiTaoNutTrongGame();
    khoiTaoNutPopup();
    khoiTaoNutReplay();
    khoiTaoOnlineSetupButtons();
    if (inputP1Name) inputP1Name->setFont(font);
    if (inputP2Name) inputP2Name->setFont(font);
    if (inputAiPlayerName) inputAiPlayerName->setFont(font);
    if (inputOnlineName) inputOnlineName->setFont(font);
    if (inputOnlineIp) inputOnlineIp->setFont(font);
    if (inputOnlinePort) inputOnlinePort->setFont(font);
    menuChinh.capNhatNutTrangPhai();
}

GameManager::~GameManager() {
    aiSearchToken++;
    aiEngine.stop();
    netManager.disconnect();
}

void GameManager::phatAmThanhKetThuc() {
    daPhatAmKetThuc = true;
    Mau winner = banCo.getNguoiThang();
    if (winner == Mau::HOA) {
        soundManager.play(SoundType::CLICK);
    } else if (cheDoChoi == CheDoChoi::VOI_MAY) {
        if (winner == aiPlayerSide) {
            soundManager.play(SoundType::VICTORY);
        } else {
            soundManager.play(SoundType::DEFEAT);
        }
    } else {
        soundManager.play(SoundType::VICTORY);
    }
}

void GameManager::khoiTaoTatCaMenu() {
    khoiTaoTitleButtons();

    float bw = 340.0f;
    float bh = 48.0f;
    float cx = (1200.0f - bw) / 2.0f;
    float sp = 62.0f;

    // Main menu
    menuChinh.setFont(font); 
    menuChinh.xoaTatCaButton();
    menuChinh.laMenuChinh = true;

    // Menu buttons (standard proportional ~ 220px x 48px)
    bool isVi = (Loc::getLanguage() == Language::TIENG_VIET);
    menuChinh.themButton(0, 0, 240.0f, 44.0f, Loc::tr(UiText::PLAY), [this]() {
        soundManager.play(SoundType::CLICK);
        menuChinh.setSection(MenuSection::PLAY);
    });
    menuChinh.themButton(0, 0, 240.0f, 44.0f, Loc::tr(UiText::LOAD_GAME), [this]() {
        soundManager.play(SoundType::CLICK);
        capNhatThongTinSlots();
        menuChinh.setSection(MenuSection::LOAD);
    });
    menuChinh.themButton(0, 0, 240.0f, 44.0f, Loc::get(LocKey::MENU_SETTINGS), [this]() {
        soundManager.play(SoundType::CLICK);
        menuChinh.setSection(MenuSection::SETTINGS);
    });
    menuChinh.themButton(0, 0, 240.0f, 44.0f, Loc::tr(UiText::INFO_RULES), [this]() {
        soundManager.play(SoundType::CLICK);
        menuChinh.setSection(MenuSection::INFO);
    });
    menuChinh.themButton(0, 0, 240.0f, 44.0f, Loc::get(LocKey::MENU_EXIT), [this]() {
        soundManager.play(SoundType::CLICK);
        menuChinh.setSection(MenuSection::EXIT);
    });

    // Gan Icons tu bo TravelBook cho 5 nut
    auto& assetMgr = AssetManager::get();
    if (auto b = menuChinh.layButton(0)) b->setIcon(&assetMgr.texture(TextureId::TB_ICON_PLAY_01A));
    if (auto b = menuChinh.layButton(1)) b->setIcon(&assetMgr.texture(TextureId::TB_ICON_RESTART_01A));
    if (auto b = menuChinh.layButton(2)) b->setIcon(&assetMgr.texture(TextureId::TB_ICON_GEAR_01A));
    if (auto b = menuChinh.layButton(3)) b->setIcon(&assetMgr.texture(TextureId::TB_ICON_STAR_01A));
    if (auto b = menuChinh.layButton(4)) b->setIcon(&assetMgr.texture(TextureId::TB_ICON_CROSS_01A));

    // Callbacks xu ly noi dung trang phai
    menuChinh.onPlayPvp = [this]() {
        soundManager.play(SoundType::CLICK);
        pvpRollBanner = "";
        pvpSetupStep = 1;
        playSetupMode = 1;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVP_SETUP;
    };
    menuChinh.onPlayPvai = [this]() {
        soundManager.play(SoundType::CLICK);
        aiRollBanner = "";
        playSetupMode = 0;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVAI_SETUP;
    };
    menuChinh.onOpenSettings = [this]() {
        soundManager.play(SoundType::CLICK);
        menuChinh.setSection(MenuSection::SETTINGS);
    };

    menuChinh.onSelectSlot = [this](int slot) {
        selectedSlot = slot;
    };
    menuChinh.onLoadSlot = [this](int slot) {
        soundManager.play(SoundType::CLICK);
        docTuSlot(slot);
    };
    menuChinh.onDeleteSlot = [this](int slot) {
        soundManager.play(SoundType::CLICK);
        xoaSlot(slot);
        capNhatThongTinSlots();
    };

    menuChinh.getSlotInfoStr = [this](int slot, int infoType) -> std::string {
        if (slot < 0 || slot >= static_cast<int>(slotInfos.size())) return "";
        const auto& info = slotInfos[slot];
        if (infoType == 0) {
            if (!info.tonTai) return Loc::tr(UiText::EMPTY_SAVE_SLOT);
            return info.tenCheDo + " • " + info.thoiGian;
        } else {
            if (!info.tonTai) return "";
            std::string pStr = (Loc::getLanguage() == Language::TIENG_VIET)
                ? ("Đỏ " + info.tenDo + " vs Đen " + info.tenDen + " • " + std::to_string(info.soNuoc) + " nước")
                : ("Red " + info.tenDo + " vs Black " + info.tenDen + " • " + std::to_string(info.soNuoc) + " moves");
            return pStr;
        }
    };

    menuChinh.onMasterVolStep = [this](float delta) {
        float cur = soundManager.getMasterVolume();
        float next = std::max(0.0f, std::min(100.0f, cur + delta));
        soundManager.setMasterVolume(next);
        soundManager.play(SoundType::CLICK);
        menuChinh.capNhatNutTrangPhai();
    };

    menuChinh.onSetMasterVolume = [this](float v) {
        soundManager.setMasterVolume(v);
    };

    menuChinh.onSetBgmVolume = [this](float v) {
        soundManager.setBgmVolume(v);
    };

    menuChinh.onSetSfxVolume = [this](float v) {
        soundManager.setSfxVolume(v);
    };

    menuChinh.getMasterVolume = [this]() {
        return soundManager.getMasterVolume();
    };

    menuChinh.getBgmVolume = [this]() {
        return soundManager.getBgmVolume();
    };

    menuChinh.getSfxVolume = [this]() {
        return soundManager.getSfxVolume();
    };

    menuChinh.getMasterBat = [this]() {
        return soundManager.getAmThanhBat();
    };

    menuChinh.getBgmBat = [this]() {
        return soundManager.getBgmBat();
    };

    menuChinh.getSfxBat = [this]() {
        return soundManager.getSfxBat();
    };

    menuChinh.onToggleMasterSound = [this]() {
        soundManager.setAmThanhBat(!soundManager.getAmThanhBat());
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onToggleSfx = [this]() {
        soundManager.setSfxBat(!soundManager.getSfxBat());
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onToggleBgm = [this]() {
        soundManager.setBgmBat(!soundManager.getBgmBat());
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onTestSound = [this]() {
        soundManager.play(SoundType::MOVE);
    };

    menuChinh.onToggleBoardTheme = [this]() {
        int t = (static_cast<int>(boardTheme) + 1) % 4;
        boardTheme = static_cast<BoardTheme>(t);
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onTogglePieceStyle = [this]() {
        int s = (static_cast<int>(pieceStyle) + 1) % 4;
        pieceStyle = static_cast<PieceStyle>(s);
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onToggleAtmosphere = [this]() {
        int cur = static_cast<int>(atmosphere.getStyle());
        int next = (cur + 1) % 3;
        atmosphere.setStyle(static_cast<AtmosphereStyle>(next));
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onToggleWindowMode = [this]() {
        fullscreenMode = !fullscreenMode;
        soundManager.play(SoundType::CLICK);
        apDungCheDoManHinh();
    };

    menuChinh.onToggleLang = [this]() {
        Loc::toggleLanguage();
        soundManager.play(SoundType::CLICK);
        capNhatFontTheoNgonNgu();
        capNhatNhanNut();
        khoiTaoPlaySetupButtons();
        khoiTaoTatCaMenu();
        luuCaiDat();
    };

    menuChinh.onDrawPiecePreview = [this](sf::RenderWindow& win, float x, float y, float w, float h) {
        vePieceStylePreview(win, x, y, w, h);
    };

    menuChinh.onToggleAiDelay = [this]() {
        aiThinkRealistic = !aiThinkRealistic;
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onToggleCheckAlarm = [this]() {
        checkAlarmSound = !checkAlarmSound;
        soundManager.play(SoundType::CLICK);
    };

    menuChinh.onPresetWasd = [this]() {
        keyConfig.setPreset(KeyPreset::WASD);
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::APPLIED_WASD_CONTROLS));
    };

    menuChinh.onPresetArrows = [this]() {
        keyConfig.setPreset(KeyPreset::ARROWS);
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::APPLIED_ARROW_CONTROLS));
    };

    menuChinh.onReturnToGame = [this]() {
        soundManager.play(SoundType::CLICK);
        if (matchMenuTuDangChoi) {
            trangThai = TrangThai::DANG_CHOI;
            matchMenuTuDangChoi = false;
            hienMenuPopUp = false;
        } else {
            menuChinh.triggerCloseAnimation();
        }
    };

    menuChinh.onApplySettings = [this]() {
        luuCaiDat();
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::SETTINGS_SAVED_SUCCESSFULLY));
        if (matchMenuTuDangChoi) {
            trangThai = TrangThai::DANG_CHOI;
            matchMenuTuDangChoi = false;
            hienMenuPopUp = false;
        }
    };

    menuChinh.onRestoreDefaults = [this]() {
        khoiPhucCaiDatMacDinh();
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::RESTORED_DEFAULT_SETTINGS));
    };

    menuChinh.onConfirmExit = [this]() {
        soundManager.play(SoundType::CLICK);
        luuCaiDat();
        window.close();
    };

    menuChinh.getSettingStatusStr = [this](int id) -> std::string {
        bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
        switch (id) {
            case 0: return std::to_string(static_cast<int>(soundManager.getMasterVolume())) + "%";
            case 1: return soundManager.getSfxBat() ? (Loc::tr(UiText::ON)) : (Loc::tr(UiText::OFF));
            case 2: return soundManager.getBgmBat() ? (Loc::tr(UiText::ON)) : (Loc::tr(UiText::OFF));
            case 3: {
                if (boardTheme == BoardTheme::CLASSIC_WOOD) return Loc::get(LocKey::THEME_WOOD);
                if (boardTheme == BoardTheme::IMPERIAL_JADE) return Loc::get(LocKey::THEME_JADE);
                if (boardTheme == BoardTheme::MIDNIGHT_INK) return Loc::get(LocKey::THEME_DARK);
                return Loc::get(LocKey::THEME_BAMBOO);
            }
            case 4: {
                if (pieceStyle == PieceStyle::REALISTIC_WOOD) return Loc::get(LocKey::PIECE_REALISTIC);
                if (pieceStyle == PieceStyle::VIETNAMESE) return Loc::get(LocKey::PIECE_VIETNAMESE);
                if (pieceStyle == PieceStyle::SHORT_CODE) return Loc::get(LocKey::PIECE_SHORT);
                return Loc::get(LocKey::PIECE_INTL);
            }
            case 5: {
                if (atmosphere.getStyle() == AtmosphereStyle::BAMBOO_LEAVES) return Loc::get(LocKey::ATMOSPHERE_LEAVES);
                if (atmosphere.getStyle() == AtmosphereStyle::PEACH_BLOSSOMS) return Loc::get(LocKey::ATMOSPHERE_PETALS);
                return Loc::get(LocKey::ATMOSPHERE_SPARKS);
            }
            case 6: return fullscreenMode ? Loc::get(LocKey::MODE_FULLSCREEN) : Loc::get(LocKey::MODE_WINDOWED);
            case 7: return Loc::tr(UiText::ENGLISH);
            case 8: return aiThinkRealistic ? Loc::get(LocKey::AI_THINK_REALISTIC) : Loc::get(LocKey::AI_THINK_INSTANT);
            case 9: return checkAlarmSound ? (Loc::tr(UiText::ON)) : (Loc::tr(UiText::OFF));
            default: return "";
        }
    };
    // Play submenu
    menuPlaySub.setFont(font);
    menuPlaySub.xoaTatCaButton();
    float psubY = 235.0f;

    menuPlaySub.themButton(cx, psubY, bw, bh, Loc::get(LocKey::PLAY_PVP), [this]() {
        soundManager.play(SoundType::CLICK);
        pvpRollBanner = "";
        pvpSetupStep = 1;
        playSetupMode = 1;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVP_SETUP;
    });
    menuPlaySub.themButton(cx, psubY + sp, bw, bh, Loc::get(LocKey::PLAY_PVAI), [this]() {
        soundManager.play(SoundType::CLICK);
        aiRollBanner = "";
        playSetupMode = 0;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVAI_SETUP;
    });
    menuPlaySub.themButton(cx, psubY + sp * 2, bw, bh, Loc::get(LocKey::BACK), [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = TrangThai::MENU_CHINH;
        menuChinh.triggerOpenAnimation();
    });

    // Load game menu
    menuLoad.setFont(font);
    menuLoad.xoaTatCaButton();

    menuLoad.themButton(260.0f, 650.0f, 220.0f, 52.0f,
        laCheDoLuu ? Loc::get(LocKey::SAVE_GAME) : Loc::get(LocKey::LOAD_BUTTON),
        [this]() {
            if (laCheDoLuu) {
                luuVaoSlot(selectedSlot);
                trangThai = trangThaiTruocLoad;
                hienMenuPopUp = false;
            } else {
                docTuSlot(selectedSlot);
            }
        });
    menuLoad.themButton(500.0f, 650.0f, 200.0f, 52.0f, Loc::get(LocKey::DELETE_BUTTON), [this]() {
        xoaSlot(selectedSlot);
    });
    menuLoad.themButton(720.0f, 650.0f, 200.0f, 52.0f, Loc::get(LocKey::BACK), [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = trangThaiTruocLoad;
        if (trangThai == TrangThai::DANG_CHOI) {
            hienMenuPopUp = true;
        }
    });

    // Intro menu
    menuIntro.setFont(fontBold);
    menuIntro.xoaTatCaButton();
    menuIntro.themButton(490.0f, 624.0f, 220.0f, 44.0f, Loc::get(LocKey::BACK), [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = trangThaiTruocIntro;
    });

    capNhatNhanNut();
}

void GameManager::capNhatNhanNut() {
    // 1. Menu Chinh (5 mục)
    bool isVi = (Loc::getLanguage() == Language::TIENG_VIET);
    if (auto b = menuChinh.layButton(0)) b->setLabel(Loc::tr(UiText::PLAY));
    if (auto b = menuChinh.layButton(1)) b->setLabel(Loc::tr(UiText::LOAD_GAME));
    if (auto b = menuChinh.layButton(2)) b->setLabel(Loc::get(LocKey::MENU_SETTINGS));
    if (auto b = menuChinh.layButton(3)) b->setLabel(Loc::tr(UiText::INFO_RULES));
    if (auto b = menuChinh.layButton(4)) b->setLabel(Loc::get(LocKey::MENU_EXIT));
    menuChinh.capNhatNutTrangPhai();

    // 2. Settings Dashboard Tabs & Buttons
    if (settingsTabButtons.size() >= 4) {
        settingsTabButtons[0]->setLabel(Loc::tr(UiText::SOUND));
        settingsTabButtons[1]->setLabel(Loc::tr(UiText::GAMEPLAY));
        settingsTabButtons[2]->setLabel(Loc::tr(UiText::LANGUAGE));
        settingsTabButtons[3]->setLabel(Loc::tr(UiText::CONTROLS));
    }
    if (settingsCloseBtn) settingsCloseBtn->setLabel(Loc::tr(UiText::CLOSE));
    if (settingsCollapseBtn) settingsCollapseBtn->setLabel(Loc::tr(UiText::BACK));

    if (sliderMaster) sliderMaster->setTitle(Loc::get(LocKey::SETTING_MASTER_VOL));
    if (sliderSfx) sliderSfx->setTitle(Loc::get(LocKey::SETTING_SFX_VOL));
    if (sliderBgm) sliderBgm->setTitle(Loc::get(LocKey::SETTING_BGM_VOL));

    if (settingsAudioButtons.size() >= 2) {
        bool sfxOn = soundManager.getSfxBat();
        bool bgmOn = soundManager.getBgmBat();
        // Nút BẬT/TẮT nhỏ cạnh thanh trượt: bật = đỏ son, tắt = sơn mài
        auto setToggle = [isVi](Button& b, bool on) {
            b.setLabel(on ? (Loc::tr(UiText::ON)) : (Loc::tr(UiText::OFF)));
            b.setKind(on ? TQ::ButtonKind::PRIMARY : TQ::ButtonKind::SECONDARY);
            b.setSelected(false);
        };
        setToggle(*settingsAudioButtons[0], sfxOn);
        setToggle(*settingsAudioButtons[1], bgmOn);
    }

    if (soundboardButtons.size() >= 6) {
        soundboardButtons[0]->setLabel(Loc::tr(UiText::MOVE));
        soundboardButtons[1]->setLabel(Loc::tr(UiText::CAPTURE));
        soundboardButtons[2]->setLabel(Loc::tr(UiText::CHECK));
        soundboardButtons[3]->setLabel(Loc::tr(UiText::WIN));
        soundboardButtons[4]->setLabel(Loc::tr(UiText::WRONG));
        soundboardButtons[5]->setLabel(Loc::tr(UiText::CLICK));
    }

    if (settingsGameplayButtons.size() >= 6) {
        // Tên mục vẽ trên thẻ; nút chỉ mang giá trị. Đang bật = đỏ son.
        auto setValue = [](Button& b, bool on, const std::string& label) {
            b.setLabel(label);
            b.setKind(on ? TQ::ButtonKind::PRIMARY : TQ::ButtonKind::SECONDARY);
            b.setSelected(false);
        };
        const std::string onS = Loc::tr(UiText::ON);
        const std::string offS = Loc::tr(UiText::OFF);
        setValue(*settingsGameplayButtons[0], aiThinkRealistic,
                 aiThinkRealistic ? (Loc::tr(UiText::NATURAL)) : (Loc::tr(UiText::INSTANT)));
        setValue(*settingsGameplayButtons[1], checkAlarmSound, checkAlarmSound ? onS : offS);
        setValue(*settingsGameplayButtons[2], hienGoiY, hienGoiY ? onS : offS);
        setValue(*settingsGameplayButtons[3], hienNuocDiCuoi, hienNuocDiCuoi ? onS : offS);
        setValue(*settingsGameplayButtons[4], hienToaDo, hienToaDo ? onS : offS);
        setValue(*settingsGameplayButtons[5], fullscreenMode,
                 fullscreenMode ? (Loc::tr(UiText::FULLSCREEN)) : (Loc::tr(UiText::WINDOWED)));
    }

    if (settingsLanguageButtons.size() >= 2) {
        settingsLanguageButtons[0]->setLabel(Loc::tr(UiText::VIETNAMESE));
        settingsLanguageButtons[1]->setLabel(Loc::tr(UiText::ENGLISH_2));
    }

    if (settingsControlButtons.size() >= 7) {
        const UiText actionNames[7] = { UiText::ACT_CURSOR_UP, UiText::ACT_CURSOR_DOWN, UiText::ACT_CURSOR_LEFT,
                                        UiText::ACT_CURSOR_RIGHT, UiText::ACT_SELECT_PIECE, UiText::ACT_DESELECT,
                                        UiText::ACT_QUICK_QUIT };
        for (int a = 0; a < 7; ++a) {
            KeyAction act = static_cast<KeyAction>(a);
            std::string actLabel = Loc::tr(actionNames[a]);
            std::string keyVal = (rebindingAction == act)
                ? (Loc::tr(UiText::PRESS_ANY_KEY))
                : KeyConfig::getKeyName(keyConfig.getActionKey(act));
            settingsControlButtons[a]->setLabel(actLabel + ":  " + keyVal);
            settingsControlButtons[a]->setSelected(rebindingAction == act);
        }
    }

    if (settingsControlButtons.size() >= 10) {
        settingsControlButtons[7]->setSelected(keyConfig.currentPreset == KeyPreset::WASD);
        settingsControlButtons[8]->setSelected(keyConfig.currentPreset == KeyPreset::ARROWS);
        settingsControlButtons[9]->setSelected(keyConfig.currentPreset == KeyPreset::IJKL);
    }

    if (settingsBottomButtons.size() >= 2) {
        settingsBottomButtons[0]->setLabel(Loc::get(LocKey::BTN_APPLY_SAVE));
        settingsBottomButtons[0]->setSelected(true);
        settingsBottomButtons[1]->setLabel(Loc::get(LocKey::BTN_RESTORE_DEFAULTS));
        settingsBottomButtons[1]->setSelected(false);
    }

    if (auto b = menuIntro.layButton(0)) {
        b->setLabel(Loc::get(LocKey::BACK));
    }

    if (auto b = menuLoad.layButton(0)) {
        b->setLabel(laCheDoLuu ? Loc::get(LocKey::SAVE_GAME) : Loc::get(LocKey::LOAD_BUTTON));
    }
    if (auto b = menuLoad.layButton(1)) b->setLabel(Loc::get(LocKey::DELETE_BUTTON));
    if (auto b = menuLoad.layButton(2)) b->setLabel(Loc::get(LocKey::BACK));

    if (auto b = menuPlaySub.layButton(0)) b->setLabel(Loc::get(LocKey::PLAY_PVP));
    if (auto b = menuPlaySub.layButton(1)) b->setLabel(Loc::get(LocKey::PLAY_PVAI));
    if (auto b = menuPlaySub.layButton(2)) b->setLabel(Loc::get(LocKey::BACK));

    khoiTaoPlaySetupButtons();
    menuChinh.setFont(fontBold);
    menuLoad.setFont(fontBold);
    menuPlaySub.setFont(fontBold);
}

void GameManager::moMenuPopUp() {
    if (banCo.getKetThuc()) return;
    if (quanDangChon != nullptr) {
        quanDangChon = nullptr;
        cacNuocDiHopLe.clear();
    }
    hienMenuPopUp = true;
    khoiTaoNutTrongGame();
    soundManager.play(SoundType::CLICK);
}

void GameManager::dongMenuPopUp() {
    hienMenuPopUp = false;
    soundManager.play(SoundType::CLICK);
}

void GameManager::moMenuCaiDat(TrangThai trangThaiTruoc) {
    trangThaiTruocSettings = trangThaiTruoc;
    trangThai = TrangThai::SETTINGS_MENU;
    settingsDetailOpen = false;
    settingsSlideProgress = 0.0f;
    rebindingAction = KeyAction::COUNT;
    khoiTaoDashboardSettings();
    capNhatViTriNutCaiDat();
}

void GameManager::capNhatCaiDat(float dt) {
    float target = settingsDetailOpen ? 1.0f : 0.0f;
    float speed = 5.2f;
    if (std::abs(settingsSlideProgress - target) > 0.001f) {
        if (settingsSlideProgress < target) {
            settingsSlideProgress = std::min(target, settingsSlideProgress + dt * speed);
        } else {
            settingsSlideProgress = std::max(target, settingsSlideProgress - dt * speed);
        }
        capNhatViTriNutCaiDat();
    } else {
        if (settingsSlideProgress != target) {
            settingsSlideProgress = target;
            capNhatViTriNutCaiDat();
        }
    }
}

void GameManager::capNhatViTriNutCaiDat() {
    namespace SL = SettingsLayout;
    float t = settingsSlideProgress * settingsSlideProgress * (3.0f - 2.0f * settingsSlideProgress);

    // Cột danh mục (giữa màn hình -> trượt sang trái), cờ hiệu bên trái
    const SL::LeftGeo g = SL::leftGeo(t);
    for (size_t i = 0; i < settingsTabButtons.size() && i < 4; ++i) {
        settingsTabButtons[i]->setPosition(g.colX, g.tabY0 + i * g.tabStep);
        settingsTabButtons[i]->setSize(g.colW, g.tabH);
    }

    if (settingsCloseBtn) {
        settingsCloseBtn->setPosition(g.colX + (g.colW - 220.0f) / 2.0f, g.py + g.ph - 62.0f);
        settingsCloseBtn->setSize(220.0f, 44.0f);
    }
    if (settingsCollapseBtn) {
        const SL::LeftGeo d = SL::leftGeo(1.0f);
        settingsCollapseBtn->setPosition(d.colX, 645.0f);
        settingsCollapseBtn->setSize(d.colW, 44.0f);
    }

    float rightPanelX = lerpVal(1220.0f, 380.0f, t);
    float offX = rightPanelX - 380.0f;
    float cx = SL::CX + offX;

    // Âm thanh: mỗi kênh một thẻ, thanh trượt + nút BẬT/TẮT cạnh nhau
    Slider* sliders[3] = { sliderMaster.get(), sliderSfx.get(), sliderBgm.get() };
    for (int i = 0; i < 3; ++i) {
        if (!sliders[i]) continue;
        float cy = SL::audioCardY(i);
        bool hasToggle = (i > 0);
        float w = SL::CW - 40.0f - (hasToggle ? SL::TOGGLE_W + 20.0f : 0.0f);
        sliders[i]->setShowHeader(false);
        sliders[i]->setPosition(cx + 20.0f, cy + SL::AUDIO_TRACK_DY);
        sliders[i]->setWidth(w);
    }
    for (size_t i = 0; i < settingsAudioButtons.size() && i < 2; ++i) {
        float cy = SL::audioCardY(static_cast<int>(i) + 1);
        float trackMid = cy + SL::AUDIO_TRACK_DY + 9.0f;
        settingsAudioButtons[i]->setPosition(cx + SL::CW - 20.0f - SL::TOGGLE_W, trackMid - SL::TOGGLE_H / 2.0f);
        settingsAudioButtons[i]->setSize(SL::TOGGLE_W, SL::TOGGLE_H);
    }
    {
        const float n = static_cast<float>(soundboardButtons.size());
        const float gap = 10.0f;
        const float sbW = n > 0 ? (SL::CW - 40.0f - gap * (n - 1.0f)) / n : 0.0f;
        for (size_t i = 0; i < soundboardButtons.size(); ++i) {
            soundboardButtons[i]->setPosition(cx + 20.0f + i * (sbW + gap), SL::SB_Y + 50.0f);
            soundboardButtons[i]->setSize(sbW, 40.0f);
        }
    }

    // Lối chơi: 2 cột x 3 thẻ, nút giá trị nằm bên phải mỗi thẻ
    if (settingsGameplayButtons.size() >= 6) {
        const int order[6] = { 0, 1, 2, 4, 3, 5 };
        for (int slot = 0; slot < 6; ++slot) {
            float x = SL::gpColX(slot / 3) + offX;
            float y = SL::gpRowY(slot % 3);
            auto& b = settingsGameplayButtons[order[slot]];
            b->setPosition(x + SL::GP_COL_W - 14.0f - SL::GP_VAL_W, y + (SL::GP_H - SL::GP_VAL_H) / 2.0f);
            b->setSize(SL::GP_VAL_W, SL::GP_VAL_H);
        }
    }

    // Ngôn ngữ: cả thẻ là vùng nhấp
    for (size_t i = 0; i < settingsLanguageButtons.size() && i < 2; ++i) {
        settingsLanguageButtons[i]->setPosition(SL::gpColX(static_cast<int>(i)) + offX, SL::LANG_Y);
        settingsLanguageButtons[i]->setSize(SL::GP_COL_W, SL::LANG_H);
    }

    // Điều khiển: 3 bộ phím sẵn có + 7 ô đổi phím (2 cột)
    if (settingsControlButtons.size() >= 10) {
        const float pW = 110.0f, pH = 36.0f, pGap = 10.0f;
        float pX = cx + SL::CW - 18.0f - (3.0f * pW + 2.0f * pGap);
        float pY = SL::CT_PRE_Y + (SL::CT_PRE_H - pH) / 2.0f;
        for (int k = 0; k < 3; ++k) {
            settingsControlButtons[7 + k]->setPosition(pX + k * (pW + pGap), pY);
            settingsControlButtons[7 + k]->setSize(pW, pH);
        }
        const float kGap = 16.0f;
        const float kW = (SL::CW - 40.0f - kGap) / 2.0f;
        const float kH = 38.0f, kStep = 46.0f;
        const float kY0 = SL::CT_KEY_Y + 44.0f;
        for (int a = 0; a < 7; ++a) {
            int col = (a < 4) ? 0 : 1;
            int row = (a < 4) ? a : a - 4;
            settingsControlButtons[a]->setPosition(cx + 20.0f + col * (kW + kGap), kY0 + row * kStep);
            settingsControlButtons[a]->setSize(kW, kH);
        }
    }

    // Hai nút cuối bảng
    if (settingsBottomButtons.size() >= 2) {
        float bY = 645.0f;
        float bW = 220.0f;
        float bGap = 20.0f;
        float bStartX = 380.0f + (710.0f - (2.0f * bW + bGap)) / 2.0f + offX;
        settingsBottomButtons[0]->setPosition(bStartX, bY);
        settingsBottomButtons[0]->setSize(bW, 44.0f);
        settingsBottomButtons[1]->setPosition(bStartX + bW + bGap, bY);
        settingsBottomButtons[1]->setSize(bW, 44.0f);
    }
}

void GameManager::khoiTaoDashboardSettings() {
    settingsTabButtons.clear();
    settingsAudioButtons.clear();
    settingsGraphicsButtons.clear();
    settingsGameplayButtons.clear();
    settingsLanguageButtons.clear();
    settingsControlButtons.clear();
    settingsBottomButtons.clear();
    soundboardButtons.clear();

    bool isVi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& f = getMenuFont(true, false);
    sf::Font& fBold = getMenuFont(true, true);

    // 1. Four Category Tabs: Sound, Gameplay, Language, Controls
    settingsTabButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 380.0f, 58.0f, Loc::tr(UiText::SOUND), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        activeSettingsTab = SettingsTab::SOUND;
        settingsDetailOpen = true;
        rebindingAction = KeyAction::COUNT;
    }));
    settingsTabButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 380.0f, 58.0f, Loc::tr(UiText::GAMEPLAY), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        activeSettingsTab = SettingsTab::GAMEPLAY;
        settingsDetailOpen = true;
        rebindingAction = KeyAction::COUNT;
    }));
    settingsTabButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 380.0f, 58.0f, Loc::tr(UiText::LANGUAGE), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        activeSettingsTab = SettingsTab::LANGUAGE;
        settingsDetailOpen = true;
        rebindingAction = KeyAction::COUNT;
    }));
    settingsTabButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 380.0f, 58.0f, Loc::tr(UiText::CONTROLS), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        activeSettingsTab = SettingsTab::CONTROLS;
        settingsDetailOpen = true;
        rebindingAction = KeyAction::COUNT;
    }));

    for (auto& btn : settingsTabButtons) {
        btn->setCharacterSize(16);
        btn->setColors(sf::Color(250, 235, 180), sf::Color(255, 245, 190), sf::Color(255, 250, 210));
    }

    // Close button (when centered popup)
    settingsCloseBtn = std::make_unique<Button>(0.0f, 0.0f, 220.0f, 44.0f, Loc::tr(UiText::CLOSE), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = trangThaiTruocSettings;
        if (trangThai == TrangThai::DANG_CHOI) {
            hienMenuPopUp = true;
        }
    });
    settingsCloseBtn->setCharacterSize(15);
    settingsCloseBtn->setColors(sf::Color(240, 220, 180), sf::Color(255, 240, 190), sf::Color(255, 250, 210));

    // Collapse button (when slid to left)
    settingsCollapseBtn = std::make_unique<Button>(0.0f, 0.0f, 224.0f, 44.0f, Loc::tr(UiText::BACK), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        settingsDetailOpen = false;
        rebindingAction = KeyAction::COUNT;
    });
    settingsCollapseBtn->setCharacterSize(15);
    settingsCollapseBtn->setColors(sf::Color(240, 220, 180), sf::Color(255, 240, 190), sf::Color(255, 250, 210));

    // 2. Sound Controls (Symmetrical 540px Width)
    const float audioCtrlW = 540.0f;
    sliderMaster = std::make_unique<Slider>(0.0f, 0.0f, audioCtrlW, 18.0f, 0.0f, 100.0f,
        soundManager.getMasterVolume(), Loc::get(LocKey::SETTING_MASTER_VOL), fBold,
        [this](float val) { soundManager.setMasterVolume(val); });

    settingsAudioButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, audioCtrlW, 40.0f, "", fBold, [this]() {
        soundManager.setSfxBat(!soundManager.getSfxBat());
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsAudioButtons.back()->setCharacterSize(14);

    sliderSfx = std::make_unique<Slider>(0.0f, 0.0f, audioCtrlW, 18.0f, 0.0f, 100.0f,
        soundManager.getSfxVolume(), Loc::get(LocKey::SETTING_SFX_VOL), fBold,
        [this](float val) { soundManager.setSfxVolume(val); });

    settingsAudioButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, audioCtrlW, 40.0f, "", fBold, [this]() {
        soundManager.setBgmBat(!soundManager.getBgmBat());
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsAudioButtons.back()->setCharacterSize(14);

    sliderBgm = std::make_unique<Slider>(0.0f, 0.0f, audioCtrlW, 18.0f, 0.0f, 100.0f,
        soundManager.getBgmVolume(), Loc::get(LocKey::SETTING_BGM_VOL), fBold,
        [this](float val) { soundManager.setBgmVolume(val); });

    // Soundboard Test Buttons (6 buttons evenly distributed across 540px)
    const float sbW = 80.0f;
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::MOVE), fBold, [this]() { soundManager.play(SoundType::MOVE); }));
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::CAPTURE), fBold, [this]() { soundManager.play(SoundType::CAPTURE); }));
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::CHECK), fBold, [this]() { soundManager.play(SoundType::CHECK); }));
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::WIN), fBold, [this]() { soundManager.play(SoundType::VICTORY); }));
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::WRONG), fBold, [this]() { soundManager.play(SoundType::WRONG); }));
    soundboardButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, sbW, 40.0f, Loc::tr(UiText::CLICK), fBold, [this]() { soundManager.play(SoundType::CLICK); }));
    for (auto& sb : soundboardButtons) sb->setCharacterSize(12);

    // 3. Gameplay Controls (7 buttons)
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        aiThinkRealistic = !aiThinkRealistic;
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        checkAlarmSound = !checkAlarmSound;
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        hienGoiY = !hienGoiY;
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        hienNuocDiCuoi = !hienNuocDiCuoi;
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        hienToaDo = !hienToaDo;
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    settingsGameplayButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 42.0f, "", fBold, [this]() {
        fullscreenMode = !fullscreenMode;
        apDungCheDoManHinh();
        soundManager.play(SoundType::CLICK);
        capNhatNhanNut();
    }));
    for (auto& gb : settingsGameplayButtons) gb->setCharacterSize(13);

    // 4. Language Selection Buttons (2 cards)
    settingsLanguageButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 330.0f, 345.0f, "", fBold, [this]() {
        Loc::setLanguage(Language::TIENG_VIET);
        capNhatFontTheoNgonNgu();
        capNhatNhanNut();
        soundManager.play(SoundType::CLICK);
        hienToast("Đã chọn ngôn ngữ: Tiếng Việt");
    }));
    settingsLanguageButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 330.0f, 345.0f, "", fBold, [this]() {
        Loc::setLanguage(Language::ENGLISH);
        capNhatFontTheoNgonNgu();
        capNhatNhanNut();
        soundManager.play(SoundType::CLICK);
        hienToast("Language set to: English");
    }));

    // 5. Controls Tab (7 action keybinds + 3 presets)
    for (int a = 0; a < 7; ++a) {
        KeyAction act = static_cast<KeyAction>(a);
        settingsControlButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 315.0f, 38.0f, "", fBold, [this, act]() {
            rebindingAction = act;
            capNhatNhanNut();
            soundManager.play(SoundType::CLICK);
        }));
        settingsControlButtons.back()->setCharacterSize(13);
    }
    // Presets
    settingsControlButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 98.0f, 38.0f, "WASD", fBold, [this]() {
        keyConfig.setPreset(KeyPreset::WASD);
        rebindingAction = KeyAction::COUNT;
        capNhatNhanNut();
        soundManager.play(SoundType::CLICK);
    }));
    settingsControlButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 98.0f, 38.0f, "Arrows", fBold, [this]() {
        keyConfig.setPreset(KeyPreset::ARROWS);
        rebindingAction = KeyAction::COUNT;
        capNhatNhanNut();
        soundManager.play(SoundType::CLICK);
    }));
    settingsControlButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 98.0f, 38.0f, "IJKL", fBold, [this]() {
        keyConfig.setPreset(KeyPreset::IJKL);
        rebindingAction = KeyAction::COUNT;
        capNhatNhanNut();
        soundManager.play(SoundType::CLICK);
    }));
    for (size_t i = 7; i < settingsControlButtons.size(); ++i) {
        settingsControlButtons[i]->setCharacterSize(13);
    }

    // 6. Bottom action buttons in right panel
    settingsBottomButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 220.0f, 44.0f, Loc::get(LocKey::BTN_APPLY_SAVE), fBold, [this]() {
        luuCaiDat();
        soundManager.play(SoundType::VICTORY);
        hienToast(Loc::tr(UiText::SETTINGS_SAVED));
    }));
    settingsBottomButtons.push_back(std::make_unique<Button>(0.0f, 0.0f, 220.0f, 44.0f, Loc::get(LocKey::BTN_RESTORE_DEFAULTS), fBold, [this]() {
        khoiPhucCaiDatMacDinh();
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::RESTORED_DEFAULTS));
    }));
    for (auto& btn : settingsBottomButtons) {
        btn->setCharacterSize(14);
        btn->setColors(sf::Color(240, 220, 180), sf::Color(255, 240, 190), sf::Color(255, 250, 210));
    }
    if (!settingsBottomButtons.empty()) settingsBottomButtons[0]->setKind(TQ::ButtonKind::PRIMARY);

    capNhatNhanNut();
    capNhatViTriNutCaiDat();
}

void GameManager::khoiTaoNutTrongGame() {
    inGameButtons.clear();
    inGameRightButtons.clear();
    inGameMenuButtons.clear();

    // 1. In-game Left Panel Action Buttons (Player 1 / Red)
    // Row 1: Resign for Player 1 (Red), full card width (no draw offer)
    if (cheDoChoi != CheDoChoi::VOI_MAY || aiPlayerSide == Mau::DO) {
        auto btnResign = std::make_unique<Button>(26.0f, 262.0f, 240.0f, 36.0f, Loc::get(LocKey::SURRENDER), font, [this]() {
            thucHienDauHang(Mau::DO);
        });
        btnResign->setCharacterSize(14);
        btnResign->setColors(sf::Color(75, 32, 32, 240), sf::Color(110, 45, 45, 255), sf::Color(55, 22, 22, 255));
        inGameButtons.push_back(std::move(btnResign));
    }

    // Help '?' button, below the match info panel (it used to sit under it)
    auto btnHelp = std::make_unique<Button>(26.0f, 730.0f, 42.0f, 38.0f, "?", fontBold, [this]() {
        soundManager.play(SoundType::CLICK);
        hienToast(Loc::tr(UiText::WASD_ARROWS_SELECT_ENTER_SPACE_MOVE_ESC));
    });
    btnHelp->setCharacterSize(16);
    btnHelp->setColors(sf::Color(65, 55, 35, 240), sf::Color(105, 90, 55, 255), sf::Color(45, 38, 25, 255));
    inGameButtons.push_back(std::move(btnHelp));

    // Match Menu [ESC] button next to the help button
    auto btnOpen = std::make_unique<Button>(76.0f, 730.0f, 190.0f, 38.0f, Loc::get(LocKey::BTN_GAME_MENU), font, [this]() {
        moMenuPopUp();
    });
    btnOpen->setCharacterSize(14);
    btnOpen->setColors(sf::Color(45, 70, 115, 250), sf::Color(65, 100, 160, 255), sf::Color(30, 50, 85, 255));
    inGameButtons.push_back(std::move(btnOpen));

    // 2. In-game Right Panel Action Buttons (Player 2 / Black)
    // Row 1: Resign for Player 2 (Black), full card width (no draw offer)
    if (cheDoChoi != CheDoChoi::VOI_MAY || aiPlayerSide == Mau::DEN) {
        auto btnResignP2 = std::make_unique<Button>(934.0f, 262.0f, 240.0f, 36.0f, Loc::get(LocKey::SURRENDER), font, [this]() {
            thucHienDauHang(Mau::DEN);
        });
        btnResignP2->setCharacterSize(14);
        btnResignP2->setColors(sf::Color(75, 32, 32, 240), sf::Color(110, 45, 45, 255), sf::Color(55, 22, 22, 255));
        inGameRightButtons.push_back(std::move(btnResignP2));
    }

    // 3. Draw Offer Dialog Buttons
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    btnAcceptDraw = std::make_unique<Button>(410.0f, 430.0f, 170.0f, 44.0f,
        Loc::tr(UiText::ACCEPT_DRAW), font, [this]() {
        chapNhanHoa();
    });
    btnAcceptDraw->setCharacterSize(15);
    btnAcceptDraw->setColors(sf::Color(45, 95, 65, 250), sf::Color(65, 135, 95, 255), sf::Color(35, 75, 50, 255));

    btnDeclineDraw = std::make_unique<Button>(620.0f, 430.0f, 170.0f, 44.0f,
        Loc::tr(UiText::DECLINE), font, [this]() {
        tuChoiHoa();
    });
    btnDeclineDraw->setCharacterSize(15);
    btnDeclineDraw->setColors(sf::Color(95, 45, 45, 250), sf::Color(135, 65, 65, 255), sf::Color(75, 35, 35, 255));

    // 2. Pause menu (quân lệnh): five full-width rows in the right column.
    //    Geometry lives in PauseLayout so the drawn rect and the hit-test match.
    sf::Font& fBtn = getMenuFont(vi, true);
    auto themNutTamDung = [&](int row, const std::string& label, TQ::ButtonKind kind,
                              std::function<void()> onClick) {
        auto b = std::make_unique<Button>(PauseLayout::COL_X,
            PauseLayout::BTN_Y + PauseLayout::BTN_STEP * static_cast<float>(row),
            PauseLayout::COL_W, PauseLayout::BTN_H, label, fBtn, std::move(onClick));
        b->setCharacterSize(16);
        b->setKind(kind);
        inGameMenuButtons.push_back(std::move(b));
    };

    themNutTamDung(0, Loc::get(LocKey::RESUME), TQ::ButtonKind::PRIMARY, [this]() {
        dongMenuPopUp();
    });
    themNutTamDung(1, Loc::get(LocKey::NEW_GAME), TQ::ButtonKind::SECONDARY, [this]() {
        dongMenuPopUp();
        batDauTroChoiMoi(cheDoChoi);
    });
    themNutTamDung(2, Loc::get(LocKey::SAVE_GAME), TQ::ButtonKind::SECONDARY, [this]() {
        dongMenuPopUp();
        thucHienLuuGame();
    });
    themNutTamDung(3, Loc::tr(UiText::SETTINGS), TQ::ButtonKind::SECONDARY, [this]() {
        dongMenuPopUp();
        moMenuCaiDat(TrangThai::DANG_CHOI);
        soundManager.play(SoundType::CLICK);
    });
    themNutTamDung(4, Loc::get(LocKey::BACK_MENU), TQ::ButtonKind::DANGER, [this]() {
        dongMenuPopUp();
        matchMenuTuDangChoi = false;
        quayLaiMenu();
    });
}

void GameManager::khoiTaoNutPopup() {
    popupButtons.clear();
    const float dw = 600.0f;
    const float dh = 404.0f; // khung ôm sát bảng tổng kết + hàng nút
    const float dx = (1200.0f - dw) / 2.0f;
    const float dy = (800.0f - dh) / 2.0f;
    const float pw = 132.0f;
    const float ph = 44.0f;
    const float gap = 10.0f;
    const float startX = dx + (dw - (pw * 4.0f + gap * 3.0f)) / 2.0f;
    const float py = dy + 322.0f;

    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBtn = getMenuFont(tiengViet, true);

    auto& assetMgr = AssetManager::get();

    // 1. Play Again
    std::string againLabel = Loc::get(LocKey::PLAY_AGAIN);
    auto btnAgain = std::make_unique<Button>(startX, py, pw, ph, againLabel, fBtn, [this]() {
        soundManager.play(SoundType::CLICK);
        if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
            netManager.disconnect();
            khoiTaoOnlineSetupButtons();
            trangThai = TrangThai::ONLINE_SETUP;
        } else {
            batDauTroChoiMoi(cheDoChoi);
        }
    });
    btnAgain->setCharacterSize(13);
    btnAgain->setColors(sf::Color(35, 125, 75, 245), sf::Color(45, 165, 95, 255), sf::Color(25, 95, 55, 255));
    btnAgain->setKind(TQ::ButtonKind::PRIMARY);
    if (assetMgr.texture(TextureId::TB_ICON_PLAY_01A).getSize().x > 0) btnAgain->setIcon(&assetMgr.texture(TextureId::TB_ICON_PLAY_01A));
    popupButtons.push_back(std::move(btnAgain));

    // 2. Match Replay (Xem lại)
    std::string replayLabel = tiengViet ? "Xem lại (R)" : "Replay (R)";
    auto btnReplay = std::make_unique<Button>(startX + (pw + gap), py, pw, ph, replayLabel, fBtn, [this]() {
        soundManager.play(SoundType::CLICK);
        tuDongLuuReplay();
        ReplayRecord rec;
        if (ReplayManager::loadReplay("replays/replay_1.rep", rec) && !rec.moves.empty()) {
            batDauReplay(rec, true);
        } else {
            bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
            hienToast(vi ? "Chưa có nước đi để xem lại!" : "No moves to replay!");
        }
    });
    btnReplay->setCharacterSize(13);
    btnReplay->setKind(TQ::ButtonKind::SECONDARY);
    popupButtons.push_back(std::move(btnReplay));

    // 3. View Board (Xem bàn cờ)
    std::string viewLabel = Loc::tr(UiText::VIEW_BOARD_V);
    auto btnView = std::make_unique<Button>(startX + (pw + gap) * 2.0f, py, pw, ph, viewLabel, fBtn, [this]() {
        soundManager.play(SoundType::CLICK);
        xemBanCoSauKetThuc = true;
    });
    btnView->setCharacterSize(13);
    btnView->setKind(TQ::ButtonKind::BLUE);
    popupButtons.push_back(std::move(btnView));

    // 4. Back to Main Menu
    std::string backLabel = Loc::get(LocKey::BACK_MENU);
    auto btnBack = std::make_unique<Button>(startX + (pw + gap) * 3.0f, py, pw, ph, backLabel, fBtn, [this]() {
        soundManager.play(SoundType::CLICK);
        quayLaiMenu();
    });
    btnBack->setCharacterSize(13);
    btnBack->setKind(TQ::ButtonKind::DANGER);
    if (assetMgr.texture(TextureId::TB_ICON_CROSS_01A).getSize().x > 0) btnBack->setIcon(&assetMgr.texture(TextureId::TB_ICON_CROSS_01A));
    popupButtons.push_back(std::move(btnBack));
}

    // Config persistence
void GameManager::luuCaiDat() {
    std::ofstream f("config.cfg");
    if (!f.is_open()) return;

    f << "# Chinese Chess Commercial Configuration\n";
    f << "masterVolume=" << soundManager.getMasterVolume() << "\n";
    f << "sfxBat=" << (soundManager.getSfxBat() ? 1 : 0) << "\n";
    f << "sfxVolume=" << soundManager.getSfxVolume() << "\n";
    f << "bgmBat=" << (soundManager.getBgmBat() ? 1 : 0) << "\n";
    f << "bgmVolume=" << soundManager.getBgmVolume() << "\n";
    f << "boardTheme=" << static_cast<int>(boardTheme) << "\n";
    f << "pieceStyle=" << static_cast<int>(pieceStyle) << "\n";
    f << "hienGoiY=" << (hienGoiY ? 1 : 0) << "\n";
    f << "hienNuocDiCuoi=" << (hienNuocDiCuoi ? 1 : 0) << "\n";
    f << "hienToaDo=" << (hienToaDo ? 1 : 0) << "\n";
    f << "fullscreenMode=" << (fullscreenMode ? 1 : 0) << "\n";
    f << "language=" << ((Loc::getLanguage() == Language::TIENG_VIET) ? 1 : 0) << "\n";
    f << "aiRealistic=" << (aiThinkRealistic ? 1 : 0) << "\n";
    f << "checkAlarm=" << (checkAlarmSound ? 1 : 0) << "\n";
    f << "keyUp=" << static_cast<int>(keyConfig.keyUp) << "\n";
    f << "keyDown=" << static_cast<int>(keyConfig.keyDown) << "\n";
    f << "keyLeft=" << static_cast<int>(keyConfig.keyLeft) << "\n";
    f << "keyRight=" << static_cast<int>(keyConfig.keyRight) << "\n";
    f << "keySelect=" << static_cast<int>(keyConfig.keySelect) << "\n";
    f << "keyDeselect=" << static_cast<int>(keyConfig.keyDeselect) << "\n";
    f << "keyQuit=" << static_cast<int>(keyConfig.keyQuit) << "\n";
    f << "atmosphereStyle=" << static_cast<int>(atmosphere.getStyle()) << "\n";
    f << "atmosphereDensity=" << atmosphere.getDensity() << "\n";
}

void GameManager::docCaiDat() {
    std::ifstream f("config.cfg");
    if (!f.is_open()) return;

    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        try {
            if (key == "masterVolume") {
                float v = std::stof(val);
                soundManager.setMasterVolume(v);
                if (sliderMaster) sliderMaster->setValue(v);
            }
            else if (key == "sfxBat") soundManager.setSfxBat(std::stoi(val) == 1);
            else if (key == "sfxVolume") {
                float v = std::stof(val);
                soundManager.setSfxVolume(v);
                if (sliderSfx) sliderSfx->setValue(v);
            }
            else if (key == "bgmBat") soundManager.setBgmBat(std::stoi(val) == 1);
            else if (key == "bgmVolume") {
                float v = std::stof(val);
                soundManager.setBgmVolume(v);
                if (sliderBgm) sliderBgm->setValue(v);
            }
            else if (key == "boardTheme") boardTheme = static_cast<BoardTheme>(std::stoi(val));
            else if (key == "pieceStyle") pieceStyle = static_cast<PieceStyle>(std::stoi(val));
            else if (key == "hienGoiY") hienGoiY = (std::stoi(val) == 1);
            else if (key == "hienNuocDiCuoi") hienNuocDiCuoi = (std::stoi(val) == 1);
            else if (key == "hienToaDo") hienToaDo = (std::stoi(val) == 1);
            else if (key == "fullscreenMode") fullscreenMode = (std::stoi(val) == 1);
            else if (key == "language") Loc::setLanguage((std::stoi(val) == 1) ? Language::TIENG_VIET : Language::ENGLISH);
            else if (key == "aiRealistic") aiThinkRealistic = (std::stoi(val) == 1);
            else if (key == "checkAlarm") checkAlarmSound = (std::stoi(val) == 1);
            else if (key == "keyUp") keyConfig.keyUp = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keyDown") keyConfig.keyDown = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keyLeft") keyConfig.keyLeft = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keyRight") keyConfig.keyRight = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keySelect") keyConfig.keySelect = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keyDeselect") keyConfig.keyDeselect = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "keyQuit") keyConfig.keyQuit = static_cast<sf::Keyboard::Key>(std::stoi(val));
            else if (key == "atmosphereStyle") atmosphere.setStyle(static_cast<AtmosphereStyle>(std::stoi(val)));
            else if (key == "atmosphereDensity") {
                float d = std::stof(val);
                atmosphere.setDensity(d);
            }
            else if (key == "p1Aura" || key == "p2Aura") {
                // Deprecated: silently ignored for backward compatibility
            }
        } catch (...) {}
    }
}

void GameManager::khoiPhucCaiDatMacDinh() {
    soundManager.setMasterVolume(80.0f);
    soundManager.setSfxBat(true);
    soundManager.setSfxVolume(80.0f);
    soundManager.setBgmBat(true);
    soundManager.setBgmVolume(50.0f);

    atmosphere.setStyle(AtmosphereStyle::BAMBOO_LEAVES);
    atmosphere.setDensity(50.0f);

    if (sliderMaster) sliderMaster->setValue(80.0f);
    if (sliderSfx) sliderSfx->setValue(80.0f);
    if (sliderBgm) sliderBgm->setValue(50.0f);

    boardTheme = BoardTheme::CLASSIC_WOOD;
    pieceStyle = PieceStyle::REALISTIC_WOOD;
    hienGoiY = true;
    hienNuocDiCuoi = true;
    hienToaDo = true;
    aiThinkRealistic = true;
    checkAlarmSound = true;
    keyConfig.setPreset(KeyPreset::WASD);

    if (fullscreenMode) {
        fullscreenMode = false;
        apDungCheDoManHinh();
    }

    capNhatNhanNut();
}

void GameManager::capNhatViewManHinh() {
    sf::Vector2u winSz = window.getSize();
    if (winSz.x == 0 || winSz.y == 0) return;

    const float baseWidth = 1200.0f;
    const float baseHeight = 800.0f;
    const float targetRatio = baseWidth / baseHeight; // 1.5f

    float windowWidth = static_cast<float>(winSz.x);
    float windowHeight = static_cast<float>(winSz.y);
    float windowRatio = windowWidth / windowHeight;

    sf::View view(sf::FloatRect(0.0f, 0.0f, baseWidth, baseHeight));
    if (windowRatio >= targetRatio) {
        float viewportW = targetRatio / windowRatio;
        float viewportX = (1.0f - viewportW) / 2.0f;
        view.setViewport(sf::FloatRect(viewportX, 0.0f, viewportW, 1.0f));
    } else {
        float viewportH = windowRatio / targetRatio;
        float viewportY = (1.0f - viewportH) / 2.0f;
        view.setViewport(sf::FloatRect(0.0f, viewportY, 1.0f, viewportH));
    }

    if (screenShakeTimer > 0.0f) {
        float shakeFactor = screenShakeIntensity * (screenShakeTimer / 0.45f);
        float sx = (static_cast<float>(rand() % 100) / 50.0f - 1.0f) * shakeFactor;
        float sy = (static_cast<float>(rand() % 100) / 50.0f - 1.0f) * shakeFactor;
        view.setCenter(baseWidth / 2.0f + sx, baseHeight / 2.0f + sy);
    }

    window.setView(view);
}

void GameManager::apDungCheDoManHinh() {
    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    if (fullscreenMode) {
        window.create(desktop, "Co Tuong - Chinese Chess (HCMUS OOP)", sf::Style::Fullscreen);
    } else {
        unsigned int targetW = 1200;
        unsigned int targetH = 800;
        if (desktop.width < targetW || desktop.height < targetH) {
            targetW = std::min(1200u, desktop.width > 60u ? desktop.width - 60u : desktop.width);
            targetH = std::min(800u, desktop.height > 80u ? desktop.height - 80u : desktop.height);
        }
        window.create(sf::VideoMode(targetW, targetH), "Co Tuong - Chinese Chess (HCMUS OOP)", sf::Style::Default);
        if (desktop.width > window.getSize().x && desktop.height > window.getSize().y) {
            window.setPosition(sf::Vector2i(
                static_cast<int>((desktop.width - window.getSize().x) / 2),
                static_cast<int>((desktop.height - window.getSize().y) / 2)
            ));
        }
    }
    window.setFramerateLimit(60);
    window.setVerticalSyncEnabled(true);
    window.setMouseCursorVisible(false);
    capNhatViewManHinh();
}

void GameManager::batDauPvp() {
    std::string n1 = inputP1Name->getValue();
    if (n1.empty()) n1 = (Loc::tr(UiText::PLAYER_1));
    std::string n2 = inputP2Name->getValue();
    if (n2.empty()) n2 = (Loc::tr(UiText::PLAYER_2));

    if (pvpFirstPlayer == 1) {
        tenNguoiChoiDo = n1;
        nhanVatDo = p1CharIndex;
        tenNguoiChoiDen = n2;
        nhanVatDen = p2CharIndex;
    } else {
        tenNguoiChoiDo = n2;
        nhanVatDo = p2CharIndex;
        tenNguoiChoiDen = n1;
        nhanVatDen = p1CharIndex;
    }

    batDauTroChoiMoi(CheDoChoi::HAI_NGUOI);
    std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
        ? (tenNguoiChoiDo + " cầm quân ĐỎ đi trước!")
        : (tenNguoiChoiDo + " plays RED and moves first!");
    hienToast(msg);
}

void GameManager::batDauPvai() {
    std::string n = inputAiPlayerName->getValue();
    if (n.empty()) n = (Loc::tr(UiText::PLAYER));

    Mau chosenSide = Mau::DO;
    if (aiFirstChoice == 0) chosenSide = Mau::DO;
    else if (aiFirstChoice == 1) chosenSide = Mau::DEN;
    else chosenSide = (turnRandomizer.flip() == TurnResult::PLAYER1_RED) ? Mau::DO : Mau::DEN;

    aiPlayerSide = chosenSide;
    
    std::string aiName = "AI (" + Loc::get((aiDifficulty == DoKho::DE) ? LocKey::DIFF_EASY : ((aiDifficulty == DoKho::TRUNG_BINH) ? LocKey::DIFF_MED : LocKey::DIFF_HARD)) + ")";

    if (chosenSide == Mau::DO) {
        tenNguoiChoiDo = n;
        nhanVatDo = aiPlayerCharIndex;
        tenNguoiChoiDen = aiName;
        nhanVatDen = layNhanVatAI();
    } else {
        tenNguoiChoiDo = aiName;
        nhanVatDo = layNhanVatAI();
        tenNguoiChoiDen = n;
        nhanVatDen = aiPlayerCharIndex;
    }

    batDauTroChoiMoi(CheDoChoi::VOI_MAY);
    std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
        ? (tenNguoiChoiDo + " cầm quân ĐỎ đi trước!")
        : (tenNguoiChoiDo + " plays RED and moves first!");
    hienToast(msg);
}

void GameManager::batDauTroChoiMoi(CheDoChoi cheDo, unsigned int coUpSeedOverride) {
    cheDoChoi = cheDo;
    dangXemReplay = false;
    replayAutoPlay = false;
    daLuuReplayTranNay = false;

    if (cheDo == CheDoChoi::DEMO_2XE_2VOI) {
        banCo.khoiTao2XeVa2Voi();
        viTriConTro = sf::Vector2i(9, 0);
        hienToast(Loc::get(LocKey::PLAY_DEMO));
    } else if (chonCheDoCoUp) {
        banCo.khoiTaoCoUp(coUpSeedOverride);
        viTriConTro = sf::Vector2i(9, 4);
    } else {
        banCo.lamMoi();
        viTriConTro = sf::Vector2i(9, 4);
    }

    quanDangChon = nullptr;
    cacNuocDiHopLe.clear();
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();
    trangThai = TrangThai::DANG_CHOI;
    hienMenuPopUp = false;
    hienPopupXinHoa = false;
    victoryParticlesActive = false;
    victoryParticles.clear();
    defeatParticlesActive = false;
    defeatParticles.clear();
    screenShakeTimer = 0.0f;
    viTriQuanRung = sf::Vector2i(-1, -1);
    thoiGianRungQuan = 0.0f;
    khoiTaoNutTrongGame();
    
    thoiGianConDo = thoiGianVanDau;
    thoiGianConDen = thoiGianVanDau;
    dtClock.restart();
    
    aiSearchToken++;
    aiEngine.cancel();
    aiDangSuyNghi = false;
    thoiGianChoAI = 0.0f;
    lyDoKetThuc = "";
    loaiKetThuc = KetThucLyDo::CHUA_KET_THUC;
    daPhatAmKetThuc = false;
    xemBanCoSauKetThuc = false;
    toastTimer = 0.0f;

    soundManager.play(SoundType::MOVE);
}

    // Save and load
std::string GameManager::layDuongDanSlot(int slotIndex) const {
    if (slotIndex == 0) return "saves/slot1.txt";
    if (slotIndex == 1) return "saves/slot2.txt";
    return "saves/slot3.txt";
}

void GameManager::capNhatThongTinSlots() {
    try {
        fs::create_directories("saves");
    } catch (...) {}

    for (int i = 0; i < 3; ++i) {
        std::string path = layDuongDanSlot(i);
        std::string metaPath = path + ".meta";
        SaveSlotInfo& info = slotInfos[i];

        if (fs::exists(path)) {
            info.tonTai = true;
            info.thoiGian = layThoiGianHienTai();
            info.tenCheDo = "Classic Match";
            info.tenDo = "Red";
            info.tenDen = "Black";
            info.soNuoc = 0;
            info.luot = Mau::DO;

            if (fs::exists(metaPath)) {
                std::ifstream mf(metaPath);
                if (mf.is_open()) {
                    std::getline(mf, info.thoiGian);
                    std::getline(mf, info.tenCheDo);
                    std::getline(mf, info.tenDo);
                    std::getline(mf, info.tenDen);
                    std::string soNuocStr, luotStr;
                    if (std::getline(mf, soNuocStr)) info.soNuoc = std::atoi(soNuocStr.c_str());
                    if (std::getline(mf, luotStr)) info.luot = (luotStr == "DEN") ? Mau::DEN : Mau::DO;
                }
            }
        } else {
            info.tonTai = false;
        }
    }
}

void GameManager::luuVaoSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= 3) return;
    try {
        fs::create_directories("saves");
    } catch (...) {}

    std::string path = layDuongDanSlot(slotIndex);
    if (banCo.luuFile(path)) {
        std::string metaPath = path + ".meta";
        std::ofstream mf(metaPath);
        if (mf.is_open()) {
            mf << layThoiGianHienTai() << "\n";
            mf << ((cheDoChoi == CheDoChoi::HAI_NGUOI) ? "PvP" : ((cheDoChoi == CheDoChoi::VOI_MAY) ? "PvAI" : "Demo")) << "\n";
            mf << tenNguoiChoiDo << "\n";
            mf << tenNguoiChoiDen << "\n";
            mf << banCo.getLichSuNuocDi().size() << "\n";
            mf << ((banCo.getLuotChoi() == Mau::DO) ? "DO" : "DEN") << "\n";
            mf << ((aiPlayerSide == Mau::DO) ? "DO" : "DEN") << "\n";
            mf << thoiGianConDo << "\n";
            mf << thoiGianConDen << "\n";
            mf << nhanVatDo << "\n";
            mf << nhanVatDen << "\n";
            mf << static_cast<int>(aiDifficulty) << "\n";
        }

        capNhatThongTinSlots();
        soundManager.play(SoundType::CLICK);
        std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
            ? ("Đã lưu vào ô số " + std::to_string(slotIndex + 1) + " thành công!")
            : ("Saved to Slot " + std::to_string(slotIndex + 1) + " successfully!");
        hienToast(msg);
    }
}

bool GameManager::docTuSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= 3) return false;
    std::string path = layDuongDanSlot(slotIndex);
    if (!fs::exists(path)) {
        soundManager.play(SoundType::ILLEGAL);
        std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
            ? ("Ô lưu số " + std::to_string(slotIndex + 1) + " đang trống!")
            : ("Save Slot " + std::to_string(slotIndex + 1) + " is empty!");
        hienToast(msg);
        return false;
    }

    if (banCo.docFile(path)) {
        std::string metaPath = path + ".meta";
        if (fs::exists(metaPath)) {
            std::ifstream mf(metaPath);
            if (mf.is_open()) {
                std::string timeStr, modeStr, d, b, movesStr, turnStr;
                std::getline(mf, timeStr);
                std::getline(mf, modeStr);
                std::getline(mf, d);
                std::getline(mf, b);
                std::getline(mf, movesStr);
                std::getline(mf, turnStr);
                if (!d.empty()) tenNguoiChoiDo = d;
                if (!b.empty()) tenNguoiChoiDen = b;
                if (modeStr == "PvAI") cheDoChoi = CheDoChoi::VOI_MAY;
                else if (modeStr == "Demo") cheDoChoi = CheDoChoi::DEMO_2XE_2VOI;
                else cheDoChoi = CheDoChoi::HAI_NGUOI;

                std::string aiSideStr, tDoStr, tDenStr, nvDoStr, nvDenStr, diffStr;
                if (std::getline(mf, aiSideStr) && !aiSideStr.empty()) {
                    aiPlayerSide = (aiSideStr == "DEN") ? Mau::DEN : Mau::DO;
                }
                if (std::getline(mf, tDoStr) && !tDoStr.empty()) {
                    thoiGianConDo = std::strtof(tDoStr.c_str(), nullptr);
                } else {
                    thoiGianConDo = thoiGianVanDau;
                }
                if (std::getline(mf, tDenStr) && !tDenStr.empty()) {
                    thoiGianConDen = std::strtof(tDenStr.c_str(), nullptr);
                } else {
                    thoiGianConDen = thoiGianVanDau;
                }
                if (std::getline(mf, nvDoStr) && !nvDoStr.empty()) {
                    nhanVatDo = std::atoi(nvDoStr.c_str());
                }
                if (std::getline(mf, nvDenStr) && !nvDenStr.empty()) {
                    nhanVatDen = std::atoi(nvDenStr.c_str());
                }
                if (std::getline(mf, diffStr) && !diffStr.empty()) {
                    int diffVal = std::atoi(diffStr.c_str());
                    if (diffVal >= 0 && diffVal <= 2) {
                        aiDifficulty = static_cast<DoKho>(diffVal);
                    }
                }
            }
        }

        quanDangChon = nullptr;
        cacNuocDiHopLe.clear();
        viTriConTro = sf::Vector2i(9, 4);
        trangThai = TrangThai::DANG_CHOI;
        hienMenuPopUp = false;
        hienPopupXinHoa = false;
        victoryParticlesActive = false;
        victoryParticles.clear();
        defeatParticlesActive = false;
        defeatParticles.clear();
        screenShakeTimer = 0.0f;
        aiSearchToken++;
        aiDangSuyNghi = false;
        thoiGianChoAI = 0.0f;
        lyDoKetThuc = "";
        loaiKetThuc = KetThucLyDo::CHUA_KET_THUC;
        daPhatAmKetThuc = false;
        xemBanCoSauKetThuc = false;
        khoiTaoNutTrongGame();
        dtClock.restart();

        soundManager.play(SoundType::CLICK);
        std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
            ? ("Đã tải ván cờ từ ô số " + std::to_string(slotIndex + 1) + "!")
            : ("Loaded game from Slot " + std::to_string(slotIndex + 1) + "!");
        hienToast(msg);
        return true;
    }
    return false;
}

void GameManager::xoaSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= 3) return;
    std::string path = layDuongDanSlot(slotIndex);
    std::string metaPath = path + ".meta";
    if (!fs::exists(path) && !fs::exists(metaPath)) {
        soundManager.play(SoundType::ILLEGAL);
        std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
            ? ("Ô lưu số " + std::to_string(slotIndex + 1) + " đang trống!")
            : ("Save Slot " + std::to_string(slotIndex + 1) + " is empty!");
        hienToast(msg);
        return;
    }
    try {
        if (fs::exists(path)) fs::remove(path);
        if (fs::exists(metaPath)) fs::remove(metaPath);
    } catch (...) {}

    capNhatThongTinSlots();
    soundManager.play(SoundType::CLICK);
    std::string msg = (Loc::getLanguage() == Language::TIENG_VIET)
        ? ("Đã xóa bản lưu ô số " + std::to_string(slotIndex + 1))
        : ("Deleted save in Slot " + std::to_string(slotIndex + 1));
    hienToast(msg);
}

    // In-game logic
void GameManager::chay() {
    sf::Clock clock;
    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        
        xuLySuKien();

        // Music track switching:
        // Dragon Dance - Loop when playing chess; Lotus Pond - Loop for everything else
        bool inMatch = (trangThai == TrangThai::DANG_CHOI) ||
                       (trangThai == TrangThai::SETTINGS_MENU && trangThaiTruocSettings == TrangThai::DANG_CHOI) ||
                       (trangThai == TrangThai::LOAD_MENU && trangThaiTruocLoad == TrangThai::DANG_CHOI);
        soundManager.switchToTrack(inMatch ? BgmTrack::MATCH : BgmTrack::MENU);
        
        if (trangThai == TrangThai::DANG_CHOI && !dangXemReplay && !banCo.getKetThuc() && !hienMenuPopUp) {
            // Immediate checkmate or stalemate safeguard
            if (!banCo.coNuocDiHopLe(banCo.getLuotChoi())) {
                banCo.setKetThuc(true);
                Mau benThang = (banCo.getLuotChoi() == Mau::DO) ? Mau::DEN : Mau::DO;
                banCo.setNguoiThang(benThang);
                bool biChieu = banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong();
                bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
                bool playerLostToAi = (cheDoChoi == CheDoChoi::VOI_MAY && benThang != aiPlayerSide);
                loaiKetThuc = biChieu ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                if (playerLostToAi) {
                    lyDoKetThuc = tiengViet
                        ? (biChieu ? "Máy AI đã chiếu bí bạn!" : "Bạn hết nước đi (Khốn bí)!")
                        : (biChieu ? "AI has checkmated you!" : "You have no legal moves (Stalemate)!");
                    soundManager.play(SoundType::DEFEAT);
                    khoiTaoDefeatParticles();
                    kichHoatRungManHinh(0.45f, 7.0f);
                } else if (biChieu) {
                    lyDoKetThuc = Loc::tr(UiText::CHECKMATE);
                    soundManager.play(SoundType::VICTORY);
                    khoiTaoVictoryParticles();
                } else {
                    lyDoKetThuc = Loc::tr(UiText::OPPONENT_HAS_NO_LEGAL_MOVES_STALEMATE);
                    soundManager.play(SoundType::VICTORY);
                    khoiTaoVictoryParticles();
                }
                tuDongLuuReplay();
                khoiTaoNutPopup();
            } else {
                capNhatDongHo(dt);
                if (cheDoChoi == CheDoChoi::VOI_MAY) {
                    xuLyLuotAI(dt);
                }
            }
        }
        if (trangThai == TrangThai::DANG_CHOI && !dangXemReplay && banCo.getKetThuc() && !daLuuReplayTranNay) {
            tuDongLuuReplay();
        }
        if (trangThai == TrangThai::DANG_CHOI && dangXemReplay) {
            capNhatReplay(dt);
        }
        if (trangThai == TrangThai::ONLINE_SETUP || (trangThai == TrangThai::DANG_CHOI && cheDoChoi == CheDoChoi::TRUC_TUYEN && !dangXemReplay)) {
            capNhatMang(dt);
        }
        capNhatHieuUngDiChuyen(dt);
        
        if (toastTimer > 0.0f) {
            toastTimer -= dt;
        }
        if (thoiGianNuocDiSai > 0.0f) {
            thoiGianNuocDiSai -= dt;
        }
        if (thoiGianRungQuan > 0.0f) {
            thoiGianRungQuan -= dt;
            if (thoiGianRungQuan < 0.0f) thoiGianRungQuan = 0.0f;
        }
        if (trangThai == TrangThai::RANDOM_LUOT) {
            capNhatRandomRoll(dt);
        }
        if (victoryParticlesActive) {
            capNhatVictoryParticles(dt);
        }
        if (defeatParticlesActive) {
            capNhatDefeatParticles(dt);
        }
        if (screenShakeTimer > 0.0f) {
            screenShakeTimer -= dt;
            if (screenShakeTimer < 0.0f) screenShakeTimer = 0.0f;
        }
        if (trangThai == TrangThai::SETTINGS_MENU) {
            capNhatCaiDat(dt);
        }
        
        atmosphere.update(dt);
        ve();
    }
}

void GameManager::xuLySuKien() {
    capNhatViewManHinh();
    sf::Event event;
    sf::Vector2f worldCoords = window.mapPixelToCoords(sf::Mouse::getPosition(window));
    sf::Vector2i mousePos(static_cast<int>(std::round(worldCoords.x)), static_cast<int>(std::round(worldCoords.y)));
    
    // Update button hovers
    if (trangThai == TrangThai::TITLE_SCREEN) capNhatHoverTitleScreen(mousePos);
    else if (trangThai == TrangThai::MENU_CHINH) menuChinh.update(mousePos);
    else if (trangThai == TrangThai::PLAY_SUBMENU) menuPlaySub.update(mousePos);
    else if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
        for (auto& btn : playSetupButtons) btn->update(mousePos);
    }
    else if (trangThai == TrangThai::ONLINE_SETUP) {
        for (auto& btn : onlineSetupButtons) btn->update(mousePos);
    }
    else if (trangThai == TrangThai::REPLAY_MENU) {
        for (auto& btn : replayMenuButtons) btn->update(mousePos);
    }
    else if (trangThai == TrangThai::RANDOM_LUOT) {
        if (!isRandomRolling) {
            if (!rollFinished) {
                if (btnRoll) btnRoll->update(mousePos);
            } else {
                if (btnStartFromRoll) btnStartFromRoll->update(mousePos);
                if (btnReroll) btnReroll->update(mousePos);
            }
            if (btnBackFromRoll) btnBackFromRoll->update(mousePos);
        }
    }

    else if (trangThai == TrangThai::LOAD_MENU) menuLoad.update(mousePos);
    else if (trangThai == TrangThai::SETTINGS_MENU) {
        for (auto& btn : settingsTabButtons) btn->update(mousePos);
        if (!settingsDetailOpen || settingsSlideProgress < 0.2f) {
            if (settingsCloseBtn) settingsCloseBtn->update(mousePos);
        }
        if (settingsDetailOpen && settingsSlideProgress > 0.8f) {
            if (settingsCollapseBtn) settingsCollapseBtn->update(mousePos);
            for (auto& btn : settingsBottomButtons) btn->update(mousePos);
            if (activeSettingsTab == SettingsTab::SOUND) {
                for (auto& btn : settingsAudioButtons) btn->update(mousePos);
                for (auto& btn : soundboardButtons) btn->update(mousePos);
            } else if (activeSettingsTab == SettingsTab::GAMEPLAY) {
                for (auto& btn : settingsGameplayButtons) btn->update(mousePos);
            } else if (activeSettingsTab == SettingsTab::LANGUAGE) {
                for (auto& btn : settingsLanguageButtons) btn->update(mousePos);
            } else if (activeSettingsTab == SettingsTab::CONTROLS) {
                for (auto& btn : settingsControlButtons) btn->update(mousePos);
            }
        }
    }
    else if (trangThai == TrangThai::INTRODUCTION_MENU) menuIntro.update(mousePos);
    else if (trangThai == TrangThai::DANG_CHOI) {
        if (dangXemReplay) {
            for (auto& btn : replayControlButtons) btn->update(mousePos);
        } else if (banCo.getKetThuc()) {
            if (!xemBanCoSauKetThuc) {
                for (auto& btn : popupButtons) btn->update(mousePos);
            }
        } else if (hienPopupXinHoa) {
            if (btnAcceptDraw) btnAcceptDraw->update(mousePos);
            if (btnDeclineDraw) btnDeclineDraw->update(mousePos);
        } else if (hienMenuPopUp) {
            for (auto& btn : inGameMenuButtons) btn->update(mousePos);
        } else {
            for (auto& btn : inGameButtons) btn->update(mousePos);
            for (auto& btn : inGameRightButtons) btn->update(mousePos);
        }
    }

    while (window.pollEvent(event)) {
        if (event.type == sf::Event::Closed) {
            luuCaiDat();
            window.close();
        }
        else if (event.type == sf::Event::Resized) {
            capNhatViewManHinh();
        }
        else if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Return && event.key.alt) {
            fullscreenMode = !fullscreenMode;
            apDungCheDoManHinh();
            capNhatNhanNut();
        }
        else if (trangThai == TrangThai::SETTINGS_MENU) {
            if (settingsDetailOpen && settingsSlideProgress > 0.8f) {
                if (activeSettingsTab == SettingsTab::SOUND) {
                    if (sliderMaster) sliderMaster->handleEvent(event, mousePos);
                    if (sliderSfx) sliderSfx->handleEvent(event, mousePos);
                    if (sliderBgm) sliderBgm->handleEvent(event, mousePos);
                }
            }
        }
        
        if (event.type == sf::Event::MouseMoved) {
            sf::Vector2f mc = window.mapPixelToCoords(sf::Vector2i(event.mouseMove.x, event.mouseMove.y));
            mousePos = sf::Vector2i(static_cast<int>(std::round(mc.x)), static_cast<int>(std::round(mc.y)));
            if (trangThai == TrangThai::TITLE_SCREEN) capNhatHoverTitleScreen(mousePos);
            else if (trangThai == TrangThai::MENU_CHINH) menuChinh.update(mousePos);
            else if (trangThai == TrangThai::PLAY_SUBMENU) menuPlaySub.update(mousePos);
            else if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
                for (auto& btn : playSetupButtons) btn->update(mousePos);
            }
            else if (trangThai == TrangThai::ONLINE_SETUP) {
                for (auto& btn : onlineSetupButtons) btn->update(mousePos);
            }
            else if (trangThai == TrangThai::REPLAY_MENU) {
                for (auto& btn : replayMenuButtons) btn->update(mousePos);
            }
            else if (trangThai == TrangThai::RANDOM_LUOT) {
                if (!isRandomRolling) {
                    if (!rollFinished) {
                        if (btnRoll) btnRoll->update(mousePos);
                    } else {
                        if (btnStartFromRoll) btnStartFromRoll->update(mousePos);
                        if (btnReroll) btnReroll->update(mousePos);
                    }
                    if (btnBackFromRoll) btnBackFromRoll->update(mousePos);
                }
            }
            else if (trangThai == TrangThai::LOAD_MENU) menuLoad.update(mousePos);
            else if (trangThai == TrangThai::SETTINGS_MENU) {
                for (auto& btn : settingsTabButtons) btn->update(mousePos);
                if (!settingsDetailOpen || settingsSlideProgress < 0.2f) {
                    if (settingsCloseBtn) settingsCloseBtn->update(mousePos);
                }
                if (settingsDetailOpen && settingsSlideProgress > 0.8f) {
                    if (settingsCollapseBtn) settingsCollapseBtn->update(mousePos);
                    for (auto& btn : settingsBottomButtons) btn->update(mousePos);
                    if (activeSettingsTab == SettingsTab::SOUND) {
                        for (auto& btn : settingsAudioButtons) btn->update(mousePos);
                        for (auto& btn : soundboardButtons) btn->update(mousePos);
                    } else if (activeSettingsTab == SettingsTab::GAMEPLAY) {
                        for (auto& btn : settingsGameplayButtons) btn->update(mousePos);
                    } else if (activeSettingsTab == SettingsTab::LANGUAGE) {
                        for (auto& btn : settingsLanguageButtons) btn->update(mousePos);
                    } else if (activeSettingsTab == SettingsTab::CONTROLS) {
                        for (auto& btn : settingsControlButtons) btn->update(mousePos);
                    }
                }
            }
            else if (trangThai == TrangThai::INTRODUCTION_MENU) menuIntro.update(mousePos);
            else if (trangThai == TrangThai::DANG_CHOI) {
                if (dangXemReplay) {
                    for (auto& btn : replayControlButtons) btn->update(mousePos);
                } else if (banCo.getKetThuc()) {
                    for (auto& btn : popupButtons) btn->update(mousePos);
                } else if (hienPopupXinHoa) {
                    if (btnAcceptDraw) btnAcceptDraw->update(mousePos);
                    if (btnDeclineDraw) btnDeclineDraw->update(mousePos);
                } else if (hienMenuPopUp) {
                    for (auto& btn : inGameMenuButtons) btn->update(mousePos);
                } else {
                    for (auto& btn : inGameButtons) btn->update(mousePos);
                    for (auto& btn : inGameRightButtons) btn->update(mousePos);
                }
            }
        }
        else if (event.type == sf::Event::TextEntered) {
            xuLyTextEntered(event.text.unicode);
        }
        else if (event.type == sf::Event::MouseButtonPressed) {
            sf::Vector2f mc = window.mapPixelToCoords(sf::Vector2i(event.mouseButton.x, event.mouseButton.y));
            sf::Vector2i clickPos(static_cast<int>(std::round(mc.x)), static_cast<int>(std::round(mc.y)));
            if (event.mouseButton.button == sf::Mouse::Left) {
                if (trangThai == TrangThai::MENU_CHINH) {
                    menuChinh.handleMouseDown(clickPos);
                }
                xuLyClickChuot(clickPos);
            } else if (event.mouseButton.button == sf::Mouse::Right) {
                if (trangThai == TrangThai::DANG_CHOI && !hienMenuPopUp && !banCo.getKetThuc()) {
                    if (quanDangChon != nullptr) {
                        quanDangChon = nullptr;
                        cacNuocDiHopLe.clear();
                        soundManager.play(SoundType::CLICK);
                    }
                }
            }
        }
        else if (event.type == sf::Event::MouseButtonReleased) {
            if (event.mouseButton.button == sf::Mouse::Left) {
                sf::Vector2f mc = window.mapPixelToCoords(sf::Vector2i(event.mouseButton.x, event.mouseButton.y));
                sf::Vector2i relPos(static_cast<int>(std::round(mc.x)), static_cast<int>(std::round(mc.y)));
                if (trangThai == TrangThai::MENU_CHINH) {
                    menuChinh.handleMouseUp(relPos);
                }
            }
        }
        else if (event.type == sf::Event::KeyPressed) {
            xuLyBanPhim(event.key.code, event.key.control);
        }
    }
}

void GameManager::xuLyTextEntered(sf::Uint32 unicode) {
    if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
        if (playSetupMode == 0) {
            if (inputAiPlayerName) inputAiPlayerName->handleTextEntered(unicode);
        } else if (playSetupMode == 1) {
            if (inputP1Name) inputP1Name->handleTextEntered(unicode);
            if (inputP2Name) inputP2Name->handleTextEntered(unicode);
        }
    } else if (trangThai == TrangThai::ONLINE_SETUP) {
        if (inputOnlineName) inputOnlineName->handleTextEntered(unicode);
        if (inputOnlineIp) inputOnlineIp->handleTextEntered(unicode);
        if (inputOnlinePort) inputOnlinePort->handleTextEntered(unicode);
    }
}


void GameManager::xuLyClickChuot(const sf::Vector2i& viTri) {
    if (trangThai == TrangThai::TITLE_SCREEN) {
        xuLyClickTitleScreen(viTri);
    }
    else if (trangThai == TrangThai::MENU_CHINH) {
        menuChinh.handleClick(viTri);
    }
    else if (trangThai == TrangThai::PLAY_SUBMENU) {
        menuPlaySub.handleClick(viTri);
    }
    else if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
        xuLyClickPlaySetup(viTri);
    }
    else if (trangThai == TrangThai::ONLINE_SETUP) {
        xuLyClickOnlineSetup(viTri);
    }
    else if (trangThai == TrangThai::REPLAY_MENU) {
        xuLyClickReplayMenu(viTri);
    }
    else if (trangThai == TrangThai::RANDOM_LUOT) {
        if (!isRandomRolling) {
            // The lot tube in the centre is clickable too
            sf::FloatRect tubeHit(530.0f, 200.0f, 140.0f, 290.0f);
            bool clickTube = tubeHit.contains(static_cast<float>(viTri.x), static_cast<float>(viTri.y));

            if (!rollFinished) {
                if (clickTube || (btnRoll && btnRoll->contains(viTri))) {
                    batDauRandomRoll();
                }
            } else {
                if (btnStartFromRoll && btnStartFromRoll->contains(viTri)) {
                    btnStartFromRoll->handleClick(viTri);
                } else if (clickTube || (btnReroll && btnReroll->contains(viTri))) {
                    batDauRandomRoll();
                }
            }
            if (btnBackFromRoll && btnBackFromRoll->contains(viTri)) {
                btnBackFromRoll->handleClick(viTri);
            }
        }
    }
    else if (trangThai == TrangThai::LOAD_MENU) {
        for (int i = 0; i < 3; ++i) {
            float sy = 125.0f + i * 154.0f;
            sf::FloatRect slotBounds(150.0f, sy, 900.0f, 138.0f);
            if (slotBounds.contains(static_cast<float>(viTri.x), static_cast<float>(viTri.y))) {
                selectedSlot = i;
                soundManager.play(SoundType::CLICK);
            }
        }
        menuLoad.handleClick(viTri);
    }
    else if (trangThai == TrangThai::SETTINGS_MENU) {
        for (auto& btn : settingsTabButtons) {
            if (btn->contains(viTri)) {
                btn->handleClick(viTri);
                return;
            }
        }
        if (!settingsDetailOpen || settingsSlideProgress < 0.2f) {
            if (settingsCloseBtn && settingsCloseBtn->contains(viTri)) {
                settingsCloseBtn->handleClick(viTri);
                return;
            }
        }
        if (settingsDetailOpen && settingsSlideProgress > 0.8f) {
            if (settingsCollapseBtn && settingsCollapseBtn->contains(viTri)) {
                settingsCollapseBtn->handleClick(viTri);
                return;
            }
            for (auto& btn : settingsBottomButtons) {
                if (btn->contains(viTri)) {
                    btn->handleClick(viTri);
                    return;
                }
            }
            if (activeSettingsTab == SettingsTab::SOUND) {
                for (auto& btn : settingsAudioButtons) {
                    if (btn->contains(viTri)) { btn->handleClick(viTri); return; }
                }
                for (auto& btn : soundboardButtons) {
                    if (btn->contains(viTri)) { btn->handleClick(viTri); return; }
                }
            } else if (activeSettingsTab == SettingsTab::GAMEPLAY) {
                for (auto& btn : settingsGameplayButtons) {
                    if (btn->contains(viTri)) { btn->handleClick(viTri); return; }
                }
            } else if (activeSettingsTab == SettingsTab::LANGUAGE) {
                for (auto& btn : settingsLanguageButtons) {
                    if (btn->contains(viTri)) { btn->handleClick(viTri); return; }
                }
            } else if (activeSettingsTab == SettingsTab::CONTROLS) {
                for (auto& btn : settingsControlButtons) {
                    if (btn->contains(viTri)) { btn->handleClick(viTri); return; }
                }
            }
        }
    }
    else if (trangThai == TrangThai::INTRODUCTION_MENU) {
        menuIntro.handleClick(viTri);
    }
    else if (trangThai == TrangThai::DANG_CHOI) {
        if (dangXemReplay) {
            for (auto& btn : replayControlButtons) {
                if (btn->contains(viTri)) {
                    btn->handleClick(viTri);
                    return;
                }
            }
            return;
        }

        if (banCo.getKetThuc()) {
            if (xemBanCoSauKetThuc) {
                xemBanCoSauKetThuc = false;
                soundManager.play(SoundType::CLICK);
                return;
            }
            for (auto& btn : popupButtons) {
                btn->handleClick(viTri);
            }
            return;
        }

        if (hienPopupXinHoa) {
            if (btnAcceptDraw && btnAcceptDraw->contains(viTri)) {
                btnAcceptDraw->handleClick(viTri);
                return;
            }
            if (btnDeclineDraw && btnDeclineDraw->contains(viTri)) {
                btnDeclineDraw->handleClick(viTri);
                return;
            }
            return;
        }

        if (hienMenuPopUp) {
            bool clickedInside = false;
            for (auto& btn : inGameMenuButtons) {
                if (btn->contains(viTri)) {
                    btn->handleClick(viTri);
                    clickedInside = true;
                    break;
                }
            }
            if (!clickedInside) {
                sf::FloatRect modalRect = PauseLayout::rect();
                if (!modalRect.contains(static_cast<float>(viTri.x), static_cast<float>(viTri.y))) {
                    dongMenuPopUp();
                }
            }
            return;
        }

        if (thoiGianNuocDiSai > 0.0f) {
            thoiGianNuocDiSai = 0.0f;
        }

        bool clickNutInGame = false;
        for (auto& btn : inGameButtons) {
            if (btn->contains(viTri)) {
                btn->handleClick(viTri);
                clickNutInGame = true;
                break;
            }
        }
        if (clickNutInGame) return;

        for (auto& btn : inGameRightButtons) {
            if (btn->contains(viTri)) {
                btn->handleClick(viTri);
                clickNutInGame = true;
                break;
            }
        }
        if (clickNutInGame) return;

        if (cheDoChoi == CheDoChoi::VOI_MAY && banCo.getLuotChoi() != aiPlayerSide) {
            return;
        }
        if (cheDoChoi == CheDoChoi::TRUC_TUYEN && banCo.getLuotChoi() != onlineLocalSide) {
            return;
        }

        sf::Vector2i toaDoBanCo = chuyenDoiToaDoManHinhThanhBanCo(viTri);
        if (toaDoBanCo.x != -1) {
            viTriConTro = toaDoBanCo;
            if (quanDangChon == nullptr) {
                chonQuan(toaDoBanCo.x, toaDoBanCo.y);
            } else {
                diChuyenQuan(toaDoBanCo.x, toaDoBanCo.y);
            }
        }
    }
}

void GameManager::xuLyBanPhim(sf::Keyboard::Key key, bool ctrl) {
    // Key rebinding
    if (trangThai == TrangThai::SETTINGS_MENU && activeSettingsTab == SettingsTab::CONTROLS && rebindingAction != KeyAction::COUNT) {
        if (key != sf::Keyboard::Escape) {
            keyConfig.setActionKey(rebindingAction, key);
            soundManager.play(SoundType::CLICK);
        }
        rebindingAction = KeyAction::COUNT;
        capNhatNhanNut();
        return;
    }

    // Thiết lập: phím 1-4 mở nhanh từng mục (Âm thanh, Lối chơi, Ngôn ngữ, Điều khiển)
    if (trangThai == TrangThai::SETTINGS_MENU && key >= sf::Keyboard::Num1 && key <= sf::Keyboard::Num4) {
        const size_t idx = static_cast<size_t>(key - sf::Keyboard::Num1);
        if (idx < settingsTabButtons.size()) {
            sf::Vector2f p = settingsTabButtons[idx]->getPosition();
            settingsTabButtons[idx]->handleClick(sf::Vector2i(static_cast<int>(p.x) + 2, static_cast<int>(p.y) + 2));
        }
        return;
    }

    // Quick quit
    if (keyConfig.isQuitKey(key)) {
        if (trangThai != TrangThai::MENU_CHINH || !menuChinh.isClosed()) {
            return;
        }
        soundManager.play(SoundType::CLICK);
        luuCaiDat();
        window.close();
        return;
    }

    if (trangThai == TrangThai::TITLE_SCREEN) {
        if (titleButtons.empty()) return;
        // Phím tắt nút góc
        if (key == sf::Keyboard::M) { titleBtn(TitleBtn::SOUND).triggerClick(); return; }
        if (key == sf::Keyboard::I) { titleBtn(TitleBtn::INFO).triggerClick(); return; }

        const auto menu = titleNutMenuCon();
        const int n = static_cast<int>(menu.size());
        if (titleMenuIndex < 0 || titleMenuIndex >= n) titleMenuIndex = 0;

        if (titleSubMenu == TitleSubMenu::MAIN_START) {
            if (key == sf::Keyboard::S) { titleBtn(TitleBtn::SETTINGS).triggerClick(); return; }
            if (key == sf::Keyboard::Escape) {
                soundManager.play(SoundType::CLICK);
                luuCaiDat();
                window.close();
                return;
            }
        } else {
            if (key == sf::Keyboard::W || key == sf::Keyboard::Up) {
                soundManager.play(SoundType::CLICK);
                titleMenuIndex = (titleMenuIndex + n - 1) % n;
                return;
            }
            if (key == sf::Keyboard::S || key == sf::Keyboard::Down) {
                soundManager.play(SoundType::CLICK);
                titleMenuIndex = (titleMenuIndex + 1) % n;
                return;
            }
            if (key == sf::Keyboard::Escape) {
                // ESC = nút "Quay lại" của menu con hiện tại (luôn ở cuối danh sách)
                titleBtn(menu.back()).triggerClick();
                return;
            }
        }
        if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
            titleBtn(menu[titleMenuIndex]).triggerClick();
            return;
        }
        return;
    }

    if (trangThai == TrangThai::MENU_CHINH) {
        if (key == sf::Keyboard::W || key == sf::Keyboard::Up) {
            menuChinh.navigateUp();
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::S || key == sf::Keyboard::Down) {
            menuChinh.navigateDown();
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::A || key == sf::Keyboard::Left) {
            menuChinh.navigateLeft();
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::D || key == sf::Keyboard::Right) {
            menuChinh.navigateRight();
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::M) {
            soundManager.setBgmBat(!soundManager.getBgmBat());
            soundManager.play(SoundType::CLICK);
            luuCaiDat();
            bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
            hienToast(soundManager.getBgmBat() ? (Loc::tr(UiText::BGM_ON)) 
                                               : (Loc::tr(UiText::BGM_OFF)));
            menuChinh.capNhatNutTrangPhai();
            return;
        }
        if (key == sf::Keyboard::Escape) {
            if (!menuChinh.isClosed()) {
                if (menuChinh.getFocus() == Menu::MenuFocus::SUB_MENU) {
                    menuChinh.switchToMainMenu();
                    soundManager.play(SoundType::CLICK);
                    return;
                }
                if (matchMenuTuDangChoi) {
                    trangThai = TrangThai::DANG_CHOI;
                    matchMenuTuDangChoi = false;
                    hienMenuPopUp = false;
                    soundManager.play(SoundType::CLICK);
                    return;
                }
                menuChinh.closeBook();
                soundManager.play(SoundType::CLICK);
            } else {
                trangThai = TrangThai::TITLE_SCREEN;
                soundManager.play(SoundType::CLICK);
            }
            return;
        }
        if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
            menuChinh.activateCurrent();
            soundManager.play(SoundType::CLICK);
            return;
        }
        return;
    }

    if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
        // Text input active
        bool textInputFocused = (inputAiPlayerName && inputAiPlayerName->isFocused()) ||
                                (inputP1Name && inputP1Name->isFocused()) ||
                                (inputP2Name && inputP2Name->isFocused());
        if (textInputFocused) {
            if (key == sf::Keyboard::Escape || key == sf::Keyboard::Return) {
                if (inputAiPlayerName) inputAiPlayerName->setFocused(false);
                if (inputP1Name) inputP1Name->setFocused(false);
                if (inputP2Name) inputP2Name->setFocused(false);
            }
            return;
        }

        if (key == sf::Keyboard::W || key == sf::Keyboard::Up || key == sf::Keyboard::Tab) {
            soundManager.play(SoundType::CLICK);
            playSetupMode = (playSetupMode == 1) ? 0 : 1;
            khoiTaoPlaySetupButtons();
            return;
        }
        if (key == sf::Keyboard::S || key == sf::Keyboard::Down) {
            soundManager.play(SoundType::CLICK);
            playSetupMode = (playSetupMode == 1) ? 0 : 1;
            khoiTaoPlaySetupButtons();
            return;
        }
        if (key == sf::Keyboard::A || key == sf::Keyboard::Left) {
            soundManager.play(SoundType::CLICK);
            if (thoiGianVanDau == 300.0f) thoiGianVanDau = 0.0f;
            else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 300.0f;
            else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 600.0f;
            else if (thoiGianVanDau == 1800.0f) thoiGianVanDau = 900.0f;
            else thoiGianVanDau = 1800.0f;
            khoiTaoPlaySetupButtons();
            return;
        }
        if (key == sf::Keyboard::D || key == sf::Keyboard::Right) {
            soundManager.play(SoundType::CLICK);
            if (thoiGianVanDau == 0.0f) thoiGianVanDau = 300.0f;
            else if (thoiGianVanDau == 300.0f) thoiGianVanDau = 600.0f;
            else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 900.0f;
            else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 1800.0f;
            else thoiGianVanDau = 0.0f;
            khoiTaoPlaySetupButtons();
            return;
        }
        if (key == sf::Keyboard::Escape) {
            soundManager.play(SoundType::CLICK);
            trangThai = TrangThai::TITLE_SCREEN;
            titleSubMenu = TitleSubMenu::MODE_SELECT;
            titleMenuIndex = (playSetupMode == 1 ? 0 : 1);
            return;
        }
        if (key == sf::Keyboard::Return) {
            soundManager.play(SoundType::CLICK);
            if (playSetupMode == 0) {
                bool needsRoll = (aiFirstChoice == 2);
                cheDoChoi = CheDoChoi::VOI_MAY;
                if (needsRoll) {
                    khoiTaoRandomLuotScene();
                    trangThai = TrangThai::RANDOM_LUOT;
                } else {
                    batDauPvai();
                }
            } else if (playSetupMode == 1) {
                cheDoChoi = CheDoChoi::HAI_NGUOI;
                khoiTaoRandomLuotScene();
                trangThai = TrangThai::RANDOM_LUOT;
            }
            return;
        }
        return;
    }

    if (trangThai == TrangThai::ONLINE_SETUP) {
        bool focused = (inputOnlineName && inputOnlineName->isFocused()) ||
                       (inputOnlineIp && inputOnlineIp->isFocused()) ||
                       (inputOnlinePort && inputOnlinePort->isFocused());
        if (focused) {
            if (key == sf::Keyboard::Escape || key == sf::Keyboard::Return) {
                if (inputOnlineName) inputOnlineName->setFocused(false);
                if (inputOnlineIp) inputOnlineIp->setFocused(false);
                if (inputOnlinePort) inputOnlinePort->setFocused(false);
            }
            return;
        }
        if (key == sf::Keyboard::Escape) {
            soundManager.play(SoundType::CLICK);
            netManager.disconnect();
            trangThai = TrangThai::TITLE_SCREEN;
            titleSubMenu = TitleSubMenu::MODE_SELECT;
            titleMenuIndex = 2;
        }
        return;
    }

    if (trangThai == TrangThai::REPLAY_MENU) {
        if (key == sf::Keyboard::Escape) {
            soundManager.play(SoundType::CLICK);
            trangThai = TrangThai::TITLE_SCREEN;
            titleSubMenu = TitleSubMenu::PLAY_LOAD;
            titleMenuIndex = 2;
            return;
        }
        if (!savedReplays.empty()) {
            if (key == sf::Keyboard::Up || key == sf::Keyboard::W) {
                selectedReplaySlot = (selectedReplaySlot + static_cast<int>(savedReplays.size()) - 1) % static_cast<int>(savedReplays.size());
                soundManager.play(SoundType::CLICK);
            } else if (key == sf::Keyboard::Down || key == sf::Keyboard::S) {
                selectedReplaySlot = (selectedReplaySlot + 1) % static_cast<int>(savedReplays.size());
                soundManager.play(SoundType::CLICK);
            } else if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
                soundManager.play(SoundType::CLICK);
                batDauReplay(savedReplays[selectedReplaySlot], false);
            }
        }
        return;
    }

    if (trangThai == TrangThai::RANDOM_LUOT) {
        if (key == sf::Keyboard::Escape) {
            soundManager.play(SoundType::CLICK);
            khoiTaoPlaySetupButtons();
            trangThai = (cheDoChoi == CheDoChoi::HAI_NGUOI) ? TrangThai::PVP_SETUP : TrangThai::PVAI_SETUP;
            return;
        }
        if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
            if (!isRandomRolling) {
                if (!rollFinished) {
                    batDauRandomRoll();
                } else {
                    soundManager.play(SoundType::CLICK);
                    if (cheDoChoi == CheDoChoi::HAI_NGUOI) {
                        pvpFirstPlayer = (rollWinner == 0) ? 1 : 2;
                        batDauPvp();
                    } else if (cheDoChoi == CheDoChoi::VOI_MAY) {
                        aiFirstChoice = (rollWinner == 0) ? 0 : 1;
                        batDauPvai();
                    }
                }
            }
            return;
        }
        return;
    }

    if (trangThai == TrangThai::LOAD_MENU) {
        if (key == sf::Keyboard::Up || key == sf::Keyboard::W) {
            selectedSlot = (selectedSlot + 2) % 3;
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::Down || key == sf::Keyboard::S) {
            selectedSlot = (selectedSlot + 1) % 3;
            soundManager.play(SoundType::CLICK);
            return;
        }
        if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
            if (laCheDoLuu) {
                luuVaoSlot(selectedSlot);
                trangThai = trangThaiTruocLoad;
                hienMenuPopUp = false;
            } else {
                docTuSlot(selectedSlot);
            }
            return;
        }
    }

    // 3. Deselect or Return back
    if (keyConfig.isDeselectKey(key)) {
        soundManager.play(SoundType::CLICK);
        if (trangThai == TrangThai::PLAY_SUBMENU) {
            rebindingAction = KeyAction::COUNT;
            trangThai = TrangThai::MENU_CHINH;
            return;
        }
        if (trangThai == TrangThai::INTRODUCTION_MENU) {
            rebindingAction = KeyAction::COUNT;
            trangThai = trangThaiTruocIntro;
            return;
        }
        if (trangThai == TrangThai::LOAD_MENU) {
            trangThai = trangThaiTruocLoad;
            if (trangThai == TrangThai::DANG_CHOI) {
                hienMenuPopUp = true;
            }
            return;
        }
        if (trangThai == TrangThai::SETTINGS_MENU) {
            rebindingAction = KeyAction::COUNT;
            if (settingsDetailOpen) {
                settingsDetailOpen = false;
                soundManager.play(SoundType::CLICK);
            } else {
                trangThai = trangThaiTruocSettings;
                if (trangThai == TrangThai::DANG_CHOI) {
                    hienMenuPopUp = true;
                }
            }
            return;
        }
        if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
            soundManager.play(SoundType::CLICK);
            trangThai = TrangThai::TITLE_SCREEN;
            titleSubMenu = TitleSubMenu::MODE_SELECT;
            titleMenuIndex = 0;
            return;
        }
        if (trangThai == TrangThai::DANG_CHOI) {
            if (dangXemReplay) {
                thoatReplay();
                return;
            }
            if (banCo.getKetThuc()) {
                if (xemBanCoSauKetThuc) {
                    xemBanCoSauKetThuc = false;
                    soundManager.play(SoundType::CLICK);
                    return;
                }
                soundManager.play(SoundType::CLICK);
                quayLaiMenu();
                return;
            }

            if (hienMenuPopUp) {
                dongMenuPopUp();
            } else {
                moMenuPopUp();
            }
            return;
        }
    }

    // 4. In game navigation and shortcuts
    if (trangThai == TrangThai::DANG_CHOI) {
        if (dangXemReplay) {
            if (key == sf::Keyboard::Right || key == sf::Keyboard::D) {
                replayAutoPlay = false;
                replayBuocTiep(true);
            } else if (key == sf::Keyboard::Left || key == sf::Keyboard::A) {
                replayAutoPlay = false;
                replayBuocLui();
            } else if (key == sf::Keyboard::Space) {
                replayAutoPlay = !replayAutoPlay;
                soundManager.play(SoundType::CLICK);
                khoiTaoNutReplay();
            } else if (key == sf::Keyboard::Home) {
                replayAutoPlay = false;
                replayVeDau();
            } else if (key == sf::Keyboard::End) {
                replayAutoPlay = false;
                replayDenCuoi();
            }
            return;
        }
        if (banCo.getKetThuc()) {
            if (xemBanCoSauKetThuc) {
                xemBanCoSauKetThuc = false;
                soundManager.play(SoundType::CLICK);
                return;
            }
            if (key == sf::Keyboard::V) {
                xemBanCoSauKetThuc = true;
                soundManager.play(SoundType::CLICK);
                return;
            }
            if (key == sf::Keyboard::R) {
                soundManager.play(SoundType::CLICK);
                tuDongLuuReplay();
                ReplayRecord rec;
                if (ReplayManager::loadReplay("replays/replay_1.rep", rec) && !rec.moves.empty()) {
                    batDauReplay(rec, true);
                }
                return;
            }
            if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
                soundManager.play(SoundType::CLICK);
                if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
                    netManager.disconnect();
                    khoiTaoOnlineSetupButtons();
                    trangThai = TrangThai::ONLINE_SETUP;
                } else {
                    batDauTroChoiMoi(cheDoChoi);
                }
                return;
            }
            return;
        }
        if (hienMenuPopUp) {
            if (key == sf::Keyboard::Return || key == sf::Keyboard::Space) {
                dongMenuPopUp();
                return;
            }
            return;
        }

        if (keyConfig.isUpKey(key)) {
            viTriConTro.x = std::max(0, viTriConTro.x - 1);
            soundManager.play(SoundType::CLICK);
        } else if (keyConfig.isDownKey(key)) {
            viTriConTro.x = std::min(BanCo::getSOHANG() - 1, viTriConTro.x + 1);
            soundManager.play(SoundType::CLICK);
        } else if (keyConfig.isLeftKey(key)) {
            viTriConTro.y = std::max(0, viTriConTro.y - 1);
            soundManager.play(SoundType::CLICK);
        } else if (keyConfig.isRightKey(key)) {
            viTriConTro.y = std::min(BanCo::getSOCOT() - 1, viTriConTro.y + 1);
            soundManager.play(SoundType::CLICK);
        } else if (keyConfig.isSelectKey(key)) {
            if (cheDoChoi == CheDoChoi::VOI_MAY && banCo.getLuotChoi() != aiPlayerSide) {
                return;
            }
            if (cheDoChoi == CheDoChoi::TRUC_TUYEN && banCo.getLuotChoi() != onlineLocalSide) {
                return;
            }
            if (quanDangChon == nullptr) {
                chonQuan(viTriConTro.x, viTriConTro.y);
            } else {
                diChuyenQuan(viTriConTro.x, viTriConTro.y);
            }
        }
    }
}

void GameManager::capNhatDongHo(float dt) {
    if (thoiGianVanDau <= 0.0f) return;

    if (banCo.getLuotChoi() == Mau::DO) {
        thoiGianConDo -= dt;
        if (thoiGianConDo <= 0.0f) {
            thoiGianConDo = 0.0f;
            banCo.setKetThuc(true);
            banCo.setNguoiThang(Mau::DEN);
            loaiKetThuc = KetThucLyDo::HET_GIO;
            bool playerLostToAi = (cheDoChoi == CheDoChoi::VOI_MAY && aiPlayerSide == Mau::DO);
            bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
            lyDoKetThuc = Loc::tr(playerLostToAi ? UiText::TIME_OUT_YOU : UiText::TIME_OUT_RED);
            if (playerLostToAi) {
                soundManager.play(SoundType::DEFEAT);
                khoiTaoDefeatParticles();
                kichHoatRungManHinh(0.4f, 6.0f);
            } else {
                soundManager.play(SoundType::VICTORY);
                khoiTaoVictoryParticles();
            }
            khoiTaoNutPopup();
        }
    } else {
        thoiGianConDen -= dt;
        if (thoiGianConDen <= 0.0f) {
            thoiGianConDen = 0.0f;
            banCo.setKetThuc(true);
            banCo.setNguoiThang(Mau::DO);
            loaiKetThuc = KetThucLyDo::HET_GIO;
            bool playerLostToAi = (cheDoChoi == CheDoChoi::VOI_MAY && aiPlayerSide == Mau::DEN);
            bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
            lyDoKetThuc = Loc::tr(playerLostToAi ? UiText::TIME_OUT_YOU : UiText::TIME_OUT_BLACK);
            if (playerLostToAi) {
                soundManager.play(SoundType::DEFEAT);
                khoiTaoDefeatParticles();
                kichHoatRungManHinh(0.4f, 6.0f);
            } else {
                soundManager.play(SoundType::VICTORY);
                khoiTaoVictoryParticles();
            }
            khoiTaoNutPopup();
        }
    }
}

void GameManager::xuLyLuotAI(float dt) {
    if (banCo.getKetThuc() || dangXemReplay) return;
    
    Mau aiMau = (aiPlayerSide == Mau::DO) ? Mau::DEN : Mau::DO;
    if (banCo.getLuotChoi() != aiMau) return;

    // Wait for ongoing player move animation to settle before launching AI move visually
    if (!aiDangSuyNghi) {
        aiDangSuyNghi = true;
        thoiGianChoAI = aiThinkRealistic ? 0.38f : 0.04f;
        aiActiveToken = aiEngine.requestMove(banCo, aiDifficulty, aiMau);
        aiSearchToken = aiActiveToken;
        return;
    }

    thoiGianChoAI -= dt;
    NuocDi aiMove;
    if (thoiGianChoAI <= 0.0f && !moveAnim.active && aiEngine.pollResult(aiMove, aiActiveToken)) {
        aiDangSuyNghi = false;
        if (aiActiveToken != aiSearchToken) {
            return;
        }
        
        if (aiMove.hangBatDau != -1) {
            auto qDi = banCo.timQuan(aiMove.hangBatDau, aiMove.cotBatDau);
            auto qBiAn = banCo.timQuan(aiMove.hangKetThuc, aiMove.cotKetThuc);
            bool anQuan = (qBiAn != nullptr);
            bool wasFlip = (qDi && qDi->getDangUp());
            bool capFaceDown = (qBiAn && qBiAn->getDangUp());

            if (banCo.diChuyen(aiMove.hangBatDau, aiMove.cotBatDau, aiMove.hangKetThuc, aiMove.cotKetThuc)) {
                batDauHieuUngNuocDi(aiMove.hangBatDau, aiMove.cotBatDau,
                                    aiMove.hangKetThuc, aiMove.cotKetThuc,
                                    qDi, qBiAn, wasFlip, capFaceDown);

                if (anQuan) soundManager.play(SoundType::CAPTURE);
                else soundManager.play(SoundType::MOVE);

                bool biChieu = banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong();
                if (banCo.getKetThuc()) {
                    if (banCo.getNguoiThang() == Mau::HOA) {
                        if (banCo.isHoaDoLapLai()) {
                            loaiKetThuc = KetThucLyDo::HOA_LAP_LAI;
                            lyDoKetThuc = Loc::tr(UiText::DRAW_BY_THREEFOLD_REPETITION_RULE);
                        } else {
                            loaiKetThuc = KetThucLyDo::KHON_BI;
                            lyDoKetThuc = Loc::tr(UiText::NO_LEGAL_MOVES_LEFT_DRAW);
                        }
                        soundManager.play(SoundType::CLICK);
                    } else if (banCo.getNguoiThang() == aiPlayerSide) {
                        loaiKetThuc = biChieu ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                        lyDoKetThuc = (Loc::getLanguage() == Language::TIENG_VIET)
                            ? (biChieu ? "Bạn đã chiếu bí máy AI!" : "Máy AI hết nước đi (Khốn bí)!")
                            : (biChieu ? "You checkmated the AI!" : "AI has no legal moves (Stalemate)!");
                        soundManager.play(SoundType::VICTORY);
                        khoiTaoVictoryParticles();
                    } else {
                        loaiKetThuc = biChieu ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                        lyDoKetThuc = (Loc::getLanguage() == Language::TIENG_VIET)
                            ? (biChieu ? "Máy AI đã chiếu bí bạn!" : "Bạn hết nước đi (Khốn bí)!")
                            : (biChieu ? "AI checkmated you!" : "You have no legal moves (Stalemate)!");
                        soundManager.play(SoundType::DEFEAT);
                        khoiTaoDefeatParticles();
                        kichHoatRungManHinh(0.45f, 7.0f);
                    }
                    tuDongLuuReplay();
                    khoiTaoNutPopup();
                } else if (biChieu) {
                    if (checkAlarmSound) soundManager.play(SoundType::CHECK);
                }
            }
        } else {
            banCo.setKetThuc(true);
            banCo.setNguoiThang(aiPlayerSide);
            if (banCo.kiemTraChieu(aiMau) || banCo.kiemTraChieuTuong()) {
                loaiKetThuc = KetThucLyDo::CHIEU_BI;
                lyDoKetThuc = Loc::tr(UiText::YOU_CHECKMATED_THE_AI);
            } else {
                loaiKetThuc = KetThucLyDo::KHON_BI;
                lyDoKetThuc = Loc::tr(UiText::AI_HAS_NO_LEGAL_MOVES_STALEMATE);
            }
            soundManager.play(SoundType::VICTORY);
            khoiTaoVictoryParticles();
            tuDongLuuReplay();
            khoiTaoNutPopup();
        }
    }
}

void GameManager::chonQuan(int hang, int cot) {
    auto q = banCo.timQuan(hang, cot);
    if (q) {
        if (q->getMau() == banCo.getLuotChoi()) {
            quanDangChon = q;
            soundManager.play(SoundType::CLICK);
            tinhCacNuocDiHopLe();
        } else {
            viTriNuocDiSai = sf::Vector2i(hang, cot);
            thoiGianNuocDiSai = 1.2f;
            lyDoNuocDiSai = Loc::tr(UiText::CANNOT_SELECT_OPPONENT_S_PIECE);
            viTriQuanRung = sf::Vector2i(hang, cot);
            thoiGianRungQuan = 0.35f;
            soundManager.play(SoundType::WRONG);
        }
    }
}

void GameManager::diChuyenQuan(int hang, int cot) {
    if (!quanDangChon) return;

    if (hang == quanDangChon->getHang() && cot == quanDangChon->getCot()) {
        quanDangChon = nullptr;
        cacNuocDiHopLe.clear();
        return;
    }

    auto quanDich = banCo.timQuan(hang, cot);
    if (quanDich && quanDich->getMau() == banCo.getLuotChoi()) {
        chonQuan(hang, cot);
        return;
    }

    bool nuocDiDung = false;
    for (const auto& nd : cacNuocDiHopLe) {
        if (nd.x == hang && nd.y == cot) {
            nuocDiDung = true;
            break;
        }
    }

    if (nuocDiDung) {
        auto qDi = quanDangChon;
        bool anQuan = (quanDich != nullptr);
        bool wasFlip = (qDi && qDi->getDangUp());
        bool capFaceDown = (quanDich && quanDich->getDangUp());
        int hbd = quanDangChon->getHang();
        int cbd = quanDangChon->getCot();

        if (banCo.diChuyen(hbd, cbd, hang, cot)) {
            quanDangChon = nullptr;
            cacNuocDiHopLe.clear();
            viTriNuocDiSai = sf::Vector2i(-1, -1);
            thoiGianNuocDiSai = 0.0f;

            batDauHieuUngNuocDi(hbd, cbd, hang, cot, qDi, quanDich, wasFlip, capFaceDown);

            if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
                netManager.sendMove(hbd, cbd, hang, cot);
            }

            if (anQuan) soundManager.play(SoundType::CAPTURE);
            else soundManager.play(SoundType::MOVE);

            bool biChieu = banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong();
            if (banCo.getKetThuc()) {
                if (banCo.getNguoiThang() == Mau::HOA) {
                    if (banCo.isHoaDoLapLai()) {
                        loaiKetThuc = KetThucLyDo::HOA_LAP_LAI;
                        lyDoKetThuc = Loc::tr(UiText::DRAW_BY_THREEFOLD_REPETITION_RULE);
                    } else {
                        loaiKetThuc = KetThucLyDo::KHON_BI;
                        lyDoKetThuc = Loc::tr(UiText::NO_LEGAL_MOVES_LEFT_DRAW_2);
                    }
                    soundManager.play(SoundType::CLICK);
                } else {
                    bool biChieuMauThua = banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong();
                    bool playerLostToAi = (cheDoChoi == CheDoChoi::VOI_MAY && banCo.getNguoiThang() != aiPlayerSide);
                    loaiKetThuc = biChieuMauThua ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                    if (playerLostToAi) {
                        lyDoKetThuc = (Loc::getLanguage() == Language::TIENG_VIET)
                            ? (biChieuMauThua ? "Máy AI đã chiếu bí bạn!" : "Bạn hết nước đi (Khốn bí)!")
                            : (biChieuMauThua ? "AI checkmated you!" : "You have no legal moves (Stalemate)!");
                        soundManager.play(SoundType::DEFEAT);
                        khoiTaoDefeatParticles();
                        kichHoatRungManHinh(0.45f, 7.0f);
                    } else if (biChieuMauThua) {
                        lyDoKetThuc = Loc::tr(UiText::CHECKMATE);
                        soundManager.play(SoundType::VICTORY);
                        khoiTaoVictoryParticles();
                    } else {
                        lyDoKetThuc = Loc::tr(UiText::OPPONENT_HAS_NO_LEGAL_MOVES_STALEMATE);
                        soundManager.play(SoundType::VICTORY);
                        khoiTaoVictoryParticles();
                    }
                }
                tuDongLuuReplay();
                khoiTaoNutPopup();
            } else if (biChieu) {
                if (checkAlarmSound) soundManager.play(SoundType::CHECK);
            }
        } else {
            viTriNuocDiSai = sf::Vector2i(hang, cot);
            thoiGianNuocDiSai = 1.3f;
            lyDoNuocDiSai = Loc::tr(UiText::ILLEGAL_MOVE);
            if (quanDangChon) {
                viTriQuanRung = sf::Vector2i(quanDangChon->getHang(), quanDangChon->getCot());
                thoiGianRungQuan = 0.35f;
            }
            soundManager.play(SoundType::WRONG);
        }
    } else {
        std::string lyDo = xacDinhLyDoNuocDiSai(quanDangChon, hang, cot);
        viTriNuocDiSai = sf::Vector2i(hang, cot);
        thoiGianNuocDiSai = 1.3f;
        lyDoNuocDiSai = lyDo;
        if (quanDangChon) {
            viTriQuanRung = sf::Vector2i(quanDangChon->getHang(), quanDangChon->getCot());
            thoiGianRungQuan = 0.35f;
        }
        soundManager.play(SoundType::WRONG);
    }
}

void GameManager::tinhCacNuocDiHopLe() {
    cacNuocDiHopLe.clear();
    if (!quanDangChon) return;

    int h = quanDangChon->getHang();
    int c = quanDangChon->getCot();

    for (int r = 0; r < BanCo::getSOHANG(); ++r) {
        for (int col = 0; col < BanCo::getSOCOT(); ++col) {
            if (banCo.kiemTraNuocDiHopLe(h, c, r, col)) {
                cacNuocDiHopLe.emplace_back(r, col);
            }
        }
    }
}

void GameManager::thucHienHoanTac() {
    // Undo removed as requested
}

void GameManager::thucHienDiTiep() {
    // Redo removed as requested
}

void GameManager::thucHienDauHang() {
    thucHienDauHang(banCo.getLuotChoi());
}

void GameManager::thucHienDauHang(Mau mau) {
    if (banCo.getKetThuc() || dangXemReplay) return;
    if (cheDoChoi == CheDoChoi::VOI_MAY && mau != aiPlayerSide) {
        mau = aiPlayerSide;
    }
    if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
        mau = onlineLocalSide;
        netManager.sendSimple(NetMsgType::MSG_RESIGN);
    }
    banCo.dauHang(mau);
    loaiKetThuc = KetThucLyDo::DAU_HANG;
    std::string tenNguoi = (mau == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
    if (mau == Mau::DO) {
        lyDoKetThuc = Loc::fmt(UiText::FMT_RESIGNED_RED, { tenNguoi });
    } else {
        lyDoKetThuc = Loc::fmt(UiText::FMT_RESIGNED_BLACK, { tenNguoi });
    }
    bool localLost = (cheDoChoi == CheDoChoi::VOI_MAY && mau == aiPlayerSide) ||
                     (cheDoChoi == CheDoChoi::TRUC_TUYEN && mau == onlineLocalSide);
    if (localLost) {
        soundManager.play(SoundType::DEFEAT);
        khoiTaoDefeatParticles();
        kichHoatRungManHinh(0.35f, 5.0f);
    } else {
        soundManager.play(SoundType::VICTORY);
        khoiTaoVictoryParticles();
    }
    tuDongLuuReplay();
    khoiTaoNutPopup();
}

void GameManager::thucHienXinHoa() {
    thucHienXinHoa(banCo.getLuotChoi());
}

void GameManager::thucHienXinHoa(Mau mau) {
    if (banCo.getKetThuc() || dangXemReplay) return;
    if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
        netManager.sendSimple(NetMsgType::MSG_DRAW_OFFER);
        bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
        hienToast(vi ? "Đã gửi lời đề nghị hòa tới đối thủ!" : "Draw offer sent to opponent!");
        soundManager.play(SoundType::CLICK);
        return;
    }
    nguoiXinHoa = mau;
    hienPopupXinHoa = true;
    soundManager.play(SoundType::CLICK);
}

void GameManager::chapNhanHoa() {
    hienPopupXinHoa = false;
    if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
        netManager.sendSimple(NetMsgType::MSG_DRAW_ACCEPT);
    }
    banCo.xinHoa();
    loaiKetThuc = KetThucLyDo::HOA_THOA_THUAN;
    lyDoKetThuc = Loc::tr(UiText::BOTH_PLAYERS_AGREED_TO_A_DRAW);
    soundManager.play(SoundType::CLICK);
    khoiTaoVictoryParticles();
    tuDongLuuReplay();
    khoiTaoNutPopup();
}

void GameManager::tuChoiHoa() {
    hienPopupXinHoa = false;
    if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
        netManager.sendSimple(NetMsgType::MSG_DRAW_DECLINE);
    }
    soundManager.play(SoundType::CLICK);
    hienToast(Loc::tr(UiText::DRAW_OFFER_WAS_DECLINED));
}

void GameManager::thucHienLuuGame() {
    capNhatThongTinSlots();
    trangThaiTruocLoad = TrangThai::DANG_CHOI;
    laCheDoLuu = true;
    capNhatNhanNut();
    trangThai = TrangThai::LOAD_MENU;
    soundManager.play(SoundType::CLICK);
}

void GameManager::thucHienLoadGame() {
    capNhatThongTinSlots();
    laCheDoLuu = false;
    capNhatNhanNut();
    trangThai = TrangThai::LOAD_MENU;
    soundManager.play(SoundType::CLICK);
}

void GameManager::quayLaiMenu() {
    aiSearchToken++;
    aiEngine.cancel();
    aiDangSuyNghi = false;
    netManager.disconnect();
    dangXemReplay = false;
    replayAutoPlay = false;
    hienMenuPopUp = false;
    trangThai = TrangThai::TITLE_SCREEN;
    titleSubMenu = TitleSubMenu::MODE_SELECT;
    titleMenuIndex = 0;
    soundManager.play(SoundType::CLICK);
}

void GameManager::hienToast(const std::string& msg) {
    toastMessage = msg;
    toastTimer = 2.5f;
}

sf::Vector2i GameManager::chuyenDoiToaDoManHinhThanhBanCo(const sf::Vector2i& viTriChuot) {
    float startX = offsetX;
    float startY = offsetY;
    float endX = offsetX + (BanCo::getSOCOT() - 1) * kichThuocO;
    float endY = offsetY + (BanCo::getSOHANG() - 1) * kichThuocO;

    float r = kichThuocO * 0.45f;
    if (viTriChuot.x < startX - r || viTriChuot.x > endX + r ||
        viTriChuot.y < startY - r || viTriChuot.y > endY + r) {
        return sf::Vector2i(-1, -1);
    }

    int cot = static_cast<int>(std::round((viTriChuot.x - startX) / kichThuocO));
    int hang = static_cast<int>(std::round((viTriChuot.y - startY) / kichThuocO));

    if (hang >= 0 && hang < BanCo::getSOHANG() && cot >= 0 && cot < BanCo::getSOCOT()) {
        return sf::Vector2i(hang, cot);
    }
    return sf::Vector2i(-1, -1);
}

sf::Vector2f GameManager::chuyenDoiToaDoBanCoThanhManHinh(int hang, int cot) {
    return sf::Vector2f(offsetX + cot * kichThuocO, offsetY + hang * kichThuocO);
}

void GameManager::taiTextures() {
    daTaiTextures = false;

    auto& am = AssetManager::get();

    textureBackground = am.texture(TextureId::BACKGROUND_PAVILION);
    texturePlayBg     = am.texture(TextureId::BACKGROUND_PAVILION);
    textureBanCo      = am.texture(TextureId::BOARD);

    // Board parameters (centered on 1200x800).
    // 65px cells + 50px rim leave room for the 29px pieces AND the coordinate
    // labels, so pieces never spill past the board edge or cover the labels.
    // Board surface: x 290..910, y 70..755; ebony bezel adds 12px each side.
    kichThuocO = 65.0f;
    offsetX    = 340.0f;
    offsetY    = 120.0f;

    // Load pieces
    const std::vector<std::string> pieceTypes = { "Tuong", "Si", "Voi", "Ma", "Xe", "Phao", "Tot" };
    for (const auto& t : pieceTypes) {
        textureQuanDo[t]  = am.getPieceTexture(t, Mau::DO);
        textureQuanDen[t] = am.getPieceTexture(t, Mau::DEN);
    }

    taiAvatarTextures();
    daTaiTextures = true;
}

void GameManager::taiAvatarTextures() {
    if (daTaiAvatarTextures) return;
    auto& am = AssetManager::get();
    for (int i = 0; i < 5; ++i) {
        avatarTextures[i] = am.getAvatarTexture(i);
    }
    daTaiAvatarTextures = true;
}


const sf::Texture* GameManager::layTextureQuan(const std::string& tenQuan, Mau mau) const {
    if (!daTaiTextures) return nullptr;
    if (mau == Mau::DO) {
        auto it = textureQuanDo.find(tenQuan);
        if (it != textureQuanDo.end() && it->second.getSize().x > 0) {
            return &(it->second);
        }
    } else if (mau == Mau::DEN) {
        auto it = textureQuanDen.find(tenQuan);
        if (it != textureQuanDen.end() && it->second.getSize().x > 0) {
            return &(it->second);
        }
    }
    return nullptr;
}

std::string GameManager::layKyHieuQuanTheoStyle(const std::string& tenGoc, Mau mau) const {
    if (pieceStyle == PieceStyle::REALISTIC_WOOD || pieceStyle == PieceStyle::VIETNAMESE) {
        return tenGoc; // "Xe", "Ma", "Voi", "Si", "Tuong", "Phao", "Tot"
    }

    if (pieceStyle == PieceStyle::SHORT_CODE) {
        if (tenGoc == "Xe") return "X";
        if (tenGoc == "Ma") return "M";
        if (tenGoc == "Voi") return "V";
        if (tenGoc == "Si") return "S";
        if (tenGoc == "Tuong") return "TG";
        if (tenGoc == "Phao") return "P";
        if (tenGoc == "Tot") return "T";
    }

    if (pieceStyle == PieceStyle::INTERNATIONAL) {
        if (tenGoc == "Xe") return "R";      // Rook
        if (tenGoc == "Ma") return "H";      // Horse / Knight
        if (tenGoc == "Voi") return "E";     // Elephant
        if (tenGoc == "Si") return "A";      // Advisor
        if (tenGoc == "Tuong") return "K";   // King
        if (tenGoc == "Phao") return "C";    // Cannon
        if (tenGoc == "Tot") return "P";     // Pawn
    }

    return tenGoc;
}

// Rendering

void GameManager::ve() {
    window.clear(sf::Color(14, 18, 26));

    // Task 1: Draw full-window cover background BEFORE applying centered 1200x800 viewport,
    // covering 100% of any aspect ratio (16:9 fullscreen, ultrawide, maximized window) with zero black bars.
    sf::Vector2u winSz = window.getSize();
    auto& assetMgr = AssetManager::get();
    if (winSz.x > 0 && winSz.y > 0) {
        float winW = static_cast<float>(winSz.x);
        float winH = static_cast<float>(winSz.y);
        sf::View fullWinView(sf::FloatRect(0.0f, 0.0f, winW, winH));
        window.setView(fullWinView);

        if (trangThai == TrangThai::DANG_CHOI) {
            const sf::Texture& titleBg = AssetManager::get().texture(TextureId::TITLE_BACKGROUND);
            if (titleBg.getSize().x > 0) {
                sf::Sprite bgSprite(titleBg);
                float tw = static_cast<float>(titleBg.getSize().x);
                float th = static_cast<float>(titleBg.getSize().y);
                float coverScale = std::max(winW / tw, winH / th);
                bgSprite.setOrigin(tw / 2.0f, th / 2.0f);
                bgSprite.setPosition(winW / 2.0f, winH / 2.0f);
                bgSprite.setScale(coverScale, coverScale);
                window.draw(bgSprite);
            }
            // Dim the whole window (not only the 1200x800 viewport) so the
            // side areas on 16:9 screens get the same tint as the centre.
            sf::RectangleShape dim(sf::Vector2f(winW, winH));
            dim.setFillColor(sf::Color(10, 8, 12, 120));
            window.draw(dim);
        } else if (trangThai == TrangThai::TITLE_SCREEN ||
                   trangThai == TrangThai::PVP_SETUP ||
                   trangThai == TrangThai::PVAI_SETUP ||
                   trangThai == TrangThai::ONLINE_SETUP ||
                   trangThai == TrangThai::REPLAY_MENU ||
                   trangThai == TrangThai::RANDOM_LUOT ||
                   trangThai == TrangThai::SETTINGS_MENU ||
                   trangThai == TrangThai::INTRODUCTION_MENU ||
                   trangThai == TrangThai::LOAD_MENU) {
            const sf::Texture& titleBg = AssetManager::get().texture(TextureId::TITLE_BACKGROUND);
            if (titleBg.getSize().x > 0) {
                sf::Sprite bgSprite(titleBg);
                float tw = static_cast<float>(titleBg.getSize().x);
                float th = static_cast<float>(titleBg.getSize().y);
                float coverScale = std::max(winW / tw, winH / th);
                bgSprite.setOrigin(tw / 2.0f, th / 2.0f);
                bgSprite.setPosition(winW / 2.0f, winH / 2.0f);
                bgSprite.setScale(coverScale, coverScale);
                window.draw(bgSprite);
            }
        } else {
            if (assetMgr.texture(TextureId::BACKGROUND_PAVILION).getSize().x > 0) {
                veNenMenuGiaoDien(window);
            } else if (textureBackground.getSize().x > 0 && textureBackground.getSize().y > 0) {
                sf::Sprite bgSprite(textureBackground);
                float tw = static_cast<float>(textureBackground.getSize().x);
                float th = static_cast<float>(textureBackground.getSize().y);
                float coverScale = std::max(winW / tw, winH / th);
                bgSprite.setOrigin(tw / 2.0f, th / 2.0f);
                bgSprite.setPosition(winW / 2.0f, winH / 2.0f);
                bgSprite.setScale(coverScale, coverScale);
                window.draw(bgSprite);
            }
        }
    }

    capNhatViewManHinh();
    if (trangThai == TrangThai::TITLE_SCREEN ||
        trangThai == TrangThai::PVP_SETUP ||
        trangThai == TrangThai::PVAI_SETUP ||
        trangThai == TrangThai::ONLINE_SETUP ||
        trangThai == TrangThai::REPLAY_MENU ||
        trangThai == TrangThai::RANDOM_LUOT ||
        trangThai == TrangThai::SETTINGS_MENU ||
        trangThai == TrangThai::INTRODUCTION_MENU ||
        trangThai == TrangThai::LOAD_MENU ||
        trangThai == TrangThai::DANG_CHOI) {
        // The background was already drawn to cover the whole window above.
        // Drawing it a second time at the 1200x800 scale left a visible seam
        // at the viewport edges on 16:9 / fullscreen.
    } else {
        atmosphere.draw(window);
    }

    if (trangThai == TrangThai::TITLE_SCREEN) {
        veTitleScreen();
    }
    else if (trangThai == TrangThai::MENU_CHINH) {
        if (menuChinh.isClosed() && !matchMenuTuDangChoi) {
            trangThai = TrangThai::TITLE_SCREEN;
            veTitleScreen();
        } else {
            veMenuChinh();
        }
    }
    else if (trangThai == TrangThai::PLAY_SUBMENU) {
        vePlaySubmenu();
    } else if (trangThai == TrangThai::PVP_SETUP || trangThai == TrangThai::PVAI_SETUP) {
        vePlaySetup();
    } else if (trangThai == TrangThai::ONLINE_SETUP) {
        veOnlineSetup();
    } else if (trangThai == TrangThai::REPLAY_MENU) {
        veReplayMenu();
    }
    else if (trangThai == TrangThai::RANDOM_LUOT) {
        veRandomLuot();
    }
    else if (trangThai == TrangThai::LOAD_MENU) {
        veLoadMenu();
    } else if (trangThai == TrangThai::SETTINGS_MENU) {
        veSettingsMenu();
    } else if (trangThai == TrangThai::INTRODUCTION_MENU) {
        veIntroMenu();
    } else if (trangThai == TrangThai::DANG_CHOI) {
        // 1. Board, highlights, pieces, move/capture animations, and keyboard cursor
        veBanCoTruyenThong();
        veHighlights();
        veCacQuanCo();
        veHieuUngDiChuyen();
        if (!dangXemReplay) {
            veConTroBanPhim();
        }

        // 2. Side player/history panels & turn/incense ribbon
        veThanhBenTrai();
        veThanhBenPhai();
        veThanhThongBao();

        // 3. Modals or Replay Controls
        if (dangXemReplay) {
            veThanhDieuKhienReplay();
        } else if (banCo.getKetThuc()) {
            veVictoryParticles();
            veDefeatParticles();
            vePopupKetThuc();
        } else if (hienPopupXinHoa) {
            vePopupXinHoa();
        } else if (hienMenuPopUp) {
            veMenuPopUpInGame();
        }

        if (thoiGianNuocDiSai > 0.0f) {
            vePopupNuocDiSai();
        }
    }

    veToast();

    // Draw cursor
    if (assetMgr.texture(TextureId::TB_CURSOR_01C).getSize().x > 0) {
        sf::Vector2i mPos = sf::Mouse::getPosition(window);
        if (mPos.x >= 0 && mPos.x < static_cast<int>(winSz.x) &&
            mPos.y >= 0 && mPos.y < static_cast<int>(winSz.y)) {
            bool isPressed = sf::Mouse::isButtonPressed(sf::Mouse::Left);
            const sf::Texture& curTex = (isPressed && assetMgr.texture(TextureId::TB_CURSOR_01D).getSize().x > 0)
                                        ? assetMgr.texture(TextureId::TB_CURSOR_01D)
                                        : assetMgr.texture(TextureId::TB_CURSOR_01C);
            sf::Sprite curSprite(curTex);
            curSprite.setOrigin(1.0f, 0.0f);
            curSprite.setScale(2.2f, 2.2f);

            sf::View prevView = window.getView();
            window.setView(sf::View(sf::FloatRect(
                0.0f, 0.0f,
                static_cast<float>(winSz.x),
                static_cast<float>(winSz.y))));
            curSprite.setPosition(static_cast<float>(mPos.x), static_cast<float>(mPos.y));
            window.draw(curSprite);
            window.setView(prevView);
        }
    }

    window.display();
}
void GameManager::veBanCoTruyenThong() {
    float gridW = (BanCo::getSOCOT() - 1) * kichThuocO;
    float gridH = (BanCo::getSOHANG() - 1) * kichThuocO;
    float margin = 50.0f;
    float bx = offsetX - margin;
    float by = offsetY - margin;
    float boardW = gridW + margin * 2.0f;
    float boardH = gridH + margin * 2.0f;

    // Wrap board cleanly with dark ebony wood bezel + brass cloud corner brackets
    FantasyUI::get().drawPanel(window, sf::FloatRect(bx - 12.0f, by - 12.0f, boardW + 24.0f, boardH + 24.0f), OrientalPanelStyle::EBONY_WOOD);

    // Crafted antique board palette (removes bright mint & mismatched shiny textures)
    sf::Color boardBgCol(220, 185, 135);
    sf::Color borderCol(70, 40, 20);
    sf::Color lineCol(70, 40, 20);
    sf::Color riverCol(70, 40, 20, 220);
    sf::Color riverEmbossCol(248, 232, 198, 95);
    sf::Color grainCol(95, 58, 28, 16);

    if (boardTheme == BoardTheme::IMPERIAL_JADE) {
        boardBgCol = sf::Color(168, 194, 162);
        borderCol = sf::Color(35, 58, 42);
        lineCol = sf::Color(35, 58, 42);
        riverCol = sf::Color(30, 52, 36, 225);
        riverEmbossCol = sf::Color(225, 240, 220, 90);
        grainCol = sf::Color(35, 60, 42, 14);
    } else if (boardTheme == BoardTheme::MIDNIGHT_INK) {
        boardBgCol = sf::Color(34, 40, 52);
        borderCol = sf::Color(150, 118, 62);
        lineCol = sf::Color(125, 150, 182);
        riverCol = sf::Color(208, 178, 116, 225);
        riverEmbossCol = sf::Color(10, 12, 18, 160);
        grainCol = sf::Color(255, 255, 255, 8);
    } else if (boardTheme == BoardTheme::WARM_BAMBOO) {
        boardBgCol = sf::Color(210, 175, 125);
        borderCol = sf::Color(68, 38, 18);
        lineCol = sf::Color(68, 38, 18);
        riverCol = sf::Color(68, 38, 18, 220);
        riverEmbossCol = sf::Color(242, 224, 188, 90);
        grainCol = sf::Color(85, 50, 22, 18);
    }

    // Main antique board surface
    sf::RectangleShape boardBg(sf::Vector2f(boardW, boardH));
    boardBg.setPosition(bx, by);
    boardBg.setFillColor(boardBgCol);
    boardBg.setOutlineThickness(2.0f);
    boardBg.setOutlineColor(borderCol);
    window.draw(boardBg);

    // Subtle horizontal wood / bamboo grain stripes
    for (float gy = by + 8.0f; gy < by + boardH - 6.0f; gy += 14.0f) {
        sf::RectangleShape grain(sf::Vector2f(boardW - 8.0f, 2.0f));
        grain.setPosition(bx + 4.0f, std::round(gy));
        grain.setFillColor(grainCol);
        window.draw(grain);
    }

    // Thick ink line helper (2.0px for crisp readability)
    auto drawThickLine = [this](sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color col) {
        sf::Vector2f diff = b - a;
        float len = std::sqrt(diff.x * diff.x + diff.y * diff.y);
        if (len <= 0.001f) {
            return;
        }
        sf::RectangleShape seg(sf::Vector2f(len, thickness));
        seg.setOrigin(0.0f, thickness / 2.0f);
        seg.setPosition(a);
        seg.setRotation(std::atan2(diff.y, diff.x) * 180.0f / 3.14159265f);
        seg.setFillColor(col);
        window.draw(seg);
    };

    // Double outer framing line around the grid
    sf::RectangleShape outerFrame(sf::Vector2f(gridW + 10.0f, gridH + 10.0f));
    outerFrame.setPosition(offsetX - 5.0f, offsetY - 5.0f);
    outerFrame.setFillColor(sf::Color::Transparent);
    outerFrame.setOutlineThickness(2.0f);
    outerFrame.setOutlineColor(lineCol);
    window.draw(outerFrame);

    // Horizontal grid rows (10)
    for (int r = 0; r < BanCo::getSOHANG(); ++r) {
        sf::Vector2f p1 = chuyenDoiToaDoBanCoThanhManHinh(r, 0);
        sf::Vector2f p2 = chuyenDoiToaDoBanCoThanhManHinh(r, BanCo::getSOCOT() - 1);
        drawThickLine(p1, p2, 2.0f, lineCol);
    }

    // Vertical grid columns (outer solid, inner split at Chu-Han river)
    for (int c = 0; c < BanCo::getSOCOT(); ++c) {
        if (c == 0 || c == BanCo::getSOCOT() - 1) {
            drawThickLine(
                chuyenDoiToaDoBanCoThanhManHinh(0, c),
                chuyenDoiToaDoBanCoThanhManHinh(BanCo::getSOHANG() - 1, c),
                2.0f, lineCol
            );
        } else {
            drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(0, c), chuyenDoiToaDoBanCoThanhManHinh(4, c), 2.0f, lineCol);
            drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(5, c), chuyenDoiToaDoBanCoThanhManHinh(9, c), 2.0f, lineCol);
        }
    }

    // Palace diagonals (top & bottom 3x3 fortresses)
    drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(0, 3), chuyenDoiToaDoBanCoThanhManHinh(2, 5), 2.0f, lineCol);
    drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(0, 5), chuyenDoiToaDoBanCoThanhManHinh(2, 3), 2.0f, lineCol);
    drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(7, 3), chuyenDoiToaDoBanCoThanhManHinh(9, 5), 2.0f, lineCol);
    drawThickLine(chuyenDoiToaDoBanCoThanhManHinh(7, 5), chuyenDoiToaDoBanCoThanhManHinh(9, 3), 2.0f, lineCol);

    // Traditional Cannon & Soldier intersection L-markers
    auto drawMarkerTicks = [&](int row, int col, bool leftEdge, bool rightEdge) {
        sf::Vector2f p = chuyenDoiToaDoBanCoThanhManHinh(row, col);
        float gap = 5.0f;
        float arm = 7.0f;
        auto tickCorner = [&](float sx, float sy) {
            sf::Vector2f corner(p.x + sx * gap, p.y + sy * gap);
            drawThickLine(corner, sf::Vector2f(corner.x + sx * arm, corner.y), 1.6f, lineCol);
            drawThickLine(corner, sf::Vector2f(corner.x, corner.y + sy * arm), 1.6f, lineCol);
        };
        if (!leftEdge) {
            tickCorner(-1.0f, -1.0f);
            tickCorner(-1.0f, 1.0f);
        }
        if (!rightEdge) {
            tickCorner(1.0f, -1.0f);
            tickCorner(1.0f, 1.0f);
        }
    };
    drawMarkerTicks(2, 1, false, false);
    drawMarkerTicks(2, 7, false, false);
    drawMarkerTicks(7, 1, false, false);
    drawMarkerTicks(7, 7, false, false);
    for (int col : {0, 2, 4, 6, 8}) {
        drawMarkerTicks(3, col, col == 0, col == 8);
        drawMarkerTicks(6, col, col == 0, col == 8);
    }

    // Engraved Traditional River Calligraphy: "楚 河" and "漢 界" using NomNaTong Hanzi font
    const sf::Font& riverFont = (!fontHan.getInfo().family.empty()) ? fontHan : fontBold;
    auto drawRiverPhrase = [&](const wchar_t* glyphText, float centerX) {
        sf::Text emboss;
        emboss.setFont(riverFont);
        emboss.setCharacterSize(30);
        emboss.setString(sf::String(glyphText));
        sf::FloatRect rb = emboss.getLocalBounds();
        emboss.setOrigin(std::round(rb.left + rb.width / 2.0f), std::round(rb.top + rb.height / 2.0f));
        emboss.setPosition(std::round(centerX + 1.0f), std::round(offsetY + 4.5f * kichThuocO + 1.0f));
        emboss.setFillColor(riverEmbossCol);
        window.draw(emboss);

        sf::Text mainTxt = emboss;
        mainTxt.setPosition(std::round(centerX), std::round(offsetY + 4.5f * kichThuocO));
        mainTxt.setFillColor(riverCol);
        window.draw(mainTxt);
    };
    drawRiverPhrase(L"\u695A  \u6CB3", offsetX + 2.0f * kichThuocO);
    drawRiverPhrase(L"\u6F22  \u754C", offsetX + 6.0f * kichThuocO);

    // Subtle engraved board coordinates around inner rim
    if (hienToaDo) {
        sf::Color coordCol = lineCol;
        coordCol.a = 175;

        for (int c = 0; c < BanCo::getSOCOT(); ++c) {
            sf::Text tTop;
            tTop.setFont(font);
            tTop.setCharacterSize(12);
            tTop.setStyle(sf::Text::Bold);
            tTop.setString(std::to_string(c + 1));
            tTop.setFillColor(coordCol);
            sf::FloatRect tb = tTop.getLocalBounds();
            tTop.setOrigin(std::round(tb.left + tb.width / 2.0f), 0.0f);
            tTop.setPosition(std::round(offsetX + c * kichThuocO), std::round(by + 5.0f));
            window.draw(tTop);

            sf::Text tBot;
            tBot.setFont(font);
            tBot.setCharacterSize(12);
            tBot.setStyle(sf::Text::Bold);
            tBot.setString(std::to_string(BanCo::getSOCOT() - c));
            tBot.setFillColor(coordCol);
            sf::FloatRect bb = tBot.getLocalBounds();
            tBot.setOrigin(std::round(bb.left + bb.width / 2.0f), 0.0f);
            tBot.setPosition(std::round(offsetX + c * kichThuocO), std::round(by + boardH - 20.0f));
            window.draw(tBot);
        }

        const char rowLetters[] = "ABCDEFGHIJ";
        for (int r = 0; r < BanCo::getSOHANG(); ++r) {
            sf::Text tLeft;
            tLeft.setFont(font);
            tLeft.setCharacterSize(12);
            tLeft.setStyle(sf::Text::Bold);
            tLeft.setString(std::string(1, rowLetters[r]));
            tLeft.setFillColor(coordCol);
            tLeft.setPosition(std::round(bx + 9.0f), std::round(offsetY + r * kichThuocO - 8.0f));
            window.draw(tLeft);

            sf::Text tRight;
            tRight.setFont(font);
            tRight.setCharacterSize(12);
            tRight.setStyle(sf::Text::Bold);
            tRight.setString(std::string(1, rowLetters[r]));
            tRight.setFillColor(coordCol);
            tRight.setPosition(std::round(bx + boardW - 18.0f), std::round(offsetY + r * kichThuocO - 8.0f));
            window.draw(tRight);
        }
    }
}

void GameManager::veHighlights() {
    // 1. Last Move Highlight (if enabled)
    if (hienNuocDiCuoi) {
        NuocDi lastMove = banCo.getNuocDiCuoi();
        if (lastMove.hangBatDau != -1) {
            sf::Vector2f p1 = chuyenDoiToaDoBanCoThanhManHinh(lastMove.hangBatDau, lastMove.cotBatDau);
            sf::Vector2f p2 = chuyenDoiToaDoBanCoThanhManHinh(lastMove.hangKetThuc, lastMove.cotKetThuc);
            
            sf::CircleShape c1(28.0f);
            c1.setOrigin(28.0f, 28.0f);
            c1.setPosition(p1);
            c1.setFillColor(sf::Color(80, 160, 240, 90));
            window.draw(c1);

            sf::CircleShape c2(28.0f);
            c2.setOrigin(28.0f, 28.0f);
            c2.setPosition(p2);
            c2.setFillColor(sf::Color(80, 160, 240, 120));
            window.draw(c2);
        }
    }

    // Move hints
    if (quanDangChon) {
        sf::Vector2f pos = chuyenDoiToaDoBanCoThanhManHinh(quanDangChon->getHang(), quanDangChon->getCot());
        if (thoiGianRungQuan > 0.0f && viTriQuanRung.x == quanDangChon->getHang() && viTriQuanRung.y == quanDangChon->getCot()) {
            float shakeOffset = std::sin(thoiGianRungQuan * 48.0f) * 7.0f * (thoiGianRungQuan / 0.35f);
            pos.x += shakeOffset;
        }
        sf::CircleShape selCircle(30.0f);
        selCircle.setOrigin(30.0f, 30.0f);
        selCircle.setPosition(pos);
        selCircle.setFillColor(sf::Color(255, 215, 0, 140));
        selCircle.setOutlineThickness(2.5f);
        selCircle.setOutlineColor(sf::Color(255, 230, 80));
        window.draw(selCircle);

        if (hienGoiY) {
            for (const auto& nd : cacNuocDiHopLe) {
                sf::Vector2f destPos = chuyenDoiToaDoBanCoThanhManHinh(nd.x, nd.y);
                bool coQuan = banCo.coQuanTai(nd.x, nd.y);
                if (coQuan) {
                    sf::CircleShape capCircle(28.0f);
                    capCircle.setOrigin(28.0f, 28.0f);
                    capCircle.setPosition(destPos);
                    capCircle.setFillColor(sf::Color(230, 40, 40, 120));
                    capCircle.setOutlineThickness(2.5f);
                    capCircle.setOutlineColor(sf::Color(250, 80, 80));
                    window.draw(capCircle);
                } else {
                    sf::CircleShape dot(8.0f);
                    dot.setOrigin(8.0f, 8.0f);
                    dot.setPosition(destPos);
                    dot.setFillColor(sf::Color(30, 180, 60, 210));
                    dot.setOutlineThickness(1.5f);
                    dot.setOutlineColor(sf::Color::White);
                    window.draw(dot);
                }
            }
        }
    }

    // 3. Invalid Move Visual Feedback on the board
    if (thoiGianNuocDiSai > 0.0f && viTriNuocDiSai.x != -1) {
        sf::Vector2f badPos = chuyenDoiToaDoBanCoThanhManHinh(viTriNuocDiSai.x, viTriNuocDiSai.y);
        float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 12.0f);
        
        // Red warning circle
        sf::CircleShape badCircle(28.0f);
        badCircle.setOrigin(28.0f, 28.0f);
        badCircle.setPosition(badPos);
        badCircle.setFillColor(sf::Color(230, 30, 30, 90));
        badCircle.setOutlineThickness(3.0f + pulse * 1.5f);
        badCircle.setOutlineColor(sf::Color(255, 50, 50, static_cast<sf::Uint8>(200 + pulse * 55)));
        window.draw(badCircle);

        // Bold red 'X' mark
        float arm = 14.0f;
        sf::Vertex xMark[] = {
            sf::Vertex(sf::Vector2f(badPos.x - arm, badPos.y - arm), sf::Color(255, 240, 240)),
            sf::Vertex(sf::Vector2f(badPos.x + arm, badPos.y + arm), sf::Color(255, 240, 240)),
            sf::Vertex(sf::Vector2f(badPos.x + arm, badPos.y - arm), sf::Color(255, 240, 240)),
            sf::Vertex(sf::Vector2f(badPos.x - arm, badPos.y + arm), sf::Color(255, 240, 240))
        };
        window.draw(xMark, 4, sf::Lines);
    }

    // Helper lambdas for check and checkmate rendering
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 8.0f);

    auto veTiaChieu = [&](sf::Vector2f pFrom, sf::Vector2f pTo, bool isCheckmate) {
        sf::Vector2f diff = pTo - pFrom;
        float dist = std::hypot(diff.x, diff.y);
        if (dist <= 30.0f) return;

        sf::Vector2f dir = diff / dist;
        sf::Vector2f normal(-dir.y, dir.x);
        sf::Vector2f pStart = pFrom + dir * 29.0f;
        sf::Vector2f pEnd = pTo - dir * 29.0f;
        float beamLen = dist - 58.0f;
        if (beamLen <= 2.0f) return;

        float angleDeg = std::atan2(dir.y, dir.x) * 180.0f / 3.14159265f;

        // 1. Outer radiant glow beam
        float beamThick = isCheckmate ? 5.5f : 4.2f;
        sf::RectangleShape outerBeam(sf::Vector2f(beamLen, beamThick));
        outerBeam.setOrigin(0.0f, beamThick / 2.0f);
        outerBeam.setPosition(pStart);
        outerBeam.setRotation(angleDeg);
        sf::Color outerCol = isCheckmate ? sf::Color(255, 60, 30, static_cast<sf::Uint8>(170 + pulse * 75))
                                         : sf::Color(255, 110, 30, static_cast<sf::Uint8>(150 + pulse * 65));
        outerBeam.setFillColor(outerCol);
        window.draw(outerBeam);

        // 2. Inner blazing core line
        sf::RectangleShape innerBeam(sf::Vector2f(beamLen, 2.0f));
        innerBeam.setOrigin(0.0f, 1.0f);
        innerBeam.setPosition(pStart);
        innerBeam.setRotation(angleDeg);
        innerBeam.setFillColor(sf::Color(255, 245, 170, 245));
        window.draw(innerBeam);

        // 3. Arrowhead pointing at the General
        sf::ConvexShape arrow(3);
        arrow.setPoint(0, pEnd);
        arrow.setPoint(1, pEnd - dir * 14.0f + normal * 7.5f);
        arrow.setPoint(2, pEnd - dir * 14.0f - normal * 7.5f);
        arrow.setFillColor(isCheckmate ? sf::Color(255, 220, 80) : sf::Color(255, 180, 60));
        arrow.setOutlineThickness(1.5f);
        arrow.setOutlineColor(isCheckmate ? sf::Color(255, 40, 30) : sf::Color(210, 50, 20));
        window.draw(arrow);

        // 4. Energy pulse particle travelling continuously along the beam
        float tPulse = std::fmod(bannerPulseClock.getElapsedTime().asSeconds() * 2.2f, 1.0f);
        sf::Vector2f dotPos = pStart + dir * (beamLen * tPulse);
        sf::CircleShape dot(isCheckmate ? 4.5f : 3.8f);
        dot.setOrigin(dot.getRadius(), dot.getRadius());
        dot.setPosition(dotPos);
        dot.setFillColor(sf::Color(255, 255, 230, 250));
        window.draw(dot);
    };

    auto veHuyHieuQuan = [&](sf::Vector2f pos, const std::string& text, sf::Color bgColor, sf::Color outlineColor, sf::Color textColor, bool placeAbove) {
        sf::Font& f = getMenuFont(tiengViet, true);
        sf::Text t;
        t.setFont(f);
        t.setCharacterSize(11);
        t.setStyle(sf::Text::Bold);
        t.setString(toUtf8(text));
        t.setFillColor(textColor);
        sf::FloatRect tb = t.getLocalBounds();

        float pw = std::max(tb.width + 14.0f, 68.0f);
        float ph = 18.0f;
        float py = placeAbove ? (pos.y - 37.0f) : (pos.y + 37.0f);

        sf::RectangleShape pill(sf::Vector2f(pw, ph));
        pill.setOrigin(pw / 2.0f, ph / 2.0f);
        pill.setPosition(pos.x, py);
        pill.setFillColor(bgColor);
        pill.setOutlineThickness(1.2f);
        pill.setOutlineColor(outlineColor);
        window.draw(pill);

        t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t.setPosition(std::round(pos.x), std::round(py));
        window.draw(t);
    };

    // 4. King under CHECK Visual Effect (Dramatic pulsing aura, shockwave, checking pieces & attack beams)
    if (!banCo.getKetThuc() && (banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong())) {
        std::shared_ptr<QuanCo> tuongBiChieu = nullptr;
        for (const auto& q : banCo.getCacQuan()) {
            if (q && !q->getDaBiAn() && q->getMau() == banCo.getLuotChoi() && q->laTuong()) {
                tuongBiChieu = q;
                break;
            }
        }

        if (tuongBiChieu) {
            sf::Vector2f kPos = chuyenDoiToaDoBanCoThanhManHinh(tuongBiChieu->getHang(), tuongBiChieu->getCot());

            // Pulsing red danger glow
            float ringR = 34.0f + pulse * 6.0f;
            sf::CircleShape checkRing(ringR);
            checkRing.setOrigin(ringR, ringR);
            checkRing.setPosition(kPos);
            checkRing.setFillColor(sf::Color(255, 30, 20, static_cast<sf::Uint8>(60 + pulse * 70)));
            checkRing.setOutlineThickness(2.5f);
            checkRing.setOutlineColor(sf::Color(255, 60, 40, static_cast<sf::Uint8>(180 + pulse * 75)));
            window.draw(checkRing);

            // Expanding shockwave ring
            float wavePulse = std::fmod(bannerPulseClock.getElapsedTime().asSeconds() * 1.5f, 1.0f);
            float waveR = 28.0f + wavePulse * 24.0f;
            sf::CircleShape wave(waveR);
            wave.setOrigin(waveR, waveR);
            wave.setPosition(kPos);
            wave.setFillColor(sf::Color::Transparent);
            wave.setOutlineThickness(2.0f);
            wave.setOutlineColor(sf::Color(255, 50, 40, static_cast<sf::Uint8>((1.0f - wavePulse) * 210)));
            window.draw(wave);

            // Highlight all pieces actively delivering check
            auto danhSachChieu = banCo.timCacQuanDangChieu(banCo.getLuotChoi());
            for (const auto& qAtk : danhSachChieu) {
                if (!qAtk || qAtk->getDaBiAn()) continue;
                sf::Vector2f atkPos = chuyenDoiToaDoBanCoThanhManHinh(qAtk->getHang(), qAtk->getCot());

                // Pulsing orange-gold aura on checking piece
                float aRingR = 32.0f + pulse * 4.0f;
                sf::CircleShape atkRing(aRingR);
                atkRing.setOrigin(aRingR, aRingR);
                atkRing.setPosition(atkPos);
                atkRing.setFillColor(sf::Color(255, 140, 20, static_cast<sf::Uint8>(50 + pulse * 60)));
                atkRing.setOutlineThickness(2.2f);
                atkRing.setOutlineColor(sf::Color(255, 185, 40, static_cast<sf::Uint8>(190 + pulse * 65)));
                window.draw(atkRing);

                ve4GocLuaChon(window, sf::Vector2f(atkPos.x - 30.0f, atkPos.y - 30.0f), sf::Vector2f(60.0f, 60.0f), 1.0f, 1.1f);
            }

            // Check if king has no legal escape moves
            bool tuongCoNuocChay = false;
            for (int r = 0; r < BanCo::getSOHANG(); ++r) {
                for (int c = 0; c < BanCo::getSOCOT(); ++c) {
                    if (banCo.kiemTraNuocDiHopLe(tuongBiChieu->getHang(), tuongBiChieu->getCot(), r, c)) {
                        tuongCoNuocChay = true;
                        break;
                    }
                }
                if (tuongCoNuocChay) break;
            }

            // If king cannot move and move hints are ON: highlight friendly pieces that can rescue the king!
            if (!tuongCoNuocChay && hienGoiY) {
                for (const auto& qSave : banCo.getCacQuan()) {
                    if (qSave && !qSave->getDaBiAn() && qSave->getMau() == banCo.getLuotChoi() && !qSave->laTuong()) {
                        bool coNuocGiai = false;
                        for (int r = 0; r < BanCo::getSOHANG(); ++r) {
                            for (int c = 0; c < BanCo::getSOCOT(); ++c) {
                                if (banCo.kiemTraNuocDiHopLe(qSave->getHang(), qSave->getCot(), r, c)) {
                                    coNuocGiai = true;
                                    break;
                                }
                            }
                            if (coNuocGiai) break;
                        }

                        if (coNuocGiai) {
                            sf::Vector2f savePos = chuyenDoiToaDoBanCoThanhManHinh(qSave->getHang(), qSave->getCot());
                            sf::CircleShape saveRing(31.0f);
                            saveRing.setOrigin(31.0f, 31.0f);
                            saveRing.setPosition(savePos);
                            saveRing.setFillColor(sf::Color(40, 200, 110, static_cast<sf::Uint8>(40 + pulse * 45)));
                            saveRing.setOutlineThickness(2.0f);
                            saveRing.setOutlineColor(sf::Color(65, 235, 140, static_cast<sf::Uint8>(170 + pulse * 70)));
                            window.draw(saveRing);
                        }
                    }
                }
            }
        }
    }

    // 5. Post-Match CHECKMATE / VICTORY Highlights:
    // Highlight the checkmating pieces, the defeated General, and attack trajectories
    if (banCo.getKetThuc() && banCo.getNguoiThang() != Mau::HOA) {
        Mau mauThang = banCo.getNguoiThang();
        Mau mauThua = (mauThang == Mau::DO) ? Mau::DEN : Mau::DO;

        std::shared_ptr<QuanCo> tuongThua = nullptr;
        for (const auto& q : banCo.getCacQuan()) {
            if (q && !q->getDaBiAn() && q->getMau() == mauThua && q->laTuong()) {
                tuongThua = q;
                break;
            }
        }

        if (tuongThua) {
            sf::Vector2f kPos = chuyenDoiToaDoBanCoThanhManHinh(tuongThua->getHang(), tuongThua->getCot());

            // 1. Defeated General: Pulsing crimson danger ring
            float ringR = 35.0f + pulse * 6.0f;
            sf::CircleShape defeatedRing(ringR);
            defeatedRing.setOrigin(ringR, ringR);
            defeatedRing.setPosition(kPos);
            defeatedRing.setFillColor(sf::Color(255, 30, 20, static_cast<sf::Uint8>(80 + pulse * 65)));
            defeatedRing.setOutlineThickness(3.0f);
            defeatedRing.setOutlineColor(sf::Color(255, 60, 40, static_cast<sf::Uint8>(200 + pulse * 55)));
            window.draw(defeatedRing);

            // Expanding shockwaves around fallen general
            float wave1 = std::fmod(bannerPulseClock.getElapsedTime().asSeconds() * 1.4f, 1.0f);
            float wave2 = std::fmod(bannerPulseClock.getElapsedTime().asSeconds() * 1.4f + 0.5f, 1.0f);
            auto drawWave = [&](float wp) {
                float wr = 28.0f + wp * 28.0f;
                sf::CircleShape w(wr);
                w.setOrigin(wr, wr);
                w.setPosition(kPos);
                w.setFillColor(sf::Color::Transparent);
                w.setOutlineThickness(2.0f);
                w.setOutlineColor(sf::Color(255, 50, 40, static_cast<sf::Uint8>((1.0f - wp) * 220)));
                window.draw(w);
            };
            drawWave(wave1);
            drawWave(wave2);

            // Crimson corner brackets on General
            ve4GocLuaChon(window, sf::Vector2f(kPos.x - 32.0f, kPos.y - 32.0f), sf::Vector2f(64.0f, 64.0f), 2.0f, 1.4f);

            // Check if there are active checkmating attackers
            auto danhSachChieu = banCo.timCacQuanDangChieu(mauThua);

            // Badge on General
            bool placeAboveK = (tuongThua->getHang() > 4);
            if (loaiKetThuc == KetThucLyDo::DAU_HANG) {
                veHuyHieuQuan(kPos, Loc::tr(UiText::RESIGNED),
                             sf::Color(120, 45, 35, 240), sf::Color(225, 110, 90), sf::Color(255, 235, 180), placeAboveK);
            } else if (loaiKetThuc == KetThucLyDo::HET_GIO) {
                veHuyHieuQuan(kPos, Loc::tr(UiText::TIME_OUT),
                             sf::Color(135, 65, 20, 240), sf::Color(245, 150, 45), sf::Color(255, 235, 180), placeAboveK);
            } else if (!danhSachChieu.empty()) {
                veHuyHieuQuan(kPos, Loc::tr(UiText::CHECKMATED),
                             sf::Color(145, 18, 18, 240), sf::Color(255, 75, 65), sf::Color(255, 235, 140), placeAboveK);
            } else {
                veHuyHieuQuan(kPos, Loc::tr(UiText::STALEMATED),
                             sf::Color(140, 75, 15, 240), sf::Color(245, 150, 40), sf::Color(255, 240, 160), placeAboveK);
            }

            // 2. Checkmating Pieces: Radiant imperial gold aura, 4 corner brackets, badges & attack beams!
            for (const auto& qAtk : danhSachChieu) {
                if (!qAtk || qAtk->getDaBiAn()) continue;
                sf::Vector2f atkPos = chuyenDoiToaDoBanCoThanhManHinh(qAtk->getHang(), qAtk->getCot());

                // Glowing radiant imperial gold halo
                float haloR = 34.0f + pulse * 5.0f;
                sf::CircleShape halo(haloR);
                halo.setOrigin(haloR, haloR);
                halo.setPosition(atkPos);
                halo.setFillColor(sf::Color(255, 195, 25, static_cast<sf::Uint8>(80 + pulse * 65)));
                halo.setOutlineThickness(3.0f);
                halo.setOutlineColor(sf::Color(255, 225, 75, static_cast<sf::Uint8>(210 + pulse * 45)));
                window.draw(halo);

                // Gold 4 corner brackets
                ve4GocLuaChon(window, sf::Vector2f(atkPos.x - 32.0f, atkPos.y - 32.0f), sf::Vector2f(64.0f, 64.0f), 2.0f, 1.4f);

                // Badge on checking piece
                bool placeAboveAtk = (qAtk->getHang() > 4);
                veHuyHieuQuan(atkPos, Loc::tr(UiText::CHECKMATE_2),
                             sf::Color(145, 95, 15, 240), sf::Color(255, 215, 60), sf::Color(255, 250, 190), placeAboveAtk);
            }
        }
    }
}

void GameManager::veMotQuanCo(sf::Vector2f pos, const std::shared_ptr<QuanCo>& q,
                              float scaleX, float scaleY, sf::Uint8 alpha,
                              bool forceFaceDown, float shadowExtra) {
    if (!q) return;
    float r = 29.0f;
    float targetDiameter = r * 2.0f;
    bool isRed = (q->getMau() == Mau::DO);
    bool faceDown = forceFaceDown || q->getDangUp();
    float sx = std::max(0.05f, scaleX);
    float sy = std::max(0.05f, scaleY);

    if (faceDown) {
        // Mặt úp (Cờ Úp): quân sơn mài đỏ son / chàm đậm với vòng đồng và dấu ấn bí ẩn
        sf::CircleShape shadow(r + 2.0f);
        shadow.setOrigin(r + 2.0f, r + 2.0f);
        shadow.setScale(sx, sy);
        shadow.setPosition(pos.x + 2.0f + shadowExtra * 0.5f, pos.y + 3.0f + shadowExtra);
        shadow.setFillColor(sf::Color(10, 6, 4, static_cast<sf::Uint8>(alpha * 0.45f)));
        window.draw(shadow);

        sf::CircleShape outer(r + 2.0f);
        outer.setOrigin(r + 2.0f, r + 2.0f);
        outer.setScale(sx, sy);
        outer.setPosition(pos);
        outer.setFillColor(sf::Color(isRed ? 112 : 24, isRed ? 22 : 34, isRed ? 16 : 56, alpha));
        outer.setOutlineThickness(1.5f);
        outer.setOutlineColor(sf::Color(196, 154, 72, alpha));
        window.draw(outer);

        sf::CircleShape body(r - 2.0f);
        body.setOrigin(r - 2.0f, r - 2.0f);
        body.setScale(sx, sy);
        body.setPosition(pos);
        body.setFillColor(sf::Color(isRed ? 148 : 34, isRed ? 30 : 48, isRed ? 22 : 76, alpha));
        body.setOutlineThickness(1.2f);
        body.setOutlineColor(sf::Color(232, 196, 108, alpha));
        window.draw(body);

        sf::CircleShape inner(r - 7.5f);
        inner.setOrigin(r - 7.5f, r - 7.5f);
        inner.setScale(sx, sy);
        inner.setPosition(pos);
        inner.setFillColor(sf::Color::Transparent);
        inner.setOutlineThickness(1.0f);
        inner.setOutlineColor(sf::Color(232, 196, 108, static_cast<sf::Uint8>(alpha * 0.65f)));
        window.draw(inner);

        sf::Text qMark;
        qMark.setFont(fontBold);
        qMark.setString("?");
        qMark.setCharacterSize(24);
        qMark.setStyle(sf::Text::Bold);
        qMark.setFillColor(sf::Color(242, 212, 128, alpha));
        sf::FloatRect tb = qMark.getLocalBounds();
        qMark.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        qMark.setScale(sx, sy);
        qMark.setPosition(pos.x, pos.y - 1.0f);
        window.draw(qMark);
        return;
    }

    const sf::Texture* tex = nullptr;
    if (pieceStyle == PieceStyle::REALISTIC_WOOD) {
        tex = layTextureQuan(q->layTen(), q->getMau());
    }

    if (tex != nullptr) {
        sf::CircleShape shadow(r);
        shadow.setOrigin(r, r);
        shadow.setScale(sx, sy);
        shadow.setPosition(pos.x + 2.0f + shadowExtra * 0.5f, pos.y + 3.0f + shadowExtra);
        shadow.setFillColor(sf::Color(10, 6, 4, static_cast<sf::Uint8>(alpha * 0.47f)));
        window.draw(shadow);

        sf::CircleShape darkRim(r + 1.0f);
        darkRim.setOrigin(r + 1.0f, r + 1.0f);
        darkRim.setScale(sx, sy);
        darkRim.setPosition(pos);
        darkRim.setFillColor(sf::Color(26, 14, 8, alpha));
        window.draw(darkRim);

        sf::Sprite sprite(*tex);
        sf::Vector2u texSize = tex->getSize();
        sprite.setOrigin(texSize.x / 2.0f, texSize.y / 2.0f);
        float baseScale = targetDiameter / static_cast<float>(texSize.x);
        sprite.setScale(baseScale * sx, baseScale * sy);
        sprite.setColor(sf::Color(255, 255, 255, alpha));
        sprite.setPosition(pos);
        window.draw(sprite);
    } else {
        sf::CircleShape shadow(r + 2.0f);
        shadow.setOrigin(r + 2.0f, r + 2.0f);
        shadow.setScale(sx, sy);
        shadow.setPosition(pos.x + 2.0f + shadowExtra * 0.5f, pos.y + 3.0f + shadowExtra);
        shadow.setFillColor(sf::Color(10, 6, 4, static_cast<sf::Uint8>(alpha * 0.45f)));
        window.draw(shadow);

        sf::CircleShape outer(r + 2.5f);
        outer.setOrigin(r + 2.5f, r + 2.5f);
        outer.setScale(sx, sy);
        outer.setPosition(pos);
        outer.setFillColor(sf::Color(isRed ? 135 : 24, isRed ? 26 : 30, isRed ? 18 : 40, alpha));
        outer.setOutlineThickness(1.2f);
        outer.setOutlineColor(sf::Color(26, 14, 8, alpha));
        window.draw(outer);

        sf::CircleShape piece(r);
        piece.setOrigin(r, r);
        piece.setScale(sx, sy);
        piece.setPosition(pos);
        piece.setFillColor(sf::Color(isRed ? 248 : 232, isRed ? 236 : 240, isRed ? 216 : 236, alpha));
        piece.setOutlineThickness(1.5f);
        piece.setOutlineColor(sf::Color(isRed ? 185 : 45, isRed ? 45 : 60, isRed ? 30 : 75, alpha));
        window.draw(piece);

        sf::CircleShape inner(r - 3.5f);
        inner.setOrigin(r - 3.5f, r - 3.5f);
        inner.setScale(sx, sy);
        inner.setPosition(pos);
        inner.setFillColor(sf::Color::Transparent);
        inner.setOutlineThickness(1.0f);
        inner.setOutlineColor(sf::Color(isRed ? 200 : 60, isRed ? 50 : 80, isRed ? 40 : 100, static_cast<sf::Uint8>(alpha * 0.65f)));
        window.draw(inner);

        std::string label = layKyHieuQuanTheoStyle(q->layTen(), q->getMau());
        sf::Text t;
        t.setFont(fontBold);
        t.setString(toUtf8(label));
        t.setCharacterSize((label.size() > 2) ? 17 : 21);
        t.setStyle(sf::Text::Bold);
        t.setFillColor(sf::Color(isRed ? 180 : 20, isRed ? 20 : 30, isRed ? 15 : 42, alpha));

        sf::FloatRect tb = t.getLocalBounds();
        t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t.setScale(sx, sy);
        t.setPosition(pos.x, pos.y - 1.0f);
        window.draw(t);
    }
}

void GameManager::veCacQuanCo() {
    for (const auto& q : banCo.getCacQuan()) {
        if (!q || q->getDaBiAn()) continue;

        // Bỏ qua quân đang trong hiệu ứng di chuyển để vẽ bay ở lớp trên cùng
        if (moveAnim.active && moveAnim.piece == q) continue;

        sf::Vector2f rawPos = chuyenDoiToaDoBanCoThanhManHinh(q->getHang(), q->getCot());
        if (thoiGianRungQuan > 0.0f && viTriQuanRung.x == q->getHang() && viTriQuanRung.y == q->getCot()) {
            float shakeOffset = std::sin(thoiGianRungQuan * 48.0f) * 7.0f * (thoiGianRungQuan / 0.35f);
            rawPos.x += shakeOffset;
        }
        sf::Vector2f pos(std::round(rawPos.x), std::round(rawPos.y));
        veMotQuanCo(pos, q);
    }
}

void GameManager::veConTroBanPhim() {
    sf::Vector2f pos = chuyenDoiToaDoBanCoThanhManHinh(viTriConTro.x, viTriConTro.y);
    float size = 32.0f;
    float len = 10.0f;
    sf::Color yellow(255, 220, 0);

    auto drawBracket = [this, pos, yellow, len](float dx, float dy) {
        sf::Vertex h[] = {
            sf::Vertex(sf::Vector2f(pos.x + dx, pos.y + dy), yellow),
            sf::Vertex(sf::Vector2f(pos.x + dx + ((dx < 0) ? len : -len), pos.y + dy), yellow)
        };
        sf::Vertex v[] = {
            sf::Vertex(sf::Vector2f(pos.x + dx, pos.y + dy), yellow),
            sf::Vertex(sf::Vector2f(pos.x + dx, pos.y + dy + ((dy < 0) ? len : -len)), yellow)
        };
        window.draw(h, 2, sf::Lines);
        window.draw(v, 2, sf::Lines);
    };

    drawBracket(-size, -size);
    drawBracket(size, -size);
    drawBracket(-size, size);
    drawBracket(size, size);
}

void GameManager::veThanhThongBao() {
    bool checkAlert = !banCo.getKetThuc() && (banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong());
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    bool isRed = (banCo.getLuotChoi() == Mau::DO);
    float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 8.0f);

    float bw = 460.0f;
    float bh = 38.0f;
    float bx = (1200.0f - bw) / 2.0f;
    float by = 6.0f;

    if (banCo.getKetThuc()) {
        sf::RectangleShape banner(sf::Vector2f(bw, bh));
        banner.setPosition(bx, by);
        banner.setOutlineThickness(2.0f);
        if (banCo.getNguoiThang() != Mau::HOA) {
            banner.setFillColor(sf::Color(140, 25, 25, static_cast<sf::Uint8>(210 + pulse * 45)));
            banner.setOutlineColor(sf::Color(255, 215, 0));
            std::string winner = (banCo.getNguoiThang() == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
            std::string winnerSide = (banCo.getNguoiThang() == Mau::DO) ? (Loc::tr(UiText::RED)) : (Loc::tr(UiText::BLACK));
            window.draw(banner);
            ve4GocLuaChon(window, sf::Vector2f(bx, by), sf::Vector2f(bw, bh), 2.0f, 1.5f);

            sf::Text t;
            t.setFont(fontBold);
            t.setCharacterSize(16);
            t.setStyle(sf::Text::Bold);
            UiText endPrefix = UiText::END_CHECKMATE;
            if (loaiKetThuc == KetThucLyDo::DAU_HANG) endPrefix = UiText::END_RESIGNATION;
            else if (loaiKetThuc == KetThucLyDo::HET_GIO) endPrefix = UiText::END_TIME_OUT;
            else if (loaiKetThuc == KetThucLyDo::KHON_BI) endPrefix = UiText::END_STALEMATE;
            t.setString(toUtf8(Loc::fmt(UiText::FMT_END_BANNER_WIN, { Loc::tr(endPrefix), winner, winnerSide })));
            t.setFillColor(sf::Color(255, 230, 100));
            sf::FloatRect tb = t.getLocalBounds();
            t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
            t.setPosition(std::round(1200.0f / 2.0f), std::round(by + bh / 2.0f));
            window.draw(t);
        } else {
            banner.setFillColor(sf::Color(40, 50, 75, 230));
            banner.setOutlineColor(sf::Color(160, 200, 240));
            window.draw(banner);
            ve4GocLuaChon(window, sf::Vector2f(bx, by), sf::Vector2f(bw, bh), 2.0f, 1.5f);

            sf::Text t;
            t.setFont(fontBold);
            t.setCharacterSize(16);
            t.setStyle(sf::Text::Bold);
            t.setString(toUtf8(Loc::tr(UiText::DRAW_MATCH_NO_WINNER)));
            t.setFillColor(sf::Color(255, 230, 140));
            sf::FloatRect tb = t.getLocalBounds();
            t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
            t.setPosition(std::round(1200.0f / 2.0f), std::round(by + bh / 2.0f));
            window.draw(t);
        }
    } else if (checkAlert) {
        std::string sideStr;
        if (banCo.getLuotChoi() == Mau::DO) {
            sideStr = Loc::tr(UiText::RED_KING_IS_UNDER_CHECK);
        } else {
            sideStr = Loc::tr(UiText::BLACK_KING_IS_UNDER_CHECK);
        }

        sf::Text t;
        t.setFont(fontBold);
        t.setCharacterSize(15);
        t.setStyle(sf::Text::Bold);
        t.setString(toUtf8(sideStr));
        t.setFillColor(sf::Color(255, 245, 120));
        sf::FloatRect tb = t.getLocalBounds();

        float bannerW = std::max(480.0f, tb.width + 60.0f);
        float bannerX = (1200.0f - bannerW) / 2.0f;

        sf::RectangleShape banner(sf::Vector2f(bannerW, bh));
        banner.setPosition(bannerX, by);
        banner.setFillColor(sf::Color(160, 20, 20, static_cast<sf::Uint8>(190 + pulse * 65)));
        banner.setOutlineThickness(2.5f);
        banner.setOutlineColor(sf::Color(255, 220, 60));
        window.draw(banner);

        ve4GocLuaChon(window, sf::Vector2f(bannerX, by), sf::Vector2f(bannerW, bh), 2.0f, 1.5f);

        t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t.setPosition(std::round(1200.0f / 2.0f), std::round(by + bh / 2.0f));
        window.draw(t);
    } else {
        float tw = 320.0f;
        float th = 36.0f;
        float tx = (1200.0f - tw) / 2.0f;
        float ty = 7.0f;

        TQ::fillRect(window, tx + 2.0f, ty + 3.0f, tw, th, TQ::SHADOW);
        TQ::bannerStrip(window, sf::FloatRect(tx, ty, tw, th), isRed ? TQ::CINNABAR : TQ::INDIGO_HI, true);

        std::string turnStr;
        if (dangXemReplay) {
            turnStr = tiengViet
                ? ("• XEM LẠI VÁN ĐẤU (" + std::to_string(replayStepIndex) + "/" + std::to_string(replayData.moves.size()) + ") •")
                : ("• MATCH REPLAY (" + std::to_string(replayStepIndex) + "/" + std::to_string(replayData.moves.size()) + ") •");
        } else if (cheDoChoi == CheDoChoi::VOI_MAY && aiDangSuyNghi) {
            turnStr = tiengViet ? "• AI ĐANG SUY NGHĨ... •" : "• AI IS THINKING... •";
        } else if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
            bool myTurn = (banCo.getLuotChoi() == onlineLocalSide);
            turnStr = tiengViet
                ? (myTurn ? "• TRỰC TUYẾN: LƯỢT CỦA BẠN •" : "• TRỰC TUYẾN: CHỜ ĐỐI THỦ... •")
                : (myTurn ? "• ONLINE: YOUR TURN •" : "• ONLINE: OPPONENT'S TURN... •");
        } else {
            turnStr = isRed
                ? (Loc::tr(UiText::TURN_RED_SIDE))
                : (Loc::tr(UiText::TURN_BLACK_SIDE));
        }

        sf::Text tShadow;
        tShadow.setFont(fontBold);
        tShadow.setCharacterSize(15);
        tShadow.setStyle(sf::Text::Bold);
        tShadow.setString(toUtf8(turnStr));
        tShadow.setFillColor(sf::Color(0, 0, 0, 180));
        sf::FloatRect tb = tShadow.getLocalBounds();
        tShadow.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        tShadow.setPosition(std::round(1200.0f / 2.0f) + 1.0f, std::round(ty + th / 2.0f) + 1.0f);
        window.draw(tShadow);

        sf::Text t = tShadow;
        t.setFillColor(isRed ? sf::Color(255, 240, 190) : sf::Color(220, 240, 255));
        t.setPosition(std::round(1200.0f / 2.0f), std::round(ty + th / 2.0f));
        window.draw(t);
    }

    // Incense countdown timer: in the gap between the banner (ends y=46) and the
    // board bezel (starts y=58), so it no longer cuts across the board frame.
    float totalTime = (thoiGianVanDau > 0.0f ? thoiGianVanDau : 600.0f);
    float curTime = isRed ? thoiGianConDo : thoiGianConDen;
    FantasyUI::get().drawIncenseTimer(window, sf::FloatRect(450.0f, 47.0f, 300.0f, 8.0f), curTime, totalTime);
}

void GameManager::veThanhBenTrai() {
    // Left column layout (1200x800 space), aligned with the board bezel y=58..768:
    //   player card 58..250 | draw/resign 262..298 | captured tray 310..450
    //   match info 462..718 | help + match menu 730..768
    float px = 26.0f;
    float py = 58.0f;
    float pw = 240.0f;
    float ph = 190.0f;
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    bool isRedTurn = (banCo.getLuotChoi() == Mau::DO);

    auto formatTime = [](float t) {
        if (t <= 0.0f) return std::string("--:--");
        int m = static_cast<int>(t / 60.0f);
        int s = static_cast<int>(t) % 60;
        char buf[16];
        snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
        return std::string(buf);
    };

    // 1. Player 1 Card (Red) - EBONY_WOOD
    FantasyUI::get().drawPanel(window, sf::FloatRect(px, py, pw, 192.0f), OrientalPanelStyle::EBONY_WOOD);

    // Header strip: Red lacquer
    // Dải cờ hiệu đỏ son (phe Đỏ), sáng lên khi tới lượt
    TQ::bannerStrip(window, sf::FloatRect(px + 9.0f, py + 9.0f, pw - 18.0f, 26.0f),
                    isRedTurn ? TQ::CINNABAR : TQ::CINNABAR_LO, isRedTurn);

    sf::Text tHead1;
    tHead1.setFont(fontBold);
    tHead1.setCharacterSize(13);
    tHead1.setStyle(sf::Text::Bold);
    bool redIsAi = (cheDoChoi == CheDoChoi::VOI_MAY && aiPlayerSide == Mau::DEN);
    tHead1.setString(toUtf8(tiengViet
        ? (redIsAi ? "ĐỐI THỦ MÁY - TIÊN" : "BÊN ĐỎ - TIÊN")
        : (redIsAi ? "AI - FIRST" : "RED - FIRST")));
    tHead1.setFillColor(isRedTurn ? sf::Color(255, 240, 200) : sf::Color(220, 180, 175));
    sf::FloatRect thb1 = tHead1.getLocalBounds();
    tHead1.setOrigin(std::round(thb1.left + thb1.width / 2.0f), std::round(thb1.top + thb1.height / 2.0f));
    tHead1.setPosition(std::round(px + pw / 2.0f), py + 22.0f);
    window.draw(tHead1);

    // Left circular avatar portrait with active glow when Red's turn
    veAvatarPortrait(sf::Vector2f(px + 46.0f, py + 84.0f), 26.0f, nhanVatDo, Mau::DO, isRedTurn);

    // Right of avatar: Player Name & Role
    sf::Text rName;
    rName.setFont(fontBold);
    rName.setCharacterSize(15);
    rName.setStyle(sf::Text::Bold);
    rName.setString(toUtf8(tenNguoiChoiDo));
    rName.setFillColor(sf::Color(255, 235, 160));
    sf::FloatRect nb = rName.getLocalBounds();
    rName.setOrigin(0.0f, std::round(nb.top + nb.height / 2.0f));
    rName.setPosition(px + 84.0f, py + 68.0f);

    sf::Text rNameShadow = rName;
    rNameShadow.setFillColor(sf::Color(0, 0, 0, 180));
    rNameShadow.setPosition(px + 85.0f, py + 69.0f);
    window.draw(rNameShadow);
    window.draw(rName);

    sf::Text rSide;
    rSide.setFont(fontBold);
    rSide.setCharacterSize(12);
    rSide.setStyle(sf::Text::Bold);
    rSide.setString(toUtf8(Loc::tr(UiText::RED_PIECES)));
    rSide.setFillColor(isRedTurn ? sf::Color(255, 180, 170) : sf::Color(180, 150, 140));
    rSide.setPosition(px + 84.0f, py + 88.0f);
    window.draw(rSide);

    // Digital Countdown Timer in JADE_INSET slot at Y = py + 134.0f
    float timerSlotY = py + 134.0f;
    float timerSlotW = pw - 24.0f;
    float timerSlotX = px + 12.0f;
    float timerSlotH = 44.0f;
    FantasyUI::get().drawPanel(window, sf::FloatRect(timerSlotX, timerSlotY, timerSlotW, timerSlotH), OrientalPanelStyle::JADE_INSET);

    sf::Text timerLbl;
    timerLbl.setFont(fontBold);
    timerLbl.setCharacterSize(12);
    timerLbl.setStyle(sf::Text::Bold);
    timerLbl.setString(toUtf8(Loc::tr(UiText::TIME)));
    timerLbl.setFillColor(sf::Color(220, 195, 135));
    timerLbl.setPosition(timerSlotX + 12.0f, timerSlotY + 14.0f);
    window.draw(timerLbl);

    sf::Text timerTxt;
    timerTxt.setFont(fontBold);
    timerTxt.setCharacterSize(18);
    timerTxt.setStyle(sf::Text::Bold);
    timerTxt.setString(toUtf8(formatTime(thoiGianConDo)));
    timerTxt.setFillColor(isRedTurn && thoiGianConDo < 30.0f && thoiGianConDo > 0.0f
                          ? sf::Color(255, 70, 60)
                          : sf::Color(255, 230, 140));
    sf::FloatRect tb = timerTxt.getLocalBounds();
    timerTxt.setOrigin(std::round(tb.left + tb.width), std::round(tb.top + tb.height / 2.0f));
    timerTxt.setPosition(timerSlotX + timerSlotW - 14.0f, std::round(timerSlotY + timerSlotH / 2.0f));
    window.draw(timerTxt);

    // 2. Action buttons for Player 1 (Draw, Resign)
    for (auto& btn : inGameButtons) {
        btn->draw(window);
    }

    // 3. Captured Pieces Tray for Red (displays Black pieces captured by Red)
    std::string capTitleRed = Loc::tr(UiText::CAPTURED_PIECES_RED);
    veKhayQuanBiAn(px, 310.0f, pw, 140.0f, Mau::DEN, capTitleRed);

    // 4. Match Status Panel (the help/menu buttons sit below it at y=730)
    float infoX = px;
    float infoY = 462.0f;
    float infoW = pw;
    float infoH = 256.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(infoX, infoY, infoW, infoH), OrientalPanelStyle::EBONY_WOOD);

    sf::RectangleShape infoInset(sf::Vector2f(infoW - 18.0f, infoH - 18.0f));
    infoInset.setPosition(infoX + 9.0f, infoY + 9.0f);
    infoInset.setFillColor(sf::Color(32, 20, 15));
    infoInset.setOutlineThickness(1.0f);
    infoInset.setOutlineColor(sf::Color(140, 102, 48, 175));
    window.draw(infoInset);

    // Header: "THÔNG TIN TRẬN ĐẤU" / "MATCH INFO"
    sf::Text titleInfoShadow;
    titleInfoShadow.setFont(fontBold);
    titleInfoShadow.setCharacterSize(14);
    titleInfoShadow.setStyle(sf::Text::Bold);
    titleInfoShadow.setString(toUtf8(Loc::tr(UiText::MATCH_INFO)));
    titleInfoShadow.setFillColor(sf::Color(0, 0, 0, 140));
    sf::FloatRect tib = titleInfoShadow.getLocalBounds();
    titleInfoShadow.setOrigin(std::round(tib.left + tib.width / 2.0f), std::round(tib.top));
    titleInfoShadow.setPosition(std::round(infoX + infoW / 2.0f) + 1.0f, infoY + 12.0f);
    window.draw(titleInfoShadow);

    sf::Text titleInfo = titleInfoShadow;
    titleInfo.setFillColor(sf::Color(235, 198, 118));
    titleInfo.setPosition(std::round(infoX + infoW / 2.0f), infoY + 11.0f);
    window.draw(titleInfo);

    sf::RectangleShape divInfo(sf::Vector2f(infoW - 36.0f, 1.5f));
    divInfo.setPosition(infoX + 18.0f, infoY + 32.0f);
    divInfo.setFillColor(sf::Color(175, 132, 62, 190));
    window.draw(divInfo);

    // Calculate match stats
    std::string sMode;
    if (dangXemReplay) {
        sMode = tiengViet ? "Xem lại (Replay)" : "Match Replay";
    } else if (cheDoChoi == CheDoChoi::TRUC_TUYEN) {
        sMode = tiengViet ? "Trực tuyến (LAN)" : "Online (TCP)";
    } else if (cheDoChoi == CheDoChoi::HAI_NGUOI) {
        sMode = Loc::tr(UiText::T_2_PLAYERS_PVP);
    } else {
        sMode = Loc::tr(UiText::VS_COMPUTER_AI);
    }
    if (banCo.isCheDoCoUp()) {
        sMode += tiengViet ? " · Cờ Úp" : " · Hidden";
    }
    int currentRound = static_cast<int>(banCo.getLichSuNuocDi().size() / 2) + 1;
    std::string sRound = std::to_string(currentRound);
    std::string sTurn = isRedTurn
        ? (Loc::tr(UiText::RED_SIDE))
        : (Loc::tr(UiText::BLACK_SIDE));
    sf::Color turnColor = isRedTurn ? sf::Color(245, 120, 110) : sf::Color(135, 185, 245);

    bool inCheck = banCo.kiemTraChieuTuong();
    std::string sStatus;
    sf::Color statusColor;
    if (banCo.isHoaDoLapLai()) {
        sStatus = Loc::tr(UiText::DRAW_REPETITION);
        statusColor = sf::Color(255, 205, 90);
    } else if (inCheck) {
        sStatus = Loc::tr(UiText::CHECK_2);
        statusColor = sf::Color(255, 75, 75);
    } else {
        sStatus = Loc::tr(UiText::NORMAL);
        statusColor = sf::Color(145, 215, 145);
    }

    int redCap = 0, blackCap = 0;
    for (const auto& q : banCo.getCacQuan()) {
        if (q && q->getDaBiAn()) {
            if (q->getMau() == Mau::DEN) redCap++;
            else blackCap++;
        }
    }

    struct InfoRow {
        std::string label;
        std::string val;
        sf::Color valColor;
    };
    std::vector<InfoRow> rows = {
        { Loc::tr(UiText::MODE), sMode, sf::Color(255, 230, 140) },
        { Loc::tr(UiText::ROUND), sRound, sf::Color(255, 230, 140) },
        { Loc::tr(UiText::TURN), sTurn, turnColor },
        { Loc::tr(UiText::STATUS), sStatus, statusColor },
        { Loc::tr(UiText::CAPTURED), (Loc::tr(UiText::RED_2)) + std::to_string(redCap) + (Loc::tr(UiText::BLACK_2)) + std::to_string(blackCap), sf::Color(255, 230, 140) }
    };

    float rowY = infoY + 44.0f;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (i % 2 == 1) {
            sf::RectangleShape strip(sf::Vector2f(infoW - 24.0f, 32.0f));
            strip.setPosition(infoX + 12.0f, rowY - 4.0f);
            strip.setFillColor(sf::Color(255, 236, 196, 10));
            window.draw(strip);
        }

        sf::Text lText;
        lText.setFont(fontBold);
        lText.setCharacterSize(13);
        lText.setStyle(sf::Text::Bold);
        lText.setString(toUtf8(rows[i].label));
        lText.setFillColor(sf::Color(220, 200, 165));
        lText.setPosition(infoX + 16.0f, rowY);
        window.draw(lText);

        sf::Text vText;
        vText.setFont(fontBold);
        vText.setCharacterSize(14);
        vText.setStyle(sf::Text::Bold);
        vText.setString(toUtf8(rows[i].val));
        vText.setFillColor(rows[i].valColor);
        sf::FloatRect vtb = vText.getLocalBounds();
        float maxValW = 125.0f;
        if (vtb.width > maxValW) {
            vText.setScale(maxValW / vtb.width, 1.0f);
        }
        vText.setPosition(infoX + infoW - 16.0f - std::min(vtb.width, maxValW), rowY);
        window.draw(vText);

        rowY += 38.0f;
    }
}

void GameManager::veKhayQuanBiAn(float x, float y, float w, float h, Mau mauQuanBiAn, const std::string& tieuDe) {
    // Same framed ebony panel + dark inset as the info / history panels
    FantasyUI::get().drawPanel(window, sf::FloatRect(x, y, w, h), OrientalPanelStyle::EBONY_WOOD);
    sf::RectangleShape trayInset(sf::Vector2f(w - 18.0f, h - 18.0f));
    trayInset.setPosition(x + 9.0f, y + 9.0f);
    trayInset.setFillColor(sf::Color(32, 20, 15));
    trayInset.setOutlineThickness(1.0f);
    trayInset.setOutlineColor(sf::Color(140, 102, 48, 175));
    window.draw(trayInset);

    sf::Text capTitle;
    capTitle.setFont(fontBold);
    capTitle.setCharacterSize(13);
    capTitle.setStyle(sf::Text::Bold);
    capTitle.setString(toUtf8(tieuDe));
    capTitle.setFillColor(sf::Color(225, 200, 155));
    sf::FloatRect ctbTitle = capTitle.getLocalBounds();
    capTitle.setOrigin(std::round(ctbTitle.left + ctbTitle.width / 2.0f), std::round(ctbTitle.top));
    capTitle.setPosition(std::round(x + w / 2.0f), y + 14.0f);
    window.draw(capTitle);

    int capCount = 0;
    float startChipX = x + 15.0f;
    float startChipY = y + 36.0f;
    float chipR = 13.0f;
    float chipStepX = 36.0f;
    float chipStepY = 32.0f;

    for (const auto& q : banCo.getCacQuan()) {
        if (!q || !q->getDaBiAn() || q->getMau() != mauQuanBiAn) continue;

        float px = startChipX + (capCount % 6) * chipStepX;
        float py = startChipY + (capCount / 6) * chipStepY;
        bool isRed = (q->getMau() == Mau::DO);

        const sf::Texture* tex = (pieceStyle == PieceStyle::REALISTIC_WOOD) 
            ? layTextureQuan(q->layTen(), q->getMau()) : nullptr;

        if (tex != nullptr) {
            sf::CircleShape sh(chipR);
            sh.setOrigin(chipR, chipR);
            sh.setPosition(px + chipR + 1.0f, py + chipR + 1.5f);
            sh.setFillColor(sf::Color(10, 6, 4, 120));
            window.draw(sh);

            sf::Sprite sp(*tex);
            sf::Vector2u sz = tex->getSize();
            sp.setOrigin(sz.x / 2.0f, sz.y / 2.0f);
            float scale = (chipR * 2.0f) / static_cast<float>(sz.x);
            sp.setScale(scale, scale);
            sp.setPosition(px + chipR, py + chipR);
            window.draw(sp);
        } else {
            sf::CircleShape sh(chipR);
            sh.setOrigin(chipR, chipR);
            sh.setPosition(px + chipR + 1.0f, py + chipR + 1.5f);
            sh.setFillColor(sf::Color(10, 6, 4, 120));
            window.draw(sh);

            sf::CircleShape chip(chipR);
            chip.setOrigin(chipR, chipR);
            chip.setPosition(px + chipR, py + chipR);
            chip.setFillColor(isRed ? sf::Color(245, 230, 210) : sf::Color(35, 42, 52));
            chip.setOutlineThickness(1.2f);
            chip.setOutlineColor(isRed ? sf::Color(180, 40, 25) : sf::Color(80, 110, 145));
            window.draw(chip);

            sf::Text chipTxt;
            chipTxt.setFont(fontBold);
            std::string code = layKyHieuQuanTheoStyle(q->layTen(), q->getMau());
            chipTxt.setString(toUtf8(code));
            chipTxt.setCharacterSize(code.size() > 2 ? 8 : 10);
            chipTxt.setStyle(sf::Text::Bold);
            chipTxt.setFillColor(isRed ? sf::Color(170, 25, 20) : sf::Color(180, 210, 245));
            sf::FloatRect ctb = chipTxt.getLocalBounds();
            chipTxt.setOrigin(std::round(ctb.left + ctb.width / 2.0f), std::round(ctb.top + ctb.height / 2.0f));
            chipTxt.setPosition(std::round(px + chipR), std::round(py + chipR - 0.5f));
            window.draw(chipTxt);
        }

        capCount++;
        if (capCount >= 16) break;
    }

    if (capCount == 0) {
        sf::Text noCap;
        noCap.setFont(fontBold);
        noCap.setCharacterSize(14);
        noCap.setStyle(sf::Text::Bold);
        noCap.setString(toUtf8(Loc::tr(UiText::NO_CAPTURED_PIECES)));
        noCap.setFillColor(sf::Color(190, 165, 125));
        sf::FloatRect ncb = noCap.getLocalBounds();
        noCap.setOrigin(std::round(ncb.left + ncb.width / 2.0f), std::round(ncb.top + ncb.height / 2.0f));
        noCap.setPosition(std::round(x + w / 2.0f), std::round(y + h / 2.0f + 10.0f));
        window.draw(noCap);
    }
}

void GameManager::veThanhBenPhai() {
    // Right column mirrors the left one: card 58..250 | draw/resign 262..298
    // | captured tray 310..450 | move history 462..768
    float px = 934.0f;
    float py = 58.0f;
    float pw = 240.0f;
    float ph = 190.0f;
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    bool isBlackTurn = (banCo.getLuotChoi() == Mau::DEN);

    auto formatTime = [](float t) {
        if (t <= 0.0f) return std::string("--:--");
        int m = static_cast<int>(t / 60.0f);
        int s = static_cast<int>(t) % 60;
        char buf[16];
        snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
        return std::string(buf);
    };

    // 1. Player 2 Card (Black) - EBONY_WOOD
    FantasyUI::get().drawPanel(window, sf::FloatRect(px, py, pw, 192.0f), OrientalPanelStyle::EBONY_WOOD);

    // Header strip: Dark indigo / navy lacquer
    // Dải cờ hiệu chàm (phe Đen), sáng lên khi tới lượt
    TQ::bannerStrip(window, sf::FloatRect(px + 9.0f, py + 9.0f, pw - 18.0f, 26.0f),
                    isBlackTurn ? TQ::INDIGO_HI : TQ::INDIGO, isBlackTurn);

    sf::Text tHead2;
    tHead2.setFont(fontBold);
    tHead2.setCharacterSize(13);
    tHead2.setStyle(sf::Text::Bold);
    bool blackIsAi = (cheDoChoi == CheDoChoi::VOI_MAY && aiPlayerSide == Mau::DO);
    tHead2.setString(toUtf8(tiengViet
        ? (blackIsAi ? "ĐỐI THỦ MÁY - HẬU" : "BÊN ĐEN - HẬU")
        : (blackIsAi ? "AI - SECOND" : "BLACK - SECOND")));
    tHead2.setFillColor(isBlackTurn ? sf::Color(220, 240, 255) : sf::Color(170, 190, 210));
    sf::FloatRect thb2 = tHead2.getLocalBounds();
    tHead2.setOrigin(std::round(thb2.left + thb2.width / 2.0f), std::round(thb2.top + thb2.height / 2.0f));
    tHead2.setPosition(std::round(px + pw / 2.0f), py + 22.0f);
    window.draw(tHead2);

    // Left circular avatar portrait with active glow when Black's turn
    veAvatarPortrait(sf::Vector2f(px + 46.0f, py + 84.0f), 26.0f, nhanVatDen, Mau::DEN, isBlackTurn);

    // Right of avatar: Player Name & Role
    sf::Text bName;
    bName.setFont(fontBold);
    bName.setCharacterSize(15);
    bName.setStyle(sf::Text::Bold);
    bName.setString(toUtf8(tenNguoiChoiDen));
    bName.setFillColor(sf::Color(255, 235, 160));
    sf::FloatRect nb = bName.getLocalBounds();
    bName.setOrigin(0.0f, std::round(nb.top + nb.height / 2.0f));
    bName.setPosition(px + 84.0f, py + 68.0f);

    sf::Text bNameShadow = bName;
    bNameShadow.setFillColor(sf::Color(0, 0, 0, 180));
    bNameShadow.setPosition(px + 85.0f, py + 69.0f);
    window.draw(bNameShadow);
    window.draw(bName);

    sf::Text bSide;
    bSide.setFont(fontBold);
    bSide.setCharacterSize(12);
    bSide.setStyle(sf::Text::Bold);
    bSide.setString(toUtf8(Loc::tr(UiText::BLACK_PIECES)));
    bSide.setFillColor(isBlackTurn ? sf::Color(170, 210, 255) : sf::Color(140, 165, 195));
    bSide.setPosition(px + 84.0f, py + 88.0f);
    window.draw(bSide);

    // Digital Countdown Timer in JADE_INSET slot at Y = py + 134.0f
    float timerSlotY = py + 134.0f;
    float timerSlotW = pw - 24.0f;
    float timerSlotX = px + 12.0f;
    float timerSlotH = 44.0f;
    FantasyUI::get().drawPanel(window, sf::FloatRect(timerSlotX, timerSlotY, timerSlotW, timerSlotH), OrientalPanelStyle::JADE_INSET);

    sf::Text timerLbl;
    timerLbl.setFont(fontBold);
    timerLbl.setCharacterSize(12);
    timerLbl.setStyle(sf::Text::Bold);
    timerLbl.setString(toUtf8(Loc::tr(UiText::TIME)));
    timerLbl.setFillColor(sf::Color(220, 195, 135));
    timerLbl.setPosition(timerSlotX + 12.0f, timerSlotY + 14.0f);
    window.draw(timerLbl);

    sf::Text timerTxt;
    timerTxt.setFont(fontBold);
    timerTxt.setCharacterSize(18);
    timerTxt.setStyle(sf::Text::Bold);
    timerTxt.setString(toUtf8(formatTime(thoiGianConDen)));
    timerTxt.setFillColor(isBlackTurn && thoiGianConDen < 30.0f && thoiGianConDen > 0.0f
                          ? sf::Color(255, 70, 60)
                          : sf::Color(255, 230, 140));
    sf::FloatRect tb = timerTxt.getLocalBounds();
    timerTxt.setOrigin(std::round(tb.left + tb.width), std::round(tb.top + tb.height / 2.0f));
    timerTxt.setPosition(timerSlotX + timerSlotW - 14.0f, std::round(timerSlotY + timerSlotH / 2.0f));
    window.draw(timerTxt);

    // 2. Action buttons for Player 2 (Draw, Resign)
    for (auto& btn : inGameRightButtons) {
        btn->draw(window);
    }

    // 3. Captured Pieces Tray for Black (displays Red pieces captured by Black)
    std::string capTitleBlack = Loc::tr(UiText::CAPTURED_PIECES_BLACK);
    veKhayQuanBiAn(px, 310.0f, pw, 140.0f, Mau::DO, capTitleBlack);

    // 4. Move History Box (KỲ PHỔ)
    float histX = px;
    float histY = 462.0f;
    float histW = pw;
    float histH = 306.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(histX, histY, histW, histH), OrientalPanelStyle::EBONY_WOOD);

    sf::RectangleShape histInset(sf::Vector2f(histW - 18.0f, histH - 18.0f));
    histInset.setPosition(histX + 9.0f, histY + 9.0f);
    histInset.setFillColor(sf::Color(32, 20, 15));
    histInset.setOutlineThickness(1.0f);
    histInset.setOutlineColor(sf::Color(140, 102, 48, 175));
    window.draw(histInset);

    // Header: "KỲ PHỔ" / "MOVE HISTORY" in gold ivory with 1px shadow
    sf::Text titleHistShadow;
    titleHistShadow.setFont(fontBold);
    titleHistShadow.setCharacterSize(14);
    titleHistShadow.setStyle(sf::Text::Bold);
    titleHistShadow.setString(toUtf8(Loc::tr(UiText::MOVE_HISTORY)));
    titleHistShadow.setFillColor(sf::Color(0, 0, 0, 140));
    sf::FloatRect thb = titleHistShadow.getLocalBounds();
    titleHistShadow.setOrigin(std::round(thb.left + thb.width / 2.0f), std::round(thb.top));
    titleHistShadow.setPosition(std::round(histX + histW / 2.0f) + 1.0f, histY + 12.0f);
    window.draw(titleHistShadow);

    sf::Text titleHist = titleHistShadow;
    titleHist.setFillColor(sf::Color(235, 198, 118));
    titleHist.setPosition(std::round(histX + histW / 2.0f), histY + 11.0f);
    window.draw(titleHist);

    sf::RectangleShape div(sf::Vector2f(histW - 36.0f, 1.5f));
    div.setPosition(histX + 18.0f, histY + 32.0f);
    div.setFillColor(sf::Color(175, 132, 62, 190));
    window.draw(div);

    const auto& lichSu = banCo.getLichSuNuocDi();
    if (lichSu.empty()) {
        sf::Text emptyT;
        emptyT.setFont(font);
        emptyT.setCharacterSize(13);
        emptyT.setStyle(sf::Text::Bold);
        emptyT.setString(toUtf8(Loc::get(LocKey::NO_MOVES_YET)));
        emptyT.setFillColor(sf::Color(180, 158, 125));
        sf::FloatRect etb = emptyT.getLocalBounds();
        emptyT.setOrigin(std::round(etb.left + etb.width / 2.0f), std::round(etb.top + etb.height / 2.0f));
        emptyT.setPosition(std::round(histX + histW / 2.0f), std::round(histY + histH / 2.0f + 8.0f));
        window.draw(emptyT);
    } else {
        float col0X = histX + 13.0f;
        float col1X = histX + 34.0f;
        float col2X = histX + 134.0f;
        float headerY = histY + 36.0f;

        // Table Headers
        sf::Text hCol0;
        hCol0.setFont(fontBold);
        hCol0.setCharacterSize(13);
        hCol0.setStyle(sf::Text::Bold);
        hCol0.setString("#");
        hCol0.setFillColor(sf::Color(220, 195, 150));
        hCol0.setPosition(col0X, headerY);
        window.draw(hCol0);

        sf::Text hCol1;
        hCol1.setFont(fontBold);
        hCol1.setCharacterSize(13);
        hCol1.setStyle(sf::Text::Bold);
        hCol1.setString(toUtf8(Loc::tr(UiText::RED_3)));
        hCol1.setFillColor(sf::Color(255, 145, 135));
        hCol1.setPosition(col1X, headerY);
        window.draw(hCol1);

        sf::Text hCol2;
        hCol2.setFont(fontBold);
        hCol2.setCharacterSize(13);
        hCol2.setStyle(sf::Text::Bold);
        hCol2.setString(toUtf8(Loc::tr(UiText::BLACK_3)));
        hCol2.setFillColor(sf::Color(155, 205, 255));
        hCol2.setPosition(col2X, headerY);
        window.draw(hCol2);

        sf::RectangleShape divTable(sf::Vector2f(histW - 26.0f, 1.0f));
        divTable.setPosition(histX + 13.0f, headerY + 17.0f);
        divTable.setFillColor(sf::Color(140, 102, 48, 120));
        window.draw(divTable);

        // Calculate rounds
        size_t totalMoves = lichSu.size();
        size_t totalRounds = (totalMoves + 1) / 2;
        // As many 22px rows as fit under the table header
        size_t maxDisplay = static_cast<size_t>(std::max(1.0f, (histY + histH - 14.0f - (headerY + 22.0f)) / 22.0f));
        size_t startRound = (totalRounds > maxDisplay) ? (totalRounds - maxDisplay) : 0;
        float rowY = headerY + 22.0f;

        for (size_t r = startRound; r < totalRounds; ++r) {
            if ((r - startRound) % 2 == 1) {
                sf::RectangleShape strip(sf::Vector2f(histW - 24.0f, 20.0f));
                strip.setPosition(histX + 12.0f, rowY - 1.0f);
                strip.setFillColor(sf::Color(255, 236, 196, 12));
                window.draw(strip);
            }

            // Col 0: Round number
            sf::Text rNum;
            rNum.setFont(fontBold);
            rNum.setCharacterSize(13);
            rNum.setStyle(sf::Text::Bold);
            rNum.setString(std::to_string(r + 1));
            rNum.setFillColor(sf::Color(210, 190, 155));
            rNum.setPosition(col0X, rowY);
            window.draw(rNum);

            // Col 1: Red move
            size_t redIdx = r * 2;
            if (redIdx < totalMoves) {
                std::string redDesc = banCo.layMoTaNuocDiNgan(lichSu[redIdx], tiengViet);
                sf::Text rTxt;
                rTxt.setFont(fontBold);
                rTxt.setCharacterSize(13);
                rTxt.setStyle(sf::Text::Bold);
                rTxt.setString(toUtf8(redDesc));
                rTxt.setFillColor(sf::Color(255, 150, 140));
                sf::FloatRect tb = rTxt.getLocalBounds();
                float maxColW = 92.0f;
                if (tb.width > maxColW) {
                    rTxt.setScale(maxColW / tb.width, 1.0f);
                }
                rTxt.setPosition(col1X, rowY);
                window.draw(rTxt);
            }

            // Col 2: Black move
            size_t blackIdx = r * 2 + 1;
            if (blackIdx < totalMoves) {
                std::string blackDesc = banCo.layMoTaNuocDiNgan(lichSu[blackIdx], tiengViet);
                sf::Text bTxt;
                bTxt.setFont(fontBold);
                bTxt.setCharacterSize(13);
                bTxt.setStyle(sf::Text::Bold);
                bTxt.setString(toUtf8(blackDesc));
                bTxt.setFillColor(sf::Color(165, 210, 255));
                sf::FloatRect tb = bTxt.getLocalBounds();
                float maxColW = 92.0f;
                if (tb.width > maxColW) {
                    bTxt.setScale(maxColW / tb.width, 1.0f);
                }
                bTxt.setPosition(col2X, rowY);
                window.draw(bTxt);
            }

            rowY += 21.0f;
        }
    }
}

void GameManager::veBannerXemBanCo() {
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 6.0f);

    float bw = 760.0f;
    float bh = 44.0f;
    float bx = (1200.0f - bw) / 2.0f;
    float by = 746.0f;

    // Dark wood background with golden border
    sf::RectangleShape plaque(sf::Vector2f(bw, bh));
    plaque.setPosition(bx, by);
    plaque.setFillColor(sf::Color(18, 12, 10, static_cast<sf::Uint8>(230 + pulse * 25)));
    plaque.setOutlineThickness(1.8f);
    plaque.setOutlineColor(sf::Color(240, 195, 75, static_cast<sf::Uint8>(200 + pulse * 55)));
    window.draw(plaque);

    ve4GocLuaChon(window, sf::Vector2f(bx, by), sf::Vector2f(bw, bh), 2.0f, 1.2f);

    sf::Font& f = getMenuFont(tiengViet, true);
    sf::Text t;
    t.setFont(f);
    t.setCharacterSize(14);
    t.setStyle(sf::Text::Bold);
    t.setString(toUtf8(Loc::tr(UiText::VIEWING_BOARD_CLICK_ANYWHERE_OR_PRESS)));
    t.setFillColor(sf::Color(255, 235, 140));
    sf::FloatRect tb = t.getLocalBounds();
    t.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
    t.setPosition(std::round(bx + bw / 2.0f), std::round(by + bh / 2.0f));
    window.draw(t);
}

void GameManager::vePopupKetThuc() {
    if (!daPhatAmKetThuc) {
        phatAmThanhKetThuc();
    }

    if (xemBanCoSauKetThuc) {
        veBannerXemBanCo();
        return;
    }

    // Dark overlay covering 100% of physical window pixels
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(0, 0, 0, 195));

    const float dw = 600.0f;
    const float dh = 404.0f;
    const float dx = (1200.0f - dw) / 2.0f;
    const float dy = (800.0f - dh) / 2.0f;

    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fTitle = getMenuFont(tiengViet, true);
    sf::Font& fBody = getMenuFont(tiengViet, false);
    sf::Font& fBodyBold = getMenuFont(tiengViet, true);

    // Match result
    Mau winner = banCo.getNguoiThang();
    enum class MatchOutcome { WIN, LOSE, DRAW };
    MatchOutcome outcome = MatchOutcome::DRAW;

    if (winner == Mau::HOA) {
        outcome = MatchOutcome::DRAW;
    } else if (cheDoChoi == CheDoChoi::VOI_MAY) {
        if (winner == aiPlayerSide) outcome = MatchOutcome::WIN;
        else outcome = MatchOutcome::LOSE;
    } else {
        outcome = MatchOutcome::WIN;
    }

    // Result colors
    sf::Color borderColor;
    sf::Color badgeBgColor;
    sf::Color titleColor;
    std::string badgeStr;
    std::string subHeaderStr;

    std::string winnerSideStr;
    if (winner == Mau::DO) {
        winnerSideStr = Loc::tr(UiText::RED_SIDE_2);
    } else if (winner == Mau::DEN) {
        winnerSideStr = Loc::tr(UiText::BLACK_SIDE_2);
    }

    if (outcome == MatchOutcome::WIN) {
        if (winner == Mau::DO) {
            borderColor = sf::Color(255, 120, 100);
            badgeBgColor = sf::Color(140, 30, 25, 235);
            titleColor = sf::Color(255, 230, 130);
            badgeStr = Loc::tr(UiText::VICTORY_RED_SIDE);
        } else if (winner == Mau::DEN) {
            borderColor = sf::Color(90, 160, 255);
            badgeBgColor = sf::Color(25, 45, 95, 235);
            titleColor = sf::Color(255, 230, 140);
            badgeStr = Loc::tr(UiText::VICTORY_BLACK_SIDE);
        } else {
            borderColor = sf::Color(225, 185, 60);
            badgeBgColor = sf::Color(32, 95, 55, 230);
            titleColor = sf::Color(255, 225, 95);
            badgeStr = Loc::tr(UiText::GLORIOUS_VICTORY);
        }

        if (cheDoChoi == CheDoChoi::VOI_MAY) {
            if (loaiKetThuc == KetThucLyDo::HET_GIO) {
                subHeaderStr = Loc::tr(UiText::THE_AI_RAN_OUT_OF_TIME_YOU_WIN);
            } else {
                subHeaderStr = tiengViet
                    ? ("Chúc mừng! " + winnerSideStr + " đã xuất sắc chiến thắng AI!")
                    : ("Outstanding! " + winnerSideStr + " has conquered the AI!");
            }
        } else if (cheDoChoi == CheDoChoi::HAI_NGUOI) {
            std::string tenThang = (winner == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
            subHeaderStr = winnerSideStr + " - " + tenThang + (Loc::tr(UiText::HAS_WON_THE_MATCH));
        } else {
            std::string tenThang = (winner == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
            subHeaderStr = winnerSideStr + " (" + tenThang + ")" + (Loc::tr(UiText::WON_THE_SIMULATION));
        }
    } else if (outcome == MatchOutcome::LOSE) {
        borderColor = sf::Color(215, 55, 45);          // Đỏ chu sa thẫm
        badgeBgColor = sf::Color(105, 25, 20, 230);     // Đỏ ruby sẫm
        titleColor = sf::Color(255, 110, 100);         // Đỏ tươi nổi bật
        badgeStr = Loc::tr(UiText::DEFEAT);
        if (loaiKetThuc == KetThucLyDo::DAU_HANG) {
            subHeaderStr = Loc::tr(UiText::YOU_RESIGNED_THIS_MATCH_TRY_AGAIN_IN_A);
        } else if (loaiKetThuc == KetThucLyDo::HET_GIO) {
            subHeaderStr = Loc::tr(UiText::YOU_RAN_OUT_OF_TIME_TRY_AGAIN_IN_A_NEW);
        } else {
            subHeaderStr = Loc::tr(UiText::THE_AI_HAS_CLAIMED_VICTORY_THIS_ROUND);
        }
    } else { // DRAW
        borderColor = sf::Color(140, 175, 215);        // Xanh lam bạc trang nhã
        badgeBgColor = sf::Color(45, 60, 85, 230);      // Lam sẫm
        titleColor = sf::Color(255, 230, 140);         // Vàng nhạt match Match Paused
        badgeStr = Loc::tr(UiText::HONORABLE_DRAW);
        subHeaderStr = Loc::tr(UiText::EQUAL_STRENGTH_DISPLAYED_THE_GAME);
    }

    // 3. Khung hộp thông báo chính
    FantasyUI::get().drawPanel(window, sf::FloatRect(dx, dy, dw, dh), FantasyPanelStyle::ORNATE_WOOD, borderColor);

    // Result badge: ornate fantasy ribbon banner
    const float badgeW = 440.0f;
    FantasyUI::get().drawRibbonTitle(window, dx + dw / 2.0f, dy + 16.0f, badgeW, 44.0f,
                                     badgeStr, fTitle, 19, titleColor, borderColor);

    // 7. Dòng phụ đề thông điệp kết quả
    sf::Text tSub;
    tSub.setFont(fBodyBold);
    tSub.setCharacterSize(16);
    tSub.setStyle(sf::Text::Bold);
    tSub.setString(toUtf8(subHeaderStr));
    tSub.setFillColor(sf::Color(255, 235, 150));
    sf::FloatRect sb = tSub.getLocalBounds();
    tSub.setOrigin(sb.left + sb.width / 2.0f, sb.top + sb.height / 2.0f);
    tSub.setPosition(dx + dw / 2.0f, dy + 76.0f);
    window.draw(tSub);

    // Match statistics
    const float statW = dw - 60.0f;
    const float statH = 205.0f;
    const float statX = dx + 30.0f;
    const float statY = dy + 98.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(statX, statY, statW, statH), FantasyPanelStyle::WOOD_SLOT);

    // Tiêu đề bảng thống kê
    sf::Text sHeader;
    sHeader.setFont(fBodyBold);
    sHeader.setCharacterSize(15);
    sHeader.setStyle(sf::Text::Bold);
    sHeader.setString(toUtf8(Loc::tr(UiText::MATCH_REPORT)));
    sHeader.setFillColor(sf::Color(230, 195, 125));
    sf::FloatRect shb = sHeader.getLocalBounds();
    sHeader.setOrigin(shb.left + shb.width / 2.0f, shb.top + shb.height / 2.0f);
    sHeader.setPosition(statX + statW / 2.0f, statY + 15.0f);
    window.draw(sHeader);

    // Đường kẻ phân cách
    sf::RectangleShape line(sf::Vector2f(statW - 36.0f, 1.0f));
    line.setPosition(statX + 18.0f, statY + 26.0f);
    line.setFillColor(sf::Color(70, 50, 32));
    window.draw(line);

    auto formatTime = [](float t) {
        if (t <= 0.0f) return std::string("--:--");
        int m = static_cast<int>(t / 60.0f);
        int s = static_cast<int>(t) % 60;
        char buf[16];
        snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
        return std::string(buf);
    };

    std::string modeStr;
    if (cheDoChoi == CheDoChoi::HAI_NGUOI) modeStr = Loc::tr(UiText::TWO_PLAYERS_PVP);
    else if (cheDoChoi == CheDoChoi::VOI_MAY) modeStr = Loc::tr(UiText::PLAY_VS_AI_PVAI);
    else if (cheDoChoi == CheDoChoi::TRUC_TUYEN) modeStr = tiengViet ? "Đấu trực tuyến (Online)" : "Online Match (TCP)";
    else modeStr = Loc::tr(UiText::AUTO_SIMULATION_DEMO);
    if (banCo.isCheDoCoUp()) {
        modeStr += tiengViet ? " - Cờ Úp" : " - Hidden Chess";
    }

    std::string reasonStr = lyDoKetThuc.empty() ? (Loc::tr(UiText::CHECKMATE_3)) : lyDoKetThuc;
    size_t movesCount = banCo.getLichSuNuocDi().size();
    size_t roundsCount = (movesCount + 1) / 2;

    struct StatRow {
        std::string label;
        std::string val;
        sf::Color valCol;
    };

    std::string winnerVal;
    sf::Color winnerValCol;
    if (winner == Mau::DO) {
        winnerVal = (Loc::tr(UiText::RED_SIDE_3)) + tenNguoiChoiDo + ")";
        winnerValCol = sf::Color(255, 120, 100);
    } else if (winner == Mau::DEN) {
        winnerVal = (Loc::tr(UiText::BLACK_SIDE_3)) + tenNguoiChoiDen + ")";
        winnerValCol = sf::Color(120, 180, 255);
    } else {
        winnerVal = Loc::tr(UiText::DRAW);
        winnerValCol = sf::Color(255, 230, 140);
    }

    std::vector<StatRow> rows = {
        { Loc::tr(UiText::WINNER_SIDE), winnerVal, winnerValCol },
        { Loc::tr(UiText::GAME_MODE), modeStr, sf::Color(255, 230, 140) },
        { Loc::tr(UiText::OUTCOME_REASON), reasonStr, sf::Color(255, 195, 100) },
        { Loc::tr(UiText::TOTAL_MOVES),
          std::to_string(movesCount) + (Loc::tr(UiText::MOVES)) + std::to_string(roundsCount) + (Loc::tr(UiText::ROUNDS)),
          sf::Color(255, 230, 140) },
        { Loc::tr(UiText::RED_REMAINING_TIME), formatTime(thoiGianConDo), sf::Color(255, 130, 120) },
        { Loc::tr(UiText::BLACK_REMAINING_TIME), formatTime(thoiGianConDen), sf::Color(135, 190, 255) }
    };

    float curRowY = statY + 33.0f;
    for (size_t r = 0; r < rows.size(); ++r) {
        if (r % 2 == 1) {
            sf::RectangleShape rowStrip(sf::Vector2f(statW - 16.0f, 24.0f));
            rowStrip.setPosition(statX + 8.0f, curRowY - 2.0f);
            rowStrip.setFillColor(sf::Color(255, 255, 255, 6));
            window.draw(rowStrip);
        }

        sf::Text tLbl;
        tLbl.setFont(fBodyBold);
        tLbl.setCharacterSize(14);
        tLbl.setStyle(sf::Text::Bold);
        tLbl.setString(toUtf8(rows[r].label));
        tLbl.setFillColor(sf::Color(240, 220, 160));
        tLbl.setPosition(statX + 20.0f, curRowY + 1.0f);
        window.draw(tLbl);

        sf::Text tVal;
        tVal.setFont(fBodyBold);
        tVal.setCharacterSize(14);
        tVal.setStyle(sf::Text::Bold);
        tVal.setString(toUtf8(rows[r].val));
        tVal.setFillColor(rows[r].valCol);
        sf::FloatRect vb = tVal.getLocalBounds();
        tVal.setPosition(statX + statW - 20.0f - vb.width, curRowY + 1.0f);
        window.draw(tVal);

        curRowY += 28.0f;
    }

    // Action buttons
    for (auto& btn : popupButtons) {
        btn->draw(window);
    }

    // Shortcut prompts
    sf::Text tHint;
    tHint.setFont(fBodyBold);
    tHint.setCharacterSize(14);
    tHint.setStyle(sf::Text::Bold);
    tHint.setString(toUtf8(Loc::tr(UiText::ENTER_PLAY_AGAIN_V_VIEW_BOARD_ESC_MAIN)));
    tHint.setFillColor(sf::Color(235, 210, 155));
    sf::FloatRect hb = tHint.getLocalBounds();
    tHint.setOrigin(hb.left + hb.width / 2.0f, hb.top + hb.height / 2.0f);
    tHint.setPosition(dx + dw / 2.0f, dy + dh - 22.0f);
    window.draw(tHint);
}

float GameManager::veCoHieuDoc(sf::FloatRect r, const wchar_t* g1, const wchar_t* g2,
                              const char* fb1, const char* fb2, unsigned glyphSize) {
    // Cờ hiệu đỏ son treo trên cán đồng, đáy cắt đuôi én (khía cùng màu nền panel).
    const bool hasHan = !fontHan.getInfo().family.empty();
    sf::Font& fBold = getMenuFont(Loc::getLanguage() == Language::TIENG_VIET, true);
    const float fx = r.left, fy = r.top, fw = r.width, fh = r.height;
    const float fcx = fx + fw / 2.0f;

    TQ::fillRect(window, fx - 6.0f, fy - 8.0f, fw + 12.0f, 6.0f, TQ::BRONZE);      // cán cờ
    TQ::fillRect(window, fx - 10.0f, fy - 10.0f, 8.0f, 10.0f, TQ::GOLD);           // đầu cán
    TQ::fillRect(window, fx + fw + 2.0f, fy - 10.0f, 8.0f, 10.0f, TQ::GOLD);
    TQ::fillRect(window, fx + 3.0f, fy + 3.0f, fw, fh, TQ::SHADOW);
    TQ::fillRect(window, fx, fy, fw, fh, TQ::CINNABAR);
    TQ::strokeRect(window, fx, fy, fw, fh, 2.0f, TQ::BRONZE);
    TQ::strokeRect(window, fx + 7.0f, fy + 7.0f, fw - 14.0f, fh - 40.0f, 1.0f, TQ::withAlpha(TQ::GOLD, 140));
    {
        sf::ConvexShape notch(3);
        notch.setPoint(0, sf::Vector2f(fx + 2.0f, fy + fh + 1.0f));
        notch.setPoint(1, sf::Vector2f(fx + fw - 2.0f, fy + fh + 1.0f));
        notch.setPoint(2, sf::Vector2f(fcx, fy + fh - 24.0f));
        notch.setFillColor(TQ::INK);
        window.draw(notch);
    }

    auto glyph = [&](const wchar_t* g, const char* fb, float cy) {
        sf::Text tx;
        if (hasHan) { tx.setFont(fontHan); tx.setCharacterSize(glyphSize); tx.setString(sf::String(g)); }
        else { tx.setFont(fBold); tx.setCharacterSize(glyphSize / 2); tx.setStyle(sf::Text::Bold); tx.setString(toUtf8(fb)); }
        sf::FloatRect b = tx.getLocalBounds();
        tx.setOrigin(std::round(b.left + b.width / 2.0f), std::round(b.top + b.height / 2.0f));
        tx.setPosition(std::round(fcx), std::round(cy));
        tx.setFillColor(TQ::GOLD);
        window.draw(tx);
    };
    const float s = static_cast<float>(glyphSize);
    const float y1 = fy + 30.0f + s * 0.44f;
    const float y2 = y1 + s * 1.28f;
    const float ruleY = y2 + s * 0.8f;
    glyph(g1, fb1, y1);
    glyph(g2, fb2, y2);
    TQ::fillRect(window, fcx - 22.0f, ruleY, 44.0f, 2.0f, TQ::withAlpha(TQ::GOLD, 170));
    return ruleY + 4.0f;
}

void GameManager::veAnTrienHan(sf::FloatRect q, const wchar_t* glyph, unsigned size, sf::Color glyphColor, bool hot) {
    TQ::fillRect(window, q.left, q.top, q.width, q.height, TQ::INK_DEEP);
    TQ::strokeRect(window, q.left, q.top, q.width, q.height, 1.0f, hot ? TQ::GOLD : TQ::BRONZE_DIM);
    if (fontHan.getInfo().family.empty()) return;
    sf::Text g;
    g.setFont(fontHan);
    g.setCharacterSize(size);
    g.setString(sf::String(glyph));
    sf::FloatRect gb = g.getLocalBounds();
    g.setOrigin(std::round(gb.left + gb.width / 2.0f), std::round(gb.top + gb.height / 2.0f));
    g.setPosition(std::round(q.left + q.width / 2.0f), std::round(q.top + q.height / 2.0f - 1.0f));
    g.setFillColor(glyphColor);
    window.draw(g);
}

void GameManager::veMenuPopUpInGame() {
    // Menu tạm dừng kiểu "quân lệnh": cờ hiệu đỏ son bên trái ghi 休戰 (đình chiến),
    // cột lệnh bên phải; mỗi nút có ấn triện chữ Hán. Toàn bộ màu phẳng.
    using namespace PauseLayout;
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 185));

    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(tiengViet, true);
    const bool hasHan = !fontHan.getInfo().family.empty();

    auto drawText = [&](const sf::String& str, const sf::Font& f, unsigned size, sf::Color col,
                        float x, float y, int align /* -1 trái, 0 giữa */, bool shadow) {
        sf::Text tx;
        tx.setFont(f);
        tx.setCharacterSize(size);
        tx.setStyle(sf::Text::Bold);
        tx.setString(str);
        sf::FloatRect b = tx.getLocalBounds();
        float ox = (align < 0) ? b.left : b.left + b.width / 2.0f;
        tx.setOrigin(std::round(ox), std::round(b.top + b.height / 2.0f));
        if (shadow) {
            sf::Text sh = tx;
            sh.setFillColor(TQ::SHADOW);
            sh.setPosition(std::round(x) + 2.0f, std::round(y) + 2.0f);
            window.draw(sh);
        }
        tx.setFillColor(col);
        tx.setPosition(std::round(x), std::round(y));
        window.draw(tx);
    };
    auto drawHan = [&](const wchar_t* glyph, const char* fallback, unsigned size, sf::Color col,
                       float x, float y) {
        if (hasHan) drawText(sf::String(glyph), fontHan, size, col, x, y, 0, false);
        else drawText(toUtf8(fallback), fBold, size / 2, col, x, y, 0, false);
    };

    // 1. Khung sơn mài
    TQ::lacquerPanel(window, rect());

    // 2. Cờ hiệu đỏ son (đuôi én ở đáy)
    const float fx = X + 16.0f;
    const float fy = Y + 22.0f;
    const float fw = FLAG_W;
    const float fh = H - 44.0f;
    const float fcx = fx + fw / 2.0f;
    veCoHieuDoc(sf::FloatRect(fx, fy, fw, fh), L"休", L"戰", "TẠM", "DỪNG", 50);

    // Ấn lượt đi: quân tướng của bên đang đi
    const bool isRed = (banCo.getLuotChoi() == Mau::DO);
    const float sealY = fy + 200.0f;
    sf::CircleShape disc(21.0f);
    disc.setOrigin(21.0f, 21.0f);
    disc.setPosition(fcx, sealY);
    disc.setFillColor(isRed ? TQ::SILK : TQ::INDIGO);
    disc.setOutlineThickness(2.0f);
    disc.setOutlineColor(TQ::GOLD);
    window.draw(disc);
    drawHan(isRed ? L"帥" : L"將", isRed ? "ĐỎ" : "ĐEN", 26,
            isRed ? TQ::CINNABAR : TQ::INDIGO_TEXT, fcx, sealY - 1.0f);

    int moveCount = static_cast<int>(banCo.getLichSuNuocDi().size() + 1);
    drawText(toUtf8(isRed ? (Loc::tr(UiText::RED_MOVES)) : (Loc::tr(UiText::BLACK_MOVES))),
             fBold, 12, TQ::IVORY, fcx, sealY + 38.0f, 0, true);
    drawText(toUtf8((Loc::tr(UiText::MOVE_2)) + std::to_string(moveCount)),
             fBold, 12, TQ::withAlpha(TQ::SILK, 210), fcx, sealY + 58.0f, 0, false);

    // 3. Cột lệnh: tiêu đề + đường kẻ đồng
    drawText(toUtf8(Loc::tr(UiText::MATCH_PAUSED)), fBold, 22, TQ::GOLD,
             COL_X, Y + 42.0f, -1, true);
    drawText(toUtf8(Loc::tr(UiText::CEASEFIRE_THE_GENERAL_GIVES_ORDERS)),
             fBold, 13, TQ::MUTED, COL_X, Y + 70.0f, -1, false);
    TQ::fillRect(window, COL_X, Y + 86.0f, COL_W, 1.0f, TQ::BRONZE_DIM);
    TQ::fillRect(window, COL_X, Y + 85.0f, 48.0f, 3.0f, TQ::BRONZE);

    // 4. Nút lệnh + ấn triện chữ Hán bên trái mỗi nút
    static const wchar_t* kSeal[BTN_COUNT] = { L"續", L"新", L"存", L"設", L"歸" };
    static const char* kSealFallback[BTN_COUNT] = { ">", "+", "S", "*", "<" };
    for (size_t i = 0; i < inGameMenuButtons.size(); ++i) {
        auto& btn = inGameMenuButtons[i];
        btn->draw(window);
        if (i >= static_cast<size_t>(BTN_COUNT)) continue;
        sf::Vector2f p = btn->getPosition();
        sf::Vector2f s = btn->getSize();
        const float q = s.y - 14.0f;
        const float qx = p.x + 8.0f;
        const float qy = p.y + 7.0f;
        const bool hot = btn->isHovered();
        TQ::fillRect(window, qx, qy, q, q, TQ::INK_DEEP);
        TQ::strokeRect(window, qx, qy, q, q, 1.0f, hot ? TQ::GOLD : TQ::BRONZE_DIM);
        sf::Color gc = (btn->getKind() == TQ::ButtonKind::DANGER) ? TQ::RED_TEXT : TQ::GOLD;
        drawHan(kSeal[i], kSealFallback[i], 20, gc, qx + q / 2.0f, qy + q / 2.0f - 1.0f);
    }

    // 5. Gợi ý cuối
    drawText(toUtf8(Loc::tr(UiText::ESC_OR_CLICK_OUTSIDE_TO_RESUME)),
             fBold, 12, TQ::withAlpha(TQ::MUTED, 220), COL_X + COL_W / 2.0f, Y + H - 26.0f, 0, false);
}

void GameManager::veToast() {
    if (toastTimer <= 0.0f || toastMessage.empty()) return;

    sf::Text t;
    t.setFont(font);
    t.setCharacterSize(16);
    t.setString(toUtf8(toastMessage));
    t.setFillColor(sf::Color(255, 235, 180));
    t.setStyle(sf::Text::Bold);

    sf::FloatRect tb = t.getLocalBounds();
    float tw = tb.width + 48.0f;
    float th = 40.0f;
    float tx = (1200.0f - tw) / 2.0f;
    float ty = 800.0f - 55.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(tx, ty, tw, th), FantasyPanelStyle::ORNATE_WOOD);

    t.setOrigin(tb.left + tb.width / 2.0f, tb.top + tb.height / 2.0f);
    t.setPosition(tx + tw / 2.0f, ty + th / 2.0f - 1.0f);

    sf::Text shadow = t;
    shadow.setPosition(tx + tw / 2.0f + 1.2f, ty + th / 2.0f + 0.2f);
    shadow.setFillColor(sf::Color(10, 6, 4, 220));
    window.draw(shadow);
    window.draw(t);
}

    // Screen renderers
void GameManager::veMenuChinh() {
    
    
    
    bool isVietnamese = (Loc::getLanguage() == Language::TIENG_VIET);
    menuChinh.draw(window, isVietnamese);
}

void GameManager::vePlaySubmenu() {
    sf::Text title;
    title.setFont(fontBold);
    title.setString(toUtf8(Loc::get(LocKey::PLAY_SUB_TITLE)));
    title.setCharacterSize(38);
    title.setFillColor(sf::Color(240, 195, 95));
    title.setStyle(sf::Text::Bold);

    sf::FloatRect tb = title.getLocalBounds();
    title.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
    title.setPosition(1200.0f / 2.0f, 110.0f);
    window.draw(title);

    sf::RectangleShape goldLine(sf::Vector2f(320.0f, 3.0f));
    goldLine.setPosition((1200.0f - 320.0f) / 2.0f, 150.0f);
    goldLine.setFillColor(sf::Color(240, 190, 70));
    window.draw(goldLine);

    menuPlaySub.draw(window);
}

    // Play setup — Unified 1200x800 Oriental Dashboard

// Implementation of khoiTaoPlaySetupButtons, vePieceStylePreview, vePlaySetup, xuLyClickPlaySetup

void GameManager::veDongHoCat(sf::RenderWindow& win, sf::Vector2f center, float h) {
    auto& am = AssetManager::get();
    const sf::Texture& hgTex = am.texture(TextureId::CHINESE_HOURGLASS);
    if (hgTex.getSize().x > 0) {
        sf::Sprite sp(hgTex);
        float tw = static_cast<float>(hgTex.getSize().x);
        float th = static_cast<float>(hgTex.getSize().y);
        sp.setOrigin(tw / 2.0f, th / 2.0f);
        float sc = h / th;
        sp.setScale(sc, sc);
        sp.setPosition(center.x, center.y);
        win.draw(sp);
        return;
    }

    float w = h * 0.52f;
    float topY = center.y - h / 2.0f;
    float btmY = center.y + h / 2.0f;
    float leftX = center.x - w / 2.0f;
    float rightX = center.x + w / 2.0f;

    // 1. Shadow beneath the hourglass
    sf::CircleShape baseShadow(w * 0.45f);
    baseShadow.setScale(1.0f, 0.35f);
    baseShadow.setOrigin(w * 0.45f, w * 0.45f);
    baseShadow.setPosition(center.x, btmY + 6.0f);
    baseShadow.setFillColor(sf::Color(0, 0, 0, 90));
    win.draw(baseShadow);

    // 2. Glass Bulb Body (Upper & Lower Bulb)
    sf::ConvexShape upperGlass(4);
    upperGlass.setPoint(0, sf::Vector2f(leftX + 6.0f, topY + 8.0f));
    upperGlass.setPoint(1, sf::Vector2f(rightX - 6.0f, topY + 8.0f));
    upperGlass.setPoint(2, sf::Vector2f(center.x + 4.0f, center.y));
    upperGlass.setPoint(3, sf::Vector2f(center.x - 4.0f, center.y));
    upperGlass.setFillColor(sf::Color(210, 235, 255, 45));
    upperGlass.setOutlineThickness(1.5f);
    upperGlass.setOutlineColor(sf::Color(170, 210, 245, 140));
    win.draw(upperGlass);

    sf::ConvexShape lowerGlass(4);
    lowerGlass.setPoint(0, sf::Vector2f(center.x - 4.0f, center.y));
    lowerGlass.setPoint(1, sf::Vector2f(center.x + 4.0f, center.y));
    lowerGlass.setPoint(2, sf::Vector2f(rightX - 6.0f, btmY - 8.0f));
    lowerGlass.setPoint(3, sf::Vector2f(leftX + 6.0f, btmY - 8.0f));
    lowerGlass.setFillColor(sf::Color(210, 235, 255, 45));
    lowerGlass.setOutlineThickness(1.5f);
    lowerGlass.setOutlineColor(sf::Color(170, 210, 245, 140));
    win.draw(lowerGlass);

    // 3. Golden Sand
    sf::ConvexShape upperSand(4);
    float sandTop = topY + 20.0f;
    float upperSandW = (w - 20.0f) * 0.72f;
    upperSand.setPoint(0, sf::Vector2f(center.x - upperSandW, sandTop));
    upperSand.setPoint(1, sf::Vector2f(center.x + upperSandW, sandTop));
    upperSand.setPoint(2, sf::Vector2f(center.x + 3.0f, center.y - 1.0f));
    upperSand.setPoint(3, sf::Vector2f(center.x - 3.0f, center.y - 1.0f));
    upperSand.setFillColor(sf::Color(235, 185, 80));
    win.draw(upperSand);

    sf::RectangleShape sandStream(sf::Vector2f(2.0f, h * 0.28f));
    sandStream.setPosition(center.x - 1.0f, center.y - 1.0f);
    sandStream.setFillColor(sf::Color(255, 215, 110));
    win.draw(sandStream);

    sf::ConvexShape lowerSand(3);
    float moundTop = btmY - 24.0f;
    lowerSand.setPoint(0, sf::Vector2f(center.x, moundTop));
    lowerSand.setPoint(1, sf::Vector2f(rightX - 8.0f, btmY - 9.0f));
    lowerSand.setPoint(2, sf::Vector2f(leftX + 8.0f, btmY - 9.0f));
    lowerSand.setFillColor(sf::Color(220, 170, 70));
    win.draw(lowerSand);

    // 4. Wooden Top & Bottom Plates
    auto drawPlate = [&](float py, bool isTop) {
        sf::RectangleShape plate(sf::Vector2f(w + 4.0f, 10.0f));
        plate.setPosition(leftX - 2.0f, py);
        plate.setFillColor(sf::Color(80, 36, 18));
        plate.setOutlineThickness(1.2f);
        plate.setOutlineColor(sf::Color(215, 175, 80));
        win.draw(plate);

        sf::RectangleShape rim(sf::Vector2f(w - 6.0f, 3.0f));
        rim.setPosition(leftX + 3.0f, isTop ? py + 1.0f : py + 6.0f);
        rim.setFillColor(sf::Color(245, 210, 110, 200));
        win.draw(rim);

        sf::CircleShape knob(3.5f);
        knob.setOrigin(3.5f, 3.5f);
        knob.setPosition(center.x, isTop ? py : py + 10.0f);
        knob.setFillColor(sf::Color(215, 175, 80));
        win.draw(knob);
    };
    drawPlate(topY, true);
    drawPlate(btmY - 10.0f, false);

    // 5. Wooden Pillars
    auto drawPillar = [&](float px) {
        sf::RectangleShape pil(sf::Vector2f(4.0f, h - 16.0f));
        pil.setPosition(px - 2.0f, topY + 8.0f);
        pil.setFillColor(sf::Color(95, 45, 22));
        pil.setOutlineThickness(0.8f);
        pil.setOutlineColor(sf::Color(190, 140, 60));
        win.draw(pil);

        sf::RectangleShape hl(sf::Vector2f(1.0f, h - 18.0f));
        hl.setPosition(px - 1.0f, topY + 9.0f);
        hl.setFillColor(sf::Color(240, 200, 110, 140));
        win.draw(hl);
    };
    drawPillar(leftX + 2.0f);
    drawPillar(rightX - 2.0f);

    // 6. Glass Highlights
    sf::RectangleShape shine1(sf::Vector2f(2.0f, h * 0.32f));
    shine1.setPosition(leftX + 9.0f, topY + 12.0f);
    shine1.setFillColor(sf::Color(255, 255, 255, 90));
    win.draw(shine1);

    sf::RectangleShape shine2(sf::Vector2f(2.0f, h * 0.28f));
    shine2.setPosition(leftX + 9.0f, center.y + 8.0f);
    shine2.setFillColor(sf::Color(255, 255, 255, 90));
    win.draw(shine2);
}

void GameManager::khoiTaoPlaySetupButtons() {
    playSetupButtons.clear();
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(tiengViet, true);

    auto getTimerLabel = [this, tiengViet]() -> std::string {
        if (thoiGianVanDau == 0.0f) return Loc::tr(UiText::UNLIMITED);
        if (thoiGianVanDau == 300.0f) return Loc::tr(UiText::T_5_MINS_SIDE);
        if (thoiGianVanDau == 600.0f) return Loc::tr(UiText::T_10_MINS_SIDE);
        if (thoiGianVanDau == 900.0f) return Loc::tr(UiText::T_15_MINS_SIDE);
        return Loc::tr(UiText::T_30_MINS_SIDE);
    };

    auto getBoardThemeLabel = [this, tiengViet]() -> std::string {
        if (boardTheme == BoardTheme::IMPERIAL_JADE) return Loc::tr(UiText::IMPERIAL_JADE);
        if (boardTheme == BoardTheme::MIDNIGHT_INK) return Loc::tr(UiText::MIDNIGHT_INK);
        if (boardTheme == BoardTheme::WARM_BAMBOO) return Loc::tr(UiText::WARM_BAMBOO);
        return Loc::tr(UiText::CLASSIC_WOOD);
    };

    auto getPieceStyleLabel = [this, tiengViet]() -> std::string {
        if (pieceStyle == PieceStyle::VIETNAMESE) return Loc::tr(UiText::VIETNAMESE_2);
        if (pieceStyle == PieceStyle::SHORT_CODE) return Loc::tr(UiText::SHORT_CODE);
        if (pieceStyle == PieceStyle::INTERNATIONAL) return Loc::tr(UiText::INTERNATIONAL);
        return Loc::tr(UiText::TRADITIONAL);
    };

    auto addCycle = [&](float x, float y, float valWidth, const std::string& valText,
                        std::function<void()> onPrev, std::function<void()> onNext) {
        const float arrW = 26.0f;
        const float h = 34.0f;
        auto bPrev = std::make_unique<Button>(x, y, arrW, h, "<", fBold, std::move(onPrev));
        bPrev->setCharacterSize(14);
        bPrev->setColors(sf::Color(242, 232, 206), sf::Color(255, 224, 128), sf::Color(255, 250, 220));
        playSetupButtons.push_back(std::move(bPrev));

        auto bVal = std::make_unique<Button>(x + arrW + 2.0f, y, valWidth, h, valText, fBold, onNext);
        bVal->setCharacterSize(13);
        bVal->setColors(sf::Color(255, 232, 165), sf::Color(255, 244, 195), sf::Color(255, 250, 224));
        playSetupButtons.push_back(std::move(bVal));

        auto bNext = std::make_unique<Button>(x + arrW + 2.0f + valWidth + 2.0f, y, arrW, h, ">", fBold, std::move(onNext));
        bNext->setCharacterSize(14);
        bNext->setColors(sf::Color(242, 232, 206), sf::Color(255, 224, 128), sf::Color(255, 250, 220));
        playSetupButtons.push_back(std::move(bNext));
    };

    const float frameX = 120.0f;
    const float frameY = 75.0f;
    const float cardY = frameY + 18.0f;  // 93.0f
    const float card1X = frameX + 22.0f; // 142.0f
    const float card2X = 614.0f;
    const float secY = 284.0f;
    const float colCycleY = secY + 54.0f; // 338.0f

    // 104px label column fits "NHÂN VẬT:" before the controls
    const float ctrlOffsetX = 104.0f;
    const float topInputW = 200.0f;
    const float topCycleValW = 144.0f; // 26 + 2 + 144 + 2 + 26 = 200px total cycle width

    // Hero picker: "< Lưu Bị >" — replaces the old role row and the small avatar arrows
    auto addHeroCycle = [&](float x, float y, int* idx) {
        addCycle(x, y, topCycleValW, Loc::getCharName(*idx),
            [this, idx]() {
                soundManager.play(SoundType::CLICK);
                *idx = (*idx + Loc::getCharCount() - 1) % Loc::getCharCount();
                khoiTaoPlaySetupButtons();
            },
            [this, idx]() {
                soundManager.play(SoundType::CLICK);
                *idx = (*idx + 1) % Loc::getCharCount();
                khoiTaoPlaySetupButtons();
            });
    };

    if (playSetupMode == 1) {
        // --- 1. Two-Player PvP Setup --- (sides are decided in the draw-lots scene)
        inputP1Name->setPosition(card1X + ctrlOffsetX, cardY + 48.0f);
        inputP1Name->setSize(topInputW, 34.0f);
        inputP1Name->setParchmentStyle(true);
        addHeroCycle(card1X + ctrlOffsetX, cardY + 98.0f, &p1CharIndex);

        inputP2Name->setPosition(card2X + ctrlOffsetX, cardY + 48.0f);
        inputP2Name->setSize(topInputW, 34.0f);
        inputP2Name->setParchmentStyle(true);
        addHeroCycle(card2X + ctrlOffsetX, cardY + 98.0f, &p2CharIndex);

    } else {
        // --- 2. Player vs AI Setup ---
        inputAiPlayerName->setPosition(card1X + ctrlOffsetX, cardY + 48.0f);
        inputAiPlayerName->setSize(topInputW, 34.0f);
        inputAiPlayerName->setParchmentStyle(true);
        addHeroCycle(card1X + ctrlOffsetX, cardY + 98.0f, &aiPlayerCharIndex);

        // Right Card (AI Opponent):
        auto getDiffLabel = [this, tiengViet]() -> std::string {
            if (aiDifficulty == DoKho::DE) return Loc::tr(UiText::EASY);
            if (aiDifficulty == DoKho::TRUNG_BINH) return Loc::tr(UiText::MEDIUM);
            return Loc::tr(UiText::HARD);
        };
        addCycle(card2X + ctrlOffsetX, cardY + 48.0f, topCycleValW, getDiffLabel(),
            [this]() {
                soundManager.play(SoundType::CLICK);
                if (aiDifficulty == DoKho::KHO) aiDifficulty = DoKho::TRUNG_BINH;
                else if (aiDifficulty == DoKho::TRUNG_BINH) aiDifficulty = DoKho::DE;
                else aiDifficulty = DoKho::KHO;
                khoiTaoPlaySetupButtons();
            },
            [this]() {
                soundManager.play(SoundType::CLICK);
                if (aiDifficulty == DoKho::DE) aiDifficulty = DoKho::TRUNG_BINH;
                else if (aiDifficulty == DoKho::TRUNG_BINH) aiDifficulty = DoKho::KHO;
                else aiDifficulty = DoKho::DE;
                khoiTaoPlaySetupButtons();
            });

        std::string aiSideStr = (aiFirstChoice == 0) ? (Loc::tr(UiText::BLACK_2ND))
                             : ((aiFirstChoice == 1) ? (Loc::tr(UiText::RED_1ST))
                                                     : (Loc::tr(UiText::RANDOM)));
        addCycle(card2X + ctrlOffsetX, cardY + 98.0f, topCycleValW, aiSideStr,
            [this]() {
                soundManager.play(SoundType::CLICK);
                aiFirstChoice = (aiFirstChoice + 2) % 3;
                khoiTaoPlaySetupButtons();
            },
            [this]() {
                soundManager.play(SoundType::CLICK);
                aiFirstChoice = (aiFirstChoice + 1) % 3;
                khoiTaoPlaySetupButtons();
            });
    }

    // --- Match Options in "TÙY CHỌN TRẬN ĐẤU" ---
    // Left side: Vertical stack for Match Timer & Rules (no hourglass/rules boxes)
    const float leftOptX = 172.0f;
    const float leftOptValW = 220.0f;

    // Row 1: Match Timer
    addCycle(leftOptX, 370.0f, leftOptValW, getTimerLabel(),
        [this]() {
            soundManager.play(SoundType::CLICK);
            if (thoiGianVanDau == 0.0f) thoiGianVanDau = 1800.0f;
            else if (thoiGianVanDau == 300.0f) thoiGianVanDau = 0.0f;
            else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 300.0f;
            else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 600.0f;
            else thoiGianVanDau = 900.0f;
            khoiTaoPlaySetupButtons();
        },
        [this]() {
            soundManager.play(SoundType::CLICK);
            if (thoiGianVanDau == 0.0f) thoiGianVanDau = 300.0f;
            else if (thoiGianVanDau == 300.0f) thoiGianVanDau = 600.0f;
            else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 900.0f;
            else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 1800.0f;
            else thoiGianVanDau = 0.0f;
            khoiTaoPlaySetupButtons();
        });

    // Row 2: Rules (Standard Xiangqi vs Hidden Chess / Cờ Úp)
    std::string ruleLabel = chonCheDoCoUp
        ? (tiengViet ? "Cờ Úp (Ẩn Quân)" : "Hidden Chess")
        : std::string(Loc::tr(UiText::STANDARD_RULES));
    addCycle(leftOptX, 470.0f, leftOptValW, ruleLabel,
        [this]() {
            soundManager.play(SoundType::CLICK);
            chonCheDoCoUp = !chonCheDoCoUp;
            khoiTaoPlaySetupButtons();
        },
        [this]() {
            soundManager.play(SoundType::CLICK);
            chonCheDoCoUp = !chonCheDoCoUp;
            khoiTaoPlaySetupButtons();
        });

    // Right side: Board Theme & Piece Style preview columns
    // Col 3: Board Theme (col3X = 486.0f)
    addCycle(486.0f + 5.0f, colCycleY, 196.0f, getBoardThemeLabel(),
        [this]() {
            soundManager.play(SoundType::CLICK);
            boardTheme = static_cast<BoardTheme>((static_cast<int>(boardTheme) + 3) % 4);
            khoiTaoPlaySetupButtons();
        },
        [this]() {
            soundManager.play(SoundType::CLICK);
            boardTheme = static_cast<BoardTheme>((static_cast<int>(boardTheme) + 1) % 4);
            khoiTaoPlaySetupButtons();
        });

    // Col 4: Piece Style (col4X = 768.0f)
    addCycle(768.0f + 5.0f, colCycleY, 196.0f, getPieceStyleLabel(),
        [this]() {
            soundManager.play(SoundType::CLICK);
            pieceStyle = static_cast<PieceStyle>((static_cast<int>(pieceStyle) + 3) % 4);
            khoiTaoPlaySetupButtons();
        },
        [this]() {
            soundManager.play(SoundType::CLICK);
            pieceStyle = static_cast<PieceStyle>((static_cast<int>(pieceStyle) + 1) % 4);
            khoiTaoPlaySetupButtons();
        });

    // --- Bottom Action Buttons ---
    const float btmY = 600.0f;
    const float btmH = 46.0f;
    const float btmBtnW = 160.0f;
    const float nextBtnX = 1058.0f - btmBtnW; // 898.0f, symmetrically balanced with Back button at 142.0f

    auto backBtn = std::make_unique<Button>(142.0f, btmY, btmBtnW, btmH,
        Loc::tr(UiText::BACK), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = TrangThai::TITLE_SCREEN;
        titleSubMenu = TitleSubMenu::MODE_SELECT;
        titleMenuIndex = 0;
    });
    backBtn->setCharacterSize(16);
    backBtn->setColors(sf::Color(242, 232, 206), sf::Color(255, 224, 128), sf::Color(255, 250, 220));
    playSetupButtons.push_back(std::move(backBtn));

    auto trimStr = [](std::string s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
        return s;
    };

    if (playSetupMode == 1) {
        auto nextBtn = std::make_unique<Button>(nextBtnX, btmY, btmBtnW, btmH,
            Loc::tr(UiText::NEXT), fBold, [this, trimStr, tiengViet]() {
            soundManager.play(SoundType::CLICK);
            std::string n1 = trimStr(inputP1Name->getValue());
            std::string n2 = trimStr(inputP2Name->getValue());
            if (n1.empty()) n1 = Loc::tr(UiText::PLAYER_1);
            if (n2.empty()) n2 = Loc::tr(UiText::PLAYER_2);
            if (n1 == n2) {
                n1 += " (1)";
                n2 += " (2)";
            }
            inputP1Name->setValue(n1);
            inputP2Name->setValue(n2);

            cheDoChoi = CheDoChoi::HAI_NGUOI;
            khoiTaoRandomLuotScene();
            trangThai = TrangThai::RANDOM_LUOT;
        });
        nextBtn->setCharacterSize(16);
        nextBtn->setKind(TQ::ButtonKind::PRIMARY);
        playSetupButtons.push_back(std::move(nextBtn));
    } else {
        bool needsRoll = (aiFirstChoice == 2);
        std::string actLabel = needsRoll
            ? (Loc::tr(UiText::NEXT))
            : (Loc::tr(UiText::START_MATCH));

        auto actBtn = std::make_unique<Button>(nextBtnX, btmY, btmBtnW, btmH, actLabel, fBold, [this, trimStr, tiengViet, needsRoll]() {
            soundManager.play(SoundType::CLICK);
            std::string n = trimStr(inputAiPlayerName->getValue());
            if (n.empty()) n = Loc::tr(UiText::PLAYER);
            inputAiPlayerName->setValue(n);

            cheDoChoi = CheDoChoi::VOI_MAY;
            if (needsRoll) {
                khoiTaoRandomLuotScene();
                trangThai = TrangThai::RANDOM_LUOT;
            } else {
                batDauPvai();
            }
        });
        actBtn->setCharacterSize(16);
        actBtn->setKind(TQ::ButtonKind::PRIMARY);
        playSetupButtons.push_back(std::move(actBtn));
    }
}

void GameManager::vePieceStylePreview(sf::RenderWindow& win, float x, float y, float w, float h) {
    sf::Font& fBold = getMenuFont(true, true);
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);

    sf::RectangleShape box(sf::Vector2f(w, h));
    box.setPosition(x, y);
    box.setFillColor(sf::Color(20, 16, 12, 230));
    box.setOutlineThickness(1.2f);
    box.setOutlineColor(sf::Color(115, 85, 45, 160));
    win.draw(box);
    ve4GocLuaChon(win, sf::Vector2f(x, y), sf::Vector2f(w, h), 1.0f, 1.0f);

    float r = 28.0f;
    float centerY = y + h * 0.44f;
    sf::Vector2f posRed(x + w * 0.32f, centerY);
    sf::Vector2f posBlack(x + w * 0.68f, centerY);

    auto drawSamplePiece = [&](sf::Vector2f pos, Mau side) {
        bool isRed = (side == Mau::DO);
        const sf::Texture* tex = (pieceStyle == PieceStyle::REALISTIC_WOOD) ? layTextureQuan("Tuong", side) : nullptr;
        if (tex != nullptr && tex->getSize().x > 0) {
            sf::CircleShape darkRim(r + 1.0f);
            darkRim.setOrigin(r + 1.0f, r + 1.0f);
            darkRim.setPosition(pos);
            darkRim.setFillColor(sf::Color(26, 14, 8));
            win.draw(darkRim);

            sf::Sprite sp(*tex);
            sf::Vector2u sz = tex->getSize();
            sp.setOrigin(sz.x / 2.0f, sz.y / 2.0f);
            float sc = (r * 2.0f) / static_cast<float>(sz.x);
            sp.setScale(sc, sc);
            sp.setPosition(pos);
            win.draw(sp);
        } else {
            sf::CircleShape shadow(r);
            shadow.setOrigin(r, r);
            shadow.setPosition(pos.x + 1.5f, pos.y + 2.0f);
            shadow.setFillColor(sf::Color(0, 0, 0, 140));
            win.draw(shadow);

            sf::CircleShape piece(r);
            piece.setOrigin(r, r);
            piece.setPosition(pos);

            sf::Color pieceFill(248, 236, 216);
            sf::Color pieceBorder = isRed ? sf::Color(180, 50, 40) : sf::Color(45, 95, 65);
            sf::Color textCol = isRed ? sf::Color(175, 25, 20) : sf::Color(22, 34, 48);

            piece.setFillColor(pieceFill);
            piece.setOutlineThickness(2.2f);
            piece.setOutlineColor(pieceBorder);
            win.draw(piece);

            sf::CircleShape innerRing(r - 3.5f);
            innerRing.setOrigin(r - 3.5f, r - 3.5f);
            innerRing.setPosition(pos);
            innerRing.setFillColor(sf::Color::Transparent);
            innerRing.setOutlineThickness(1.0f);
            innerRing.setOutlineColor(sf::Color(pieceBorder.r, pieceBorder.g, pieceBorder.b, 150));
            win.draw(innerRing);

            sf::Text sym;
            sym.setFont(fBold);
            std::string s;
            if (pieceStyle == PieceStyle::VIETNAMESE) {
                s = "Tướng";
            } else if (pieceStyle == PieceStyle::SHORT_CODE) {
                s = "TG";
            } else if (pieceStyle == PieceStyle::INTERNATIONAL) {
                s = "K";
            } else {
                s = isRed ? "帥" : "將";
            }
            sym.setString(toUtf8(s));
            sym.setCharacterSize((pieceStyle == PieceStyle::VIETNAMESE) ? 14 : 22);
            sym.setStyle(sf::Text::Bold);
            sym.setFillColor(textCol);
            sf::FloatRect sb = sym.getLocalBounds();
            sym.setOrigin(std::round(sb.left + sb.width / 2.0f), std::round(sb.top + sb.height / 2.0f));
            sym.setPosition(pos.x, pos.y - 1.0f);
            win.draw(sym);
        }
    };

    drawSamplePiece(posRed, Mau::DO);
    drawSamplePiece(posBlack, Mau::DEN);

    sf::Text nameLbl;
    nameLbl.setFont(fBold);
    std::string styleName;
    if (pieceStyle == PieceStyle::REALISTIC_WOOD) styleName = Loc::tr(UiText::CLASSIC_WOOD_2);
    else if (pieceStyle == PieceStyle::VIETNAMESE) styleName = Loc::tr(UiText::VIETNAMESE_2);
    else if (pieceStyle == PieceStyle::SHORT_CODE) styleName = Loc::tr(UiText::SHORT_CODE_2);
    else styleName = Loc::tr(UiText::INTERNATIONAL);

    nameLbl.setString(toUtf8(styleName));
    nameLbl.setCharacterSize(13);
    nameLbl.setStyle(sf::Text::Bold);
    nameLbl.setFillColor(sf::Color(245, 225, 160));
    sf::FloatRect nlb = nameLbl.getLocalBounds();
    nameLbl.setOrigin(std::round(nlb.left + nlb.width / 2.0f), std::round(nlb.top + nlb.height / 2.0f));
    nameLbl.setPosition(std::round(x + w / 2.0f), std::round(y + h - 20.0f));
    win.draw(nameLbl);
}

void GameManager::veBoardThemePreview(sf::RenderWindow& win, float x, float y, float w, float h) {
    sf::Font& fBold = getMenuFont(true, true);
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);

    sf::RectangleShape box(sf::Vector2f(w, h));
    box.setPosition(x, y);
    box.setFillColor(sf::Color(20, 16, 12, 230));
    box.setOutlineThickness(1.2f);
    box.setOutlineColor(sf::Color(115, 85, 45, 160));
    win.draw(box);
    ve4GocLuaChon(win, sf::Vector2f(x, y), sf::Vector2f(w, h), 1.0f, 1.0f);

    float canvasH = h - 24.0f;
    float canvasW = std::round(canvasH * 0.92f);
    float canvasX = std::round(x + (w - canvasW) / 2.0f);
    float canvasY = y + 12.0f;

    sf::Color boardBgCol(220, 185, 135);
    sf::Color borderCol(70, 40, 20);
    sf::Color lineCol(70, 40, 20);
    sf::Color riverCol(70, 40, 20, 220);

    if (boardTheme == BoardTheme::IMPERIAL_JADE) {
        boardBgCol = sf::Color(168, 194, 162);
        borderCol = sf::Color(35, 58, 42);
        lineCol = sf::Color(35, 58, 42);
        riverCol = sf::Color(30, 52, 36, 225);
    } else if (boardTheme == BoardTheme::MIDNIGHT_INK) {
        boardBgCol = sf::Color(34, 40, 52);
        borderCol = sf::Color(150, 118, 62);
        lineCol = sf::Color(125, 150, 182);
        riverCol = sf::Color(208, 178, 116, 225);
    } else if (boardTheme == BoardTheme::WARM_BAMBOO) {
        boardBgCol = sf::Color(210, 175, 125);
        borderCol = sf::Color(68, 38, 18);
        lineCol = sf::Color(68, 38, 18);
        riverCol = sf::Color(68, 38, 18, 220);
    }

    sf::RectangleShape boardSurface(sf::Vector2f(canvasW, canvasH));
    boardSurface.setPosition(canvasX, canvasY);
    boardSurface.setFillColor(boardBgCol);
    boardSurface.setOutlineThickness(1.5f);
    boardSurface.setOutlineColor(borderCol);
    win.draw(boardSurface);

    sf::RectangleShape innerBorder(sf::Vector2f(canvasW - 4.0f, canvasH - 4.0f));
    innerBorder.setPosition(canvasX + 2.0f, canvasY + 2.0f);
    innerBorder.setFillColor(sf::Color::Transparent);
    innerBorder.setOutlineThickness(1.0f);
    innerBorder.setOutlineColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 120));
    win.draw(innerBorder);

    for (float gy = canvasY + 6.0f; gy < canvasY + canvasH - 4.0f; gy += 8.0f) {
        sf::RectangleShape gr(sf::Vector2f(canvasW - 6.0f, 1.0f));
        gr.setPosition(canvasX + 3.0f, std::round(gy));
        gr.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 25));
        win.draw(gr);
    }

    float riverTop = canvasY + canvasH / 2.0f - 7.0f;
    float riverBtm = canvasY + canvasH / 2.0f + 7.0f;
    sf::RectangleShape riverZone(sf::Vector2f(canvasW - 6.0f, riverBtm - riverTop));
    riverZone.setPosition(canvasX + 3.0f, riverTop);
    riverZone.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 20));
    win.draw(riverZone);

    float rowsY[] = {
        canvasY + 3.0f,
        canvasY + (riverTop - canvasY) * 0.5f + 1.5f,
        riverTop,
        riverBtm,
        riverBtm + (canvasY + canvasH - riverBtm) * 0.5f - 1.5f,
        canvasY + canvasH - 3.0f
    };
    for (float ry : rowsY) {
        sf::RectangleShape hl(sf::Vector2f(canvasW - 6.0f, 1.0f));
        hl.setPosition(canvasX + 3.0f, std::round(ry));
        hl.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 170));
        win.draw(hl);
    }

    int numCols = 9;
    float colSpacing = (canvasW - 14.0f) / static_cast<float>(numCols - 1);
    for (int c = 0; c < numCols; ++c) {
        float cx = canvasX + 7.0f + static_cast<float>(c) * colSpacing;
        if (c == 0 || c == numCols - 1) {
            sf::RectangleShape vl(sf::Vector2f(1.0f, canvasH - 6.0f));
            vl.setPosition(cx, canvasY + 3.0f);
            vl.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 180));
            win.draw(vl);
        } else {
            sf::RectangleShape vlTop(sf::Vector2f(1.0f, riverTop - (canvasY + 3.0f)));
            vlTop.setPosition(cx, canvasY + 3.0f);
            vlTop.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 130));
            win.draw(vlTop);

            sf::RectangleShape vlBtm(sf::Vector2f(1.0f, (canvasY + canvasH - 3.0f) - riverBtm));
            vlBtm.setPosition(cx, riverBtm);
            vlBtm.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 130));
            win.draw(vlBtm);
        }
    }

    float pX1 = canvasX + 7.0f + 3.0f * colSpacing;
    float pX2 = canvasX + 7.0f + 5.0f * colSpacing;
    auto drawDiag = [&](sf::Vector2f p1, sf::Vector2f p2) {
        sf::Vector2f diff = p2 - p1;
        float len = std::hypot(diff.x, diff.y);
        if (len > 0.001f) {
            sf::RectangleShape seg(sf::Vector2f(len, 1.0f));
            seg.setPosition(p1);
            seg.setRotation(std::atan2(diff.y, diff.x) * 180.0f / 3.14159265f);
            seg.setFillColor(sf::Color(lineCol.r, lineCol.g, lineCol.b, 110));
            win.draw(seg);
        }
    };
    drawDiag(sf::Vector2f(pX1, rowsY[0]), sf::Vector2f(pX2, rowsY[2]));
    drawDiag(sf::Vector2f(pX2, rowsY[0]), sf::Vector2f(pX1, rowsY[2]));
    drawDiag(sf::Vector2f(pX1, rowsY[3]), sf::Vector2f(pX2, rowsY[5]));
    drawDiag(sf::Vector2f(pX2, rowsY[3]), sf::Vector2f(pX1, rowsY[5]));

    sf::Text riverText;
    riverText.setFont(fBold);
    riverText.setCharacterSize(10);
    riverText.setStyle(sf::Text::Bold);
    riverText.setString(toUtf8(Loc::tr(UiText::CHU_RIVER_HAN_BORDER)));
    riverText.setFillColor(riverCol);
    sf::FloatRect rtb = riverText.getLocalBounds();
    riverText.setOrigin(std::round(rtb.left + rtb.width / 2.0f), std::round(rtb.top + rtb.height / 2.0f));
    riverText.setPosition(std::round(canvasX + canvasW / 2.0f), std::round(canvasY + canvasH / 2.0f - 0.5f));
    win.draw(riverText);

    float dotR = 5.0f;
    sf::CircleShape dotBlack(dotR);
    dotBlack.setOrigin(dotR, dotR);
    dotBlack.setPosition(canvasX + 7.0f + 4.0f * colSpacing, rowsY[0]);
    dotBlack.setFillColor(sf::Color(30, 36, 48));
    dotBlack.setOutlineThickness(1.0f);
    dotBlack.setOutlineColor(sf::Color(190, 215, 240));
    win.draw(dotBlack);

    sf::CircleShape dotRed(dotR);
    dotRed.setOrigin(dotR, dotR);
    dotRed.setPosition(canvasX + 7.0f + 4.0f * colSpacing, rowsY[5]);
    dotRed.setFillColor(sf::Color(175, 25, 20));
    dotRed.setOutlineThickness(1.0f);
    dotRed.setOutlineColor(sf::Color(255, 225, 120));
    win.draw(dotRed);
}

void GameManager::vePlaySetup() {
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(true, true);

    // 1. Fullscreen Dim Backdrop over High-Res Landscape
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 175));

    // 2. Main Oriental Dashboard Frame (960x595 at X=120, Y=75) — NO TOP SCROLL BANNER TITLE!
    // Height hugs the content: the bottom buttons end at y=646, so the frame
    // ends at 670 instead of leaving an empty 80px band under them.
    const float frameX = 120.0f;
    const float frameY = 75.0f;
    const float frameW = 960.0f;
    const float frameH = 595.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(frameX, frameY, frameW, frameH), OrientalPanelStyle::EBONY_WOOD);

    sf::RectangleShape inner(sf::Vector2f(frameW - 16.0f, frameH - 16.0f));
    inner.setPosition(frameX + 8.0f, frameY + 8.0f);
    inner.setFillColor(sf::Color(22, 16, 12, 235));
    inner.setOutlineThickness(1.2f);
    inner.setOutlineColor(sf::Color(140, 102, 50, 160));
    window.draw(inner);

    ve4GocLuaChon(window, sf::Vector2f(frameX + 8.0f, frameY + 8.0f), sf::Vector2f(frameW - 16.0f, frameH - 16.0f), 2.0f, 1.2f);

    auto drawSubCard = [this](sf::FloatRect rect, sf::Color tintCol) {
        FantasyUI::get().drawPanel(window, rect, OrientalPanelStyle::EBONY_WOOD, tintCol);
    };

    // Hero epithet on a flat ink strip along the bottom of a player card
    auto drawHeroEpithet = [&](float cardX, float cardTop, const std::string& text) {
        sf::FloatRect strip(cardX + 16.0f, cardTop + 140.0f, 444.0f - 32.0f, 24.0f);
        TQ::insetSlot(window, strip);
        sf::Text d;
        d.setFont(fBold);
        d.setCharacterSize(12);
        d.setString(toUtf8(text));
        d.setFillColor(TQ::MUTED);
        sf::FloatRect db = d.getLocalBounds();
        d.setOrigin(std::round(db.left + db.width / 2.0f), std::round(db.top + db.height / 2.0f));
        d.setPosition(std::round(strip.left + strip.width / 2.0f), std::round(strip.top + strip.height / 2.0f));
        window.draw(d);
    };

    const float cardY = frameY + 18.0f;  // 93.0f
    const float cardH = 175.0f;
    const float cardW = 444.0f;
    const float card1X = frameX + 22.0f; // 142.0f
    const float card2X = 614.0f;

    if (playSetupMode == 1) {
        // --- 1. Two-Player PvP Setup ---
        // Left Card: Player 1 (Red Side) [142, 93, 444, 175]
        drawSubCard(sf::FloatRect(card1X, cardY, cardW, cardH), sf::Color(255, 220, 220));

        sf::RectangleShape h1(sf::Vector2f(cardW - 16.0f, 28.0f));
        h1.setPosition(card1X + 8.0f, cardY + 8.0f);
        h1.setFillColor(sf::Color(80, 24, 24, 220));
        h1.setOutlineThickness(1.0f);
        h1.setOutlineColor(sf::Color(160, 55, 50, 170));
        window.draw(h1);

        sf::Text t1;
        t1.setFont(fBold);
        t1.setCharacterSize(15);
        t1.setStyle(sf::Text::Bold);
        t1.setString(toUtf8(Loc::tr(UiText::PLAYER_1_2)));
        t1.setFillColor(sf::Color(255, 230, 224));
        sf::FloatRect tb = t1.getLocalBounds();
        t1.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t1.setPosition(card1X + cardW / 2.0f, cardY + 22.0f);
        window.draw(t1);

        // Name
        sf::Text lName1;
        lName1.setFont(fBold);
        lName1.setString(toUtf8(Loc::tr(UiText::NAME)));
        lName1.setCharacterSize(13);
        lName1.setStyle(sf::Text::Bold);
        lName1.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect nb1 = lName1.getLocalBounds();
        lName1.setOrigin(0.0f, std::round(nb1.top + nb1.height / 2.0f));
        lName1.setPosition(card1X + 16.0f, cardY + 65.0f);
        window.draw(lName1);

        inputP1Name->draw(window);

        // Role / Side
        sf::Text lRole1;
        lRole1.setFont(fBold);
        lRole1.setString(toUtf8(Loc::tr(UiText::HERO)));
        lRole1.setCharacterSize(13);
        lRole1.setStyle(sf::Text::Bold);
        lRole1.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect rb1 = lRole1.getLocalBounds();
        lRole1.setOrigin(0.0f, std::round(rb1.top + rb1.height / 2.0f));
        lRole1.setPosition(card1X + 16.0f, cardY + 115.0f);
        window.draw(lRole1);

        // P1 Avatar Portrait (Circular with red/gold rim)
        Mau p1Mau = (pvpFirstPlayer == 1) ? Mau::DO : Mau::DEN;
        veAvatarPortrait(sf::Vector2f(514.0f, cardY + 84.0f), 32.0f, p1CharIndex, p1Mau, false);
        drawHeroEpithet(card1X, cardY, Loc::getCharDesc(p1CharIndex));

        // Right Card: Player 2 (Black Side) [614, 93, 444, 175]
        drawSubCard(sf::FloatRect(card2X, cardY, cardW, cardH), sf::Color(215, 230, 255));

        sf::RectangleShape h2(sf::Vector2f(cardW - 16.0f, 28.0f));
        h2.setPosition(card2X + 8.0f, cardY + 8.0f);
        h2.setFillColor(sf::Color(24, 38, 58, 220));
        h2.setOutlineThickness(1.0f);
        h2.setOutlineColor(sf::Color(55, 90, 145, 170));
        window.draw(h2);

        sf::Text t2;
        t2.setFont(fBold);
        t2.setCharacterSize(15);
        t2.setStyle(sf::Text::Bold);
        t2.setString(toUtf8(Loc::tr(UiText::PLAYER_2_2)));
        t2.setFillColor(sf::Color(215, 235, 255));
        tb = t2.getLocalBounds();
        t2.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t2.setPosition(card2X + cardW / 2.0f, cardY + 22.0f);
        window.draw(t2);

        sf::Text lName2;
        lName2.setFont(fBold);
        lName2.setString(toUtf8(Loc::tr(UiText::NAME)));
        lName2.setCharacterSize(13);
        lName2.setStyle(sf::Text::Bold);
        lName2.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect nb2 = lName2.getLocalBounds();
        lName2.setOrigin(0.0f, std::round(nb2.top + nb2.height / 2.0f));
        lName2.setPosition(card2X + 16.0f, cardY + 65.0f);
        window.draw(lName2);

        inputP2Name->draw(window);

        sf::Text lRole2;
        lRole2.setFont(fBold);
        lRole2.setString(toUtf8(Loc::tr(UiText::HERO)));
        lRole2.setCharacterSize(13);
        lRole2.setStyle(sf::Text::Bold);
        lRole2.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect rb2 = lRole2.getLocalBounds();
        lRole2.setOrigin(0.0f, std::round(rb2.top + rb2.height / 2.0f));
        lRole2.setPosition(card2X + 16.0f, cardY + 115.0f);
        window.draw(lRole2);

        Mau p2Mau = (pvpFirstPlayer == 1) ? Mau::DEN : Mau::DO;
        veAvatarPortrait(sf::Vector2f(986.0f, cardY + 84.0f), 32.0f, p2CharIndex, p2Mau, false);
        drawHeroEpithet(card2X, cardY, Loc::getCharDesc(p2CharIndex));

    } else {
        // --- 2. Player vs AI Setup ---
        // Left Card: Human Player [142, 93, 444, 175]
        drawSubCard(sf::FloatRect(card1X, cardY, cardW, cardH), sf::Color(255, 225, 205));

        sf::RectangleShape h1(sf::Vector2f(cardW - 16.0f, 28.0f));
        h1.setPosition(card1X + 8.0f, cardY + 8.0f);
        h1.setFillColor(sf::Color(80, 24, 24, 220));
        h1.setOutlineThickness(1.0f);
        h1.setOutlineColor(sf::Color(160, 55, 50, 170));
        window.draw(h1);

        sf::Text t1;
        t1.setFont(fBold);
        t1.setCharacterSize(15);
        t1.setStyle(sf::Text::Bold);
        t1.setString(toUtf8(Loc::tr(UiText::HUMAN_PLAYER)));
        t1.setFillColor(sf::Color(255, 230, 224));
        sf::FloatRect tb = t1.getLocalBounds();
        t1.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t1.setPosition(card1X + cardW / 2.0f, cardY + 22.0f);
        window.draw(t1);

        sf::Text lName1;
        lName1.setFont(fBold);
        lName1.setString(toUtf8(Loc::tr(UiText::NAME)));
        lName1.setCharacterSize(13);
        lName1.setStyle(sf::Text::Bold);
        lName1.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect nb1 = lName1.getLocalBounds();
        lName1.setOrigin(0.0f, std::round(nb1.top + nb1.height / 2.0f));
        lName1.setPosition(card1X + 16.0f, cardY + 65.0f);
        window.draw(lName1);

        inputAiPlayerName->draw(window);

        sf::Text lRole1;
        lRole1.setFont(fBold);
        lRole1.setString(toUtf8(Loc::tr(UiText::HERO)));
        lRole1.setCharacterSize(13);
        lRole1.setStyle(sf::Text::Bold);
        lRole1.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect rb1 = lRole1.getLocalBounds();
        lRole1.setOrigin(0.0f, std::round(rb1.top + rb1.height / 2.0f));
        lRole1.setPosition(card1X + 16.0f, cardY + 115.0f);
        window.draw(lRole1);

        Mau humanMau = (aiFirstChoice == 1) ? Mau::DEN : Mau::DO;
        veAvatarPortrait(sf::Vector2f(514.0f, cardY + 84.0f), 32.0f, aiPlayerCharIndex, humanMau, false);
        drawHeroEpithet(card1X, cardY, Loc::getCharDesc(aiPlayerCharIndex));

        // Right Card: AI Opponent [614, 93, 444, 175]
        drawSubCard(sf::FloatRect(card2X, cardY, cardW, cardH), sf::Color(215, 230, 255));

        sf::RectangleShape h2(sf::Vector2f(cardW - 16.0f, 28.0f));
        h2.setPosition(card2X + 8.0f, cardY + 8.0f);
        h2.setFillColor(sf::Color(24, 38, 58, 220));
        h2.setOutlineThickness(1.0f);
        h2.setOutlineColor(sf::Color(55, 90, 145, 170));
        window.draw(h2);

        sf::Text t2;
        t2.setFont(fBold);
        t2.setCharacterSize(15);
        t2.setStyle(sf::Text::Bold);
        t2.setString(toUtf8(Loc::tr(UiText::AI_OPPONENT)));
        t2.setFillColor(sf::Color(215, 235, 255));
        tb = t2.getLocalBounds();
        t2.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        t2.setPosition(card2X + cardW / 2.0f, cardY + 22.0f);
        window.draw(t2);

        sf::Text lDiff;
        lDiff.setFont(fBold);
        lDiff.setString(toUtf8(Loc::tr(UiText::DIFF)));
        lDiff.setCharacterSize(13);
        lDiff.setStyle(sf::Text::Bold);
        lDiff.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect db = lDiff.getLocalBounds();
        lDiff.setOrigin(0.0f, std::round(db.top + db.height / 2.0f));
        lDiff.setPosition(card2X + 16.0f, cardY + 65.0f);
        window.draw(lDiff);

        sf::Text lFirst;
        lFirst.setFont(fBold);
        lFirst.setString(toUtf8(Loc::tr(UiText::SIDE)));
        lFirst.setCharacterSize(13);
        lFirst.setStyle(sf::Text::Bold);
        lFirst.setFillColor(sf::Color(255, 235, 165));
        sf::FloatRect fb = lFirst.getLocalBounds();
        lFirst.setOrigin(0.0f, std::round(fb.top + fb.height / 2.0f));
        lFirst.setPosition(card2X + 16.0f, cardY + 115.0f);
        window.draw(lFirst);

        Mau aiMau = (aiFirstChoice == 1) ? Mau::DO : Mau::DEN;
        veAvatarPortrait(sf::Vector2f(986.0f, cardY + 84.0f), 32.0f, layNhanVatAI(), aiMau, false);
        drawHeroEpithet(card2X, cardY, Loc::getCharName(layNhanVatAI()) + " — " + Loc::getCharDesc(layNhanVatAI()));
    }

    // --- 3. Match Options Panel: "TÙY CHỌN TRẬN ĐẤU" (916x300 at 142, 284) ---
    const float secX = 142.0f;
    const float secY = 284.0f;
    const float secW = 916.0f;
    const float secH = 300.0f;

    FantasyUI::get().drawPanel(window, sf::FloatRect(secX, secY, secW, secH), OrientalPanelStyle::EBONY_WOOD);
    sf::RectangleShape secInset(sf::Vector2f(secW - 8.0f, secH - 8.0f));
    secInset.setPosition(secX + 4.0f, secY + 4.0f);
    secInset.setFillColor(sf::Color(22, 16, 12, 230));
    secInset.setOutlineThickness(1.0f);
    secInset.setOutlineColor(sf::Color(135, 95, 45, 140));
    window.draw(secInset);
    ve4GocLuaChon(window, sf::Vector2f(secX + 4.0f, secY + 4.0f), sf::Vector2f(secW - 8.0f, secH - 8.0f), 1.0f, 1.0f);

    // Section Header Title
    sf::Text rTitle;
    rTitle.setFont(fBold);
    rTitle.setCharacterSize(15);
    rTitle.setStyle(sf::Text::Bold);
    rTitle.setString(toUtf8(Loc::tr(UiText::MATCH_SETTINGS)));
    rTitle.setFillColor(sf::Color(255, 225, 120));
    rTitle.setPosition(secX + 16.0f, secY + 12.0f);
    window.draw(rTitle);

    // Left side: Vertical stack for Timer & Rules (no hourglass / rules boxes)
    const float leftOptX = 172.0f;
    // Right side: Board Theme & Piece Style preview columns
    const float colW = 262.0f;
    const float col3X = 486.0f;
    const float col4X = 768.0f;
    const float colHeaderY = secY + 38.0f;

    auto drawHeaderAt = [&](float cx, float cy, const std::string& title) {
        sf::Text th;
        th.setFont(fBold);
        th.setCharacterSize(13);
        th.setStyle(sf::Text::Bold);
        th.setString(toUtf8(title));
        th.setFillColor(sf::Color(245, 230, 185));
        th.setPosition(cx, cy);
        window.draw(th);
    };

    drawHeaderAt(leftOptX + 2.0f, 344.0f, Loc::tr(UiText::TIME_PER_SIDE));
    drawHeaderAt(leftOptX + 2.0f, 444.0f, Loc::tr(UiText::MATCH_RULES));
    drawHeaderAt(col3X + 6.0f, colHeaderY, Loc::tr(UiText::BOARD_THEME));
    drawHeaderAt(col4X + 6.0f, colHeaderY, Loc::tr(UiText::PIECE_STYLE));

    const float boxY = secY + 104.0f; // 388.0f
    const float boxH = 180.0f;

    // --- Board Theme Preview ---
    veBoardThemePreview(window, col3X, boxY, colW, boxH);

    // --- Piece Style Preview ---
    vePieceStylePreview(window, col4X, boxY, colW, boxH);

    // 4. Interactive Action Buttons
    for (auto& btn : playSetupButtons) {
        btn->draw(window);
    }

    // 5. Minimalist Footer Prompt
    sf::Text footer;
    footer.setFont(fBold);
    footer.setString(toUtf8(Loc::tr(UiText::ENTER_SPACE_CONTINUE_ESC_BACK_TO_MENU)));
    footer.setCharacterSize(13);
    footer.setStyle(sf::Text::Bold);
    footer.setFillColor(sf::Color(210, 185, 135, 200));
    sf::FloatRect fb = footer.getLocalBounds();
    footer.setOrigin(std::round(fb.left + fb.width / 2.0f), std::round(fb.top + fb.height / 2.0f));
    footer.setPosition(600.0f, 694.0f);
    window.draw(footer);
}

void GameManager::xuLyClickPlaySetup(const sf::Vector2i& viTri) {
    if (playSetupMode == 0) {
        inputAiPlayerName->handleClick(viTri);
    } else if (playSetupMode == 1) {
        inputP1Name->handleClick(viTri);
        inputP2Name->handleClick(viTri);
    }

    // Direct click on avatars to cycle character
    float r = 36.0f;
    float p1AvaX = 514.0f;
    float p1AvaY = 177.0f;
    float d1 = std::hypot(static_cast<float>(viTri.x) - p1AvaX, static_cast<float>(viTri.y) - p1AvaY);
    if (d1 <= r) {
        soundManager.play(SoundType::CLICK);
        if (playSetupMode == 1) {
            p1CharIndex = (p1CharIndex + 1) % Loc::getCharCount();
        } else {
            aiPlayerCharIndex = (aiPlayerCharIndex + 1) % Loc::getCharCount();
        }
        khoiTaoPlaySetupButtons();
        return;
    }

    if (playSetupMode == 1) {
        float p2AvaX = 986.0f;
        float p2AvaY = 177.0f;
        float d2 = std::hypot(static_cast<float>(viTri.x) - p2AvaX, static_cast<float>(viTri.y) - p2AvaY);
        if (d2 <= r) {
            soundManager.play(SoundType::CLICK);
            p2CharIndex = (p2CharIndex + 1) % Loc::getCharCount();
            khoiTaoPlaySetupButtons();
            return;
        }
    }

    for (size_t i = 0; i < playSetupButtons.size(); ++i) {
        if (playSetupButtons[i]->contains(viTri)) {
            playSetupButtons[i]->handleClick(viTri);
            break;
        }
    }
}


void GameManager::veLoadMenu() {
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 185));
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    auto& am = AssetManager::get();

    // 0. Header Title
    sf::Text headerTitle;
    headerTitle.setFont(fontBold);
    headerTitle.setCharacterSize(30);
    headerTitle.setStyle(sf::Text::Bold);
    headerTitle.setString(toUtf8(laCheDoLuu
        ? (tiengViet ? "CHỌN Ô ĐỂ LƯU VÁN ĐẤU" : "SELECT SLOT TO SAVE GAME")
        : Loc::get(LocKey::LOAD_TITLE)));
    headerTitle.setFillColor(sf::Color(250, 222, 140));
    sf::FloatRect htb = headerTitle.getLocalBounds();
    headerTitle.setOrigin(std::round(htb.left + htb.width / 2.0f), std::round(htb.top + htb.height / 2.0f));
    headerTitle.setPosition(600.0f, 62.0f);
    window.draw(headerTitle);

    // 1. Center Modal Panel (510px height, centered vertically at Y = 105)
    FantasyUI::get().drawPanel(window, sf::FloatRect(126.0f, 105.0f, 948.0f, 510.0f), OrientalPanelStyle::EBONY_WOOD);

    for (int i = 0; i < 3; ++i) {
        float sy = 125.0f + i * 154.0f;
        sf::FloatRect cardRect(150.0f, sy, 900.0f, 138.0f);
        bool isSel = (selectedSlot == i);

        FantasyUI::get().drawPanel(window, cardRect,
            isSel ? OrientalPanelStyle::PARCHMENT_SCROLL : OrientalPanelStyle::EBONY_WOOD);
        if (isSel) {
            ve4GocLuaChon(window, sf::Vector2f(150.0f, sy), sf::Vector2f(900.0f, 138.0f), 2.0f, 2.0f);
        }

        // Slot Number Badge
        sf::Text slotHeader;
        slotHeader.setFont(fontBold);
        slotHeader.setCharacterSize(20);
        slotHeader.setStyle(sf::Text::Bold);
        slotHeader.setString(toUtf8(Loc::get(LocKey::SLOT_LABEL) + std::to_string(i + 1)));
        slotHeader.setFillColor(isSel ? sf::Color(165, 25, 20) : sf::Color(245, 215, 120));
        slotHeader.setPosition(180.0f, sy + 16.0f);
        window.draw(slotHeader);

        const SaveSlotInfo& info = slotInfos[i];
        if (info.tonTai) {
            // Mode Badge
            bool isPvp = (info.tenCheDo.find("Hai") != std::string::npos || info.tenCheDo.find("Two") != std::string::npos || info.tenCheDo.find("PvP") != std::string::npos);
            sf::RectangleShape modeBadge(sf::Vector2f(180.0f, 26.0f));
            modeBadge.setPosition(330.0f, sy + 16.0f);
            modeBadge.setFillColor(isPvp ? sf::Color(115, 28, 22, 230) : sf::Color(22, 45, 80, 230));
            modeBadge.setOutlineThickness(1.0f);
            modeBadge.setOutlineColor(isSel ? sf::Color(165, 30, 25) : sf::Color(215, 175, 75));
            window.draw(modeBadge);

            sf::Text modeTxt;
            modeTxt.setFont(fontBold);
            modeTxt.setCharacterSize(12);
            modeTxt.setStyle(sf::Text::Bold);
            modeTxt.setString(toUtf8(info.tenCheDo));
            modeTxt.setFillColor(sf::Color(255, 245, 210));
            sf::FloatRect mb = modeTxt.getLocalBounds();
            modeTxt.setOrigin(std::round(mb.left + mb.width / 2.0f), std::round(mb.top + mb.height / 2.0f));
            modeTxt.setPosition(330.0f + 90.0f, sy + 16.0f + 13.0f);
            window.draw(modeTxt);

            // Date / Time Info
            sf::Text detDate;
            detDate.setFont(fontBold);
            detDate.setCharacterSize(14);
            detDate.setStyle(sf::Text::Bold);
            detDate.setString(toUtf8((Loc::tr(UiText::SAVED_ON)) + info.thoiGian));
            detDate.setFillColor(isSel ? sf::Color(80, 45, 25) : sf::Color(220, 195, 150));
            detDate.setPosition(535.0f, sy + 20.0f);
            window.draw(detDate);

            // Player Matchup Details
            sf::CircleShape redDot(6.0f);
            redDot.setFillColor(sf::Color(215, 45, 35));
            redDot.setOutlineThickness(1.0f);
            redDot.setOutlineColor(sf::Color(255, 220, 120));
            redDot.setPosition(180.0f, sy + 58.0f);
            window.draw(redDot);

            sf::Text rName;
            rName.setFont(fontBold);
            rName.setCharacterSize(15);
            rName.setStyle(sf::Text::Bold);
            rName.setString(toUtf8((Loc::tr(UiText::RED_4)) + info.tenDo));
            rName.setFillColor(isSel ? sf::Color(135, 25, 20) : sf::Color(255, 225, 135));
            rName.setPosition(200.0f, sy + 52.0f);
            window.draw(rName);

            sf::CircleShape blackDot(6.0f);
            blackDot.setFillColor(sf::Color(35, 65, 115));
            blackDot.setOutlineThickness(1.0f);
            blackDot.setOutlineColor(sf::Color(255, 220, 120));
            blackDot.setPosition(400.0f, sy + 58.0f);
            window.draw(blackDot);

            sf::Text bName;
            bName.setFont(fontBold);
            bName.setCharacterSize(15);
            bName.setStyle(sf::Text::Bold);
            bName.setString(toUtf8((Loc::tr(UiText::BLACK_4)) + info.tenDen));
            bName.setFillColor(isSel ? sf::Color(25, 45, 80) : sf::Color(200, 225, 255));
            bName.setPosition(420.0f, sy + 52.0f);
            window.draw(bName);

            // Move count
            sf::Text detStats;
            detStats.setFont(fontBold);
            detStats.setCharacterSize(14);
            detStats.setStyle(sf::Text::Bold);
            std::string statsStr = (Loc::tr(UiText::TOTAL_MOVES_2)) + std::to_string(info.soNuoc) + (Loc::tr(UiText::MOVES_2));
            detStats.setString(toUtf8(statsStr));
            detStats.setFillColor(isSel ? sf::Color(90, 55, 30) : sf::Color(235, 210, 165));
            detStats.setPosition(180.0f, sy + 92.0f);
            window.draw(detStats);

            // Turn Indicator Plaque
            bool isRedTurn = (info.luot == Mau::DO);
            sf::RectangleShape turnBadge(sf::Vector2f(210.0f, 32.0f));
            turnBadge.setPosition(710.0f, sy + 52.0f);
            turnBadge.setFillColor(isRedTurn ? sf::Color(130, 28, 22, 240) : sf::Color(28, 52, 95, 240));
            turnBadge.setOutlineThickness(1.5f);
            turnBadge.setOutlineColor(sf::Color(255, 215, 95));
            window.draw(turnBadge);
            ve4GocLuaChon(window, sf::Vector2f(710.0f, sy + 52.0f), sf::Vector2f(210.0f, 32.0f), 1.0f, 1.0f);

            sf::Text turnTxt;
            turnTxt.setFont(fontBold);
            turnTxt.setCharacterSize(13);
            turnTxt.setStyle(sf::Text::Bold);
            std::string turnLabel = isRedTurn ? (Loc::tr(UiText::CURRENT_RED_SIDE))
                                              : (Loc::tr(UiText::CURRENT_BLACK_SIDE));
            turnTxt.setString(toUtf8(turnLabel));
            turnTxt.setFillColor(sf::Color(255, 245, 205));
            sf::FloatRect tb = turnTxt.getLocalBounds();
            turnTxt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
            turnTxt.setPosition(710.0f + 105.0f, sy + 52.0f + 16.0f);
            window.draw(turnTxt);
        } else {
            sf::Text emp;
            emp.setFont(fontBold);
            emp.setCharacterSize(16);
            emp.setStyle(sf::Text::Bold);
            emp.setString(toUtf8(Loc::tr(UiText::EMPTY_SAVE_SLOT_NO_SAVED_GAME_DATA)));
            emp.setFillColor(isSel ? sf::Color(125, 80, 45) : sf::Color(170, 145, 115));
            emp.setPosition(180.0f, sy + 64.0f);
            window.draw(emp);
        }
    }

    menuLoad.draw(window);
}

void GameManager::veSettingsMenu() {
    namespace SL = SettingsLayout;
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fTitle = tiengViet ? fontVnBold : fontEnBold;
    sf::Font& f = getMenuFont(true, false);
    sf::Font& fBold = getMenuFont(true, true);

    // Chữ một dòng (màu phẳng + bóng khối 1px). align: 0 trái, 1 giữa, 2 phải.
    auto drawLabel = [&](const std::string& s, sf::Font& fo, unsigned int size, sf::Color col,
                         float x, float cy, int align) {
        sf::Text tx;
        tx.setFont(fo);
        tx.setString(toUtf8(s));
        tx.setCharacterSize(size);
        tx.setStyle(sf::Text::Bold);
        sf::FloatRect b = tx.getLocalBounds();
        float ox = (align == 0) ? b.left : (align == 1 ? b.left + b.width / 2.0f : b.left + b.width);
        tx.setOrigin(std::round(ox), std::round(b.top + b.height / 2.0f));
        tx.setPosition(std::round(x) + 1.0f, std::round(cy) + 1.0f);
        tx.setFillColor(sf::Color(0, 0, 0, 160));
        window.draw(tx);
        tx.setPosition(std::round(x), std::round(cy));
        tx.setFillColor(col);
        window.draw(tx);
    };

    // Thẻ cài đặt: ô chìm sơn mài + góc hoa văn đồng (màu phẳng).
    auto drawCard = [&](sf::FloatRect r, bool active) {
        TQ::fillRect(window, r.left + 2, r.top + 3, r.width, r.height, TQ::SHADOW);
        TQ::fillRect(window, r.left, r.top, r.width, r.height, active ? TQ::INK_RAISED : TQ::INK_DEEP);
        TQ::strokeRect(window, r.left, r.top, r.width, r.height, active ? 2.0f : 1.0f,
                       active ? TQ::GOLD : TQ::BRONZE_DIM);
        TQ::fretCorners(window, r.left + 3, r.top + 3, r.width - 6, r.height - 6, 4.0f,
                        active ? TQ::GOLD : TQ::BRONZE_DIM);
    };

    // 1. Nền mờ phẳng
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 190));

    float t = settingsSlideProgress * settingsSlideProgress * (3.0f - 2.0f * settingsSlideProgress);

    // 2. Cột danh mục (giữa màn hình -> trượt sang trái): bố cục menu tạm dừng,
    //    cờ hiệu đỏ son 設定 bên trái, cột mục bên phải, mỗi mục có ấn triện chữ Hán.
    const SL::LeftGeo g = SL::leftGeo(t);
    float panelX = g.px, panelY = g.py, panelW = g.pw, panelH = g.ph;
    TQ::lacquerPanel(window, sf::FloatRect(panelX, panelY, panelW, panelH));

    static const wchar_t* kTabSeal[4] = { L"音", L"弈", L"語", L"鍵" };
    const int activeIdx = static_cast<int>(activeSettingsTab);
    auto tabName = [&](int i) -> std::string {
        if (i == 0) return Loc::tr(UiText::SOUND);
        if (i == 1) return Loc::tr(UiText::GAMEPLAY);
        if (i == 2) return Loc::tr(UiText::LANGUAGE);
        return Loc::tr(UiText::CONTROLS);
    };
    // Chữ thu nhỏ cho vừa bề rộng
    auto fitLabel = [&](const std::string& s, sf::Font& fo, unsigned size, sf::Color col,
                        float x, float cy, int align, float maxW) {
        sf::Text probe;
        probe.setFont(fo);
        probe.setStyle(sf::Text::Bold);
        probe.setString(toUtf8(s));
        probe.setCharacterSize(size);
        while (probe.getLocalBounds().width > maxW && size > 10) probe.setCharacterSize(--size);
        drawLabel(s, fo, size, col, x, cy, align);
    };

    // Cờ hiệu
    {
        const sf::FloatRect flag(g.fx, g.fy, g.fw, g.fh);
        const unsigned gs = static_cast<unsigned>(std::round(lerpVal(50.0f, 40.0f, t)));
        float below = veCoHieuDoc(flag, L"設", L"定", "THIẾT", "LẬP", gs);
        const float fcx = flag.left + flag.width / 2.0f;
        fitLabel(Loc::tr(UiText::SETTINGS_2), fTitle, 13, TQ::IVORY, fcx, below + 20.0f, 1, flag.width - 14.0f);
        if (t >= 0.5f) {
            // Ấn tròn chữ Hán của mục đang mở
            const float sealY = below + 66.0f;
            sf::CircleShape disc(20.0f);
            disc.setOrigin(20.0f, 20.0f);
            disc.setPosition(fcx, sealY);
            disc.setFillColor(TQ::SILK);
            disc.setOutlineThickness(2.0f);
            disc.setOutlineColor(TQ::GOLD);
            window.draw(disc);
            if (!fontHan.getInfo().family.empty()) {
                sf::Text hg;
                hg.setFont(fontHan);
                hg.setCharacterSize(24);
                hg.setString(sf::String(kTabSeal[std::clamp(activeIdx, 0, 3)]));
                sf::FloatRect hb = hg.getLocalBounds();
                hg.setOrigin(std::round(hb.left + hb.width / 2.0f), std::round(hb.top + hb.height / 2.0f));
                hg.setPosition(std::round(fcx), std::round(sealY - 1.0f));
                hg.setFillColor(TQ::CINNABAR);
                window.draw(hg);
            }
            fitLabel(tabName(std::clamp(activeIdx, 0, 3)), fBold, 11, TQ::withAlpha(TQ::SILK, 220),
                     fcx, sealY + 36.0f, 1, flag.width - 14.0f);
        }
    }

    // Tiêu đề cột
    if (t < 0.5f) {
        drawLabel(Loc::tr(UiText::SELECT_CATEGORY), fTitle, 21, TQ::GOLD, g.colX, panelY + 42.0f, 0);
        drawLabel(Loc::tr(UiText::THE_STRATEGIST_ADJUSTS_THE_CAMP),
                  fBold, 13, TQ::MUTED, g.colX, panelY + 70.0f, 0);
        TQ::fillRect(window, g.colX, panelY + 86.0f, g.colW, 1.0f, TQ::BRONZE_DIM);
        TQ::fillRect(window, g.colX, panelY + 85.0f, 48.0f, 3.0f, TQ::BRONZE);
    } else {
        drawLabel(Loc::tr(UiText::CATEGORIES), fTitle, 16, TQ::GOLD, g.colX + g.colW / 2.0f, panelY + 34.0f, 1);
        TQ::fillRect(window, g.colX, panelY + 52.0f, g.colW, 1.0f, TQ::BRONZE_DIM);
        TQ::fillRect(window, g.colX + g.colW / 2.0f - 24.0f, panelY + 51.0f, 48.0f, 3.0f, TQ::BRONZE);
    }

    for (size_t i = 0; i < settingsTabButtons.size() && i < 4; ++i) {
        bool isActive = (activeIdx == static_cast<int>(i));
        sf::Vector2f pos = settingsTabButtons[i]->getPosition();
        sf::Vector2f sz = settingsTabButtons[i]->getSize();
        bool isHovered = settingsTabButtons[i]->isHovered();
        sf::FloatRect r(pos.x, pos.y, sz.x, sz.y);
        std::string catName = tabName(static_cast<int>(i));
        sf::Color txt;
        bool hot;

        if (t < 0.5f) {
            // Popup giữa màn hình: nút lệnh đỏ son phẳng
            TQ::flatButton(window, r, TQ::ButtonKind::PRIMARY, isHovered, true);
            txt = TQ::buttonColors(TQ::ButtonKind::PRIMARY, isHovered, true).text;
            hot = isHovered;
        } else {
            // Mục đang mở = đỏ son + viền vàng, còn lại = sơn mài + viền đồng mờ
            sf::Color fill = isActive ? TQ::CINNABAR : (isHovered ? TQ::INK_RAISED : TQ::INK);
            sf::Color border = isActive ? TQ::GOLD : (isHovered ? TQ::BRONZE : TQ::BRONZE_DIM);
            TQ::fillRect(window, r.left + 2, r.top + 3, r.width, r.height, TQ::SHADOW);
            TQ::fillRect(window, r.left, r.top, r.width, r.height, fill);
            TQ::strokeRect(window, r.left, r.top, r.width, r.height, isActive ? 2.0f : 1.0f, border);
            if (isActive)
                TQ::fretCorners(window, r.left + 3, r.top + 3, r.width - 6, r.height - 6, 4.0f, TQ::GOLD);
            txt = isActive ? sf::Color(255, 244, 214) : (isHovered ? TQ::GOLD : TQ::MUTED);
            hot = isActive || isHovered;
        }

        // Ấn triện chữ Hán bên trái + tên mục căn giữa phần còn lại
        const float q = sz.y - lerpVal(16.0f, 20.0f, t);
        const float qy = pos.y + (sz.y - q) / 2.0f;
        veAnTrienHan(sf::FloatRect(pos.x + 9.0f, qy, q, q), kTabSeal[i],
                     static_cast<unsigned>(q * 0.62f), TQ::GOLD, hot);
        const float textL = pos.x + 9.0f + q + 10.0f;
        const float textW = pos.x + sz.x - 10.0f - textL;
        fitLabel(catName, fTitle, t < 0.5f ? 19 : 14, txt, textL + textW / 2.0f, pos.y + sz.y / 2.0f, 1, textW);
    }

    if (t < 0.3f && settingsCloseBtn) {
        settingsCloseBtn->draw(window);
        drawLabel(Loc::tr(UiText::ESC_CLOSE_BACK_KEYS_1_4_OR_CLICK_SELECT),
                  f, 12, TQ::MUTED, panelX + panelW / 2.0f, panelY + panelH + 20.0f, 1);
    }
    if (t > 0.7f && settingsCollapseBtn) settingsCollapseBtn->draw(window);

    // 3. Bảng tùy chỉnh bên phải
    if (t <= 0.05f) return;

    float rightPanelX = lerpVal(1220.0f, 380.0f, t);
    float rightPanelY = 85.0f;
    float rightW = 710.0f;
    float rightH = 635.0f;
    float offX = rightPanelX - 380.0f;
    float cx = SL::CX + offX;

    TQ::lacquerPanel(window, sf::FloatRect(rightPanelX, rightPanelY, rightW, rightH));

    // Dải tiêu đề
    std::string headText;
    if (activeSettingsTab == SettingsTab::SOUND) headText = Loc::tr(UiText::AUDIO);
    else if (activeSettingsTab == SettingsTab::GAMEPLAY) headText = Loc::tr(UiText::GAMEPLAY_DISPLAY);
    else if (activeSettingsTab == SettingsTab::LANGUAGE) headText = Loc::tr(UiText::LANGUAGE_2);
    else headText = Loc::tr(UiText::KEYBOARD_CONTROLS);
    TQ::bannerStrip(window, sf::FloatRect(cx, 103.0f, SL::CW, 40.0f), TQ::CINNABAR_LO);
    drawLabel(headText, fTitle, 18, TQ::GOLD, rightPanelX + rightW / 2.0f, 123.0f, 1);

    if (activeSettingsTab == SettingsTab::SOUND) {
        Slider* sliders[3] = { sliderMaster.get(), sliderSfx.get(), sliderBgm.get() };
        const UiText labels[3] = { UiText::AUDIO_MASTER_VOLUME, UiText::AUDIO_SFX_VOLUME, UiText::AUDIO_BGM_VOLUME };
        bool chanOn[3] = { true, soundManager.getSfxBat(), soundManager.getBgmBat() };
        for (int i = 0; i < 3; ++i) {
            float cy = SL::audioCardY(i);
            drawCard(sf::FloatRect(cx, cy, SL::CW, SL::AUDIO_H), false);
            drawLabel(Loc::tr(labels[i]), fBold, 15,
                      chanOn[i] ? TQ::IVORY : TQ::MUTED, cx + 20.0f, cy + 22.0f, 0);
            int pct = sliders[i] ? static_cast<int>(std::round(sliders[i]->getValue())) : 0;
            std::string pctStr = std::to_string(pct) + "%";
            drawLabel(pctStr, fBold, 15, chanOn[i] ? TQ::GOLD : TQ::MUTED,
                      cx + SL::CW - 20.0f, cy + 22.0f, 2);
            if (sliders[i]) { sliders[i]->setDimmed(!chanOn[i]); sliders[i]->draw(window); }
        }
        for (auto& btn : settingsAudioButtons) btn->draw(window);

        // Thẻ nghe thử
        float sy = SL::SB_Y;
        drawCard(sf::FloatRect(cx, sy, SL::CW, SL::SB_H), false);
        drawLabel(Loc::tr(UiText::SOUND_TEST), fBold, 15, TQ::IVORY, cx + 20.0f, sy + 24.0f, 0);
        for (auto& btn : soundboardButtons) btn->draw(window);

    } else if (activeSettingsTab == SettingsTab::GAMEPLAY) {
        drawLabel(Loc::tr(UiText::RULES_AI), fBold, 14, TQ::GOLD,
                  SL::gpColX(0) + offX, SL::GP_HEAD_Y, 0);
        drawLabel(Loc::tr(UiText::DISPLAY_INTERFACE), fBold, 14, TQ::GOLD,
                  SL::gpColX(1) + offX, SL::GP_HEAD_Y, 0);

        // Thứ tự ô: cột 1 = [0] AI, [1] báo chiếu, [2] gợi ý; cột 2 = [4] tọa độ, [3] nước vừa đi, [5] hiển thị
        const int order[6] = { 0, 1, 2, 4, 3, 5 };
        const UiText names[6] = { UiText::GP_AI_PACING, UiText::GP_CHECK_ALARM, UiText::GP_MOVE_HINTS,
                                  UiText::GP_LAST_MOVE, UiText::GP_COORDINATES, UiText::GP_DISPLAY_MODE };
        for (int slot = 0; slot < 6; ++slot) {
            int idx = order[slot];
            float x = SL::gpColX(slot / 3) + offX;
            float y = SL::gpRowY(slot % 3);
            drawCard(sf::FloatRect(x, y, SL::GP_COL_W, SL::GP_H), false);
            drawLabel(Loc::tr(names[idx]), fBold, 14, TQ::IVORY,
                      x + 18.0f, y + SL::GP_H / 2.0f, 0);
        }
        for (auto& btn : settingsGameplayButtons) btn->draw(window);

        // Thẻ hướng dẫn (tự xuống dòng)
        float gx = cx, gy = SL::GP_GUIDE_Y, gw = SL::CW, gh = SL::GP_GUIDE_H;
        drawCard(sf::FloatRect(gx, gy, gw, gh), false);
        drawLabel(Loc::tr(UiText::GUIDE), fBold, 14, TQ::GOLD, gx + 20.0f, gy + 22.0f, 0);
        TQ::fillRect(window, gx + 20.0f, gy + 38.0f, gw - 40.0f, 1.0f, TQ::BRONZE_DIM);

        const std::vector<std::string> gpBullets = {
            Loc::tr(UiText::GP_GUIDE_DISPLAY), Loc::tr(UiText::GP_GUIDE_ASSISTS), Loc::tr(UiText::GP_GUIDE_AI)
        };
        const float maxTextW = gw - 40.0f;
        const unsigned int descCharSize = 13;
        std::string fullDesc;
        for (const auto& bullet : gpBullets) {
            std::istringstream iss(bullet);
            std::string word, curLine, wrapped;
            while (iss >> word) {
                std::string test = curLine.empty() ? word : (curLine + " " + word);
                sf::Text probe;
                probe.setFont(fBold);
                probe.setCharacterSize(descCharSize);
                probe.setStyle(sf::Text::Bold);
                probe.setString(toUtf8(test));
                if (probe.getLocalBounds().width > maxTextW && !curLine.empty()) {
                    if (!wrapped.empty()) wrapped += "\n";
                    wrapped += curLine;
                    curLine = "  " + word;
                } else {
                    curLine = test;
                }
            }
            if (!curLine.empty()) { if (!wrapped.empty()) wrapped += "\n"; wrapped += curLine; }
            if (!fullDesc.empty()) fullDesc += "\n";
            fullDesc += wrapped;
        }
        sf::Text guide;
        guide.setFont(fBold);
        guide.setString(toUtf8(fullDesc));
        guide.setCharacterSize(descCharSize);
        guide.setStyle(sf::Text::Bold);
        guide.setLineSpacing(1.4f);
        guide.setFillColor(TQ::IVORY);
        guide.setPosition(gx + 20.0f, gy + 50.0f);
        window.draw(guide);

    } else if (activeSettingsTab == SettingsTab::LANGUAGE) {
        struct LangCard { bool current; const char* title; const char* sub; sf::Color band; };
        LangCard cards[2] = {
            { tiengViet,  "TIẾNG VIỆT", "Vietnamese", TQ::CINNABAR },
            { !tiengViet, "ENGLISH",    "Tiếng Anh",  TQ::INDIGO }
        };
        for (int i = 0; i < 2; ++i) {
            float x = SL::gpColX(i) + offX;
            float y = SL::LANG_Y;
            bool hov = (settingsLanguageButtons.size() > static_cast<size_t>(i)) && settingsLanguageButtons[i]->isHovered();
            drawCard(sf::FloatRect(x, y, SL::GP_COL_W, SL::LANG_H), cards[i].current || hov);

            TQ::bannerStrip(window, sf::FloatRect(x + 16.0f, y + 18.0f, SL::GP_COL_W - 32.0f, 44.0f),
                            cards[i].band, cards[i].current);
            drawLabel(cards[i].title, fBold, 19, sf::Color(255, 244, 214), x + SL::GP_COL_W / 2.0f, y + 40.0f, 1);
            drawLabel(cards[i].sub, fBold, 13, TQ::MUTED, x + SL::GP_COL_W / 2.0f, y + 80.0f, 1);

            sf::FloatRect badge(x + 40.0f, y + SL::LANG_H - 52.0f, SL::GP_COL_W - 80.0f, 34.0f);
            TQ::fillRect(window, badge.left, badge.top, badge.width, badge.height,
                         cards[i].current ? TQ::CINNABAR_LO : TQ::INK);
            TQ::strokeRect(window, badge.left, badge.top, badge.width, badge.height, 1.0f,
                           cards[i].current ? TQ::GOLD : TQ::BRONZE_DIM);
            std::string status = cards[i].current ? (Loc::tr(UiText::IN_USE))
                                                  : (Loc::tr(UiText::CLICK_TO_SELECT));
            drawLabel(status, fBold, 14, cards[i].current ? TQ::GOLD : TQ::MUTED,
                      badge.left + badge.width / 2.0f, badge.top + badge.height / 2.0f, 1);
        }
        drawLabel(Loc::tr(UiText::CLICK_A_CARD_TO_SWITCH_THE_INTERFACE),
                  fBold, 14, TQ::MUTED, rightPanelX + rightW / 2.0f, SL::LANG_Y + SL::LANG_H + 34.0f, 1);

    } else if (activeSettingsTab == SettingsTab::CONTROLS) {
        // Thẻ bộ phím sẵn có
        drawCard(sf::FloatRect(cx, SL::CT_PRE_Y, SL::CW, SL::CT_PRE_H), false);
        drawLabel(Loc::tr(UiText::QUICK_PRESETS), fBold, 15, TQ::IVORY,
                  cx + 20.0f, SL::CT_PRE_Y + SL::CT_PRE_H / 2.0f, 0);

        // Thẻ tùy biến phím
        drawCard(sf::FloatRect(cx, SL::CT_KEY_Y, SL::CW, SL::CT_KEY_H), false);
        drawLabel(Loc::tr(UiText::KEY_BINDINGS), fBold, 15, TQ::IVORY,
                  cx + 20.0f, SL::CT_KEY_Y + 22.0f, 0);
        drawLabel(Loc::tr(UiText::CLICK_A_SLOT_TO_REBIND), fBold, 13, TQ::MUTED,
                  cx + SL::CW - 20.0f, SL::CT_KEY_Y + 22.0f, 2);

        for (auto& btn : settingsControlButtons) btn->draw(window);

        sf::FloatRect info(cx, SL::CT_INFO_Y, SL::CW, SL::CT_INFO_H);
        if (rebindingAction != KeyAction::COUNT) {
            TQ::fillRect(window, info.left + 2, info.top + 3, info.width, info.height, TQ::SHADOW);
            TQ::fillRect(window, info.left, info.top, info.width, info.height, TQ::CINNABAR);
            TQ::strokeRect(window, info.left, info.top, info.width, info.height, 2.0f, TQ::GOLD);
            TQ::fretCorners(window, info.left + 3, info.top + 3, info.width - 6, info.height - 6, 4.0f, TQ::GOLD);
            drawLabel(Loc::tr(UiText::PRESS_A_NEW_KEY), fTitle, 18,
                      sf::Color(255, 244, 214), info.left + info.width / 2.0f, info.top + 34.0f, 1);
            drawLabel(Loc::tr(UiText::PRESS_ESC_TO_CANCEL), fBold, 13, TQ::GOLD,
                      info.left + info.width / 2.0f, info.top + 64.0f, 1);
        } else {
            drawCard(info, false);
            drawLabel(Loc::tr(UiText::MOUSE_SHORTCUTS), fBold, 14, TQ::GOLD,
                      info.left + 20.0f, info.top + 20.0f, 0);
            TQ::fillRect(window, info.left + 20.0f, info.top + 34.0f, info.width - 40.0f, 1.0f, TQ::BRONZE_DIM);
            drawLabel(Loc::tr(UiText::LEFT_CLICK_SELECT_PIECE_AND_TARGET),
                      fBold, 13, TQ::IVORY, info.left + 20.0f, info.top + 52.0f, 0);
            drawLabel(Loc::tr(UiText::U_UNDO_ESC_DESELECT_PAUSE_Q_QUICK_QUIT),
                      fBold, 13, TQ::IVORY, info.left + 20.0f, info.top + 74.0f, 0);
        }
    }

    // Đường kẻ + hai nút cuối bảng
    TQ::fillRect(window, cx, SL::DIV_Y, SL::CW, 1.0f, TQ::BRONZE_DIM);
    for (auto& btn : settingsBottomButtons) btn->draw(window);
}

void GameManager::veKeybindingMenu() {
    activeSettingsTab = SettingsTab::CONTROLS;
    settingsDetailOpen = true;
    settingsSlideProgress = 1.0f;
    capNhatViTriNutCaiDat();
    veSettingsMenu();
}

void GameManager::veIntroMenu() {
    bool tiengViet = (Loc::getLanguage() == Language::TIENG_VIET);

    // 1. Full Dim Backdrop (Unified with Title & Setup)
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 175));

    // Bảng hiệu treo tiêu đề (cùng kiểu với màn hình tiêu đề)
    {
        TQ::hangingPlaque(window, sf::FloatRect(380.0f, 26.0f, 440.0f, 72.0f));
        sf::Text titleText;
        titleText.setFont(tiengViet ? fontVnBold : fontEnBold);
        titleText.setString(toUtf8(Loc::tr(UiText::GAME_INFO_RULES)));
        titleText.setCharacterSize(22);
        titleText.setStyle(sf::Text::Bold);
        sf::FloatRect tb = titleText.getLocalBounds();
        titleText.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        titleText.setFillColor(sf::Color(0, 0, 0, 200));
        titleText.setPosition(602.0f, 64.0f);
        window.draw(titleText);
        titleText.setFillColor(TQ::GOLD);
        titleText.setPosition(600.0f, 62.0f);
        window.draw(titleText);
    }

    // 2. Outer Oriental Ebony Wood Frame (1000x576 at X=100, Y=112)
    FantasyUI::get().drawPanel(window, sf::FloatRect(100.0f, 112.0f, 1000.0f, 576.0f), OrientalPanelStyle::EBONY_WOOD);

    const sf::Color inkDark(35, 18, 10);

    const float colW = 472.0f;
    const float colH = 478.0f;
    const float col1X = 118.0f;
    const float col2X = 610.0f;
    const float colY = 132.0f;
    const float padX = 18.0f;
    const float contentW = colW - padX * 2.0f; // 436.0f
    const float col1TextX = col1X + padX;      // 136.0f
    const float col2TextX = col2X + padX;      // 628.0f
    const unsigned int contentCharSize = tiengViet ? 13 : 12;

    auto drawXuanColumnHeader = [&](float centerX, float topY, const std::string& headerText, float divStartX, float divWidth) {
        sf::Text sh;
        sh.setFont(fontBold);
        sh.setString(toUtf8(headerText));
        sh.setCharacterSize(17);
        sh.setStyle(sf::Text::Bold);
        sh.setFillColor(sf::Color(0, 0, 0, 100));
        sf::FloatRect b = sh.getLocalBounds();
        sh.setOrigin(std::round(b.left + b.width / 2.0f), std::round(b.top + b.height / 2.0f));
        sh.setPosition(centerX + 1.0f, topY + 1.0f);
        window.draw(sh);

        sf::Text tx = sh;
        tx.setFillColor(sf::Color(175, 25, 20));
        tx.setPosition(centerX, topY);
        window.draw(tx);

        sf::RectangleShape div(sf::Vector2f(divWidth, 2.0f));
        div.setPosition(divStartX, topY + 18.0f);
        div.setFillColor(sf::Color(135, 92, 42));
        window.draw(div);
    };

    // 3. Left Symmetrical Column: OOP Project & Design Patterns
    FantasyUI::get().drawPanel(window, sf::FloatRect(col1X, colY, colW, colH), OrientalPanelStyle::PARCHMENT_SCROLL);
    drawXuanColumnHeader(col1X + colW / 2.0f, 154.0f, Loc::tr(UiText::OOP_PROJECT_DESIGN), col1TextX, contentW);

    std::string oopText = tiengViet
        ? "• TRƯỜNG ĐH KHOA HỌC TỰ NHIÊN (HCMUS)\n"
          "  Đồ án Lập trình Hướng đối tượng - C++17 / SFML.\n\n"
          "• ĐA HÌNH & TRỪU TƯỢNG (Polymorphism):\n"
          "  Lớp thuần ảo QuanCo định nghĩa giao diện chung:\n"
          "  kiemTraNuocDi(), layGiaTri(), layDiemViTri().\n\n"
          "• KẾ THỪA (Inheritance) & FACTORY:\n"
          "  7 quân cờ: Xe, Voi, Phao, Ma, Tuong, Si, Tot.\n"
          "  QuanCoFactory chuẩn hóa khởi tạo thực thể.\n\n"
          "• MẪU PROTOTYPE (Deep Copy):\n"
          "  Hiện thực clone() sao chép sâu trạng thái bàn cờ,\n"
          "  hỗ trợ tìm kiếm mô phỏng nước đi hiệu năng cao.\n\n"
          "• TRÍ TUỆ NHÂN TẠO (AI Engine):\n"
          "  Thuật toán Minimax + cắt tỉa Alpha-Beta,\n"
          "  kết hợp bảng điểm vị trí và Move Ordering."
        : "• VNU-HCM UNIVERSITY OF SCIENCE (HCMUS)\n"
          "  Object-Oriented Programming - C++17 / SFML.\n\n"
          "• POLYMORPHISM & ABSTRACTION:\n"
          "  Abstract QuanCo defines core polymorphic APIs:\n"
          "  kiemTraNuocDi(), layGiaTri(), layDiemViTri().\n\n"
          "• INHERITANCE & FACTORY PATTERN:\n"
          "  7 pieces: Chariot, Elephant, Cannon, Horse,\n"
          "  General, Advisor, Soldier via QuanCoFactory.\n\n"
          "• PROTOTYPE PATTERN (Deep Copy):\n"
          "  Robust clone() for zero-leak board copying,\n"
          "  supporting search and move simulations.\n\n"
          "• ARTIFICIAL INTELLIGENCE (AI Engine):\n"
          "  Minimax search with Alpha-Beta pruning,\n"
          "  Piece-Square Tables and move ordering.";

    sf::Text oopContent;
    oopContent.setFont(fontBold);
    oopContent.setString(toUtf8(oopText));
    oopContent.setCharacterSize(contentCharSize);
    oopContent.setStyle(sf::Text::Bold);
    oopContent.setLineSpacing(1.22f);
    oopContent.setFillColor(inkDark);
    oopContent.setPosition(col1TextX, 186.0f);
    window.draw(oopContent);

    // 4. Right Symmetrical Column: 7 Piece Rules & Controls
    FantasyUI::get().drawPanel(window, sf::FloatRect(col2X, colY, colW, colH), OrientalPanelStyle::PARCHMENT_SCROLL);
    drawXuanColumnHeader(col2X + colW / 2.0f, 154.0f, Loc::tr(UiText::T_7_PIECES_RULES_CONTROLS), col2TextX, contentW);

    std::string rulesText = tiengViet
        ? "1. XE: Đi ngang/dọc tùy ý; bị cản bởi quân cờ.\n"
          "2. PHÁO: Đi như Xe; ăn quân phải nhảy qua 1 ngòi.\n"
          "3. MÃ: Đi chữ Nhật (2x1); cản chân tại mắt Mã.\n"
          "4. TƯỢNG: Đi chéo 2 ô; không qua sông; cản mắt.\n"
          "5. SĨ: Đi chéo 1 ô bên trong Cung Cửu Cung.\n"
          "6. TƯỚNG: Đi 1 ô ngang/dọc trong Cung;\n"
          "   Hai Tướng không đối mặt trực tiếp trên cùng cột.\n"
          "7. TỐT: Đi thẳng 1 ô; qua sông đi thêm ngang, không lùi.\n\n"
          "• THAO TÁC TRẬN ĐẤU:\n"
          "  - Chuột: Nhấp chọn quân cờ và ô đích hợp lệ.\n"
          "  - Bàn phím: W/A/S/D di chuyển, Enter để chọn/đi.\n"
          "  - Phím tắt: ESC (Hủy / Tạm dừng), U (Đi lại / Undo)."
        : "1. CHARIOT: Moves orthogonally any distance.\n"
          "2. CANNON: Moves like Chariot; jumps 1 piece to capture.\n"
          "3. HORSE: Moves in L-shape (2x1); hobbled at foot / eye.\n"
          "4. ELEPHANT: Diagonal 2 squares; own side; eye-blocked.\n"
          "5. ADVISOR: Diagonal 1 square within Palace.\n"
          "6. GENERAL: 1 step in Palace (horizontal / vertical);\n"
          "   Cannot face enemy General directly on open file.\n"
          "7. SOLDIER: 1 forward; moves sideways across river.\n\n"
          "• MATCH CONTROLS:\n"
          "  - Mouse: Left click to select piece & destination.\n"
          "  - Keyboard: W/A/S/D move cursor, Enter to select.\n"
          "  - Hotkeys: ESC (Deselect / Pause), U (Undo move).";

    sf::Text rulesContent;
    rulesContent.setFont(fontBold);
    rulesContent.setString(toUtf8(rulesText));
    rulesContent.setCharacterSize(contentCharSize);
    rulesContent.setStyle(sf::Text::Bold);
    rulesContent.setLineSpacing(1.22f);
    rulesContent.setFillColor(inkDark);
    rulesContent.setPosition(col2TextX, 186.0f);
    window.draw(rulesContent);

    // 5. Centered Bottom Action Button (X=490, Y=624, W=220, H=44)
    if (auto b = menuIntro.layButton(0)) {
        b->setPosition(490.0f, 624.0f);
        b->setSize(220.0f, 44.0f);
        b->setColors(sf::Color(255, 230, 140), sf::Color(255, 248, 175), sf::Color(255, 250, 190));
    }
    menuIntro.draw(window);
}

std::string GameManager::xacDinhLyDoNuocDiSai(std::shared_ptr<QuanCo> quan, int hMoi, int cMoi) {
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    if (!quan) return Loc::tr(UiText::NO_PIECE_SELECTED);

    if (!banCo.trongBanCo(hMoi, cMoi)) {
        return Loc::tr(UiText::POSITION_OUTSIDE_BOARD);
    }

    int h = quan->getHang();
    int c = quan->getCot();
    if (hMoi == h && cMoi == c) {
        return Loc::tr(UiText::PIECE_IS_ALREADY_HERE);
    }

    auto quanDich = banCo.timQuan(hMoi, cMoi);
    if (quanDich && quanDich->getMau() == quan->getMau()) {
        return Loc::tr(UiText::CANNOT_CAPTURE_YOUR_OWN_PIECE);
    }

    int dh = std::abs(hMoi - h);
    int dc = std::abs(cMoi - c);
    std::string ten = quan->layTenHienTai();
    bool coUpDaLat = banCo.isCheDoCoUp() && !quan->getDangUp();

    // 1. Kiểm tra quy tắc di chuyển cơ bản của từng quân
    if (ten == "Ma") {
        if (!((dh == 2 && dc == 1) || (dh == 1 && dc == 2))) {
            return Loc::tr(UiText::KNIGHT_MUST_MOVE_IN_AN_L_SHAPE_2_BY_1);
        }
        int hangChan = (dh == 2) ? (h + (hMoi - h) / 2) : h;
        int cotChan = (dh == 2) ? c : (c + (cMoi - c) / 2);
        if (banCo.coQuanTai(hangChan, cotChan)) {
            return Loc::tr(UiText::KNIGHT_S_PATH_IS_BLOCKED_BY_AN_ADJACENT);
        }
    }
    else if (ten == "Voi") {
        if (!coUpDaLat) {
            if (quan->getMau() == Mau::DO && hMoi < 5) {
                return Loc::tr(UiText::ELEPHANT_CANNOT_CROSS_THE_RIVER);
            }
            if (quan->getMau() == Mau::DEN && hMoi > 4) {
                return Loc::tr(UiText::ELEPHANT_CANNOT_CROSS_THE_RIVER);
            }
        }
        if (!(dh == 2 && dc == 2)) {
            return Loc::tr(UiText::ELEPHANT_MUST_MOVE_DIAGONALLY_2_SQUARES);
        }
        int hangChan = h + (hMoi - h) / 2;
        int cotChan = c + (cMoi - c) / 2;
        if (banCo.coQuanTai(hangChan, cotChan)) {
            return Loc::tr(UiText::ELEPHANT_S_EYE_IS_BLOCKED_BY_A_PIECE_IN);
        }
    }
    else if (ten == "Si") {
        if (!coUpDaLat) {
            if (cMoi < 3 || cMoi > 5) {
                return Loc::tr(UiText::ADVISOR_CANNOT_LEAVE_THE_PALACE);
            }
            if (quan->getMau() == Mau::DO && (hMoi < 7 || hMoi > 9)) {
                return Loc::tr(UiText::RED_ADVISOR_CANNOT_LEAVE_THE_PALACE);
            }
            if (quan->getMau() == Mau::DEN && (hMoi < 0 || hMoi > 2)) {
                return Loc::tr(UiText::BLACK_ADVISOR_CANNOT_LEAVE_THE_PALACE);
            }
        }
        if (!(dh == 1 && dc == 1)) {
            return Loc::tr(UiText::ADVISOR_ONLY_MOVES_1_DIAGONAL_STEP_IN);
        }
    }
    else if (ten == "Tuong") {
        if (cMoi < 3 || cMoi > 5) {
            return Loc::tr(UiText::GENERAL_CANNOT_LEAVE_THE_PALACE);
        }
        if (quan->getMau() == Mau::DO && (hMoi < 7 || hMoi > 9)) {
            return Loc::tr(UiText::RED_GENERAL_CANNOT_LEAVE_THE_PALACE);
        }
        if (quan->getMau() == Mau::DEN && (hMoi < 0 || hMoi > 2)) {
            return Loc::tr(UiText::BLACK_GENERAL_CANNOT_LEAVE_THE_PALACE);
        }
        if (!((dh == 1 && dc == 0) || (dh == 0 && dc == 1))) {
            return Loc::tr(UiText::GENERAL_MOVES_1_STEP_HORIZONTALLY_OR);
        }
    }
    else if (ten == "Xe") {
        if (dh != 0 && dc != 0) {
            return Loc::tr(UiText::CHARIOT_MUST_MOVE_IN_STRAIGHT_LINES);
        }
        if (banCo.demQuanTrenDuong(h, c, hMoi, cMoi) > 0) {
            return Loc::tr(UiText::CHARIOT_PATH_IS_BLOCKED_BY_OTHER_PIECES);
        }
    }
    else if (ten == "Phao") {
        if (dh != 0 && dc != 0) {
            return Loc::tr(UiText::CANNON_MUST_MOVE_IN_STRAIGHT_LINES);
        }
        int dem = banCo.demQuanTrenDuong(h, c, hMoi, cMoi);
        if (quanDich == nullptr) {
            if (dem > 0) return Loc::tr(UiText::CANNON_CANNOT_JUMP_WITHOUT_CAPTURING);
        } else {
            if (dem != 1) return Loc::tr(UiText::CANNON_NEEDS_EXACTLY_1_SCREEN_PIECE_TO);
        }
    }
    else if (ten == "Tot") {
        if (quan->getMau() == Mau::DO) {
            if (hMoi > h) return Loc::tr(UiText::SOLDIER_CANNOT_MOVE_BACKWARDS);
            if (h >= 5 && dc != 0) return Loc::tr(UiText::SOLDIER_CANNOT_MOVE_SIDEWAYS_BEFORE);
            if (dh + dc != 1) return Loc::tr(UiText::SOLDIER_MOVES_ONLY_1_STEP);
        } else {
            if (hMoi < h) return Loc::tr(UiText::SOLDIER_CANNOT_MOVE_BACKWARDS);
            if (h <= 4 && dc != 0) return Loc::tr(UiText::SOLDIER_CANNOT_MOVE_SIDEWAYS_BEFORE);
            if (dh + dc != 1) return Loc::tr(UiText::SOLDIER_MOVES_ONLY_1_STEP);
        }
    }

    // 2. Kiểm tra nước đi không bảo vệ được Tướng hoặc lộ mặt Tướng
    if (banCo.kiemTraChieuTuong() || banCo.kiemTraChieu(quan->getMau())) {
        return Loc::tr(UiText::KING_IS_UNDER_CHECK_PROTECT_THE_KING);
    }
    return Loc::tr(UiText::EXPOSES_KING_TO_CHECK_OR_FLYING_GENERALS);
}

void GameManager::veAvatarPortrait(sf::Vector2f center, float radius, int charIndex, Mau mau, bool activeGlow) {
    if (activeGlow) {
        float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 6.0f);
        float glowR = radius + 6.0f + pulse * 4.0f;
        sf::CircleShape glow(glowR);
        glow.setOrigin(glowR, glowR);
        glow.setPosition(center);
        sf::Color glowColor = (mau == Mau::DO) ? sf::Color(255, 90, 70, 110) : sf::Color(70, 160, 255, 110);
        glow.setFillColor(glowColor);
        window.draw(glow);
    }

    sf::CircleShape disc(radius);
    disc.setOrigin(radius, radius);
    disc.setPosition(center);

    sf::Color innerBg = (mau == Mau::DO) ? sf::Color(52, 24, 20) : sf::Color(22, 28, 38);
    sf::Color borderCol = (mau == Mau::DO) ? sf::Color(215, 65, 55) : sf::Color(70, 130, 205);
    disc.setFillColor(innerBg);
    disc.setOutlineThickness(2.5f);
    disc.setOutlineColor(borderCol);
    window.draw(disc);

    sf::CircleShape innerRing(radius - 3.5f);
    innerRing.setOrigin(radius - 3.5f, radius - 3.5f);
    innerRing.setPosition(center);
    innerRing.setFillColor(sf::Color::Transparent);
    innerRing.setOutlineThickness(1.0f);
    innerRing.setOutlineColor(sf::Color(borderCol.r, borderCol.g, borderCol.b, 140));
    window.draw(innerRing);

    const sf::Texture& pieceTex = AssetManager::get().getAvatarTexture(charIndex, mau);
    if (pieceTex.getSize().x > 0) {
        sf::Sprite sp(pieceTex);
        float scale = (radius * 1.95f) / static_cast<float>(pieceTex.getSize().y);
        sp.setScale(scale, scale);
        float sw = static_cast<float>(pieceTex.getSize().x) * scale;
        float sh = static_cast<float>(pieceTex.getSize().y) * scale;
        sp.setPosition(center.x - sw / 2.0f, center.y - sh / 2.0f);
        window.draw(sp);
    } else {
        std::string sigil;
        switch (charIndex % 5) {
            case 0: sigil = Loc::tr(UiText::GEN); break;
            case 1: sigil = Loc::tr(UiText::STR); break;
            case 2: sigil = Loc::tr(UiText::GM); break;
            case 3: sigil = Loc::tr(UiText::KNT); break;
            case 4: default: sigil = Loc::tr(UiText::SCH); break;
        }
        sf::Text txt;
        txt.setFont(fontBold);
        txt.setCharacterSize(static_cast<unsigned int>(radius * 0.42f));
        txt.setStyle(sf::Text::Bold);
        txt.setString(toUtf8(sigil));
        txt.setFillColor(sf::Color(255, 230, 160));
        sf::FloatRect tb = txt.getLocalBounds();
        txt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        txt.setPosition(center.x, center.y - 1.0f);
        window.draw(txt);
    }
}

void GameManager::khoiTaoRandomLuotScene() {
    isRandomRolling = false;
    rollFinished = false;
    rollTimer = 0.0f;
    rollAngle = 0.0f;   // after the draw: 0..1 progress of the lot rising out of the tube
    rollWinner = 0;

    sf::Font& fBold = getMenuFont(true, true);

    btnRoll = std::make_unique<Button>(
        460.0f, 640.0f, 280.0f, 52.0f,
        Loc::get(LocKey::RANDOM_BTN_ROLL), fBold,
        [this]() {
            batDauRandomRoll();
        }
    );
    btnRoll->setCharacterSize(18);
    btnRoll->setKind(TQ::ButtonKind::PRIMARY);

    btnStartFromRoll = std::make_unique<Button>(
        620.0f, 640.0f, 250.0f, 52.0f,
        Loc::get(LocKey::RANDOM_BTN_START), fBold,
        [this]() {
            soundManager.play(SoundType::CLICK);
            if (cheDoChoi == CheDoChoi::HAI_NGUOI) {
                pvpFirstPlayer = (rollWinner == 0) ? 1 : 2;
                batDauPvp();
            } else if (cheDoChoi == CheDoChoi::VOI_MAY) {
                aiFirstChoice = (rollWinner == 0) ? 0 : 1;
                batDauPvai();
            }
        }
    );
    btnStartFromRoll->setCharacterSize(18);
    btnStartFromRoll->setKind(TQ::ButtonKind::PRIMARY);

    btnReroll = std::make_unique<Button>(
        330.0f, 640.0f, 250.0f, 52.0f,
        Loc::get(LocKey::RANDOM_BTN_REROLL), fBold,
        [this]() {
            batDauRandomRoll();
        }
    );
    btnReroll->setCharacterSize(18);
    btnReroll->setKind(TQ::ButtonKind::SECONDARY);

    btnBackFromRoll = std::make_unique<Button>(
        40.0f, 35.0f, 150.0f, 42.0f,
        Loc::get(LocKey::BACK), fBold,
        [this]() {
            soundManager.play(SoundType::CLICK);
            khoiTaoPlaySetupButtons();
            trangThai = (cheDoChoi == CheDoChoi::HAI_NGUOI) ? TrangThai::PVP_SETUP : TrangThai::PVAI_SETUP;
        }
    );
    btnBackFromRoll->setCharacterSize(16);
}

void GameManager::batDauRandomRoll() {
    soundManager.play(SoundType::CLICK);
    isRandomRolling = true;
    rollFinished = false;
    rollTimer = 1.6f;
    rollAngle = 0.0f;
    rollWinner = (turnRandomizer.flip() == TurnResult::PLAYER1_RED) ? 0 : 1;
}

void GameManager::capNhatRandomRoll(float dt) {
    if (isRandomRolling) {
        rollTimer -= dt;
        if (rollTimer <= 0.0f) {
            rollTimer = 0.0f;
            rollAngle = 0.0f;
            isRandomRolling = false;
            rollFinished = true;
            soundManager.play(SoundType::CAPTURE);
        }
    } else if (rollFinished && rollAngle < 1.0f) {
        rollAngle = std::min(1.0f, rollAngle + dt * 3.0f);
    }
}

// ---------------------------------------------------------------------------
// Draw-lots scene ("Bốc Thăm Lượt Đi"), Tam Quốc style, flat colours only.
// Two generals' cards face each other; in the middle a bamboo tube of command
// lots is shaken and one lot rises out bearing 先 (first). Whoever draws it
// commands Red and moves first; the other commands Black.
// ---------------------------------------------------------------------------
void GameManager::veRandomLuot() {
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(10, 8, 12, 165));

    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(true, true);
    const bool hasHan = !fontHan.getInfo().family.empty();
    const float t = bannerPulseClock.getElapsedTime().asSeconds();

    const sf::Color BAMBOO(158, 122, 62);
    const sf::Color BAMBOO_DARK(108, 80, 38);
    const sf::Color BAMBOO_LIGHT(186, 150, 86);

    auto drawText = [&](const sf::String& str, const sf::Font& font, unsigned size, sf::Color col,
                        float x, float y, bool shadow = true, float maxW = 0.0f) {
        sf::Text tx;
        tx.setFont(font);
        tx.setCharacterSize(size);
        tx.setString(str);
        if (maxW > 0.0f) {
            while (tx.getLocalBounds().width > maxW && size > 10) {
                --size;
                tx.setCharacterSize(size);
            }
        }
        sf::FloatRect b = tx.getLocalBounds();
        tx.setOrigin(std::round(b.left + b.width / 2.0f), std::round(b.top + b.height / 2.0f));
        if (shadow) {
            sf::Text sh = tx;
            sh.setFillColor(TQ::SHADOW);
            sh.setPosition(std::round(x) + 2.0f, std::round(y) + 2.0f);
            window.draw(sh);
        }
        tx.setFillColor(col);
        tx.setPosition(std::round(x), std::round(y));
        window.draw(tx);
    };
    // Han glyph with a Vietnamese fallback if the Nom font failed to load
    auto drawGlyph = [&](const wchar_t* glyph, const std::string& fallback, unsigned size,
                         sf::Color col, float x, float y) {
        if (hasHan) drawText(sf::String(glyph), fontHan, size, col, x, y, false);
        else drawText(toUtf8(fallback), fBold, size / 2, col, x, y, false);
    };

    // 1. Title plaque
    TQ::hangingPlaque(window, sf::FloatRect(390.0f, 12.0f, 420.0f, 66.0f));
    drawText(toUtf8(Loc::get(LocKey::RANDOM_TITLE)), fBold, 28, TQ::GOLD, 600.0f, 45.0f);
    drawText(toUtf8(Loc::get(LocKey::RANDOM_SUBTITLE)), fBold, 15, TQ::IVORY, 600.0f, 101.0f, true, 1000.0f);

    // Names and heroes
    std::string p1Name, p2Name;
    int p1Char = 0, p2Char = 1;
    if (cheDoChoi == CheDoChoi::HAI_NGUOI) {
        p1Name = inputP1Name->getValue();
        if (p1Name.empty()) p1Name = Loc::tr(UiText::PLAYER_1);
        p1Char = p1CharIndex;
        p2Name = inputP2Name->getValue();
        if (p2Name.empty()) p2Name = Loc::tr(UiText::PLAYER_2);
        p2Char = p2CharIndex;
    } else {
        p1Name = inputAiPlayerName->getValue();
        if (p1Name.empty()) p1Name = Loc::tr(UiText::PLAYER);
        p1Char = aiPlayerCharIndex;
        p2Name = "AI (" + Loc::get((aiDifficulty == DoKho::DE) ? LocKey::DIFF_EASY
                 : ((aiDifficulty == DoKho::TRUNG_BINH) ? LocKey::DIFF_MED : LocKey::DIFF_HARD)) + ")";
        p2Char = layNhanVatAI();
    }

    // Which seal flashes while the tube is being shaken
    const bool flashRed = (static_cast<int>(t * 8.0f) % 2) == 0;

    // 2. General cards
    auto drawGeneralCard = [&](sf::FloatRect r, bool isLeft, const std::string& label,
                               const std::string& playerName, int charIdx, bool isRed) {
        const float cx = r.left + r.width / 2.0f;
        const bool known = rollFinished;
        const bool winner = known && isRed;

        if (winner) {
            // flat gold frame around the general who moves first
            TQ::strokeRect(window, r.left - 6.0f, r.top - 6.0f, r.width + 12.0f, r.height + 12.0f, 3.0f, TQ::GOLD);
        }
        TQ::lacquerPanel(window, r, TQ::INK);

        // banner strip: neutral before the draw, side colour after
        sf::FloatRect strip(r.left + 16.0f, r.top + 18.0f, r.width - 32.0f, 34.0f);
        sf::Color stripCol = !known ? TQ::INK_RAISED : (isRed ? TQ::CINNABAR : TQ::INDIGO);
        TQ::bannerStrip(window, strip, stripCol, true);
        std::string stripText = !known ? label
            : (isRed ? (Loc::tr(UiText::RED_MOVES_FIRST))
                     : (Loc::tr(UiText::BLACK_MOVES_SECOND)));
        drawText(toUtf8(stripText), fBold, 15, TQ::IVORY, cx, strip.top + strip.height / 2.0f, false, strip.width - 20.0f);

        // portrait
        Mau m = known ? (isRed ? Mau::DO : Mau::DEN) : (isLeft ? Mau::DO : Mau::DEN);
        veAvatarPortrait(sf::Vector2f(cx, r.top + 130.0f), 60.0f, charIdx, m, winner);

        // hero name, divider, player name, epithet
        drawText(toUtf8(Loc::getCharName(charIdx)), fBold, 26, TQ::GOLD, cx, r.top + 222.0f, true, r.width - 30.0f);
        TQ::fillRect(window, cx - 70.0f, r.top + 246.0f, 56.0f, 1.0f, TQ::BRONZE_DIM);
        TQ::fillRect(window, cx + 14.0f, r.top + 246.0f, 56.0f, 1.0f, TQ::BRONZE_DIM);
        TQ::fillRect(window, cx - 3.0f, r.top + 243.0f, 6.0f, 6.0f, TQ::BRONZE);
        drawText(toUtf8(playerName), fBold, 17, TQ::IVORY, cx, r.top + 268.0f, true, r.width - 30.0f);
        drawText(toUtf8(Loc::getCharDesc(charIdx)), fBold, 13, TQ::MUTED, cx, r.top + 294.0f, false, r.width - 30.0f);

        // seal: 帥 (Red general) or 將 (Black general)
        sf::Vector2f sc(cx, r.top + 350.0f);
        const float half = 30.0f;
        if (known || isRandomRolling) {
            bool showRed = known ? isRed : (isLeft ? flashRed : !flashRed);
            sf::FloatRect sr(sc.x - half, sc.y - half, half * 2.0f, half * 2.0f);
            TQ::fillRect(window, sr.left + 2.0f, sr.top + 3.0f, sr.width, sr.height, TQ::SHADOW);
            TQ::fillRect(window, sr.left, sr.top, sr.width, sr.height, showRed ? TQ::CINNABAR : TQ::INDIGO);
            TQ::strokeRect(window, sr.left, sr.top, sr.width, sr.height, 2.0f, winner ? TQ::GOLD : TQ::BRONZE);
            TQ::strokeRect(window, sr.left + 5.0f, sr.top + 5.0f, sr.width - 10.0f, sr.height - 10.0f, 1.0f,
                           TQ::withAlpha(TQ::IVORY, 150));
            drawGlyph(showRed ? L"帥" : L"將", showRed ? (Loc::tr(UiText::RED_5)) : (Loc::tr(UiText::BLK)),
                      36, TQ::IVORY, sc.x, sc.y - 2.0f);
        } else {
            TQ::insetSlot(window, sf::FloatRect(sc.x - half, sc.y - half, half * 2.0f, half * 2.0f));
            drawText("?", fBold, 26, TQ::BRONZE_DIM, sc.x, sc.y, false);
        }
    };

    const std::string label1 = (cheDoChoi == CheDoChoi::HAI_NGUOI) ? Loc::get(LocKey::P1_LABEL) : Loc::get(LocKey::PLAYER_LABEL);
    const std::string label2 = (cheDoChoi == CheDoChoi::HAI_NGUOI) ? Loc::get(LocKey::P2_LABEL) : std::string(Loc::tr(UiText::AI_ENGINE));
    drawGeneralCard(sf::FloatRect(90.0f, 140.0f, 320.0f, 400.0f), true, label1, p1Name, p1Char, rollFinished && rollWinner == 0);
    drawGeneralCard(sf::FloatRect(790.0f, 140.0f, 320.0f, 400.0f), false, label2, p2Name, p2Char, rollFinished && rollWinner == 1);

    // 3. Bamboo lot tube (centre)
    const float shake = isRandomRolling ? std::sin(t * 46.0f) * 6.0f : 0.0f;
    const float tubeX = 562.0f + shake;
    const float tubeTop = 340.0f;
    const float tubeW = 76.0f;
    const float tubeH = 158.0f;

    // lots standing in the tube (drawn first, the tube covers their lower half)
    for (int i = 0; i < 7; ++i) {
        if (rollFinished && i == 3) continue; // this one has been drawn
        float lx = tubeX + 8.0f + i * 9.0f;
        float ly = tubeTop - 52.0f + static_cast<float>((i * 37) % 5) * 6.0f;
        if (isRandomRolling) ly += std::sin(t * 31.0f + i * 1.7f) * 9.0f;
        TQ::fillRect(window, lx, ly, 6.0f, 80.0f, TQ::SILK);
        TQ::fillRect(window, lx, ly, 6.0f, 9.0f, (i % 2 == 0) ? TQ::CINNABAR : TQ::INDIGO);
    }

    // the drawn lot rises out of the tube
    if (rollFinished) {
        float p = rollAngle;
        float ease = 1.0f - (1.0f - p) * (1.0f - p);
        sf::FloatRect lot(566.0f, 128.0f + (1.0f - ease) * 170.0f, 68.0f, 142.0f);
        TQ::fillRect(window, lot.left + 3.0f, lot.top + 4.0f, lot.width, lot.height, TQ::SHADOW);
        TQ::fillRect(window, lot.left, lot.top, lot.width, lot.height, TQ::SILK);
        TQ::strokeRect(window, lot.left, lot.top, lot.width, lot.height, 2.0f, TQ::INK_TEXT);
        TQ::fillRect(window, lot.left + 2.0f, lot.top + 2.0f, lot.width - 4.0f, 14.0f, TQ::CINNABAR);
        TQ::strokeRect(window, lot.left + 6.0f, lot.top + 20.0f, lot.width - 12.0f, lot.height - 26.0f, 1.0f, TQ::SILK_LINE);
        drawGlyph(L"先", Loc::tr(UiText::T_1ST), 44, TQ::CINNABAR, lot.left + lot.width / 2.0f, lot.top + 62.0f);
        drawText(toUtf8(Loc::tr(UiText::FIRST)), fBold, 14, TQ::INK_TEXT, lot.left + lot.width / 2.0f, lot.top + 112.0f, false);
    }

    // rim, body, nodes, highlight stripe, base — all flat blocks
    TQ::fillRect(window, tubeX + 3.0f, tubeTop + 4.0f, tubeW, tubeH, TQ::SHADOW);
    TQ::fillRect(window, tubeX, tubeTop, tubeW, tubeH, BAMBOO);
    TQ::fillRect(window, tubeX + 9.0f, tubeTop + 4.0f, 7.0f, tubeH - 8.0f, BAMBOO_LIGHT);
    for (float ny : { 34.0f, 88.0f, 136.0f })
        TQ::fillRect(window, tubeX, tubeTop + ny, tubeW, 4.0f, BAMBOO_DARK);
    TQ::strokeRect(window, tubeX, tubeTop, tubeW, tubeH, 2.0f, TQ::INK_DEEP);
    TQ::fillRect(window, tubeX - 6.0f, tubeTop - 8.0f, tubeW + 12.0f, 12.0f, BAMBOO_DARK);
    TQ::strokeRect(window, tubeX - 6.0f, tubeTop - 8.0f, tubeW + 12.0f, 12.0f, 2.0f, TQ::INK_DEEP);
    TQ::fillRect(window, 552.0f, tubeTop + tubeH - 2.0f, 96.0f, 10.0f, TQ::INK_DEEP);
    TQ::strokeRect(window, 552.0f, tubeTop + tubeH - 2.0f, 96.0f, 10.0f, 1.0f, TQ::BRONZE);
    // 令 (command) seal on the tube
    {
        sf::Vector2f sc(tubeX + tubeW / 2.0f, tubeTop + 62.0f);
        TQ::fillRect(window, sc.x - 17.0f, sc.y - 17.0f, 34.0f, 34.0f, TQ::CINNABAR);
        TQ::strokeRect(window, sc.x - 17.0f, sc.y - 17.0f, 34.0f, 34.0f, 1.0f, TQ::GOLD);
        drawGlyph(L"令", Loc::tr(UiText::CMD), 24, TQ::IVORY, sc.x, sc.y - 2.0f);
    }

    // 4. Result scroll under the tube
    sf::FloatRect scroll(425.0f, 538.0f, 350.0f, 44.0f);
    TQ::silkPanel(window, scroll);
    std::string msg;
    if (isRandomRolling) {
        msg = Loc::tr(UiText::SHAKING_THE_LOT_TUBE);
    } else if (rollFinished) {
        const std::string& who = (rollWinner == 0) ? p1Name : p2Name;
        msg = Loc::fmt(UiText::FMT_DREW_FIRST_LOT, { who });
    } else {
        msg = Loc::tr(UiText::CLICK_THE_TUBE_TO_DRAW);
    }
    drawText(toUtf8(msg), fBold, 16, TQ::INK_TEXT, scroll.left + scroll.width / 2.0f,
             scroll.top + scroll.height / 2.0f, false, scroll.width - 24.0f);

    // 5. Buttons
    if (!isRandomRolling) {
        if (!rollFinished) {
            if (btnRoll) btnRoll->draw(window);
        } else {
            if (btnReroll) btnReroll->draw(window);
            if (btnStartFromRoll) btnStartFromRoll->draw(window);
        }
    }
    if (btnBackFromRoll) btnBackFromRoll->draw(window);
}

void GameManager::vePopupXinHoa() {
    FantasyUI::get().drawFullDimOverlay(window, sf::Color(0, 0, 0, 185));

    const float dw = 480.0f;
    const float dh = 270.0f;
    const float dx = (1200.0f - dw) / 2.0f;
    const float dy = (800.0f - dh) / 2.0f;

    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fTitle = getMenuFont(vi, true);
    sf::Font& fBody = getMenuFont(vi, true);

    // Modal background
    FantasyUI::get().drawPanel(window, sf::FloatRect(dx, dy, dw, dh), FantasyPanelStyle::ORNATE_WOOD, sf::Color(140, 185, 230));

    // Ribbon Title
    std::string titleStr = Loc::tr(UiText::OFFER_A_DRAW);
    FantasyUI::get().drawRibbonTitle(window, dx + dw / 2.0f, dy + 18.0f, 320.0f, 42.0f,
                                     titleStr, fTitle, 16, sf::Color(215, 235, 255), sf::Color(130, 180, 230));

    // Content: who is asking
    std::string senderName = (nguoiXinHoa == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
    std::string senderSide = (nguoiXinHoa == Mau::DO) ? (Loc::tr(UiText::RED_SIDE)) : (Loc::tr(UiText::BLACK_SIDE));

    sf::Text tMsg1;
    tMsg1.setFont(fBody);
    tMsg1.setCharacterSize(17);
    tMsg1.setStyle(sf::Text::Bold);
    tMsg1.setString(toUtf8(senderName + " (" + senderSide + ") " + (Loc::tr(UiText::PROPOSES_AN_HONORABLE_DRAW))));
    tMsg1.setFillColor(sf::Color(255, 240, 190));
    tMsg1.setOutlineThickness(0.8f);
    tMsg1.setOutlineColor(sf::Color(20, 15, 10, 220));
    sf::FloatRect b1 = tMsg1.getLocalBounds();
    tMsg1.setOrigin(std::round(b1.left + b1.width / 2.0f), std::round(b1.top + b1.height / 2.0f));
    tMsg1.setPosition(dx + dw / 2.0f, dy + 88.0f);
    window.draw(tMsg1);

    sf::Text tMsg2;
    tMsg2.setFont(fBody);
    tMsg2.setCharacterSize(18);
    tMsg2.setStyle(sf::Text::Bold);
    tMsg2.setString(toUtf8(Loc::tr(UiText::DO_YOU_AGREE_TO_CONCLUDE_THIS_MATCH_AS)));
    tMsg2.setFillColor(sf::Color(255, 245, 215));
    tMsg2.setOutlineThickness(0.8f);
    tMsg2.setOutlineColor(sf::Color(20, 15, 10, 220));
    sf::FloatRect b2 = tMsg2.getLocalBounds();
    tMsg2.setOrigin(std::round(b2.left + b2.width / 2.0f), std::round(b2.top + b2.height / 2.0f));
    tMsg2.setPosition(dx + dw / 2.0f, dy + 120.0f);
    window.draw(tMsg2);

    // Decorative line
    sf::RectangleShape divLine(sf::Vector2f(dw - 80.0f, 1.5f));
    divLine.setPosition(dx + 40.0f, dy + 155.0f);
    divLine.setFillColor(sf::Color(100, 80, 60, 180));
    window.draw(divLine);

    // Action buttons
    if (btnAcceptDraw) btnAcceptDraw->draw(window);
    if (btnDeclineDraw) btnDeclineDraw->draw(window);
}

void GameManager::vePopupNuocDiSai() {
    float alphaRatio = (thoiGianNuocDiSai < 0.35f) ? (thoiGianNuocDiSai / 0.35f) : 1.0f;
    if (alphaRatio < 0.0f) alphaRatio = 0.0f;
    sf::Uint8 alpha = static_cast<sf::Uint8>(255.0f * alphaRatio);
    if (alpha == 0) return;

    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fTitle = getMenuFont(vi, true);
    sf::Font& fBody = getMenuFont(vi, true);

    const float dw = 520.0f;
    const float dh = 86.0f;
    const float dx = (1200.0f - dw) / 2.0f;
    const float dy = 160.0f;

    // Elegant compact floating oriental panel with pulsing crimson-gold border (no full screen dimming)
    float pulse = 0.5f + 0.5f * std::sin(bannerPulseClock.getElapsedTime().asSeconds() * 10.0f);
    sf::Color borderColor(255, 60, 50, static_cast<sf::Uint8>(alpha * (0.8f + 0.2f * pulse)));
    FantasyUI::get().drawPanel(window, sf::FloatRect(dx, dy, dw, dh), FantasyPanelStyle::ORNATE_WOOD, borderColor);

    // Ribbon Title
    std::string titleStr = Loc::tr(UiText::ILLEGAL_MOVE_2);
    FantasyUI::get().drawRibbonTitle(window, dx + dw / 2.0f, dy + 14.0f, 320.0f, 32.0f,
                                     titleStr, fTitle, 14, sf::Color(255, 230, 200, alpha), borderColor);

    // Warning message (concise, centered, never overflows)
    sf::Text tReason;
    tReason.setFont(fBody);
    tReason.setCharacterSize(14);
    tReason.setStyle(sf::Text::Bold);
    tReason.setString(toUtf8(lyDoNuocDiSai));
    tReason.setFillColor(sf::Color(255, 240, 180, alpha));
    tReason.setOutlineThickness(1.0f);
    tReason.setOutlineColor(sf::Color(20, 12, 8, alpha));
    sf::FloatRect rb = tReason.getLocalBounds();
    tReason.setOrigin(std::round(rb.left + rb.width / 2.0f), std::round(rb.top + rb.height / 2.0f));
    tReason.setPosition(dx + dw / 2.0f, dy + 58.0f);
    window.draw(tReason);
}

void GameManager::khoiTaoVictoryParticles() {
    victoryParticles.clear();
    victoryParticlesActive = true;
    const sf::Color colors[] = {
        sf::Color(255, 215, 0),    // Gold
        sf::Color(255, 60, 50),    // Crimson
        sf::Color(60, 220, 120),   // Jade green
        sf::Color(80, 170, 255),   // Azure
        sf::Color(255, 175, 40),   // Amber
        sf::Color(255, 250, 230),  // Ivory white
        sf::Color(230, 80, 210)    // Orchid
    };
    size_t numColors = sizeof(colors) / sizeof(colors[0]);

    for (int i = 0; i < 140; ++i) {
        VictoryParticle p;
        p.pos.x = static_cast<float>(rand() % 1200);
        p.pos.y = -20.0f - static_cast<float>(rand() % 400);
        p.vel.x = static_cast<float>((rand() % 120) - 60) * 1.5f;
        p.vel.y = 80.0f + static_cast<float>(rand() % 160);
        p.rot = static_cast<float>(rand() % 360);
        p.rotSpeed = static_cast<float>((rand() % 240) - 120) * 1.5f;
        p.size = 6.0f + static_cast<float>(rand() % 8);
        p.color = colors[rand() % numColors];
        victoryParticles.push_back(p);
    }
}

void GameManager::capNhatVictoryParticles(float dt) {
    if (!victoryParticlesActive) return;

    for (auto& p : victoryParticles) {
        p.pos += p.vel * dt;
        p.rot += p.rotSpeed * dt;
        p.vel.x += std::sin(p.pos.y * 0.04f) * 20.0f * dt;

        if (p.pos.y > 830.0f) {
            p.pos.y = -20.0f - static_cast<float>(rand() % 100);
            p.pos.x = static_cast<float>(rand() % 1200);
            p.vel.y = 80.0f + static_cast<float>(rand() % 160);
        }
    }
}

void GameManager::veVictoryParticles() {
    if (!victoryParticlesActive) return;

    for (const auto& p : victoryParticles) {
        sf::RectangleShape shape(sf::Vector2f(p.size, p.size * 0.6f));
        shape.setOrigin(p.size / 2.0f, (p.size * 0.6f) / 2.0f);
        shape.setPosition(p.pos);
        shape.setRotation(p.rot);
        shape.setFillColor(p.color);
        window.draw(shape);
    }
}

void GameManager::kichHoatRungManHinh(float thoiGian, float cuongDo) {
    screenShakeTimer = thoiGian;
    screenShakeIntensity = cuongDo;
}

void GameManager::khoiTaoDefeatParticles() {
    defeatParticles.clear();
    defeatParticlesActive = true;
    defeatVignetteTimer = 0.0f;

    sf::Color palette[] = {
        sf::Color(230, 60, 20),   // Vivid ember red
        sf::Color(255, 120, 30),  // Bright orange spark
        sf::Color(180, 40, 25),   // Deep crimson cinder
        sf::Color(140, 20, 20),   // Blood ruby ember
        sf::Color(70, 60, 65),    // Dark ash flake
        sf::Color(45, 40, 42),    // Charcoal flake
        sf::Color(100, 85, 80),   // Warm grey smoke flake
        sf::Color(255, 180, 50)   // Golden cinder
    };
    size_t numColors = sizeof(palette) / sizeof(palette[0]);

    for (int i = 0; i < 95; ++i) {
        DefeatParticle p;
        p.pos.x = static_cast<float>(rand() % 1200);
        p.pos.y = -20.0f - static_cast<float>(rand() % 500);
        p.vel.x = static_cast<float>((rand() % 80) - 40) * 0.8f;
        p.vel.y = 50.0f + static_cast<float>(rand() % 110);
        p.rot = static_cast<float>(rand() % 360);
        p.rotSpeed = static_cast<float>((rand() % 160) - 80) * 1.2f;
        p.size = 4.0f + static_cast<float>(rand() % 7);
        p.baseColor = palette[rand() % numColors];
        p.alpha = 140.0f + static_cast<float>(rand() % 115);
        p.flickerSpeed = 3.0f + static_cast<float>(rand() % 6);
        p.flickerPhase = static_cast<float>(rand() % 360) * 0.0174533f;
        defeatParticles.push_back(p);
    }
}

void GameManager::capNhatDefeatParticles(float dt) {
    if (!defeatParticlesActive) return;
    defeatVignetteTimer += dt;

    for (auto& p : defeatParticles) {
        p.pos += p.vel * dt;
        p.rot += p.rotSpeed * dt;
        p.flickerPhase += p.flickerSpeed * dt;
        p.vel.x += std::sin(p.pos.y * 0.025f + p.flickerPhase) * 15.0f * dt;

        if (p.pos.y > 830.0f) {
            p.pos.y = -20.0f - static_cast<float>(rand() % 80);
            p.pos.x = static_cast<float>(rand() % 1200);
            p.vel.y = 50.0f + static_cast<float>(rand() % 110);
        }
    }
}

void GameManager::veDefeatParticles() {
    if (!defeatParticlesActive) return;

    // 1. Sombre fullscreen dark crimson/charcoal vignette border
    float pulse = 0.8f + 0.2f * std::sin(defeatVignetteTimer * 2.2f);
    sf::Uint8 vigAlpha = static_cast<sf::Uint8>(std::min(255.0f, 130.0f * pulse));

    // Khung tang đỏ thẫm phẳng quanh màn hình (thay cho viền gradient)
    sf::Color frameCol(80, 10, 10, vigAlpha);
    TQ::fillRect(window, 0.0f, 0.0f, 1200.0f, 14.0f, frameCol);
    TQ::fillRect(window, 0.0f, 786.0f, 1200.0f, 14.0f, frameCol);
    TQ::fillRect(window, 0.0f, 14.0f, 14.0f, 772.0f, frameCol);
    TQ::fillRect(window, 1186.0f, 14.0f, 14.0f, 772.0f, frameCol);

    // 2. Render falling embers and ash particles
    for (const auto& p : defeatParticles) {
        float fVal = 0.65f + 0.35f * std::sin(p.flickerPhase);
        sf::Uint8 a = static_cast<sf::Uint8>(std::min(255.0f, std::max(0.0f, p.alpha * fVal)));
        sf::Color c = p.baseColor;
        c.a = a;

        sf::RectangleShape shape(sf::Vector2f(p.size, p.size * 0.7f));
        shape.setOrigin(p.size / 2.0f, (p.size * 0.7f) / 2.0f);
        shape.setPosition(p.pos);
        shape.setRotation(p.rot);
        shape.setFillColor(c);
        window.draw(shape);
    }
}

void GameManager::chuyenTitleSubMenu(TitleSubMenu sub) {
    titleSubMenu = sub;
    titleMenuIndex = 0;
}

void GameManager::khoiTaoTitleButtons() {
    titleButtons.clear();
    titleButtons.resize(static_cast<size_t>(TitleBtn::COUNT));
    auto make = [this](TitleBtn id, std::function<void()> action) {
        // Nhãn rỗng: chữ và ấn triện do veTitleScreen() vẽ; Button lo vị trí + hover + click.
        titleButtons[static_cast<size_t>(id)] = std::make_unique<Button>(
            0.0f, 0.0f, 0.0f, 0.0f, "", fontBold, [this, action]() {
                soundManager.play(SoundType::CLICK);
                action();
            });
    };

    make(TitleBtn::START,     [this]() { chuyenTitleSubMenu(TitleSubMenu::PLAY_LOAD); });
    make(TitleBtn::PLAY,      [this]() { chuyenTitleSubMenu(TitleSubMenu::MODE_SELECT); });
    make(TitleBtn::LOAD,      [this]() {
        trangThaiTruocLoad = TrangThai::TITLE_SCREEN;
        capNhatThongTinSlots();
        laCheDoLuu = false;
        capNhatNhanNut();
        trangThai = TrangThai::LOAD_MENU;
    });
    make(TitleBtn::REPLAY,    [this]() {
        khoiTaoReplayMenu();
        trangThai = TrangThai::REPLAY_MENU;
    });
    make(TitleBtn::BACK,      [this]() { chuyenTitleSubMenu(TitleSubMenu::MAIN_START); });
    make(TitleBtn::PVP,       [this]() {
        pvpRollBanner = "";
        pvpSetupStep = 1;
        playSetupMode = 1;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVP_SETUP;
    });
    make(TitleBtn::PVAI,      [this]() {
        aiRollBanner = "";
        playSetupMode = 0;
        khoiTaoPlaySetupButtons();
        trangThai = TrangThai::PVAI_SETUP;
    });
    make(TitleBtn::ONLINE,    [this]() {
        netManager.disconnect();
        onlineHandshakeSent = false;
        onlineHandshakeDone = false;
        khoiTaoOnlineSetupButtons();
        trangThai = TrangThai::ONLINE_SETUP;
    });
    make(TitleBtn::MODE_BACK, [this]() { chuyenTitleSubMenu(TitleSubMenu::PLAY_LOAD); });
    make(TitleBtn::SETTINGS,  [this]() { moMenuCaiDat(TrangThai::TITLE_SCREEN); });
    make(TitleBtn::SOUND,     [this]() {
        soundManager.setBgmBat(!soundManager.getBgmBat());
        luuCaiDat();
        hienToast(Loc::tr(soundManager.getBgmBat() ? UiText::BGM_ON : UiText::BGM_OFF));
    });
    make(TitleBtn::INFO,      [this]() {
        trangThaiTruocIntro = TrangThai::TITLE_SCREEN;
        trangThai = TrangThai::INTRODUCTION_MENU;
    });
}

std::vector<GameManager::TitleBtn> GameManager::titleNutMenuCon() const {
    switch (titleSubMenu) {
        case TitleSubMenu::MAIN_START:  return { TitleBtn::START };
        case TitleSubMenu::PLAY_LOAD:   return { TitleBtn::PLAY, TitleBtn::LOAD, TitleBtn::REPLAY, TitleBtn::BACK };
        case TitleSubMenu::MODE_SELECT: return { TitleBtn::PVP, TitleBtn::PVAI, TitleBtn::ONLINE, TitleBtn::MODE_BACK };
    }
    return {};
}

std::vector<GameManager::TitleBtn> GameManager::titleNutDangHien() const {
    std::vector<TitleBtn> v = { TitleBtn::SETTINGS, TitleBtn::SOUND, TitleBtn::INFO };
    for (TitleBtn b : titleNutMenuCon()) v.push_back(b);
    return v;
}

void GameManager::capNhatHoverTitleScreen(const sf::Vector2i& viTri) {
    if (titleButtons.empty()) return;
    for (auto& b : titleButtons) b->setHovered(false);
    for (TitleBtn id : titleNutDangHien()) titleBtn(id).update(viTri);

    const auto menu = titleNutMenuCon();
    for (size_t i = 0; i < menu.size(); ++i) {
        if (titleBtn(menu[i]).isHovered()) titleMenuIndex = static_cast<int>(i);
    }
}

void GameManager::xuLyClickTitleScreen(const sf::Vector2i& viTri) {
    if (titleButtons.empty()) return;
    // Nút góc trước, rồi nút menu con; chỉ một nút nhận click.
    for (TitleBtn id : titleNutDangHien()) {
        Button& b = titleBtn(id);
        if (b.contains(viTri)) {
            b.triggerClick();
            return;
        }
    }
}

void GameManager::veTitleScreen() {
    auto& am = AssetManager::get();
    bool isVi = (Loc::getLanguage() == Language::TIENG_VIET);

    // 1. Bảng hiệu treo Tam Quốc: "Cờ Tướng" + dòng mở đầu của Tam Quốc diễn nghĩa
    {
        const sf::FloatRect plaque(330.0f, 58.0f, 540.0f, 132.0f);
        TQ::hangingPlaque(window, plaque);

        sf::Text titleText;
        titleText.setFont(isVi ? fontVnBold : fontEnBold);
        titleText.setString(toUtf8(Loc::tr(UiText::CHINESE_CHESS)));
        titleText.setCharacterSize(isVi ? 52 : 42);
        titleText.setStyle(sf::Text::Bold);
        sf::FloatRect tb = titleText.getLocalBounds();
        titleText.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        titleText.setFillColor(sf::Color(0, 0, 0, 200));
        titleText.setPosition(603.0f, 113.0f);
        window.draw(titleText);
        titleText.setFillColor(TQ::GOLD);
        titleText.setPosition(600.0f, 110.0f);
        window.draw(titleText);

        sf::Text sub;
        sub.setFont(isVi ? fontVnBold : fontEnBold);
        sub.setString(toUtf8(Loc::tr(UiText::THE_EMPIRE_LONG_DIVIDED_MUST_UNITE_LONG)));
        sub.setCharacterSize(14);
        sf::FloatRect sb = sub.getLocalBounds();
        sub.setOrigin(std::round(sb.left + sb.width / 2.0f), std::round(sb.top + sb.height / 2.0f));
        sub.setFillColor(TQ::MUTED);
        sub.setPosition(600.0f, 160.0f);
        window.draw(sub);
    }

    // 2. Nút lệnh phẳng. Menu con (Chơi / Chế độ) dùng bố cục của menu tạm dừng:
    //    cờ hiệu đỏ son dọc bên trái (chữ Hán), cột lệnh bên phải, mỗi nút có ấn triện chữ Hán.
    const float titleBtnH = 52.0f;
    auto drawTitleButton = [&](sf::Vector2f center, float btnW, TQ::ButtonKind kind, const wchar_t* seal,
                               const std::string& labelText, bool keySelected, Button& btn) {
        const sf::FloatRect outRect(center.x - btnW / 2.0f, center.y - titleBtnH / 2.0f, btnW, titleBtnH);
        btn.setPosition(outRect.left, outRect.top);
        btn.setSize(outRect.width, outRect.height);
        const bool hovered = keySelected || btn.isHovered();
        TQ::flatButton(window, outRect, kind, hovered, true);

        if (seal) {
            const float q = titleBtnH - 16.0f;
            veAnTrienHan(sf::FloatRect(outRect.left + 9.0f, outRect.top + 8.0f, q, q), seal, 24,
                         kind == TQ::ButtonKind::DANGER ? TQ::RED_TEXT : TQ::GOLD, hovered);
        }

        sf::Text btnText;
        btnText.setFont(isVi ? fontVnBold : fontEnBold);
        btnText.setStyle(sf::Text::Bold);
        const float textRoom = btnW - (seal ? 110.0f : 40.0f);
        TextFit::fitToBox(btnText, toUtf8(labelText), textRoom, titleBtnH - 8.0f, 22, 14, 1);
        sf::FloatRect bb = btnText.getLocalBounds();
        const float tcx = center.x + (seal ? 18.0f : 0.0f);
        btnText.setOrigin(std::round(bb.left + bb.width / 2.0f), std::round(bb.top + bb.height / 2.0f));
        btnText.setFillColor(sf::Color(0, 0, 0, 170));
        btnText.setPosition(std::round(tcx) + 1.0f, std::round(center.y) + 1.0f);
        window.draw(btnText);
        btnText.setFillColor(TQ::buttonColors(kind, hovered, true).text);
        btnText.setPosition(std::round(tcx), std::round(center.y));
        window.draw(btnText);
    };

    // Bảng quân lệnh: 4 nút lệnh vừa vặn gọn gàng
    const sf::FloatRect cmdBoard(330.0f, 206.0f, 540.0f, 404.0f);
    const float flagW = 112.0f;
    const float colX = cmdBoard.left + flagW + 34.0f;                     // 476
    const float colW = cmdBoard.left + cmdBoard.width - 28.0f - colX;     // 366
    const float colCx = colX + colW / 2.0f;
    const float cmdRow0 = cmdBoard.top + 128.0f;
    const float cmdStep = 60.0f;
    auto boardText = [&](const std::string& s, unsigned size, sf::Color col, float x, float y, bool center) {
        sf::Text tx;
        tx.setFont(isVi ? fontVnBold : fontEnBold);
        tx.setString(toUtf8(s));
        tx.setCharacterSize(size);
        tx.setStyle(sf::Text::Bold);
        sf::FloatRect b = tx.getLocalBounds();
        while (b.width > colW && size > 10) { tx.setCharacterSize(--size); b = tx.getLocalBounds(); }
        tx.setOrigin(std::round(center ? b.left + b.width / 2.0f : b.left), std::round(b.top + b.height / 2.0f));
        tx.setFillColor(TQ::SHADOW);
        tx.setPosition(std::round(x) + 2.0f, std::round(y) + 2.0f);
        window.draw(tx);
        tx.setFillColor(col);
        tx.setPosition(std::round(x), std::round(y));
        window.draw(tx);
    };
    auto drawCommandBoard = [&](const wchar_t* g1, const wchar_t* g2, const char* fb1, const char* fb2,
                                const std::string& flagCaption, const std::string& heading,
                                const std::string& sub) {
        TQ::lacquerPanel(window, cmdBoard);
        const sf::FloatRect flag(cmdBoard.left + 16.0f, cmdBoard.top + 22.0f, flagW, cmdBoard.height - 44.0f);
        float below = veCoHieuDoc(flag, g1, g2, fb1, fb2, 50);
        const float fcx = flag.left + flag.width / 2.0f;
        sf::Text cap;
        cap.setFont(isVi ? fontVnBold : fontEnBold);
        cap.setString(toUtf8(flagCaption));
        cap.setCharacterSize(13);
        cap.setStyle(sf::Text::Bold);
        sf::FloatRect cb = cap.getLocalBounds();
        cap.setOrigin(std::round(cb.left + cb.width / 2.0f), std::round(cb.top + cb.height / 2.0f));
        cap.setPosition(std::round(fcx), std::round(below + 22.0f));
        cap.setFillColor(TQ::IVORY);
        window.draw(cap);

        boardText(heading, 22, TQ::GOLD, colX, cmdBoard.top + 42.0f, false);
        boardText(sub, 13, TQ::MUTED, colX, cmdBoard.top + 70.0f, false);
        TQ::fillRect(window, colX, cmdBoard.top + 86.0f, colW, 1.0f, TQ::BRONZE_DIM);
        TQ::fillRect(window, colX, cmdBoard.top + 85.0f, 48.0f, 3.0f, TQ::BRONZE);
        boardText(Loc::tr(UiText::UP_DOWN_SELECT_ENTER_CONFIRM_ESC_BACK),
                  12, TQ::MUTED, colCx, cmdBoard.top + cmdBoard.height - 26.0f, true);
    };

    if (titleSubMenu == TitleSubMenu::MAIN_START) {
        drawTitleButton(sf::Vector2f(600.0f, 338.0f), 300.0f, TQ::ButtonKind::PRIMARY, nullptr,
                        Loc::tr(UiText::START),
                        titleMenuIndex == 0, titleBtn(TitleBtn::START));
    } else if (titleSubMenu == TitleSubMenu::PLAY_LOAD) {
        drawCommandBoard(L"軍", L"令", "QUÂN", "LỆNH", Loc::tr(UiText::MARCH),
                         Loc::tr(UiText::ORDERS),
                         Loc::tr(UiText::THE_GENERAL_ISSUES_HIS_ORDERS));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0), colW, TQ::ButtonKind::PRIMARY, L"戰",
                        Loc::tr(UiText::PLAY_2),
                        titleMenuIndex == 0, titleBtn(TitleBtn::PLAY));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep), colW, TQ::ButtonKind::PRIMARY, L"卷",
                        Loc::tr(UiText::LOAD_GAME_2),
                        titleMenuIndex == 1, titleBtn(TitleBtn::LOAD));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep * 2.0f), colW, TQ::ButtonKind::PRIMARY, L"錄",
                        isVi ? "Xem lại ván đấu" : "Match Replay",
                        titleMenuIndex == 2, titleBtn(TitleBtn::REPLAY));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep * 3.0f), colW, TQ::ButtonKind::SECONDARY, L"歸",
                        Loc::tr(UiText::BACK),
                        titleMenuIndex == 3, titleBtn(TitleBtn::BACK));
    } else if (titleSubMenu == TitleSubMenu::MODE_SELECT) {
        drawCommandBoard(L"佈", L"陣", "BỐ", "TRẬN", Loc::tr(UiText::DEPLOY),
                         Loc::tr(UiText::CHOOSE_BATTLE),
                         Loc::tr(UiText::PICK_YOUR_OPPONENT));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0), colW, TQ::ButtonKind::PRIMARY, L"對",
                        Loc::tr(UiText::TWO_PLAYERS_PVP_2),
                        titleMenuIndex == 0, titleBtn(TitleBtn::PVP));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep), colW, TQ::ButtonKind::PRIMARY, L"機",
                        Loc::tr(UiText::PLAY_VS_AI),
                        titleMenuIndex == 1, titleBtn(TitleBtn::PVAI));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep * 2.0f), colW, TQ::ButtonKind::BLUE, L"聯",
                        isVi ? "Đấu Trực Tuyến (Online)" : "Online Match (LAN/TCP)",
                        titleMenuIndex == 2, titleBtn(TitleBtn::ONLINE));
        drawTitleButton(sf::Vector2f(colCx, cmdRow0 + cmdStep * 3.0f), colW, TQ::ButtonKind::SECONDARY, L"歸",
                        Loc::tr(UiText::BACK),
                        titleMenuIndex == 3, titleBtn(TitleBtn::MODE_BACK));
    }

    // 3. Corner Action Buttons (Settings, Sound, Info)
    auto drawCircularButton = [this](sf::Vector2f center, float radius, Button& btn) {
        // Ấn triện vuông đỏ son (thay nút tròn); Button giữ vùng bấm
        btn.setPosition(center.x - radius, center.y - radius);
        btn.setSize(radius * 2.0f, radius * 2.0f);
        TQ::sealButton(window, center, radius, btn.isHovered());
    };

    // Button 1: Settings (Bottom-Left: 52, 735)
    drawCircularButton(sf::Vector2f(52.0f, 735.0f), 24.0f, titleBtn(TitleBtn::SETTINGS));
    auto& assetMgr = AssetManager::get();
    if (assetMgr.texture(TextureId::TB_ICON_GEAR_01A).getSize().x > 0) {
        sf::Sprite gearSp(assetMgr.texture(TextureId::TB_ICON_GEAR_01A));
        float gw = static_cast<float>(assetMgr.texture(TextureId::TB_ICON_GEAR_01A).getSize().x);
        float gh = static_cast<float>(assetMgr.texture(TextureId::TB_ICON_GEAR_01A).getSize().y);
        gearSp.setOrigin(gw / 2.0f, gh / 2.0f);
        gearSp.setPosition(52.0f, 735.0f);
        float gScale = (titleBtn(TitleBtn::SETTINGS).isHovered() ? 1.9f : 1.75f);
        gearSp.setScale(gScale, gScale);
        gearSp.setColor(titleBtn(TitleBtn::SETTINGS).isHovered() ? sf::Color(255, 244, 214) : TQ::IVORY);
        window.draw(gearSp);
    }

    // Button 2: Sound (Bottom-Left: 116, 735) - Quick BGM Toggle
    drawCircularButton(sf::Vector2f(116.0f, 735.0f), 24.0f, titleBtn(TitleBtn::SOUND));
    bool bgmOn = soundManager.getBgmBat();
    {
        sf::Color iconCol = titleBtn(TitleBtn::SOUND).isHovered() ? sf::Color(255, 244, 214) : TQ::IVORY;
        if (!bgmOn) iconCol = TQ::MUTED;

        // Speaker box (body)
        sf::RectangleShape spkBox(sf::Vector2f(6.0f, 10.0f));
        spkBox.setPosition(108.0f, 730.0f);
        spkBox.setFillColor(iconCol);
        window.draw(spkBox);

        // Speaker cone
        sf::ConvexShape spkCone;
        spkCone.setPointCount(4);
        spkCone.setPoint(0, sf::Vector2f(114.0f, 730.0f));
        spkCone.setPoint(1, sf::Vector2f(121.0f, 725.0f));
        spkCone.setPoint(2, sf::Vector2f(121.0f, 745.0f));
        spkCone.setPoint(3, sf::Vector2f(114.0f, 740.0f));
        spkCone.setFillColor(iconCol);
        window.draw(spkCone);

        if (bgmOn) {
            // Sound wave 1
            sf::RectangleShape w1a(sf::Vector2f(2.0f, 6.0f));
            w1a.setPosition(125.0f, 729.0f);
            w1a.setRotation(25.0f);
            w1a.setFillColor(iconCol);
            window.draw(w1a);

            sf::RectangleShape w1b(sf::Vector2f(2.0f, 6.0f));
            w1b.setPosition(125.0f, 736.0f);
            w1b.setRotation(-25.0f);
            w1b.setFillColor(iconCol);
            window.draw(w1b);

            // Sound wave 2
            sf::RectangleShape w2a(sf::Vector2f(2.0f, 8.0f));
            w2a.setPosition(129.0f, 727.0f);
            w2a.setRotation(25.0f);
            w2a.setFillColor(iconCol);
            window.draw(w2a);

            sf::RectangleShape w2b(sf::Vector2f(2.0f, 8.0f));
            w2b.setPosition(129.0f, 737.0f);
            w2b.setRotation(-25.0f);
            w2b.setFillColor(iconCol);
            window.draw(w2b);
        } else {
            // Mute red diagonal slash
            sf::RectangleShape slash(sf::Vector2f(28.0f, 2.5f));
            slash.setOrigin(14.0f, 1.25f);
            slash.setPosition(116.0f, 735.0f);
            slash.setRotation(-40.0f);
            slash.setFillColor(TQ::GOLD);
            window.draw(slash);
        }
    }

    // Button 3: Info (Bottom-Right: 1148, 735)
    drawCircularButton(sf::Vector2f(1148.0f, 735.0f), 24.0f, titleBtn(TitleBtn::INFO));
    {
        sf::Text infoText;
        infoText.setFont(fontBold);
        infoText.setString("i");
        infoText.setCharacterSize(titleBtn(TitleBtn::INFO).isHovered() ? 26 : 24);
        infoText.setStyle(sf::Text::Bold | sf::Text::Italic);
        infoText.setFillColor(titleBtn(TitleBtn::INFO).isHovered() ? sf::Color(255, 244, 214) : TQ::IVORY);
        sf::FloatRect ib = infoText.getLocalBounds();
        infoText.setOrigin(std::round(ib.left + ib.width / 2.0f), std::round(ib.top + ib.height / 2.0f));
        infoText.setPosition(1148.0f, 734.0f);
        window.draw(infoText);
    }

    // Tooltips on hover for Corner Buttons
    if (titleBtn(TitleBtn::SETTINGS).isHovered()) {
        std::string tipStr = Loc::tr(UiText::SETTINGS_S);
        sf::Text tipTxt;
        tipTxt.setFont(isVi ? fontVnBold : fontEnBold);
        tipTxt.setString(toUtf8(tipStr));
        tipTxt.setCharacterSize(13);
        tipTxt.setFillColor(sf::Color(255, 235, 140));
        sf::FloatRect tb = tipTxt.getLocalBounds();
        tipTxt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        tipTxt.setPosition(52.0f, 692.0f);

        sf::RectangleShape tipBg(sf::Vector2f(tb.width + 16.0f, 24.0f));
        tipBg.setOrigin(std::round((tb.width + 16.0f) / 2.0f), 12.0f);
        tipBg.setPosition(52.0f, 692.0f);
        tipBg.setFillColor(sf::Color(22, 15, 10, 235));
        tipBg.setOutlineThickness(1.0f);
        tipBg.setOutlineColor(sf::Color(210, 170, 75));

        window.draw(tipBg);
        window.draw(tipTxt);
    }

    if (titleBtn(TitleBtn::SOUND).isHovered()) {
        std::string tipStr = Loc::tr(UiText::MUSIC_BGM_M);
        sf::Text tipTxt;
        tipTxt.setFont(isVi ? fontVnBold : fontEnBold);
        tipTxt.setString(toUtf8(tipStr));
        tipTxt.setCharacterSize(13);
        tipTxt.setFillColor(sf::Color(255, 235, 140));
        sf::FloatRect tb = tipTxt.getLocalBounds();
        tipTxt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        tipTxt.setPosition(116.0f, 692.0f);

        sf::RectangleShape tipBg(sf::Vector2f(tb.width + 16.0f, 24.0f));
        tipBg.setOrigin(std::round((tb.width + 16.0f) / 2.0f), 12.0f);
        tipBg.setPosition(116.0f, 692.0f);
        tipBg.setFillColor(sf::Color(22, 15, 10, 235));
        tipBg.setOutlineThickness(1.0f);
        tipBg.setOutlineColor(sf::Color(210, 170, 75));

        window.draw(tipBg);
        window.draw(tipTxt);
    }

    if (titleBtn(TitleBtn::INFO).isHovered()) {
        std::string tipStr = Loc::tr(UiText::INFO_I);
        sf::Text tipTxt;
        tipTxt.setFont(isVi ? fontVnBold : fontEnBold);
        tipTxt.setString(toUtf8(tipStr));
        tipTxt.setCharacterSize(13);
        tipTxt.setFillColor(sf::Color(255, 235, 140));
        sf::FloatRect tb = tipTxt.getLocalBounds();
        tipTxt.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
        tipTxt.setPosition(1148.0f, 692.0f);

        sf::RectangleShape tipBg(sf::Vector2f(tb.width + 16.0f, 24.0f));
        tipBg.setOrigin(std::round((tb.width + 16.0f) / 2.0f), 12.0f);
        tipBg.setPosition(1148.0f, 692.0f);
        tipBg.setFillColor(sf::Color(22, 15, 10, 235));
        tipBg.setOutlineThickness(1.0f);
        tipBg.setOutlineColor(sf::Color(210, 170, 75));

        window.draw(tipBg);
        window.draw(tipTxt);
    }
}


