#include "GameManager.h"
#include "FantasyUI.h"
#include "AssetManager.h"
#include "TamQuocTheme.h"
#include "TextFit.h"
#include <cmath>
#include <chrono>
#include <algorithm>
#include <cstdlib>

// ============================================================================
// 1. MOVE, CAPTURE & FLIP ANIMATIONS
// ============================================================================

void GameManager::batDauHieuUngNuocDi(int hBD, int cBD, int hKT, int cKT,
                                      std::shared_ptr<QuanCo> piece,
                                      std::shared_ptr<QuanCo> captured,
                                      bool isFlip, bool capFaceDown) {
    if (!piece) return;

    // If a previous animation was still running, finalize it cleanly
    moveAnim = PieceMoveAnim();
    moveAnim.active = true;
    moveAnim.piece = piece;
    moveAnim.fromPos = chuyenDoiToaDoBanCoThanhManHinh(hBD, cBD);
    moveAnim.toPos = chuyenDoiToaDoBanCoThanhManHinh(hKT, cKT);
    moveAnim.targetH = hKT;
    moveAnim.targetC = cKT;
    moveAnim.elapsed = 0.0f;
    moveAnim.duration = isFlip ? 0.30f : 0.22f;
    moveAnim.isFlip = isFlip;
    moveAnim.triggeredCapture = false;
    moveAnim.capturedPiece = captured;
    moveAnim.capturedWasFaceDown = capFaceDown;
}

void GameManager::capNhatHieuUngDiChuyen(float dt) {
    if (moveAnim.active) {
        moveAnim.elapsed += dt;
        float t = std::min(1.0f, moveAnim.elapsed / std::max(0.01f, moveAnim.duration));

        // Trigger capture impact burst right as moving piece arrives (t >= 0.72)
        if (moveAnim.capturedPiece && !moveAnim.triggeredCapture && t >= 0.72f) {
            moveAnim.triggeredCapture = true;
            captureBurst.active = true;
            captureBurst.piece = moveAnim.capturedPiece;
            captureBurst.pos = moveAnim.toPos;
            captureBurst.elapsed = 0.0f;
            captureBurst.duration = 0.30f;
            captureBurst.wasFaceDown = moveAnim.capturedWasFaceDown;

            // Spawn crimson/gold spark particles radiating from impact
            captureSparks.clear();
            const int sparkCount = 16;
            for (int i = 0; i < sparkCount; ++i) {
                float angle = (static_cast<float>(i) / static_cast<float>(sparkCount)) * 6.2831853f
                              + static_cast<float>(rand() % 100) * 0.004f;
                float speed = 75.0f + static_cast<float>(rand() % 115);
                CaptureSparkParticle p;
                p.pos = moveAnim.toPos;
                p.vel = sf::Vector2f(std::cos(angle) * speed, std::sin(angle) * speed);
                p.color = (i % 2 == 0) ? TQ::GOLD : sf::Color(235, 86, 62);
                p.size = 3.0f + static_cast<float>(rand() % 4);
                p.life = 0.0f;
                p.maxLife = 0.28f + static_cast<float>(rand() % 16) * 0.01f;
                captureSparks.push_back(p);
            }

            // Subtle micro-shake when capturing high-value pieces
            std::string capTen = moveAnim.capturedPiece->layTen();
            if (capTen == "Xe" || capTen == "Phao" || capTen == "Ma") {
                kichHoatRungManHinh(0.14f, 3.5f);
            }
        }

        if (moveAnim.elapsed >= moveAnim.duration) {
            moveAnim.active = false;
            moveAnim.piece = nullptr;
            moveAnim.capturedPiece = nullptr;
        }
    }

    if (captureBurst.active) {
        captureBurst.elapsed += dt;
        if (captureBurst.elapsed >= captureBurst.duration) {
            captureBurst.active = false;
            captureBurst.piece = nullptr;
        }
    }

    if (!captureSparks.empty()) {
        for (auto& p : captureSparks) {
            p.life += dt;
            p.pos += p.vel * dt;
            p.vel *= 0.92f;
        }
        captureSparks.erase(
            std::remove_if(captureSparks.begin(), captureSparks.end(),
                           [](const CaptureSparkParticle& p) { return p.life >= p.maxLife; }),
            captureSparks.end());
    }
}

void GameManager::veHieuUngDiChuyen() {
    // 1. Captured piece still sitting at target before impact, OR dissolving after impact
    if (moveAnim.active && moveAnim.capturedPiece && !moveAnim.triggeredCapture) {
        veMotQuanCo(moveAnim.toPos, moveAnim.capturedPiece, 1.0f, 1.0f, 255, moveAnim.capturedWasFaceDown);
    }

    if (captureBurst.active && captureBurst.piece) {
        float t = std::min(1.0f, captureBurst.elapsed / std::max(0.01f, captureBurst.duration));
        float shrink = 1.0f - t * 0.55f;
        sf::Uint8 alpha = static_cast<sf::Uint8>(255.0f * (1.0f - t));
        veMotQuanCo(captureBurst.pos, captureBurst.piece, shrink, shrink, alpha, captureBurst.wasFaceDown);

        // Expanding bronze/crimson shockwave ring
        float ringR = 26.0f + t * 34.0f;
        sf::CircleShape ring(ringR);
        ring.setOrigin(ringR, ringR);
        ring.setPosition(captureBurst.pos);
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineThickness(3.0f * (1.0f - t * 0.6f));
        ring.setOutlineColor(sf::Color(232, 196, 108, static_cast<sf::Uint8>(220.0f * (1.0f - t))));
        window.draw(ring);
    }

    // 2. Capture spark particles
    for (const auto& p : captureSparks) {
        float ratio = 1.0f - std::min(1.0f, p.life / std::max(0.01f, p.maxLife));
        sf::RectangleShape sq(sf::Vector2f(p.size * ratio, p.size * ratio));
        sq.setOrigin(sq.getSize().x / 2.0f, sq.getSize().y / 2.0f);
        sq.setPosition(p.pos);
        sf::Color c = p.color;
        c.a = static_cast<sf::Uint8>(255.0f * ratio);
        sq.setFillColor(c);
        window.draw(sq);
    }

    // 3. Moving / Flipping piece on top of everything
    if (moveAnim.active && moveAnim.piece) {
        float t = std::min(1.0f, moveAnim.elapsed / std::max(0.01f, moveAnim.duration));
        // Cubic ease-out
        float ease = 1.0f - std::pow(1.0f - t, 3.0f);
        sf::Vector2f curPos(
            moveAnim.fromPos.x + (moveAnim.toPos.x - moveAnim.fromPos.x) * ease,
            moveAnim.fromPos.y + (moveAnim.toPos.y - moveAnim.fromPos.y) * ease
        );

        // Parabolic lift arc
        float arc = std::sin(t * 3.14159265f);
        curPos.y -= arc * 10.0f;
        float liftScale = 1.0f + arc * 0.13f;
        float shadowExtra = arc * 8.0f;

        // Horizontal 3D flip effect when revealing a hidden piece in Cờ Úp
        float flipScaleX = liftScale;
        bool showBackFace = false;
        if (moveAnim.isFlip) {
            float flipCos = std::cos(t * 3.14159265f);
            flipScaleX = std::max(0.08f, std::abs(flipCos)) * liftScale;
            showBackFace = (t < 0.5f);

            // Golden reveal flash ring right after midpoint
            if (t >= 0.45f) {
                float ft = (t - 0.45f) / 0.55f;
                float fr = 24.0f + ft * 22.0f;
                sf::CircleShape glow(fr);
                glow.setOrigin(fr, fr);
                glow.setPosition(curPos);
                glow.setFillColor(sf::Color::Transparent);
                glow.setOutlineThickness(2.5f);
                glow.setOutlineColor(sf::Color(255, 224, 128, static_cast<sf::Uint8>(220.0f * (1.0f - ft))));
                window.draw(glow);
            }
        }

        veMotQuanCo(curPos, moveAnim.piece, flipScaleX, liftScale, 255, showBackFace, shadowExtra);
    }
}

// ============================================================================
// 2. ONLINE MULTIPLAYER (TCP / LAN VIA SFML NETWORK)
// ============================================================================

void GameManager::khoiTaoOnlineSetupButtons() {
    onlineSetupButtons.clear();
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(vi, true);

    const float frameX = 160.0f;
    const float frameY = 92.0f;
    const float frameW = 880.0f;

    // Role selector tabs: Host (Red) vs Join (Black)
    const float tabY = frameY + 78.0f;
    const float tabW = 260.0f;
    const float tabH = 42.0f;
    const float tab1X = frameX + frameW / 2.0f - tabW - 14.0f;
    const float tab2X = frameX + frameW / 2.0f + 14.0f;

    auto btnHostTab = std::make_unique<Button>(tab1X, tabY, tabW, tabH,
        vi ? "Tạo Phòng (Chủ Phòng - Đỏ)" : "Host Room (Red - 1st)", fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        netManager.disconnect();
        onlineSetupTab = 0;
        khoiTaoOnlineSetupButtons();
    });
    btnHostTab->setCharacterSize(14);
    btnHostTab->setKind(onlineSetupTab == 0 ? TQ::ButtonKind::PRIMARY : TQ::ButtonKind::SECONDARY);
    onlineSetupButtons.push_back(std::move(btnHostTab));

    auto btnJoinTab = std::make_unique<Button>(tab2X, tabY, tabW, tabH,
        vi ? "Vào Phòng (Khách - Đen)" : "Join Room (Black - 2nd)", fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        netManager.disconnect();
        onlineSetupTab = 1;
        khoiTaoOnlineSetupButtons();
    });
    btnJoinTab->setCharacterSize(14);
    btnJoinTab->setKind(onlineSetupTab == 1 ? TQ::ButtonKind::BLUE : TQ::ButtonKind::SECONDARY);
    onlineSetupButtons.push_back(std::move(btnJoinTab));

    // Left panel inputs: Player Name & Hero
    const float leftCtrlX = frameX + 150.0f;
    if (inputOnlineName) {
        inputOnlineName->setPosition(leftCtrlX, frameY + 190.0f);
        inputOnlineName->setSize(220.0f, 36.0f);
        inputOnlineName->setParchmentStyle(true);
    }

    auto addCycle = [&](float x, float y, float valW, const std::string& valText,
                        std::function<void()> onPrev, std::function<void()> onNext) {
        const float arrW = 28.0f;
        const float h = 36.0f;
        auto bPrev = std::make_unique<Button>(x, y, arrW, h, "<", fBold, std::move(onPrev));
        bPrev->setCharacterSize(14);
        onlineSetupButtons.push_back(std::move(bPrev));

        auto bVal = std::make_unique<Button>(x + arrW + 2.0f, y, valW, h, valText, fBold, onNext);
        bVal->setCharacterSize(13);
        onlineSetupButtons.push_back(std::move(bVal));

        auto bNext = std::make_unique<Button>(x + arrW + 2.0f + valW + 2.0f, y, arrW, h, ">", fBold, std::move(onNext));
        bNext->setCharacterSize(14);
        onlineSetupButtons.push_back(std::move(bNext));
    };

    // Hero cycle
    addCycle(leftCtrlX, frameY + 244.0f, 160.0f, Loc::getCharName(onlineCharIndex),
        [this]() {
            soundManager.play(SoundType::CLICK);
            onlineCharIndex = (onlineCharIndex + Loc::getCharCount() - 1) % Loc::getCharCount();
            khoiTaoOnlineSetupButtons();
        },
        [this]() {
            soundManager.play(SoundType::CLICK);
            onlineCharIndex = (onlineCharIndex + 1) % Loc::getCharCount();
            khoiTaoOnlineSetupButtons();
        });

    // Right panel controls (Host vs Join)
    const float rightCtrlX = frameX + 560.0f;
    if (onlineSetupTab == 0) {
        // Host: Rules (Standard / Cờ Úp), Timer, Port
        std::string ruleStr = chonCheDoCoUp
            ? (vi ? "Cờ Úp (Ẩn Quân)" : "Hidden Chess")
            : std::string(Loc::tr(UiText::STANDARD_RULES));
        addCycle(rightCtrlX, frameY + 190.0f, 180.0f, ruleStr,
            [this]() {
                soundManager.play(SoundType::CLICK);
                chonCheDoCoUp = !chonCheDoCoUp;
                khoiTaoOnlineSetupButtons();
            },
            [this]() {
                soundManager.play(SoundType::CLICK);
                chonCheDoCoUp = !chonCheDoCoUp;
                khoiTaoOnlineSetupButtons();
            });

        std::string timeStr;
        if (thoiGianVanDau == 0.0f) timeStr = Loc::tr(UiText::UNLIMITED);
        else if (thoiGianVanDau == 300.0f) timeStr = Loc::tr(UiText::T_5_MINS_SIDE);
        else if (thoiGianVanDau == 600.0f) timeStr = Loc::tr(UiText::T_10_MINS_SIDE);
        else if (thoiGianVanDau == 900.0f) timeStr = Loc::tr(UiText::T_15_MINS_SIDE);
        else timeStr = Loc::tr(UiText::T_30_MINS_SIDE);

        addCycle(rightCtrlX, frameY + 244.0f, 180.0f, timeStr,
            [this]() {
                soundManager.play(SoundType::CLICK);
                if (thoiGianVanDau == 0.0f) thoiGianVanDau = 1800.0f;
                else if (thoiGianVanDau == 300.0f) thoiGianVanDau = 0.0f;
                else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 300.0f;
                else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 600.0f;
                else thoiGianVanDau = 900.0f;
                khoiTaoOnlineSetupButtons();
            },
            [this]() {
                soundManager.play(SoundType::CLICK);
                if (thoiGianVanDau == 0.0f) thoiGianVanDau = 300.0f;
                else if (thoiGianVanDau == 300.0f) thoiGianVanDau = 600.0f;
                else if (thoiGianVanDau == 600.0f) thoiGianVanDau = 900.0f;
                else if (thoiGianVanDau == 900.0f) thoiGianVanDau = 1800.0f;
                else thoiGianVanDau = 0.0f;
                khoiTaoOnlineSetupButtons();
            });

        if (inputOnlinePort) {
            inputOnlinePort->setPosition(rightCtrlX, frameY + 298.0f);
            inputOnlinePort->setSize(160.0f, 36.0f);
            inputOnlinePort->setParchmentStyle(true);
        }
    } else {
        // Join: Host IP & Port
        if (inputOnlineIp) {
            inputOnlineIp->setPosition(rightCtrlX, frameY + 190.0f);
            inputOnlineIp->setSize(220.0f, 36.0f);
            inputOnlineIp->setParchmentStyle(true);
        }
        if (inputOnlinePort) {
            inputOnlinePort->setPosition(rightCtrlX, frameY + 244.0f);
            inputOnlinePort->setSize(160.0f, 36.0f);
            inputOnlinePort->setParchmentStyle(true);
        }
    }

    // Bottom buttons: Back + Action (Host/Connect or Cancel)
    const float btmY = frameY + 516.0f;
    auto btnBack = std::make_unique<Button>(frameX + 32.0f, btmY, 170.0f, 46.0f,
        Loc::tr(UiText::BACK), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        netManager.disconnect();
        trangThai = TrangThai::TITLE_SCREEN;
        titleSubMenu = TitleSubMenu::MODE_SELECT;
        titleMenuIndex = 2;
    });
    btnBack->setCharacterSize(15);
    onlineSetupButtons.push_back(std::move(btnBack));

    NetState st = netManager.getState();
    bool isBusy = (st == NetState::HOSTING_WAITING || st == NetState::CONNECTING);
    std::string actLabel;
    if (isBusy) {
        actLabel = vi ? "Hủy kết nối" : "Cancel";
    } else if (onlineSetupTab == 0) {
        actLabel = vi ? "Mở Phòng (Host)" : "Open Room (Host)";
    } else {
        actLabel = vi ? "Kết Nối (Join)" : "Connect (Join)";
    }

    auto btnAction = std::make_unique<Button>(frameX + frameW - 252.0f, btmY, 220.0f, 46.0f,
        actLabel, fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        NetState cur = netManager.getState();
        if (cur == NetState::HOSTING_WAITING || cur == NetState::CONNECTING) {
            netManager.disconnect();
            onlineHandshakeSent = false;
            onlineHandshakeDone = false;
            khoiTaoOnlineSetupButtons();
            return;
        }

        unsigned short port = 54000;
        if (inputOnlinePort) {
            try {
                int p = std::stoi(inputOnlinePort->getValue());
                if (p >= 1024 && p <= 65535) port = static_cast<unsigned short>(p);
            } catch (...) {}
        }

        onlineHandshakeSent = false;
        onlineHandshakeDone = false;

        if (onlineSetupTab == 0) {
            auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
            onlinePendingSeed = static_cast<unsigned int>(now ^ (now >> 32));
            if (onlinePendingSeed == 0) onlinePendingSeed = 2026u;
            netManager.startHost(port);
        } else {
            std::string ip = inputOnlineIp ? inputOnlineIp->getValue() : "127.0.0.1";
            if (ip.empty()) ip = "127.0.0.1";
            netManager.startConnect(ip, port);
        }
        khoiTaoOnlineSetupButtons();
    });
    btnAction->setCharacterSize(15);
    btnAction->setKind(isBusy ? TQ::ButtonKind::DANGER : TQ::ButtonKind::PRIMARY);
    onlineSetupButtons.push_back(std::move(btnAction));
}

void GameManager::veOnlineSetup() {
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(vi, true);
    sf::Font& fReg = getMenuFont(vi, false);

    const float frameX = 160.0f;
    const float frameY = 92.0f;
    const float frameW = 880.0f;
    const float frameH = 590.0f;

    TQ::lacquerPanel(window, sf::FloatRect(frameX, frameY, frameW, frameH));
    TQ::bannerStrip(window, sf::FloatRect(frameX + 24.0f, frameY + 18.0f, frameW - 48.0f, 44.0f), TQ::CINNABAR, true);

    sf::Text title;
    title.setFont(fBold);
    title.setCharacterSize(20);
    title.setStyle(sf::Text::Bold);
    title.setString(toUtf8(vi ? "ĐẤU TRỰC TUYẾN (LAN / TCP MULTIPLAYER)" : "ONLINE MATCH (LAN / TCP MULTIPLAYER)"));
    title.setFillColor(TQ::GOLD);
    sf::FloatRect tb = title.getLocalBounds();
    title.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
    title.setPosition(frameX + frameW / 2.0f, frameY + 40.0f);
    window.draw(title);

    // Two cards: Left (Player Profile) & Right (Connection Settings)
    TQ::insetSlot(window, sf::FloatRect(frameX + 28.0f, frameY + 140.0f, 386.0f, 240.0f));
    TQ::insetSlot(window, sf::FloatRect(frameX + 432.0f, frameY + 140.0f, 420.0f, 240.0f));

    auto drawLabel = [&](const std::string& s, float x, float y, unsigned sz = 14, sf::Color col = TQ::GOLD) {
        sf::Text t;
        t.setFont(fBold);
        t.setCharacterSize(sz);
        t.setStyle(sf::Text::Bold);
        t.setString(toUtf8(s));
        t.setFillColor(col);
        t.setPosition(x, y);
        window.draw(t);
    };

    drawLabel(vi ? "HỒ SƠ KỲ THỦ" : "PLAYER PROFILE", frameX + 46.0f, frameY + 152.0f, 14, TQ::GOLD);
    drawLabel(vi ? "TÊN:" : "NAME:", frameX + 46.0f, frameY + 198.0f, 13, TQ::IVORY);
    drawLabel(vi ? "NHÂN VẬT:" : "HERO:", frameX + 46.0f, frameY + 252.0f, 13, TQ::IVORY);

    // Avatar preview
    veAvatarPortrait(sf::Vector2f(frameX + 220.0f, frameY + 332.0f), 32.0f, onlineCharIndex,
                     onlineSetupTab == 0 ? Mau::DO : Mau::DEN, true);

    if (onlineSetupTab == 0) {
        drawLabel(vi ? "THIẾT LẬP PHÒNG (CHỦ PHÒNG - ĐỎ)" : "ROOM SETTINGS (HOST - RED)", frameX + 450.0f, frameY + 152.0f, 14, TQ::GOLD);
        drawLabel(vi ? "LUẬT:" : "RULES:", frameX + 450.0f, frameY + 198.0f, 13, TQ::IVORY);
        drawLabel(vi ? "THỜI GIAN:" : "TIMER:", frameX + 450.0f, frameY + 252.0f, 13, TQ::IVORY);
        drawLabel(vi ? "CỔNG (PORT):" : "PORT:", frameX + 450.0f, frameY + 306.0f, 13, TQ::IVORY);

        std::string ipHint = (vi ? "IP máy của bạn (LAN): " : "Your Local IP (LAN): ") + netManager.getLocalIp()
                             + (vi ? "   (Cùng máy: 127.0.0.1)" : "   (Same PC: 127.0.0.1)");
        drawLabel(ipHint, frameX + 450.0f, frameY + 350.0f, 12, TQ::MUTED);
    } else {
        drawLabel(vi ? "KẾT NỐI TỚI CHỦ PHÒNG (ĐEN)" : "CONNECT TO HOST (BLACK)", frameX + 450.0f, frameY + 152.0f, 14, TQ::INDIGO_TEXT);
        drawLabel(vi ? "IP CHỦ PHÒNG:" : "HOST IP:", frameX + 450.0f, frameY + 198.0f, 13, TQ::IVORY);
        drawLabel(vi ? "CỔNG (PORT):" : "PORT:", frameX + 450.0f, frameY + 252.0f, 13, TQ::IVORY);

        sf::Text hint;
        hint.setFont(fReg);
        hint.setCharacterSize(12);
        hint.setString(toUtf8(vi
            ? "Mẹo: Để thử nghiệm trên cùng 1 máy tính,\nmở 2 cửa sổ game và giữ IP 127.0.0.1."
            : "Tip: To test on the same PC, open 2 game\nwindows and keep Host IP as 127.0.0.1."));
        hint.setFillColor(TQ::MUTED);
        hint.setPosition(frameX + 450.0f, frameY + 304.0f);
        window.draw(hint);
    }

    // Status Banner Box
    TQ::insetSlot(window, sf::FloatRect(frameX + 28.0f, frameY + 400.0f, frameW - 56.0f, 92.0f));
    NetState st = netManager.getState();
    std::string statusMsg;
    sf::Color statusCol = TQ::IVORY;
    if (st == NetState::DISCONNECTED) {
        statusMsg = vi
            ? "Sẵn sàng. Chọn Tạo Phòng hoặc Vào Phòng để bắt đầu đấu trực tuyến."
            : "Ready. Choose Host Room or Join Room to start an online match.";
        statusCol = TQ::MUTED;
    } else if (st == NetState::HOSTING_WAITING) {
        statusMsg = (vi ? "ĐANG CHỜ ĐỐI THỦ KẾT NỐI TỚI " : "WAITING FOR OPPONENT AT ")
                    + netManager.getLocalIp() + ":" + std::to_string(netManager.getPort()) + "...";
        statusCol = TQ::GOLD;
    } else if (st == NetState::CONNECTING) {
        statusMsg = vi ? "Đang kết nối tới máy chủ..." : "Connecting to host...";
        statusCol = TQ::GOLD;
    } else if (st == NetState::CONNECTED) {
        statusMsg = vi ? "Đã kết nối! Đang đồng bộ bàn cờ..." : "Connected! Syncing match...";
        statusCol = TQ::PINE;
    } else {
        statusMsg = (vi ? "Lỗi kết nối: " : "Connection error: ") + netManager.getErrorMessage();
        statusCol = TQ::ALARM;
    }

    sf::Text stTxt;
    stTxt.setFont(fBold);
    stTxt.setCharacterSize(15);
    stTxt.setStyle(sf::Text::Bold);
    stTxt.setString(toUtf8(statusMsg));
    stTxt.setFillColor(statusCol);
    sf::FloatRect stb = stTxt.getLocalBounds();
    stTxt.setOrigin(std::round(stb.left + stb.width / 2.0f), std::round(stb.top + stb.height / 2.0f));
    stTxt.setPosition(frameX + frameW / 2.0f, frameY + 446.0f);
    window.draw(stTxt);

    // Draw inputs & buttons
    if (inputOnlineName) inputOnlineName->draw(window);
    if (onlineSetupTab == 1 && inputOnlineIp) inputOnlineIp->draw(window);
    if (inputOnlinePort) inputOnlinePort->draw(window);
    for (auto& btn : onlineSetupButtons) {
        btn->draw(window);
    }
}

void GameManager::xuLyClickOnlineSetup(const sf::Vector2i& viTri) {
    if (inputOnlineName) inputOnlineName->handleClick(viTri);
    if (onlineSetupTab == 1 && inputOnlineIp) inputOnlineIp->handleClick(viTri);
    if (inputOnlinePort) inputOnlinePort->handleClick(viTri);

    for (auto& btn : onlineSetupButtons) {
        if (btn->contains(viTri)) {
            btn->handleClick(viTri);
            return;
        }
    }
}

void GameManager::batDauTranOnline(const std::string& oppName, int oppChar, bool isCoUp, unsigned int seed, float matchTime) {
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    std::string myName = inputOnlineName ? inputOnlineName->getValue() : "";
    if (myName.empty()) myName = vi ? "Kỳ thủ" : "Player";
    std::string otherName = oppName.empty() ? (vi ? "Đối thủ" : "Opponent") : oppName;

    chonCheDoCoUp = isCoUp;
    thoiGianVanDau = matchTime;

    if (netManager.getRole() == NetRole::HOST) {
        onlineLocalSide = Mau::DO;
        tenNguoiChoiDo = myName;
        nhanVatDo = onlineCharIndex;
        tenNguoiChoiDen = otherName;
        nhanVatDen = oppChar;
    } else {
        onlineLocalSide = Mau::DEN;
        tenNguoiChoiDo = otherName;
        nhanVatDo = oppChar;
        tenNguoiChoiDen = myName;
        nhanVatDen = onlineCharIndex;
    }

    onlineHandshakeDone = true;
    batDauTroChoiMoi(CheDoChoi::TRUC_TUYEN, seed);
    hienToast(vi
        ? (onlineLocalSide == Mau::DO ? "Kết nối thành công! Bạn cầm quân ĐỎ (đi trước)." : "Kết nối thành công! Bạn cầm quân ĐEN (đi sau).")
        : (onlineLocalSide == Mau::DO ? "Connected! You play RED (first)." : "Connected! You play BLACK (second)."));
}

void GameManager::xuLyNuocDiDoiPhuongOnline(int hBD, int cBD, int hKT, int cKT) {
    if (banCo.getKetThuc() || dangXemReplay) return;
    auto qDi = banCo.timQuan(hBD, cBD);
    auto qBiAn = banCo.timQuan(hKT, cKT);
    bool anQuan = (qBiAn != nullptr);
    bool wasFlip = (qDi && qDi->getDangUp());
    bool capFaceDown = (qBiAn && qBiAn->getDangUp());

    if (banCo.diChuyen(hBD, cBD, hKT, cKT)) {
        quanDangChon = nullptr;
        cacNuocDiHopLe.clear();
        batDauHieuUngNuocDi(hBD, cBD, hKT, cKT, qDi, qBiAn, wasFlip, capFaceDown);

        if (anQuan) soundManager.play(SoundType::CAPTURE);
        else soundManager.play(SoundType::MOVE);

        bool biChieu = banCo.kiemTraChieu(banCo.getLuotChoi()) || banCo.kiemTraChieuTuong();
        if (banCo.getKetThuc()) {
            if (banCo.getNguoiThang() == Mau::HOA) {
                loaiKetThuc = banCo.isHoaDoLapLai() ? KetThucLyDo::HOA_LAP_LAI : KetThucLyDo::KHON_BI;
                lyDoKetThuc = banCo.isHoaDoLapLai()
                    ? Loc::tr(UiText::DRAW_BY_THREEFOLD_REPETITION_RULE)
                    : Loc::tr(UiText::NO_LEGAL_MOVES_LEFT_DRAW);
                soundManager.play(SoundType::CLICK);
            } else if (banCo.getNguoiThang() == onlineLocalSide) {
                loaiKetThuc = biChieu ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                lyDoKetThuc = Loc::tr(UiText::CHECKMATE);
                soundManager.play(SoundType::VICTORY);
                khoiTaoVictoryParticles();
            } else {
                loaiKetThuc = biChieu ? KetThucLyDo::CHIEU_BI : KetThucLyDo::KHON_BI;
                bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
                lyDoKetThuc = vi ? "Đối thủ đã chiếu bí bạn!" : "Opponent checkmated you!";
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
}

void GameManager::capNhatMang(float /*dt*/) {
    NetState prevState = netManager.getState();
    netManager.update();
    NetState curState = netManager.getState();

    // Refresh setup button label if connection state changed while on setup screen
    if (trangThai == TrangThai::ONLINE_SETUP && prevState != curState) {
        khoiTaoOnlineSetupButtons();
    }

    // Send HELLO immediately when TCP connection establishes
    if (curState == NetState::CONNECTED && !onlineHandshakeSent) {
        std::string myName = inputOnlineName ? inputOnlineName->getValue() : "Player";
        if (myName.empty()) myName = "Player";
        netManager.sendHello(myName, onlineCharIndex, chonCheDoCoUp, onlinePendingSeed, thoiGianVanDau);
        onlineHandshakeSent = true;
    }

    // Detect mid-game disconnect
    if (trangThai == TrangThai::DANG_CHOI && cheDoChoi == CheDoChoi::TRUC_TUYEN &&
        !banCo.getKetThuc() && curState == NetState::ERROR_STATE) {
        bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
        banCo.setKetThuc(true);
        banCo.setNguoiThang(onlineLocalSide);
        loaiKetThuc = KetThucLyDo::DAU_HANG;
        lyDoKetThuc = vi ? "Đối thủ đã mất kết nối!" : "Opponent disconnected!";
        soundManager.play(SoundType::VICTORY);
        khoiTaoVictoryParticles();
        tuDongLuuReplay();
        khoiTaoNutPopup();
        hienToast(lyDoKetThuc);
        return;
    }

    NetMessage msg;
    while (netManager.pollMessage(msg)) {
        if (msg.type == NetMsgType::MSG_HELLO) {
            if (trangThai == TrangThai::ONLINE_SETUP && !onlineHandshakeDone) {
                if (netManager.getRole() == NetRole::HOST) {
                    batDauTranOnline(msg.playerName, msg.charIndex, chonCheDoCoUp, onlinePendingSeed, thoiGianVanDau);
                } else {
                    batDauTranOnline(msg.playerName, msg.charIndex, msg.isCoUp, msg.coUpSeed, msg.matchTime);
                }
            }
        } else if (msg.type == NetMsgType::MSG_MOVE) {
            if (trangThai == TrangThai::DANG_CHOI && cheDoChoi == CheDoChoi::TRUC_TUYEN) {
                xuLyNuocDiDoiPhuongOnline(msg.hBD, msg.cBD, msg.hKT, msg.cKT);
            }
        } else if (msg.type == NetMsgType::MSG_RESIGN) {
            if (trangThai == TrangThai::DANG_CHOI && !banCo.getKetThuc()) {
                Mau oppSide = (onlineLocalSide == Mau::DO) ? Mau::DEN : Mau::DO;
                banCo.dauHang(oppSide);
                loaiKetThuc = KetThucLyDo::DAU_HANG;
                std::string oppName = (oppSide == Mau::DO) ? tenNguoiChoiDo : tenNguoiChoiDen;
                lyDoKetThuc = (oppSide == Mau::DO)
                    ? Loc::fmt(UiText::FMT_RESIGNED_RED, { oppName })
                    : Loc::fmt(UiText::FMT_RESIGNED_BLACK, { oppName });
                soundManager.play(SoundType::VICTORY);
                khoiTaoVictoryParticles();
                tuDongLuuReplay();
                khoiTaoNutPopup();
            }
        } else if (msg.type == NetMsgType::MSG_DRAW_OFFER) {
            if (trangThai == TrangThai::DANG_CHOI && !banCo.getKetThuc()) {
                nguoiXinHoa = (onlineLocalSide == Mau::DO) ? Mau::DEN : Mau::DO;
                hienPopupXinHoa = true;
                soundManager.play(SoundType::CLICK);
            }
        } else if (msg.type == NetMsgType::MSG_DRAW_ACCEPT) {
            if (trangThai == TrangThai::DANG_CHOI && !banCo.getKetThuc()) {
                hienPopupXinHoa = false;
                banCo.xinHoa();
                loaiKetThuc = KetThucLyDo::HOA_THOA_THUAN;
                lyDoKetThuc = Loc::tr(UiText::BOTH_PLAYERS_AGREED_TO_A_DRAW);
                soundManager.play(SoundType::CLICK);
                khoiTaoVictoryParticles();
                tuDongLuuReplay();
                khoiTaoNutPopup();
            }
        } else if (msg.type == NetMsgType::MSG_DRAW_DECLINE) {
            hienToast(Loc::tr(UiText::DRAW_OFFER_WAS_DECLINED));
        }
    }
}

// ============================================================================
// 3. MATCH REPLAY MODE
// ============================================================================

void GameManager::tuDongLuuReplay() {
    if (daLuuReplayTranNay || dangXemReplay) return;
    const auto& lichSu = banCo.getLichSuNuocDi();
    if (lichSu.empty()) return;

    ReplayRecord rec;
    rec.tenDo = tenNguoiChoiDo;
    rec.tenDen = tenNguoiChoiDen;
    rec.nhanVatDo = nhanVatDo;
    rec.nhanVatDen = nhanVatDen;
    rec.laCoUp = banCo.isCheDoCoUp();
    rec.coUpSeed = banCo.getCoUpSeed();
    rec.cheDo = (cheDoChoi == CheDoChoi::HAI_NGUOI) ? 1 : ((cheDoChoi == CheDoChoi::VOI_MAY) ? 2 : 3);
    rec.nguoiThang = banCo.getNguoiThang();
    rec.lyDoKetThuc = lyDoKetThuc;

    rec.moves.reserve(lichSu.size());
    for (const auto& nd : lichSu) {
        rec.moves.push_back({ nd.hangBatDau, nd.cotBatDau, nd.hangKetThuc, nd.cotKetThuc });
    }

    ReplayManager::autoSaveMatch(rec);
    daLuuReplayTranNay = true;
}

void GameManager::khoiTaoNutReplay() {
    replayControlButtons.clear();
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(vi, true);

    const float barW = 608.0f;
    const float barX = (1200.0f - barW) / 2.0f;
    const float btnY = 744.0f;
    const float btnH = 38.0f;
    const float gap = 8.0f;

    float curX = barX + 12.0f;
    auto addBtn = [&](float w, const std::string& label, TQ::ButtonKind kind, std::function<void()> cb) {
        auto b = std::make_unique<Button>(curX, btnY, w, btnH, label, fBold, std::move(cb));
        b->setCharacterSize(13);
        b->setKind(kind);
        replayControlButtons.push_back(std::move(b));
        curX += w + gap;
    };

    addBtn(56.0f, "|<", TQ::ButtonKind::SECONDARY, [this]() {
        replayAutoPlay = false;
        replayVeDau();
        khoiTaoNutReplay();
    });
    addBtn(62.0f, "<", TQ::ButtonKind::SECONDARY, [this]() {
        replayAutoPlay = false;
        replayBuocLui();
        khoiTaoNutReplay();
    });
    addBtn(116.0f, replayAutoPlay ? (vi ? "Tạm dừng" : "Pause") : (vi ? "Tự phát" : "Auto Play"),
           replayAutoPlay ? TQ::ButtonKind::BLUE : TQ::ButtonKind::PRIMARY, [this]() {
        replayAutoPlay = !replayAutoPlay;
        replayTimer = 0.0f;
        soundManager.play(SoundType::CLICK);
        khoiTaoNutReplay();
    });
    addBtn(62.0f, ">", TQ::ButtonKind::SECONDARY, [this]() {
        replayAutoPlay = false;
        replayBuocTiep(true);
        khoiTaoNutReplay();
    });
    addBtn(56.0f, ">|", TQ::ButtonKind::SECONDARY, [this]() {
        replayAutoPlay = false;
        replayDenCuoi();
        khoiTaoNutReplay();
    });

    std::string spdLabel = (replaySpeed <= 0.6f) ? "0.5x" : ((replaySpeed >= 1.5f) ? "2.0x" : "1.0x");
    addBtn(72.0f, spdLabel, TQ::ButtonKind::SECONDARY, [this]() {
        soundManager.play(SoundType::CLICK);
        if (replaySpeed < 0.75f) replaySpeed = 1.0f;
        else if (replaySpeed < 1.5f) replaySpeed = 2.0f;
        else replaySpeed = 0.5f;
        khoiTaoNutReplay();
    });

    addBtn(112.0f, vi ? "Thoát" : "Exit", TQ::ButtonKind::DANGER, [this]() {
        thoatReplay();
    });
}

void GameManager::batDauReplay(const ReplayRecord& rec, bool tuKetThuc) {
    aiSearchToken++;
    aiEngine.cancel();
    aiDangSuyNghi = false;

    replayData = rec;
    replayTuKetThuc = tuKetThuc;
    dangXemReplay = true;
    replayStepIndex = 0;
    replayAutoPlay = false;
    replayTimer = 0.0f;
    replaySpeed = 1.0f;

    tenNguoiChoiDo = rec.tenDo;
    tenNguoiChoiDen = rec.tenDen;
    nhanVatDo = rec.nhanVatDo;
    nhanVatDen = rec.nhanVatDen;
    chonCheDoCoUp = rec.laCoUp;
    thoiGianConDo = 0.0f;
    thoiGianConDen = 0.0f;

    if (rec.laCoUp) {
        banCo.khoiTaoCoUp(rec.coUpSeed);
    } else {
        banCo.lamMoi();
    }

    quanDangChon = nullptr;
    cacNuocDiHopLe.clear();
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();
    hienMenuPopUp = false;
    hienPopupXinHoa = false;
    xemBanCoSauKetThuc = false;

    khoiTaoNutReplay();
    trangThai = TrangThai::DANG_CHOI;
    soundManager.play(SoundType::CLICK);
}

void GameManager::thoatReplay() {
    soundManager.play(SoundType::CLICK);
    dangXemReplay = false;
    replayAutoPlay = false;
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();

    if (replayTuKetThuc) {
        // Restore final position of the completed match and show end popup
        replayDenCuoi();
        banCo.setKetThuc(true);
        banCo.setNguoiThang(replayData.nguoiThang);
        lyDoKetThuc = replayData.lyDoKetThuc;
        khoiTaoNutPopup();
    } else {
        khoiTaoReplayMenu();
        trangThai = TrangThai::REPLAY_MENU;
    }
}

void GameManager::replayBuocTiep(bool voiHieuUng) {
    if (replayStepIndex >= replayData.moves.size()) {
        replayAutoPlay = false;
        return;
    }

    const ReplayMove& m = replayData.moves[replayStepIndex];
    auto qDi = banCo.timQuan(m.hBD, m.cBD);
    auto qBiAn = banCo.timQuan(m.hKT, m.cKT);
    bool anQuan = (qBiAn != nullptr);
    bool wasFlip = (qDi && qDi->getDangUp());
    bool capFaceDown = (qBiAn && qBiAn->getDangUp());

    if (banCo.diChuyen(m.hBD, m.cBD, m.hKT, m.cKT)) {
        replayStepIndex++;
        if (voiHieuUng) {
            batDauHieuUngNuocDi(m.hBD, m.cBD, m.hKT, m.cKT, qDi, qBiAn, wasFlip, capFaceDown);
            if (anQuan) soundManager.play(SoundType::CAPTURE);
            else soundManager.play(SoundType::MOVE);
        }
    } else {
        replayAutoPlay = false;
    }
}

void GameManager::replayBuocLui() {
    if (replayStepIndex == 0) return;
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();
    if (banCo.hoanTac()) {
        replayStepIndex--;
        soundManager.play(SoundType::CLICK);
    }
}

void GameManager::replayVeDau() {
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();
    if (replayData.laCoUp) {
        banCo.khoiTaoCoUp(replayData.coUpSeed);
    } else {
        banCo.lamMoi();
    }
    replayStepIndex = 0;
    soundManager.play(SoundType::CLICK);
}

void GameManager::replayDenCuoi() {
    moveAnim = PieceMoveAnim();
    captureBurst = CaptureBurstEffect();
    captureSparks.clear();
    while (replayStepIndex < replayData.moves.size()) {
        const ReplayMove& m = replayData.moves[replayStepIndex];
        if (!banCo.diChuyen(m.hBD, m.cBD, m.hKT, m.cKT)) break;
        replayStepIndex++;
    }
}

void GameManager::capNhatReplay(float dt) {
    if (!replayAutoPlay) return;
    if (moveAnim.active) return;

    replayTimer += dt;
    float interval = 0.85f / std::max(0.25f, replaySpeed);
    if (replayTimer >= interval) {
        replayTimer = 0.0f;
        if (replayStepIndex < replayData.moves.size()) {
            replayBuocTiep(true);
        } else {
            replayAutoPlay = false;
            khoiTaoNutReplay();
        }
    }
}

void GameManager::veThanhDieuKhienReplay() {
    const float barW = 608.0f;
    const float barH = 54.0f;
    const float barX = (1200.0f - barW) / 2.0f;
    const float barY = 736.0f;

    TQ::lacquerPanel(window, sf::FloatRect(barX, barY, barW, barH), TQ::INK, false);
    for (auto& btn : replayControlButtons) {
        btn->draw(window);
    }
}

void GameManager::khoiTaoReplayMenu() {
    savedReplays = ReplayManager::listReplays();
    if (selectedReplaySlot >= static_cast<int>(savedReplays.size())) {
        selectedReplaySlot = 0;
    }

    replayMenuButtons.clear();
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(vi, true);

    auto btnBack = std::make_unique<Button>(160.0f, 680.0f, 180.0f, 46.0f,
        Loc::tr(UiText::BACK), fBold, [this]() {
        soundManager.play(SoundType::CLICK);
        trangThai = TrangThai::TITLE_SCREEN;
        titleSubMenu = TitleSubMenu::PLAY_LOAD;
        titleMenuIndex = 2;
    });
    btnBack->setCharacterSize(15);
    replayMenuButtons.push_back(std::move(btnBack));

    auto btnWatch = std::make_unique<Button>(820.0f, 680.0f, 220.0f, 46.0f,
        vi ? "Xem lại ván này" : "Watch Replay", fBold, [this]() {
        if (!savedReplays.empty() && selectedReplaySlot >= 0 &&
            selectedReplaySlot < static_cast<int>(savedReplays.size())) {
            batDauReplay(savedReplays[selectedReplaySlot], false);
        } else {
            bool isVi = (Loc::getLanguage() == Language::TIENG_VIET);
            hienToast(isVi ? "Chưa có ván đấu nào được lưu!" : "No saved replays yet!");
        }
    });
    btnWatch->setCharacterSize(15);
    btnWatch->setKind(TQ::ButtonKind::PRIMARY);
    btnWatch->setEnabled(!savedReplays.empty());
    replayMenuButtons.push_back(std::move(btnWatch));
}

void GameManager::veReplayMenu() {
    bool vi = (Loc::getLanguage() == Language::TIENG_VIET);
    sf::Font& fBold = getMenuFont(vi, true);
    sf::Font& fReg = getMenuFont(vi, false);

    const float frameX = 140.0f;
    const float frameY = 72.0f;
    const float frameW = 920.0f;
    const float frameH = 676.0f;

    TQ::lacquerPanel(window, sf::FloatRect(frameX, frameY, frameW, frameH));
    TQ::bannerStrip(window, sf::FloatRect(frameX + 24.0f, frameY + 18.0f, frameW - 48.0f, 44.0f), TQ::CINNABAR, true);

    sf::Text title;
    title.setFont(fBold);
    title.setCharacterSize(20);
    title.setStyle(sf::Text::Bold);
    title.setString(toUtf8(vi ? "KHO KỲ PHỔ — XEM LẠI VÁN ĐẤU (REPLAY)" : "MATCH ARCHIVE — REPLAY VIEWER"));
    title.setFillColor(TQ::GOLD);
    sf::FloatRect tb = title.getLocalBounds();
    title.setOrigin(std::round(tb.left + tb.width / 2.0f), std::round(tb.top + tb.height / 2.0f));
    title.setPosition(frameX + frameW / 2.0f, frameY + 40.0f);
    window.draw(title);

    if (savedReplays.empty()) {
        TQ::insetSlot(window, sf::FloatRect(frameX + 40.0f, frameY + 110.0f, frameW - 80.0f, 460.0f));
        sf::Text emptyTxt;
        emptyTxt.setFont(fBold);
        emptyTxt.setCharacterSize(17);
        emptyTxt.setString(toUtf8(vi
            ? "Chưa có ván đấu nào được lưu lại.\nHãy hoàn thành một ván cờ để hệ thống tự động lưu Kỳ Phổ Replay!"
            : "No recorded matches found yet.\nFinish any match and it will be automatically archived for replay!"));
        emptyTxt.setFillColor(TQ::MUTED);
        sf::FloatRect eb = emptyTxt.getLocalBounds();
        emptyTxt.setOrigin(std::round(eb.left + eb.width / 2.0f), std::round(eb.top + eb.height / 2.0f));
        emptyTxt.setPosition(frameX + frameW / 2.0f, frameY + 340.0f);
        window.draw(emptyTxt);
    } else {
        for (size_t i = 0; i < savedReplays.size(); ++i) {
            const auto& rec = savedReplays[i];
            float sy = frameY + 84.0f + static_cast<float>(i) * 102.0f;
            sf::FloatRect card(frameX + 34.0f, sy, frameW - 68.0f, 90.0f);
            bool selected = (static_cast<int>(i) == selectedReplaySlot);

            TQ::fillRect(window, card.left, card.top, card.width, card.height, selected ? TQ::INK_RAISED : TQ::INK_DEEP);
            TQ::strokeRect(window, card.left, card.top, card.width, card.height, selected ? 2.0f : 1.0f,
                           selected ? TQ::GOLD : TQ::BRONZE_DIM);

            std::string modeTag = (rec.cheDo == 1) ? "PvP" : ((rec.cheDo == 2) ? "PvAI" : "Online");
            if (rec.laCoUp) modeTag += vi ? " · Cờ Úp" : " · Hidden";

            std::string header = "#" + std::to_string(i + 1) + "  " + rec.tenDo + " vs " + rec.tenDen + "   [" + modeTag + "]";
            sf::Text tHead;
            tHead.setFont(fBold);
            tHead.setCharacterSize(16);
            tHead.setStyle(sf::Text::Bold);
            tHead.setString(toUtf8(header));
            tHead.setFillColor(selected ? TQ::GOLD : TQ::IVORY);
            tHead.setPosition(card.left + 20.0f, card.top + 14.0f);
            window.draw(tHead);

            std::string winnerStr = (rec.nguoiThang == Mau::DO)
                ? (vi ? "Đỏ thắng" : "Red wins")
                : ((rec.nguoiThang == Mau::DEN) ? (vi ? "Đen thắng" : "Black wins") : (vi ? "Hòa cờ" : "Draw"));
            std::string meta = rec.timestamp + "   •   " + std::to_string(rec.moves.size())
                             + (vi ? " nước   •   " : " moves   •   ") + winnerStr;
            sf::Text tMeta;
            tMeta.setFont(fReg);
            tMeta.setCharacterSize(13);
            tMeta.setString(toUtf8(meta));
            tMeta.setFillColor(TQ::MUTED);
            tMeta.setPosition(card.left + 20.0f, card.top + 48.0f);
            window.draw(tMeta);
        }
    }

    for (auto& btn : replayMenuButtons) {
        btn->draw(window);
    }
}

void GameManager::xuLyClickReplayMenu(const sf::Vector2i& viTri) {
    const float frameX = 140.0f;
    const float frameY = 72.0f;
    const float frameW = 920.0f;

    for (size_t i = 0; i < savedReplays.size(); ++i) {
        float sy = frameY + 84.0f + static_cast<float>(i) * 102.0f;
        sf::FloatRect card(frameX + 34.0f, sy, frameW - 68.0f, 90.0f);
        if (card.contains(static_cast<float>(viTri.x), static_cast<float>(viTri.y))) {
            selectedReplaySlot = static_cast<int>(i);
            soundManager.play(SoundType::CLICK);
            return;
        }
    }

    for (auto& btn : replayMenuButtons) {
        if (btn->contains(viTri)) {
            btn->handleClick(viTri);
            return;
        }
    }
}
