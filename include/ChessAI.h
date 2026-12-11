#pragma once
#include "BanCo.h"
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <cstdint>

enum class DoKho {
    DE,
    TRUNG_BINH,
    KHO
};

class ChessAI {
public:
    static NuocDi timNuocDi(BanCo& banCo, DoKho doKho, Mau mauAI,
                            const std::atomic<bool>* cancelFlag = nullptr,
                            int* outNodes = nullptr);

private:
    static int danhGiaTheTran(const BanCo& banCo, Mau mauAI);
    static int layGiaTriQuan(const std::shared_ptr<QuanCo>& quan);
    static int layDiemViTri(const std::shared_ptr<QuanCo>& quan);

    static int minimax(BanCo& banCo, int doSau, int alpha, int beta,
                       bool laLuotAI, Mau mauAI,
                       const std::atomic<bool>* cancelFlag,
                       int& nodesVisited);
    static std::vector<NuocDi> layTatCaNuocDiHopLe(const BanCo& banCo, Mau mau);
};

// Independent background AI engine running on its own dedicated worker thread.
// Decouples Minimax/Alpha-Beta search completely from the SFML render/event loop.
class AIEngine {
public:
    AIEngine();
    ~AIEngine();

    AIEngine(const AIEngine&) = delete;
    AIEngine& operator=(const AIEngine&) = delete;

    void start();
    void stop();

    // Queue a new search on an immutable board snapshot; cancels any prior search.
    uint64_t requestMove(const BanCo& boardSnapshot, DoKho doKho, Mau mauAI);

    // Abort any running search and invalidate pending results.
    void cancel();

    // Non-blocking poll from main thread; returns true when expectedToken finished.
    bool pollResult(NuocDi& outMove, uint64_t expectedToken);

    bool isThinking() const { return thinking.load(std::memory_order_relaxed); }
    int getLastNodes() const { return lastNodes.load(std::memory_order_relaxed); }
    int getLastTimeMs() const { return lastTimeMs.load(std::memory_order_relaxed); }

private:
    struct SearchJob {
        BanCo snapshot;
        DoKho doKho = DoKho::TRUNG_BINH;
        Mau mauAI = Mau::DEN;
        uint64_t token = 0;
    };

    void workerLoop();

    std::thread workerThread;
    mutable std::mutex mtx;
    std::condition_variable cv;

    bool running = false;
    bool stopRequested = false;
    bool hasPendingJob = false;
    SearchJob pendingJob;

    bool hasResult = false;
    NuocDi completedMove;
    uint64_t completedToken = 0;

    std::atomic<uint64_t> activeToken{0};
    std::atomic<bool> cancelFlag{false};
    std::atomic<bool> thinking{false};
    std::atomic<int> lastNodes{0};
    std::atomic<int> lastTimeMs{0};
};
