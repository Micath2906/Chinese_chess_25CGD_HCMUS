#pragma once
#include <SFML/Network.hpp>
#include <string>
#include <queue>
#include <mutex>
#include <thread>
#include <atomic>

enum class NetRole {
    NONE,
    HOST,   // Holds Red (goes first)
    CLIENT  // Holds Black (goes second)
};

enum class NetState {
    DISCONNECTED,
    HOSTING_WAITING,
    CONNECTING,
    CONNECTED,
    ERROR_STATE
};

enum class NetMsgType : sf::Uint8 {
    MSG_HELLO = 1,
    MSG_MOVE = 2,
    MSG_RESIGN = 3,
    MSG_DRAW_OFFER = 4,
    MSG_DRAW_ACCEPT = 5,
    MSG_DRAW_DECLINE = 6,
    MSG_REMATCH = 7
};

struct NetMessage {
    NetMsgType type = NetMsgType::MSG_HELLO;
    std::string playerName;
    int charIndex = 0;
    bool isCoUp = false;
    sf::Uint32 coUpSeed = 0;
    float matchTime = 600.0f;
    int hBD = -1;
    int cBD = -1;
    int hKT = -1;
    int cKT = -1;
};

class NetworkManager {
public:
    NetworkManager();
    ~NetworkManager();

    NetworkManager(const NetworkManager&) = delete;
    NetworkManager& operator=(const NetworkManager&) = delete;

    bool startHost(unsigned short port);
    bool startConnect(const std::string& ip, unsigned short port);
    void disconnect();

    // Non-blocking per-frame poll (accepts host client & receives packets)
    void update();

    bool sendHello(const std::string& name, int charIdx, bool isCoUp, unsigned int seed, float matchTime);
    bool sendMove(int hBD, int cBD, int hKT, int cKT);
    bool sendSimple(NetMsgType type);

    bool pollMessage(NetMessage& outMsg);

    NetRole getRole() const { return role; }
    NetState getState() const { return state.load(std::memory_order_relaxed); }
    bool isConnected() const { return state.load(std::memory_order_relaxed) == NetState::CONNECTED; }
    unsigned short getPort() const { return activePort; }
    std::string getLocalIp() const;
    std::string getErrorMessage() const;

private:
    bool sendPacket(sf::Packet& pkt);
    void joinConnectThread();

    sf::TcpListener listener;
    sf::TcpSocket socket;
    NetRole role = NetRole::NONE;
    std::atomic<NetState> state{NetState::DISCONNECTED};
    unsigned short activePort = 54000;

    std::thread connectThread;
    std::atomic<bool> cancelConnect{false};

    mutable std::mutex mtx;
    std::queue<NetMessage> inbox;
    std::string errorMessage;
};
