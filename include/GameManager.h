#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <memory>
#include <string>
#include <future>
#include <cstdint>

#include "BanCo.h"
#include "Menu.h"
#include "SoundManager.h"
#include "ChessAI.h"
#include "Localization.h"
#include "KeyConfig.h"
#include "TextInput.h"
#include "Slider.h"
#include "Atmosphere.h"
#include "TurnOrderRandomizer.h"

enum class TrangThai {
    TITLE_SCREEN,
    MENU_CHINH,
    PLAY_SUBMENU,
    PVP_SETUP,
    PVAI_SETUP,
    RANDOM_LUOT,
    LOAD_MENU,
    SETTINGS_MENU,
    KEYBINDING_MENU,
    INTRODUCTION_MENU,
    DANG_CHOI
};

enum class CheDoChoi {
    DEMO_2XE_2VOI,
    HAI_NGUOI,
    VOI_MAY
};

enum class KetThucLyDo {
    CHUA_KET_THUC,
    CHIEU_BI,
    KHON_BI,
    DAU_HANG,
    HET_GIO,
    HOA_THOA_THUAN,
    HOA_LAP_LAI
};

enum class SettingsTab {
    SOUND,
    GAMEPLAY,
    LANGUAGE,
    CONTROLS,
    AUDIO = SOUND,
    GRAPHICS = GAMEPLAY
};

enum class BoardTheme {
    CLASSIC_WOOD,
    IMPERIAL_JADE,
    MIDNIGHT_INK,
    WARM_BAMBOO
};

enum class PieceStyle {
    REALISTIC_WOOD,
    VIETNAMESE,
    SHORT_CODE,
    INTERNATIONAL
};

enum class TitleSubMenu {
    MAIN_START,
    PLAY_LOAD,
    MODE_SELECT
};

struct SaveSlotInfo {
    bool tonTai;
    std::string thoiGian;
    std::string tenCheDo;
    std::string tenDo;
    std::string tenDen;
    int soNuoc;
    Mau luot;
};

class GameManager {
private:
    sf::RenderWindow window;
    sf::Font font;
    sf::Font fontBold;
    sf::Font fontEn;
    sf::Font fontEnBold;
    sf::Font fontVn;
    sf::Font fontVnBold;
    sf::Font fontHan;
    
    TrangThai trangThai;
    CheDoChoi cheDoChoi;
    BanCo banCo;
    SoundManager soundManager;
    KeyConfig keyConfig;
    KeyAction rebindingAction;

    // Settings state
    SettingsTab activeSettingsTab;
    bool settingsDetailOpen;
    float settingsSlideProgress;
    BoardTheme boardTheme;
    PieceStyle pieceStyle;
    bool hienGoiY;
    bool hienNuocDiCuoi;
    bool hienToaDo;
    bool fullscreenMode;
    bool aiThinkRealistic;
    bool checkAlarmSound;
    
    // Menus
    Menu menuChinh;
    Menu menuPlaySub;
    Menu menuLoad;
    Menu menuSettings;
    Menu menuKeybinding;
    Menu menuIntro;

    // Play setup mode
    int playSetupMode;
    std::vector<std::unique_ptr<Button>> playSetupButtons;
    void khoiTaoPlaySetupButtons();
    void vePlaySetup();
    void vePieceStylePreview(sf::RenderWindow& win, float x, float y, float w, float h);
    void veBoardThemePreview(sf::RenderWindow& win, float x, float y, float w, float h);
    void veDongHoCat(sf::RenderWindow& win, sf::Vector2f center, float h);
    void xuLyClickPlaySetup(const sf::Vector2i& viTri);

    // Settings buttons
    std::vector<std::unique_ptr<Button>> settingsTabButtons;
    std::unique_ptr<Button> settingsCloseBtn;
    std::unique_ptr<Button> settingsCollapseBtn;
    std::vector<std::unique_ptr<Button>> settingsAudioButtons;
    std::vector<std::unique_ptr<Button>> settingsGraphicsButtons;
    std::vector<std::unique_ptr<Button>> settingsGameplayButtons;
    std::vector<std::unique_ptr<Button>> settingsLanguageButtons;
    std::vector<std::unique_ptr<Button>> settingsControlButtons;
    std::vector<std::unique_ptr<Button>> settingsBottomButtons;
    void moMenuCaiDat(TrangThai trangThaiTruoc);
    void capNhatCaiDat(float dt);
    void capNhatViTriNutCaiDat();
    
    // Atmosphere system
    AtmosphereSystem atmosphere;

    // Turn order randomization
    TurnOrderRandomizer turnRandomizer;

    // Sliders
    std::unique_ptr<Slider> sliderMaster;
    std::unique_ptr<Slider> sliderSfx;
    std::unique_ptr<Slider> sliderBgm;
    std::vector<std::unique_ptr<Button>> soundboardButtons;

    // In-game buttons
    std::vector<std::unique_ptr<Button>> inGameButtons;
    std::vector<std::unique_ptr<Button>> popupButtons;
    std::vector<std::unique_ptr<Button>> inGameMenuButtons;
    bool hienMenuPopUp;
    TrangThai trangThaiTruocSettings;
    TrangThai trangThaiTruocLoad;
    TrangThai trangThaiTruocIntro = TrangThai::TITLE_SCREEN;
    bool matchMenuTuDangChoi = false;
    bool daPhatAmKetThuc = false;
    bool xemBanCoSauKetThuc = false;
    void capNhatFontTheoNgonNgu();
    void phatAmThanhKetThuc();
    
    // Text inputs
    std::unique_ptr<TextInput> inputP1Name;
    std::unique_ptr<TextInput> inputP2Name;
    std::unique_ptr<TextInput> inputAiPlayerName;
    
    // PvP setup state
    int pvpSetupStep; // 1 = P1, 2 = P2
    int p1CharIndex;
    int p2CharIndex;
    int pvpFirstPlayer; // 1 = P1, 2 = P2
    std::string pvpRollBanner;
    
    // PvAI setup state
    int aiPlayerCharIndex;
    DoKho aiDifficulty;
    int aiFirstChoice; // 0 = Player, 1 = AI, 2 = Random
    Mau aiPlayerSide;
    std::string aiRollBanner;
    
    // Player profiles
    std::string tenNguoiChoiDo;
    std::string tenNguoiChoiDen;
    int nhanVatDo;
    int nhanVatDen;
    
    // Save slots
    int selectedSlot;
    std::vector<SaveSlotInfo> slotInfos;
    
    // Game selection state
    std::shared_ptr<QuanCo> quanDangChon;
    std::vector<sf::Vector2i> cacNuocDiHopLe;
    
    // Keyboard cursor
    sf::Vector2i viTriConTro; // (hang, cot)
    
    // Board UI parameters
    float kichThuocO;
    float offsetX;
    float offsetY;
    
    // Match settings
    float thoiGianVanDau; // Match duration
    
    // Chess clocks
    float thoiGianConDo;
    float thoiGianConDen;
    sf::Clock dtClock;
    
    // AI think state
    bool aiDangSuyNghi;
    float thoiGianChoAI;
    std::future<NuocDi> aiFuture;
    uint64_t aiSearchToken;
    uint64_t aiActiveToken;
    
    // Notifications
    std::string toastMessage;
    float toastTimer;
    std::string lyDoKetThuc;
    KetThucLyDo loaiKetThuc;

    // Draw Offer Dialog
    bool hienPopupXinHoa;
    Mau nguoiXinHoa;
    std::unique_ptr<Button> btnAcceptDraw;
    std::unique_ptr<Button> btnDeclineDraw;

    // In-game buttons for Player 2 (Right panel)
    std::vector<std::unique_ptr<Button>> inGameRightButtons;

    // Victory celebration particles
    struct VictoryParticle {
        sf::Vector2f pos;
        sf::Vector2f vel;
        sf::Color color;
        float rot;
        float rotSpeed;
        float size;
    };
    std::vector<VictoryParticle> victoryParticles;
    bool victoryParticlesActive;

    // Defeat melancholic embers & smoke particles
    struct DefeatParticle {
        sf::Vector2f pos;
        sf::Vector2f vel;
        sf::Color baseColor;
        float rot;
        float rotSpeed;
        float size;
        float alpha;
        float flickerSpeed;
        float flickerPhase;
    };
    std::vector<DefeatParticle> defeatParticles;
    bool defeatParticlesActive;
    float defeatVignetteTimer;
    float screenShakeTimer;
    float screenShakeIntensity;

    // Random Turn Order Scene state
    bool isRandomRolling;
    bool rollFinished;
    float rollTimer;
    float rollAngle;
    int rollWinner;
    std::unique_ptr<Button> btnRoll;
    std::unique_ptr<Button> btnStartFromRoll;
    std::unique_ptr<Button> btnReroll;
    std::unique_ptr<Button> btnBackFromRoll;

    // Invalid move feedback & piece shaking animation
    sf::Vector2i viTriNuocDiSai;
    float thoiGianNuocDiSai;
    std::string lyDoNuocDiSai;
    sf::Vector2i viTriQuanRung;
    float thoiGianRungQuan;

    // Pulse animation clock
    sf::Clock bannerPulseClock;

    // Title Screen UI state
    TitleSubMenu titleSubMenu = TitleSubMenu::MAIN_START;
    int titleMenuIndex = 0;

    bool titleBtnStartHovered = false;
    bool titleBtnSettingsHovered = false;
    bool titleBtnSoundHovered = false;
    bool titleBtnInfoHovered = false;
    sf::FloatRect titleStartRect;
    sf::FloatRect titleSettingsRect;
    sf::FloatRect titleSoundRect;
    sf::FloatRect titleInfoRect;

    // Submenu 1: Play & Load
    bool titleBtnPlayHovered = false;
    bool titleBtnLoadHovered = false;
    bool titleBtnBackHovered = false;
    sf::FloatRect titleBtnPlayRect;
    sf::FloatRect titleBtnLoadRect;
    sf::FloatRect titleBtnBackRect;

    // Submenu 2: Game Modes (PvP & PvAI)
    bool titleBtnPvpHovered = false;
    bool titleBtnPvaiHovered = false;
    bool titleBtnModeBackHovered = false;
    sf::FloatRect titleBtnPvpRect;
    sf::FloatRect titleBtnPvaiRect;
    sf::FloatRect titleBtnModeBackRect;

public:
    GameManager();
    ~GameManager();
    
    void khoiTao();
    void chay();
    
private:
    void khoiTaoTatCaMenu();
    void khoiTaoDashboardSettings();
    void capNhatNhanNut();
    void khoiTaoNutTrongGame();
    void khoiTaoNutPopup();
    
    // Config
    void luuCaiDat();
    void docCaiDat();
    void khoiPhucCaiDatMacDinh();
    void apDungCheDoManHinh();
    void capNhatViewManHinh();
    
    // Event handling
    void xuLySuKien();
    void xuLyClickChuot(const sf::Vector2i& viTri);
    void xuLyBanPhim(sf::Keyboard::Key key, bool ctrl);
    void xuLyTextEntered(sf::Uint32 unicode);
    
    // Game flow
    void batDauPvp();
    void batDauPvai();
    void batDauTroChoiMoi(CheDoChoi cheDo);
    void xuLyLuotAI(float dt);
    void capNhatDongHo(float dt);
    
    // In-game actions
    void chonQuan(int hang, int cot);
    void diChuyenQuan(int hang, int cot);
    void tinhCacNuocDiHopLe();
    void thucHienHoanTac();
    void thucHienDiTiep();
    void thucHienDauHang();
    void thucHienDauHang(Mau mau);
    void thucHienXinHoa();
    void thucHienXinHoa(Mau mau);
    void chapNhanHoa();
    void tuChoiHoa();
    void thucHienLuuGame();
    void thucHienLoadGame();
    void quayLaiMenu();
    void moMenuPopUp();
    void dongMenuPopUp();
    
    // Save and load
    void capNhatThongTinSlots();
    void luuVaoSlot(int slotIndex);
    bool docTuSlot(int slotIndex);
    void xoaSlot(int slotIndex);
    std::string layDuongDanSlot(int slotIndex) const;
    
    // Textures
    std::map<std::string, sf::Texture> textureQuanDo;
    std::map<std::string, sf::Texture> textureQuanDen;
    sf::Texture textureBackground;
    sf::Texture texturePlayBg;
    sf::Texture textureBanCo;
    sf::Texture avatarTextures[5];
    bool daTaiTextures;
    bool daTaiAvatarTextures;
    void taiAvatarTextures();
    void taiTextures();
    const sf::Texture* layTextureQuan(const std::string& tenQuan, Mau mau) const;

    // Toast
    void hienToast(const std::string& msg);
    
    // Coordinates
    sf::Vector2i chuyenDoiToaDoManHinhThanhBanCo(const sf::Vector2i& viTriChuot);
    sf::Vector2f chuyenDoiToaDoBanCoThanhManHinh(int hang, int cot);
    std::string layKyHieuQuanTheoStyle(const std::string& tenGoc, Mau mau) const;
    void veAvatarPortrait(sf::Vector2f center, float radius, int charIndex, Mau mau, bool activeGlow = false);
    // Nhân vật của máy: Tư Mã Ý, đổi sang Gia Cát Lượng nếu người chơi đã chọn Tư Mã Ý
    int layNhanVatAI() const { return (aiPlayerCharIndex == 3) ? 1 : 3; }
    std::string xacDinhLyDoNuocDiSai(std::shared_ptr<QuanCo> quan, int hMoi, int cMoi);

    // Random Turn Scene
    void khoiTaoRandomLuotScene();
    void batDauRandomRoll();
    void capNhatRandomRoll(float dt);
    void veRandomLuot();
    
    // Rendering
    void ve();
    void veBanCoTruyenThong();
    void veCacQuanCo();
    void veHighlights();
    void veConTroBanPhim();
    void veThanhBenTrai();
    void veThanhBenPhai();
    void veThanhThongBao();
    void vePopupKetThuc();
    void veBannerXemBanCo();
    void vePopupXinHoa();
    void vePopupNuocDiSai();
    void veVictoryParticles();
    void khoiTaoVictoryParticles();
    void capNhatVictoryParticles(float dt);
    void veDefeatParticles();
    void khoiTaoDefeatParticles();
    void capNhatDefeatParticles(float dt);
    void kichHoatRungManHinh(float thoiGian, float cuongDo);
    void veKhayQuanBiAn(float x, float y, float w, float h, Mau mauQuanBiAn, const std::string& tieuDe);
    void veMenuPopUpInGame();
    // Cờ hiệu đỏ son dọc (đuôi én) với hai chữ Hán; trả về y ngay dưới gạch ngang.
    float veCoHieuDoc(sf::FloatRect r, const wchar_t* g1, const wchar_t* g2,
                      const char* fb1, const char* fb2, unsigned glyphSize);
    // Ấn triện vuông nhỏ chứa một chữ Hán (dùng trên nút lệnh).
    void veAnTrienHan(sf::FloatRect q, const wchar_t* glyph, unsigned size, sf::Color glyphColor, bool hot);
    void veToast();
    
    // Screens
    void veTitleScreen();
    void xuLyClickTitleScreen(const sf::Vector2i& viTri);
    void capNhatHoverTitleScreen(const sf::Vector2i& viTri);
    void veMenuChinh();
    void vePlaySubmenu();
    void veLoadMenu();
    void veSettingsMenu();
    void veKeybindingMenu();
    void veIntroMenu();
};
