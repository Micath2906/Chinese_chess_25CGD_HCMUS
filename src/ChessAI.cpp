#include "ChessAI.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <chrono>

int ChessAI::layGiaTriQuan(const std::shared_ptr<QuanCo>& quan) {
    if (!quan || quan->getDaBiAn()) return 0;
    // Trong Cờ Úp, quân chưa lật được đánh giá theo giá trị trung bình để AI không "nhìn trộm"
    if (quan->getDangUp()) return 300;
    return quan->layGiaTri();
}

int ChessAI::layDiemViTri(const std::shared_ptr<QuanCo>& quan) {
    if (!quan || quan->getDaBiAn() || quan->getDangUp()) return 0;
    return quan->layDiemViTri();
}

int ChessAI::danhGiaTheTran(const BanCo& banCo, Mau mauAI) {
    Mau mauDoiThu = (mauAI == Mau::DO) ? Mau::DEN : Mau::DO;
    int diemAI = 0;
    int diemDoiThu = 0;

    int hTuongDoiThu = (mauDoiThu == Mau::DO) ? 9 : 0;
    int cTuongDoiThu = 4;
    int hTuongAI = (mauAI == Mau::DO) ? 9 : 0;
    int cTuongAI = 4;

    int soSiDoiThu = 0;
    int soTuongDoiThu = 0;
    int soSiAI = 0;
    int soTuongAI = 0;

    for (const auto& quan : banCo.getCacQuan()) {
        if (!quan || quan->getDaBiAn()) continue;
        if (quan->laTuong()) {
            if (quan->getMau() == mauDoiThu) {
                hTuongDoiThu = quan->getHang();
                cTuongDoiThu = quan->getCot();
            } else {
                hTuongAI = quan->getHang();
                cTuongAI = quan->getCot();
            }
        } else if (!quan->getDangUp()) {
            std::string ten = quan->layTen();
            if (quan->getMau() == mauDoiThu) {
                if (ten == "Si") soSiDoiThu++;
                else if (ten == "Voi") soTuongDoiThu++;
            } else if (quan->getMau() == mauAI) {
                if (ten == "Si") soSiAI++;
                else if (ten == "Voi") soTuongAI++;
            }
        }
    }

    for (const auto& quan : banCo.getCacQuan()) {
        if (!quan || quan->getDaBiAn()) continue;
        int giaTri = layGiaTriQuan(quan) + layDiemViTri(quan);
        std::string ten = quan->layTenHienTai();

        if (quan->getMau() == mauAI) {
            diemAI += giaTri;

            // Khuyến khích lật quân úp sớm trong Cờ Úp để mở thế trận
            if (banCo.isCheDoCoUp() && !quan->getDangUp() && !quan->laTuong()) {
                diemAI += 35;
            }

            if (ten == "Xe" || ten == "Phao" || ten == "Ma") {
                int dist = std::abs(quan->getHang() - hTuongDoiThu) + std::abs(quan->getCot() - cTuongDoiThu);
                diemAI += (14 - dist) * 14;

                bool apSatCung = (mauDoiThu == Mau::DEN)
                    ? (quan->getHang() <= 3 && quan->getCot() >= 2 && quan->getCot() <= 6)
                    : (quan->getHang() >= 6 && quan->getCot() >= 2 && quan->getCot() <= 6);
                if (apSatCung) {
                    diemAI += 120;
                }
            } else if (ten == "Tot") {
                bool quaSong = (mauAI == Mau::DO) ? (quan->getHang() <= 4) : (quan->getHang() >= 5);
                if (quaSong) {
                    int dist = std::abs(quan->getHang() - hTuongDoiThu) + std::abs(quan->getCot() - cTuongDoiThu);
                    diemAI += 70 + (12 - dist) * 16;
                }
            }
        } else {
            diemDoiThu += giaTri;

            if (banCo.isCheDoCoUp() && !quan->getDangUp() && !quan->laTuong()) {
                diemDoiThu += 35;
            }

            if (ten == "Xe" || ten == "Phao" || ten == "Ma") {
                int dist = std::abs(quan->getHang() - hTuongAI) + std::abs(quan->getCot() - cTuongAI);
                diemDoiThu += (14 - dist) * 14;
            } else if (ten == "Tot") {
                bool quaSong = (mauDoiThu == Mau::DO) ? (quan->getHang() <= 4) : (quan->getHang() >= 5);
                if (quaSong) {
                    int dist = std::abs(quan->getHang() - hTuongAI) + std::abs(quan->getCot() - cTuongAI);
                    diemDoiThu += 70 + (12 - dist) * 16;
                }
            }
        }
    }

    diemAI += (2 - soSiDoiThu) * 45;
    diemAI += (2 - soTuongDoiThu) * 35;
    diemDoiThu += (2 - soSiAI) * 45;
    diemDoiThu += (2 - soTuongAI) * 35;

    if (banCo.kiemTraChieu(mauDoiThu)) {
        diemAI += 160;
    }
    if (banCo.kiemTraChieu(mauAI)) {
        diemDoiThu += 160;
    }

    return diemAI - diemDoiThu;
}

std::vector<NuocDi> ChessAI::layTatCaNuocDiHopLe(const BanCo& banCo, Mau mau) {
    std::vector<NuocDi> danhSach;

    for (const auto& quan : banCo.getCacQuan()) {
        if (!quan || quan->getDaBiAn() || quan->getMau() != mau) continue;
        int hBD = quan->getHang();
        int cBD = quan->getCot();
        std::string ten = quan->layTenHienTai();

        auto thuThemNuoc = [&](int hKT, int cKT) {
            if (banCo.trongBanCo(hKT, cKT) && banCo.kiemTraNuocDiHopLe(hBD, cBD, hKT, cKT)) {
                auto qAn = banCo.timQuan(hKT, cKT);
                danhSach.emplace_back(hBD, cBD, hKT, cKT, qAn, ten, mau);
            }
        };

        if (ten == "Tuong") {
            static const int dH[] = {1, -1, 0, 0};
            static const int dC[] = {0, 0, 1, -1};
            for (int i = 0; i < 4; ++i) {
                thuThemNuoc(hBD + dH[i], cBD + dC[i]);
            }
            for (const auto& qDich : banCo.getCacQuan()) {
                if (qDich && !qDich->getDaBiAn() && qDich->getMau() != mau && qDich->laTuong()) {
                    if (qDich->getCot() == cBD) {
                        thuThemNuoc(qDich->getHang(), qDich->getCot());
                    }
                    break;
                }
            }
        } else if (ten == "Si") {
            static const int dH[] = {1, 1, -1, -1};
            static const int dC[] = {1, -1, 1, -1};
            for (int i = 0; i < 4; ++i) {
                thuThemNuoc(hBD + dH[i], cBD + dC[i]);
            }
        } else if (ten == "Voi") {
            static const int dH[] = {2, 2, -2, -2};
            static const int dC[] = {2, -2, 2, -2};
            for (int i = 0; i < 4; ++i) {
                thuThemNuoc(hBD + dH[i], cBD + dC[i]);
            }
        } else if (ten == "Ma") {
            static const int jumps[8][2] = {
                {2, 1}, {2, -1}, {-2, 1}, {-2, -1},
                {1, 2}, {1, -2}, {-1, 2}, {-1, -2}
            };
            for (int i = 0; i < 8; ++i) {
                thuThemNuoc(hBD + jumps[i][0], cBD + jumps[i][1]);
            }
        } else if (ten == "Tot") {
            int stepH = (mau == Mau::DO) ? -1 : 1;
            thuThemNuoc(hBD + stepH, cBD);
            bool quaSong = (mau == Mau::DO) ? (hBD <= 4) : (hBD >= 5);
            if (quaSong) {
                thuThemNuoc(hBD, cBD - 1);
                thuThemNuoc(hBD, cBD + 1);
            }
        } else if (ten == "Xe") {
            static const int dH[] = {1, -1, 0, 0};
            static const int dC[] = {0, 0, 1, -1};
            for (int i = 0; i < 4; ++i) {
                for (int step = 1; step <= 9; ++step) {
                    int nh = hBD + dH[i] * step;
                    int nc = cBD + dC[i] * step;
                    if (!banCo.trongBanCo(nh, nc)) break;
                    thuThemNuoc(nh, nc);
                    if (banCo.coQuanTai(nh, nc)) break;
                }
            }
        } else if (ten == "Phao") {
            static const int dH[] = {1, -1, 0, 0};
            static const int dC[] = {0, 0, 1, -1};
            for (int i = 0; i < 4; ++i) {
                bool coNgoi = false;
                for (int step = 1; step <= 9; ++step) {
                    int nh = hBD + dH[i] * step;
                    int nc = cBD + dC[i] * step;
                    if (!banCo.trongBanCo(nh, nc)) break;
                    if (!coNgoi) {
                        if (!banCo.coQuanTai(nh, nc)) {
                            thuThemNuoc(nh, nc);
                        } else {
                            coNgoi = true;
                        }
                    } else {
                        if (banCo.coQuanTai(nh, nc)) {
                            thuThemNuoc(nh, nc);
                            break;
                        }
                    }
                }
            }
        }
    }

    // Move ordering: ăn quân (MVV-LVA) và quân chủ lực xếp trước để tăng tốc tỉa nhánh Alpha-Beta
    std::sort(danhSach.begin(), danhSach.end(), [&](const NuocDi& a, const NuocDi& b) {
        int vA = a.quanBiAn ? layGiaTriQuan(a.quanBiAn) * 10 : 0;
        int vB = b.quanBiAn ? layGiaTriQuan(b.quanBiAn) * 10 : 0;
        if (a.tenQuan == "Xe" || a.tenQuan == "Phao" || a.tenQuan == "Ma") vA += 30;
        if (b.tenQuan == "Xe" || b.tenQuan == "Phao" || b.tenQuan == "Ma") vB += 30;
        return vA > vB;
    });

    return danhSach;
}

int ChessAI::minimax(BanCo& banCo, int doSau, int alpha, int beta,
                     bool laLuotAI, Mau mauAI,
                     const std::atomic<bool>* cancelFlag,
                     int& nodesVisited) {
    nodesVisited++;
    if (cancelFlag && (nodesVisited & 127) == 0 && cancelFlag->load(std::memory_order_relaxed)) {
        return danhGiaTheTran(banCo, mauAI);
    }

    if (banCo.getKetThuc()) {
        if (banCo.getNguoiThang() == mauAI) {
            return 100000 + doSau * 100;
        } else if (banCo.getNguoiThang() == Mau::HOA) {
            return 0;
        } else {
            return -100000 - doSau * 100;
        }
    }

    if (doSau == 0) {
        return danhGiaTheTran(banCo, mauAI);
    }

    Mau mauHienTai = laLuotAI ? mauAI : ((mauAI == Mau::DO) ? Mau::DEN : Mau::DO);
    auto danhSachNuocDi = layTatCaNuocDiHopLe(banCo, mauHienTai);

    if (danhSachNuocDi.empty()) {
        if (banCo.kiemTraChieu(mauHienTai)) {
            return laLuotAI ? (-100000 - doSau * 100) : (100000 + doSau * 100);
        } else {
            return 0;
        }
    }

    if (laLuotAI) {
        int maxEval = -999999;
        for (const auto& nd : danhSachNuocDi) {
            if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) break;
            banCo.diChuyen(nd.hangBatDau, nd.cotBatDau, nd.hangKetThuc, nd.cotKetThuc);
            int eval = minimax(banCo, doSau - 1, alpha, beta, false, mauAI, cancelFlag, nodesVisited);
            banCo.hoanTac();

            maxEval = std::max(maxEval, eval);
            alpha = std::max(alpha, eval);
            if (beta <= alpha) break;
        }
        return maxEval;
    } else {
        int minEval = 999999;
        for (const auto& nd : danhSachNuocDi) {
            if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) break;
            banCo.diChuyen(nd.hangBatDau, nd.cotBatDau, nd.hangKetThuc, nd.cotKetThuc);
            int eval = minimax(banCo, doSau - 1, alpha, beta, true, mauAI, cancelFlag, nodesVisited);
            banCo.hoanTac();

            minEval = std::min(minEval, eval);
            beta = std::min(beta, eval);
            if (beta <= alpha) break;
        }
        return minEval;
    }
}

NuocDi ChessAI::timNuocDi(BanCo& banCo, DoKho doKho, Mau mauAI,
                          const std::atomic<bool>* cancelFlag,
                          int* outNodes) {
    auto danhSachNuocDi = layTatCaNuocDiHopLe(banCo, mauAI);
    if (danhSachNuocDi.empty()) {
        if (outNodes) *outNodes = 0;
        return NuocDi(-1, -1, -1, -1);
    }

    int targetDepth = (doKho == DoKho::DE) ? 2 : ((doKho == DoKho::TRUNG_BINH) ? 3 : 4);
    int nodesVisited = 0;

    const auto& lichSu = banCo.getLichSuNuocDi();
    NuocDi nuocTruocCuaAI;
    if (lichSu.size() >= 2) {
        nuocTruocCuaAI = lichSu[lichSu.size() - 2];
    }

    std::vector<std::pair<int, NuocDi>> danhGiaList;
    danhGiaList.reserve(danhSachNuocDi.size());
    for (const auto& nd : danhSachNuocDi) {
        danhGiaList.emplace_back(0, nd);
    }

    // Iterative Deepening: tìm sâu dần 1..targetDepth và sắp xếp nước tốt nhất lên đầu mỗi vòng
    NuocDi bestOverall = danhSachNuocDi[0];
    for (int currentDepth = 1; currentDepth <= targetDepth; ++currentDepth) {
        if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) break;

        std::vector<std::pair<int, NuocDi>> nextScores;
        nextScores.reserve(danhGiaList.size());

        for (const auto& item : danhGiaList) {
            if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) break;
            const NuocDi& nd = item.second;

            banCo.diChuyen(nd.hangBatDau, nd.cotBatDau, nd.hangKetThuc, nd.cotKetThuc);

            int score = 0;
            if (banCo.getKetThuc()) {
                if (banCo.getNguoiThang() == mauAI) {
                    score = 100000 + currentDepth * 100;
                } else if (banCo.getNguoiThang() == Mau::HOA) {
                    score = 0;
                } else {
                    score = -100000;
                }
            } else {
                score = minimax(banCo, currentDepth - 1, -999999, 999999, false, mauAI, cancelFlag, nodesVisited);
            }

            // Phạt nặng nước lặp lại thế cờ
            int repCount = banCo.demSoLanLapTrangThai(banCo.layChuoiTrangThai());
            if (repCount >= 2) score -= 4000;
            if (repCount >= 3) score -= 10000;

            // Phạt nước đi qua lại vô nghĩa
            if (nuocTruocCuaAI.hangBatDau != -1 && !nd.quanBiAn) {
                if (nd.hangBatDau == nuocTruocCuaAI.hangKetThuc && nd.cotBatDau == nuocTruocCuaAI.cotKetThuc &&
                    nd.hangKetThuc == nuocTruocCuaAI.hangBatDau && nd.cotKetThuc == nuocTruocCuaAI.cotBatDau) {
                    score -= 2500;
                }
            }

            score += (rand() % 4);
            banCo.hoanTac();
            nextScores.emplace_back(score, nd);
        }

        if (nextScores.size() == danhGiaList.size()) {
            std::sort(nextScores.begin(), nextScores.end(), [](const auto& a, const auto& b) {
                return a.first > b.first;
            });
            danhGiaList = std::move(nextScores);
            bestOverall = danhGiaList[0].second;

            // Nếu đã tìm thấy nước chiếu bí chắc chắn -> dừng sớm
            if (danhGiaList[0].first >= 90000) {
                break;
            }
        }
    }

    if (outNodes) *outNodes = nodesVisited;

    if (doKho == DoKho::DE && !danhGiaList.empty()) {
        int maxChoices = std::min(static_cast<int>(danhGiaList.size()), 3);
        int choice = rand() % maxChoices;
        return danhGiaList[choice].second;
    }

    return bestOverall;
}

// ============================================================================
// AIEngine: Persistent Independent Background Worker Thread
// ============================================================================

AIEngine::AIEngine() {
    start();
}

AIEngine::~AIEngine() {
    stop();
}

void AIEngine::start() {
    std::lock_guard<std::mutex> lock(mtx);
    if (running) return;
    stopRequested = false;
    running = true;
    workerThread = std::thread(&AIEngine::workerLoop, this);
}

void AIEngine::stop() {
    {
        std::lock_guard<std::mutex> lock(mtx);
        if (!running) return;
        stopRequested = true;
        cancelFlag.store(true, std::memory_order_relaxed);
        hasPendingJob = false;
    }
    cv.notify_all();
    if (workerThread.joinable()) {
        workerThread.join();
    }
    std::lock_guard<std::mutex> lock(mtx);
    running = false;
    thinking.store(false, std::memory_order_relaxed);
}

uint64_t AIEngine::requestMove(const BanCo& boardSnapshot, DoKho doKho, Mau mauAI) {
    uint64_t newToken = activeToken.fetch_add(1, std::memory_order_relaxed) + 1;
    cancelFlag.store(true, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mtx);
        if (!running) {
            stopRequested = false;
            running = true;
            workerThread = std::thread(&AIEngine::workerLoop, this);
        }
        pendingJob.snapshot = boardSnapshot;
        pendingJob.doKho = doKho;
        pendingJob.mauAI = mauAI;
        pendingJob.token = newToken;
        hasPendingJob = true;
        hasResult = false;
        thinking.store(true, std::memory_order_relaxed);
    }
    cv.notify_one();
    return newToken;
}

void AIEngine::cancel() {
    activeToken.fetch_add(1, std::memory_order_relaxed);
    cancelFlag.store(true, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(mtx);
    hasPendingJob = false;
    hasResult = false;
    thinking.store(false, std::memory_order_relaxed);
}

bool AIEngine::pollResult(NuocDi& outMove, uint64_t expectedToken) {
    std::lock_guard<std::mutex> lock(mtx);
    if (hasResult && completedToken == expectedToken) {
        outMove = completedMove;
        hasResult = false;
        return true;
    }
    return false;
}

void AIEngine::workerLoop() {
    while (true) {
        SearchJob job;
        {
            std::unique_lock<std::mutex> lock(mtx);
            cv.wait(lock, [this]() { return stopRequested || hasPendingJob; });
            if (stopRequested) break;

            job = std::move(pendingJob);
            hasPendingJob = false;
            cancelFlag.store(false, std::memory_order_relaxed);
            thinking.store(true, std::memory_order_relaxed);
        }

        auto t0 = std::chrono::steady_clock::now();
        int nodes = 0;
        NuocDi move = ChessAI::timNuocDi(job.snapshot, job.doKho, job.mauAI, &cancelFlag, &nodes);
        auto t1 = std::chrono::steady_clock::now();
        int elapsedMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

        {
            std::lock_guard<std::mutex> lock(mtx);
            lastNodes.store(nodes, std::memory_order_relaxed);
            lastTimeMs.store(elapsedMs, std::memory_order_relaxed);
            if (!stopRequested && job.token == activeToken.load(std::memory_order_relaxed) &&
                !cancelFlag.load(std::memory_order_relaxed)) {
                completedMove = move;
                completedToken = job.token;
                hasResult = true;
            }
            if (!hasPendingJob) {
                thinking.store(false, std::memory_order_relaxed);
            }
        }
    }
}
