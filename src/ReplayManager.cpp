#include "ReplayManager.h"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <ctime>

namespace fs = std::filesystem;

static std::string getNowString() {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmBuf);
    return std::string(buf);
}

bool ReplayManager::saveReplay(const ReplayRecord& rec, const std::string& path) {
    try {
        fs::path p(path);
        if (p.has_parent_path()) {
            fs::create_directories(p.parent_path());
        }
    } catch (...) {}

    std::ofstream f(path);
    if (!f.is_open()) return false;

    f << "XIANGQI_REPLAY_V1\n";
    f << (rec.timestamp.empty() ? getNowString() : rec.timestamp) << "\n";
    f << (rec.tenDo.empty() ? "Red" : rec.tenDo) << "\n";
    f << (rec.tenDen.empty() ? "Black" : rec.tenDen) << "\n";
    f << rec.nhanVatDo << " " << rec.nhanVatDen << " "
      << (rec.laCoUp ? 1 : 0) << " " << rec.coUpSeed << " "
      << rec.cheDo << " "
      << (rec.nguoiThang == Mau::DO ? "DO" : (rec.nguoiThang == Mau::DEN ? "DEN" : "HOA")) << "\n";
    f << rec.lyDoKetThuc << "\n";
    f << rec.moves.size() << "\n";
    for (const auto& m : rec.moves) {
        f << m.hBD << " " << m.cBD << " " << m.hKT << " " << m.cKT << "\n";
    }
    return true;
}

bool ReplayManager::loadReplay(const std::string& path, ReplayRecord& outRec) {
    std::ifstream f(path);
    if (!f.is_open()) return false;

    std::string header;
    if (!std::getline(f, header) || header != "XIANGQI_REPLAY_V1") return false;

    outRec = ReplayRecord();
    outRec.filePath = path;

    if (!std::getline(f, outRec.timestamp)) return false;
    if (!std::getline(f, outRec.tenDo)) return false;
    if (!std::getline(f, outRec.tenDen)) return false;

    std::string metaLine;
    if (!std::getline(f, metaLine)) return false;
    {
        std::istringstream iss(metaLine);
        int isUp = 0;
        std::string winnerStr;
        if (!(iss >> outRec.nhanVatDo >> outRec.nhanVatDen >> isUp >> outRec.coUpSeed >> outRec.cheDo >> winnerStr)) {
            return false;
        }
        outRec.laCoUp = (isUp == 1);
        if (winnerStr == "DO") outRec.nguoiThang = Mau::DO;
        else if (winnerStr == "DEN") outRec.nguoiThang = Mau::DEN;
        else outRec.nguoiThang = Mau::HOA;
    }

    if (!std::getline(f, outRec.lyDoKetThuc)) return false;

    size_t count = 0;
    if (!(f >> count)) return false;
    outRec.moves.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        ReplayMove m;
        if (!(f >> m.hBD >> m.cBD >> m.hKT >> m.cKT)) break;
        outRec.moves.push_back(m);
    }

    return true;
}

std::string ReplayManager::autoSaveMatch(const ReplayRecord& rec) {
    try {
        fs::create_directories("replays");
    } catch (...) {}

    ReplayRecord copy = rec;
    if (copy.timestamp.empty()) copy.timestamp = getNowString();

    // Rotate replay_5 <- replay_4 <- ... <- replay_1
    for (int i = 5; i >= 2; --i) {
        std::string src = "replays/replay_" + std::to_string(i - 1) + ".rep";
        std::string dst = "replays/replay_" + std::to_string(i) + ".rep";
        try {
            if (fs::exists(src)) {
                fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
            }
        } catch (...) {}
    }

    std::string latestPath = "replays/replay_1.rep";
    saveReplay(copy, latestPath);
    return latestPath;
}

std::vector<ReplayRecord> ReplayManager::listReplays() {
    std::vector<ReplayRecord> list;
    for (int i = 1; i <= 5; ++i) {
        std::string path = "replays/replay_" + std::to_string(i) + ".rep";
        if (fs::exists(path)) {
            ReplayRecord rec;
            if (loadReplay(path, rec)) {
                list.push_back(std::move(rec));
            }
        }
    }
    return list;
}
