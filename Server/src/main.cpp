#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <algorithm>
#include <atomic>
#include <csignal>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using Socket = SOCKET;
    constexpr Socket kInvalidSocket = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <unistd.h>
    using Socket = int;
    constexpr Socket kInvalidSocket = -1;
#endif

namespace {
std::atomic_bool g_running{true};
std::atomic<std::uint64_t> g_nextPlayerId{1};

struct Config {
    std::string placeId;
    std::string bindAddress{"0.0.0.0"};
    std::filesystem::path scenePath;
    unsigned short port{27015};
    std::size_t maxPlayers{12};
};

struct Client {
    Socket socket{kInvalidSocket};
    std::uint64_t id{0};
    std::string name;
    std::mutex sendMutex;
};

std::mutex g_clientsMutex;
std::vector<std::shared_ptr<Client>> g_clients;

void closeSocket(Socket socket) {
    if (socket == kInvalidSocket) return;
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

void interruptHandler(int) {
    g_running.store(false);
}

bool sendAll(const std::shared_ptr<Client>& client, const std::string& message) {
    std::lock_guard lock(client->sendMutex);
    if (client->socket == kInvalidSocket) return false;

    const char* data = message.data();
    std::size_t remaining = message.size();
    while (remaining > 0) {
#ifdef _WIN32
        const int sent = send(client->socket, data,
            static_cast<int>(std::min<std::size_t>(remaining, 1U << 20)), 0);
#else
        const auto sent = send(client->socket, data, remaining, MSG_NOSIGNAL);
#endif
        if (sent <= 0) return false;
        data += sent;
        remaining -= static_cast<std::size_t>(sent);
    }
    return true;
}

void broadcast(const std::string& message, std::uint64_t exceptId = 0) {
    std::vector<std::shared_ptr<Client>> snapshot;
    {
        std::lock_guard lock(g_clientsMutex);
        snapshot = g_clients;
    }
    for (const auto& client : snapshot) {
        if (client->id != exceptId) sendAll(client, message);
    }
}

std::size_t playerCount() {
    std::lock_guard lock(g_clientsMutex);
    return g_clients.size();
}

void removeClient(const std::shared_ptr<Client>& client) {
    {
        std::lock_guard lock(g_clientsMutex);
        std::erase_if(g_clients, [&](const auto& item) { return item->id == client->id; });
    }

    {
        std::lock_guard lock(client->sendMutex);
        if (client->socket != kInvalidSocket) {
#ifdef _WIN32
            shutdown(client->socket, SD_BOTH);
#else
            shutdown(client->socket, SHUT_RDWR);
#endif
            closeSocket(client->socket);
            client->socket = kInvalidSocket;
        }
    }

    std::cout << "[SERVER] " << client->name << " disconnected. "
              << playerCount() << " players online.\n";
    broadcast("PLAYER_LEFT " + std::to_string(client->id) + "\n");
}

bool validPlayerName(const std::string& name) {
    if (name.empty() || name.size() > 24) return false;
    return std::all_of(name.begin(), name.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
               (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
    });
}

bool receiveHandshake(Socket socket, std::string& line) {
    line.clear();
    char ch = 0;
    while (line.size() < 127) {
#ifdef _WIN32
        const int count = recv(socket, &ch, 1, 0);
#else
        const auto count = recv(socket, &ch, 1, 0);
#endif
        if (count <= 0) return false;
        if (ch == '\n') return true;
        if (ch != '\r') line.push_back(ch);
    }
    return false;
}

void clientLoop(const std::shared_ptr<Client>& client, const Config& config) {
    std::string pending;
    char buffer[2048];

    if (!sendAll(client, "BLOCKVERSE/1 WELCOME " + std::to_string(client->id) +
                        " " + config.placeId + " " +
                        std::to_string(playerCount()) + " " +
                        std::to_string(config.maxPlayers) + "\n")) {
        removeClient(client);
        return;
    }

    broadcast("PLAYER_JOINED " + std::to_string(client->id) + " " +
              client->name + "\n", client->id);

    std::cout << "[SERVER] " << client->name << " joined ("
              << playerCount() << '/' << config.maxPlayers << ").\n";

    while (g_running.load()) {
#ifdef _WIN32
        const int received = recv(client->socket, buffer, sizeof(buffer), 0);
#else
        const auto received = recv(client->socket, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0) break;

        pending.append(buffer, static_cast<std::size_t>(received));
        if (pending.size() > 8192) break;

        std::size_t newline = std::string::npos;
        while ((newline = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, newline);
            pending.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();

            std::istringstream input(line);
            std::string command;
            input >> command;

            if (command == "PING") {
                if (!sendAll(client, "PONG\n")) {
                    break;
                }
            } else if (command == "CHAT") {
                std::string message;
                std::getline(input >> std::ws, message);
                if (message.size() > 240) message.resize(240);
                if (!message.empty()) {
                    broadcast("CHAT " + std::to_string(client->id) + " " +
                              client->name + " " + message + "\n");
                }
            } else if (command == "MOVE") {
                float x = 0.0F, y = 0.0F, z = 0.0F, yaw = 0.0F;
                if (!(input >> x >> y >> z >> yaw) ||
                    !std::isfinite(x) || !std::isfinite(y) ||
                    !std::isfinite(z) || !std::isfinite(yaw) ||
                    std::abs(x) > 100000.0F || std::abs(y) > 100000.0F ||
                    std::abs(z) > 100000.0F || std::abs(yaw) > 100000.0F) {
                    sendAll(client, "ERROR invalid_move\n");
                    continue;
                }
                std::ostringstream state;
                state.precision(6);
                state << "STATE " << client->id << ' '
                      << x << ' ' << y << ' ' << z << ' ' << yaw << '\n';
                broadcast(state.str());
            } else if (command == "LEAVE") {
                pending.clear();
                removeClient(client);
                return;
            } else if (!command.empty()) {
                sendAll(client, "ERROR unknown_command\n");
            }
        }
    }

    removeClient(client);
}

bool parseArguments(int argc, char** argv, Config& config) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout
                << "BLOCKVERSE Dedicated Server\n"
                << "Usage: blockverse_server --place-id ID --scene FILE "
                   "[--port 27015] [--max-players 12] [--bind 0.0.0.0]\n\n"
                << "Options:\n"
                << "  --place-id ID       Unique Place identifier (required)\n"
                << "  --scene FILE        .bvxscene world file (required)\n"
                << "  --port PORT         TCP port (default: 27015)\n"
                << "  --max-players N     Player limit, 1..256 (default: 12)\n"
                << "  --bind ADDRESS      Bind address (default: 0.0.0.0)\n"
                << "  --help              Show this help\n\n"
                << "Protocol: newline-delimited BLOCKVERSE/1; commands: PING, CHAT, MOVE, LEAVE.\n";
            return false;
        }
        if (i + 1 >= argc) {
            std::cerr << "Missing value after " << arg << '\n';
            return false;
        }
        const std::string value = argv[++i];
        try {
            if (arg == "--place-id") config.placeId = value;
            else if (arg == "--scene") config.scenePath = value;
            else if (arg == "--bind") config.bindAddress = value;
            else if (arg == "--port") {
                const auto port = std::stoul(value);
                if (port == 0 || port > 65535) throw std::out_of_range("port");
                config.port = static_cast<unsigned short>(port);
            } else if (arg == "--max-players") {
                const auto count = std::stoul(value);
                if (count == 0 || count > 256) throw std::out_of_range("max players");
                config.maxPlayers = count;
            } else {
                std::cerr << "Unknown option: " << arg << '\n';
                return false;
            }
        } catch (const std::exception&) {
            std::cerr << "Invalid value for " << arg << ": " << value << '\n';
            return false;
        }
    }

    if (config.placeId.empty() || config.scenePath.empty()) {
        std::cerr << "--place-id and --scene are required. Use --help for usage.\n";
        return false;
    }
    if (config.placeId.size() > 64 ||
        !std::all_of(config.placeId.begin(), config.placeId.end(), [](unsigned char ch) {
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                   (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
        })) {
        std::cerr << "Place ID may contain only letters, digits, '-' and '_'.\n";
        return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    Config config;
    if (!parseArguments(argc, argv, config)) {
        return (argc > 1 && (std::string(argv[1]) == "--help" ||
                            std::string(argv[1]) == "-h")) ? 0 : 2;
    }

    blockverse::Scene scene{"BLOCKVERSE Server World"};
    std::ifstream sceneFile(config.scenePath);
    if (!sceneFile) {
        std::cerr << "[SERVER] Cannot open scene: " << config.scenePath << '\n';
        return 3;
    }
    std::string sceneError;
    if (!blockverse::SceneSerializer::load(scene, sceneFile, &sceneError)) {
        std::cerr << "[SERVER] Invalid scene: " << sceneError << '\n';
        return 4;
    }

#ifdef _WIN32
    WSADATA winsockData{};
    if (WSAStartup(MAKEWORD(2, 2), &winsockData) != 0) {
        std::cerr << "[SERVER] Winsock initialization failed.\n";
        return 5;
    }
#endif

    addrinfo hints{};
    // The first client transport is IPv4; avoid an IPv6-only wildcard listener on Windows.
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    addrinfo* addresses = nullptr;
    const std::string portText = std::to_string(config.port);
    const char* bindHost = config.bindAddress == "0.0.0.0" ? nullptr : config.bindAddress.c_str();

    if (getaddrinfo(bindHost, portText.c_str(), &hints, &addresses) != 0) {
        std::cerr << "[SERVER] Invalid bind address.\n";
#ifdef _WIN32
        WSACleanup();
#endif
        return 6;
    }

    Socket listener = kInvalidSocket;
    for (addrinfo* address = addresses; address != nullptr; address = address->ai_next) {
        listener = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (listener == kInvalidSocket) continue;
        int reuse = 1;
#ifdef _WIN32
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
        if (bind(listener, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0 &&
            listen(listener, SOMAXCONN) == 0) break;
        closeSocket(listener);
        listener = kInvalidSocket;
    }
    freeaddrinfo(addresses);

    if (listener == kInvalidSocket) {
        std::cerr << "[SERVER] Could not bind TCP port " << config.port << ".\n";
#ifdef _WIN32
        WSACleanup();
#endif
        return 7;
    }

    std::signal(SIGINT, interruptHandler);
    std::signal(SIGTERM, interruptHandler);

    std::cout << "========================================\n"
              << " BLOCKVERSE DEDICATED SERVER\n"
              << " Place: " << config.placeId << '\n'
              << " World: " << scene.name() << '\n'
              << " Entities: " << scene.entityCount() << '\n'
              << " Bind: " << config.bindAddress << ':' << config.port << '\n'
              << " Player limit: " << config.maxPlayers << '\n'
              << "========================================\n"
              << "[SERVER] Waiting for connections...\n";

    std::vector<std::thread> workers;
    while (g_running.load()) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(listener, &readable);
        timeval waitTime{0, 250000};
#ifdef _WIN32
        const int ready = select(0, &readable, nullptr, nullptr, &waitTime);
#else
        const int ready = select(listener + 1, &readable, nullptr, nullptr, &waitTime);
#endif
        if (ready == 0) continue;
        if (ready < 0) {
            if (!g_running.load()) break;
            continue;
        }

        sockaddr_storage peerAddress{};
#ifdef _WIN32
        int peerLength = sizeof(peerAddress);
#else
        socklen_t peerLength = sizeof(peerAddress);
#endif
        const Socket peer = accept(listener,
            reinterpret_cast<sockaddr*>(&peerAddress), &peerLength);
        if (peer == kInvalidSocket) {
            if (!g_running.load()) break;
            continue;
        }

        std::shared_ptr<Client> client = std::make_shared<Client>();
        client->socket = peer;
        client->id = g_nextPlayerId.fetch_add(1);

        bool accepted = false;
        {
            std::lock_guard lock(g_clientsMutex);
            if (g_clients.size() < config.maxPlayers) {
                g_clients.push_back(client);
                accepted = true;
            }
        }

        if (!accepted) {
            const std::string fullMessage = "ERROR server_full\n";
#ifdef _WIN32
            send(peer, fullMessage.data(), static_cast<int>(fullMessage.size()), 0);
#else
            send(peer, fullMessage.data(), fullMessage.size(), MSG_NOSIGNAL);
#endif
            closeSocket(peer);
            continue;
        }

        // The first line must identify the player; the worker reads it before
        // entering the regular command loop.
        // Bound the handshake wait so idle TCP connections cannot reserve a slot forever.
#ifdef _WIN32
        const DWORD receiveTimeout = 5000;
        setsockopt(peer, SOL_SOCKET, SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&receiveTimeout), sizeof(receiveTimeout));
#else
        timeval receiveTimeout{5, 0};
        setsockopt(peer, SOL_SOCKET, SO_RCVTIMEO, &receiveTimeout, sizeof(receiveTimeout));
#endif
        workers.emplace_back([client, config]() {
            std::string line;
            if (!receiveHandshake(client->socket, line)) {
                removeClient(client);
                return;
            }

            std::istringstream request(line);
            std::string protocol, command, requestedPlace, name;
            request >> protocol >> command >> requestedPlace >> name;
            if (protocol != "BLOCKVERSE/1" || command != "HELLO" ||
                !validPlayerName(name)) {
                sendAll(client, "ERROR expected_BLOCKVERSE_1_HELLO_place_name\n");
                removeClient(client);
                return;
            }
            if (requestedPlace != config.placeId) {
                sendAll(client, "ERROR wrong_place\n");
                removeClient(client);
                return;
            }
            client->name = name;
#ifdef _WIN32
            const DWORD noTimeout = 0;
            setsockopt(client->socket, SOL_SOCKET, SO_RCVTIMEO,
                       reinterpret_cast<const char*>(&noTimeout), sizeof(noTimeout));
#else
            timeval noTimeout{0, 0};
            setsockopt(client->socket, SOL_SOCKET, SO_RCVTIMEO, &noTimeout, sizeof(noTimeout));
#endif
            clientLoop(client, config);
        });
    }


    g_running.store(false);
#ifdef _WIN32
    shutdown(listener, SD_BOTH);
#else
    shutdown(listener, SHUT_RDWR);
#endif
    closeSocket(listener);

    std::vector<std::shared_ptr<Client>> remaining;
    {
        std::lock_guard lock(g_clientsMutex);
        remaining = g_clients;
    }
    for (const auto& client : remaining) {
        std::lock_guard lock(client->sendMutex);
        if (client->socket != kInvalidSocket) {
#ifdef _WIN32
            shutdown(client->socket, SD_BOTH);
#else
            shutdown(client->socket, SHUT_RDWR);
#endif
        }
    }
    for (auto& worker : workers) {
        if (worker.joinable()) worker.join();
    }

#ifdef _WIN32
    WSACleanup();
#endif
    std::cout << "[SERVER] Shutdown complete.\n";
    return 0;
}
