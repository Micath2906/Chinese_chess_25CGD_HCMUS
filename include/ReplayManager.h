#pragma once
#include "BanCo.h"
#include <string>
#include <vector>

struct ReplayMove {
    int hBD = -1;
    int cBD = -1;
    int hKT = -1;
    int cKT = -1;
};

struct ReplayRecord {
    std::string filePath;
    std::string timestamp;
    std::string tenDo;
    std::string tenDen;
    int nhanVatDo = 0;
    int nhanVatDen = 1;
    bool laCoUp = false;
    unsigned int coUpSeed = 0;
    int cheDo = 1; // 1 = PvP, 2 = PvAI, 3 = Online
    Mau nguoiThang = Mau::HOA;
    std::string lyDoKetThuc;
    std::vector<ReplayMove> moves;
};

class ReplayManager {
public:
    static bool saveReplay(const ReplayRecord& rec, const std::string& path);
    static bool loadReplay(const std::string& path, ReplayRecord& outRec);
    static std::string autoSaveMatch(const ReplayRecord& rec);
    static std::vector<ReplayRecord> listReplays();
};
