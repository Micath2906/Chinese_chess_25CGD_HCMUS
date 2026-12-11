#include "NetworkManager.h"

NetworkManager::NetworkManager() {
    listener.setBlocking(false);
    socket.setBlocking(false);
}

NetworkManager::~NetworkManager() {
    disconnect();
}

void NetworkManager::joinConnectThread() {
    cancelConnect.store(true, std::memory_order_relaxed);
    if (connectThread.joinable()) {
        connectThread.join();
    }
    cancelConnect.store(false, std::memory_order_relaxed);
}

bool NetworkManager::startHost(unsigned short port) {
    disconnect();
    role = NetRole::HOST;
    activePort = port;

    sf::Socket::Status st = listener.listen(port, sf::IpAddress::Any);
    if (st != sf::Socket::Done) {
        st = listener.listen(port, sf::IpAddress::LocalHost);
    }
    if (st != sf::Socket::Done) {
        std::lock_guard<std::mutex> lock(mtx);
        errorMessage = "Cannot bind port " + std::to_string(port);
        state.store(NetState::ERROR_STATE, std::memory_order_relaxed);
        return false;
    }

    listener.setBlocking(false);
    state.store(NetState::HOSTING_WAITING, std::memory_order_relaxed);
    return true;
}

bool NetworkManager::startConnect(const std::string& ip, unsigned short port) {
    disconnect();
    role = NetRole::CLIENT;
    activePort = port;
    state.store(NetState::CONNECTING, std::memory_order_relaxed);

    connectThread = std::thread([this, ip, port]() {
        socket.setBlocking(true);
        sf::Socket::Status status = socket.connect(sf::IpAddress(ip), port, sf::seconds(3.0f));
        socket.setBlocking(false);

        if (cancelConnect.load(std::memory_order_relaxed)) {
            socket.disconnect();
            return;
        }

        if (status == sf::Socket::Done) {
            state.store(NetState::CONNECTED, std::memory_order_relaxed);
        } else {
            std::lock_guard<std::mutex> lock(mtx);
            errorMessage = "Failed to connect to " + ip + ":" + std::to_string(port);
            state.store(NetState::ERROR_STATE, std::memory_order_relaxed);
        }
    });

    return true;
}

void NetworkManager::disconnect() {
    joinConnectThread();
    listener.close();
    socket.disconnect();
    socket.setBlocking(false);
    role = NetRole::NONE;
    state.store(NetState::DISCONNECTED, std::memory_order_relaxed);

    std::lock_guard<std::mutex> lock(mtx);
    while (!inbox.empty()) inbox.pop();
    errorMessage.clear();
}

void NetworkManager::update() {
    NetState st = state.load(std::memory_order_relaxed);

    if (st == NetState::HOSTING_WAITING) {
        if (listener.accept(socket) == sf::Socket::Done) {
            socket.setBlocking(false);
            listener.close();
            state.store(NetState::CONNECTED, std::memory_order_relaxed);
        }
        return;
    }

    if (st != NetState::CONNECTED) {
        return;
    }

    // Drain all available incoming packets (non-blocking)
    while (true) {
        sf::Packet pkt;
        sf::Socket::Status status = socket.receive(pkt);
        if (status == sf::Socket::Done) {
            sf::Uint8 rawType = 0;
            if (!(pkt >> rawType)) continue;

            NetMessage msg;
            msg.type = static_cast<NetMsgType>(rawType);
            if (msg.type == NetMsgType::MSG_HELLO) {
                sf::Int32 cIdx = 0;
                sf::Uint8 up = 0;
                sf::Uint32 seed = 0;
                float mt = 600.0f;
                if (pkt >> msg.playerName >> cIdx >> up >> seed >> mt) {
                    msg.charIndex = static_cast<int>(cIdx);
                    msg.isCoUp = (up != 0);
                    msg.coUpSeed = seed;
                    msg.matchTime = mt;
                }
            } else if (msg.type == NetMsgType::MSG_MOVE) {
                sf::Int32 a = -1, b = -1, c = -1, d = -1;
                if (pkt >> a >> b >> c >> d) {
                    msg.hBD = static_cast<int>(a);
                    msg.cBD = static_cast<int>(b);
                    msg.hKT = static_cast<int>(c);
                    msg.cKT = static_cast<int>(d);
                }
            }

            std::lock_guard<std::mutex> lock(mtx);
            inbox.push(std::move(msg));
        } else if (status == sf::Socket::Disconnected) {
            std::lock_guard<std::mutex> lock(mtx);
            errorMessage = "Opponent disconnected";
            state.store(NetState::ERROR_STATE, std::memory_order_relaxed);
            socket.disconnect();
            break;
        } else {
            break; // NotReady or Partial
        }
    }
}

bool NetworkManager::sendPacket(sf::Packet& pkt) {
    if (state.load(std::memory_order_relaxed) != NetState::CONNECTED) return false;
    socket.setBlocking(true);
    sf::Socket::Status st = socket.send(pkt);
    socket.setBlocking(false);
    if (st == sf::Socket::Disconnected || st == sf::Socket::Error) {
        std::lock_guard<std::mutex> lock(mtx);
        errorMessage = "Connection lost";
        state.store(NetState::ERROR_STATE, std::memory_order_relaxed);
        return false;
    }
    return (st == sf::Socket::Done);
}

bool NetworkManager::sendHello(const std::string& name, int charIdx, bool isCoUp, unsigned int seed, float matchTime) {
    sf::Packet pkt;
    pkt << static_cast<sf::Uint8>(NetMsgType::MSG_HELLO)
        << name
        << static_cast<sf::Int32>(charIdx)
        << static_cast<sf::Uint8>(isCoUp ? 1 : 0)
        << static_cast<sf::Uint32>(seed)
        << matchTime;
    return sendPacket(pkt);
}

bool NetworkManager::sendMove(int hBD, int cBD, int hKT, int cKT) {
    sf::Packet pkt;
    pkt << static_cast<sf::Uint8>(NetMsgType::MSG_MOVE)
        << static_cast<sf::Int32>(hBD)
        << static_cast<sf::Int32>(cBD)
        << static_cast<sf::Int32>(hKT)
        << static_cast<sf::Int32>(cKT);
    return sendPacket(pkt);
}

bool NetworkManager::sendSimple(NetMsgType type) {
    sf::Packet pkt;
    pkt << static_cast<sf::Uint8>(type);
    return sendPacket(pkt);
}

bool NetworkManager::pollMessage(NetMessage& outMsg) {
    std::lock_guard<std::mutex> lock(mtx);
    if (inbox.empty()) return false;
    outMsg = std::move(inbox.front());
    inbox.pop();
    return true;
}

std::string NetworkManager::getLocalIp() const {
    sf::IpAddress ip = sf::IpAddress::getLocalAddress();
    if (ip == sf::IpAddress::None) return "127.0.0.1";
    return ip.toString();
}

std::string NetworkManager::getErrorMessage() const {
    std::lock_guard<std::mutex> lock(mtx);
    return errorMessage;
}
