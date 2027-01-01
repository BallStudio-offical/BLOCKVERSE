#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #define WIN32_LEAN_AND_MEAN
    // Winsock only needs Windows base types. Avoid importing GDI/User APIs
    // whose names collide with raylib (Rectangle, CloseWindow, DrawText, etc.).
    #define NOGDI
    #define NOUSER
    #define NOSOUND
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <mstcpip.h>
#endif

#include "raylib.h"
#include "rlgl.h"

#include "blockverse/core/Version.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
    using Socket = SOCKET;
    constexpr Socket kInvalidSocket = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <sys/socket.h>
    #include <unistd.h>
    using Socket = int;
    constexpr Socket kInvalidSocket = -1;
#endif

namespace {
struct RemotePlayer {
    std::uint64_t id{0};
    Vector3 position{0.0F, 0.0F, 0.0F};
    float yaw{0.0F};
};

enum class Screen { Menu, Playing, Paused };

struct App {
    Screen screen{Screen::Menu};
    std::string host{"127.0.0.1"};
    std::string playerName{"Player"};
    std::string placeId{"parkour-main"};
    bool editingHost{false};
    bool editingName{false};
    bool editingPlace{false};
    std::string status{"Choose a mode to begin."};
    bool online{false};
    bool connected{false};
    Socket socket{kInvalidSocket};
    std::uint64_t playerId{0};
    std::string networkBuffer;
    std::vector<RemotePlayer> remotePlayers;
    Vector3 position{0.0F, 0.0F, 0.0F};
    float verticalVelocity{0.0F};
    float yaw{0.0F};
    float cameraPitch{0.22F};
    float moveSendTimer{0.0F};
};

void closeSocket(Socket socket) {
    if (socket == kInvalidSocket) return;
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

bool sendLine(Socket socket, const std::string& line) {
    const std::string message = line + "\n";
    std::size_t offset = 0;
    while (offset < message.size()) {
#ifdef _WIN32
        const int sent = send(socket, message.data() + offset,
                              static_cast<int>(message.size() - offset), 0);
#else
        const auto sent = send(socket, message.data() + offset,
                               message.size() - offset, MSG_NOSIGNAL);
#endif
        if (sent <= 0) return false;
        offset += static_cast<std::size_t>(sent);
    }
    return true;
}

void disconnect(App& app) {
    if (app.socket != kInvalidSocket) {
        if (app.connected) sendLine(app.socket, "LEAVE");
#ifdef _WIN32
        shutdown(app.socket, SD_BOTH);
#else
        shutdown(app.socket, SHUT_RDWR);
#endif
        closeSocket(app.socket);
    }
    app.socket = kInvalidSocket;
    app.connected = false;
    app.online = false;
    app.playerId = 0;
    app.remotePlayers.clear();
    app.networkBuffer.clear();
}

bool connectToServer(App& app) {
#ifdef _WIN32
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        app.status = "Network initialization failed.";
        return false;
    }
#endif
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(app.host.c_str(), "27015", &hints, &addresses) != 0) {
        app.status = "Invalid server address.";
        return false;
    }

    Socket connectedSocket = kInvalidSocket;
    for (addrinfo* address = addresses; address != nullptr; address = address->ai_next) {
        Socket candidate = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (candidate == kInvalidSocket) continue;
        if (connect(candidate, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0) {
            connectedSocket = candidate;
            break;
        }
        closeSocket(candidate);
    }
    freeaddrinfo(addresses);

    if (connectedSocket == kInvalidSocket) {
        app.status = "Could not connect. Check host and server port 27015.";
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    if (!sendLine(connectedSocket, "BLOCKVERSE/1 HELLO " + app.placeId + " " + app.playerName)) {
        closeSocket(connectedSocket);
        app.status = "Could not send handshake.";
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

#ifdef _WIN32
    u_long nonBlocking = 1;
    ioctlsocket(connectedSocket, FIONBIO, &nonBlocking);
#else
    const int flags = fcntl(connectedSocket, F_GETFL, 0);
    fcntl(connectedSocket, F_SETFL, flags | O_NONBLOCK);
#endif

    app.socket = connectedSocket;
    app.online = true;
    app.status = "Connected to server. Waiting for welcome...";
    return true;
}

void processNetwork(App& app) {
    if (app.socket == kInvalidSocket) return;
    char buffer[4096];
#ifdef _WIN32
    const int received = recv(app.socket, buffer, sizeof(buffer), 0);
#else
    const auto received = recv(app.socket, buffer, sizeof(buffer), 0);
#endif
    if (received == 0) {
        disconnect(app);
        app.status = "Server disconnected.";
        app.screen = Screen::Paused;
        return;
    }
    if (received < 0) {
#ifdef _WIN32
        const int error = WSAGetLastError();
        if (error != WSAEWOULDBLOCK) {
#else
        if (errno != EWOULDBLOCK && errno != EAGAIN && errno != EINTR) {
#endif
            disconnect(app);
            app.status = "Network connection lost.";
            app.screen = Screen::Paused;
        }
        return;
    }

    app.networkBuffer.append(buffer, static_cast<std::size_t>(received));
    if (app.networkBuffer.size() > 16384) {
        disconnect(app);
        app.status = "Server sent an oversized message.";
        app.screen = Screen::Paused;
        return;
    }

    std::size_t newline = std::string::npos;
    while ((newline = app.networkBuffer.find('\n')) != std::string::npos) {
        const std::string line = app.networkBuffer.substr(0, newline);
        app.networkBuffer.erase(0, newline + 1);
        std::istringstream input(line);
        std::string first, second;
        input >> first >> second;
        if (first == "BLOCKVERSE/1" && second == "WELCOME") {
            std::string place;
            std::size_t players = 0, capacity = 0;
            input >> app.playerId >> place >> players >> capacity;
            if (place != app.placeId) {
                disconnect(app);
                app.status = "Wrong Place server. Expected: " + app.placeId;
                app.screen = Screen::Paused;
                EnableCursor();
            } else {
                app.connected = app.playerId != 0;
                app.status = app.connected ? "Online: " + place : "Server handshake failed.";
            }
        } else if (first == "STATE") {
            RemotePlayer remote;
            input >> remote.id >> remote.position.x >> remote.position.y
                  >> remote.position.z >> remote.yaw;
            if (input && remote.id != app.playerId) {
                auto it = std::find_if(app.remotePlayers.begin(), app.remotePlayers.end(),
                    [&](const RemotePlayer& item) { return item.id == remote.id; });
                if (it == app.remotePlayers.end()) app.remotePlayers.push_back(remote);
                else *it = remote;
            }
        } else if (first == "PLAYER_LEFT") {
            std::uint64_t id = 0;
            input >> id;
            std::erase_if(app.remotePlayers, [&](const RemotePlayer& item) { return item.id == id; });
        } else if (first == "ERROR") {
            app.status = "Server rejected the connection.";
        }
    }
}

void drawCharacter(Vector3 position, float yaw, Color color) {
    const Vector3 body{position.x, position.y + 0.9F, position.z};
    DrawCubeV(body, Vector3{0.65F, 1.25F, 0.38F}, color);
    DrawCubeWiresV(body, Vector3{0.65F, 1.25F, 0.38F}, Color{25, 30, 42, 255});
    const Vector3 head{position.x, position.y + 1.7F, position.z};
    DrawSphere(head, 0.28F, Color{235, 198, 160, 255});
    const Vector3 facing{
        position.x + std::sin(yaw) * 0.48F,
        position.y + 1.0F,
        position.z + std::cos(yaw) * 0.48F
    };
    DrawLine3D(Vector3{position.x, position.y + 1.0F, position.z}, facing, RAYWHITE);
}

void beginLocalGame(App& app) {
    disconnect(app);
    app.screen = Screen::Playing;
    app.position = Vector3{0.0F, 0.0F, 0.0F};
    app.verticalVelocity = 0.0F;
    app.yaw = 0.0F;
    app.status = "Local world";
    EnableCursor();
}

void beginOnlineGame(App& app) {
    if (!connectToServer(app)) return;
    app.screen = Screen::Playing;
    app.position = Vector3{0.0F, 0.0F, 0.0F};
    app.verticalVelocity = 0.0F;
    app.yaw = 0.0F;
    EnableCursor();
}

bool button(Rectangle rect, const char* label, Color base = Color{35, 75, 120, 255}) {
    const Vector2 mouse = GetMousePosition();
    const bool hovered = CheckCollisionPointRec(mouse, rect);
    DrawRectangleRounded(rect, 0.18F, 8, hovered ? Color{60, 125, 190, 255} : base);
    DrawRectangleRoundedLines(rect, 0.18F, 8, Color{100, 160, 220, 255});
    const int width = MeasureText(label, 20);
    DrawText(label, static_cast<int>(rect.x + (rect.width - width) / 2.0F),
             static_cast<int>(rect.y + (rect.height - 20) / 2.0F), 20, RAYWHITE);
    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void drawMenu(App& app) {
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    DrawRectangleGradientV(0, 0, width, height, Color{10, 17, 31, 255}, Color{19, 28, 48, 255});
    DrawCircle(width - 100, 100, 190, Fade(Color{40, 100, 170, 255}, 0.12F));
    DrawText("BLOCKVERSE", 70, 65, 48, RAYWHITE);
    DrawText("PLAY. CREATE. EXPLORE.", 74, 120, 18, Color{120, 190, 255, 255});
    DrawText("PLAYER", 74, 190, 15, Color{155, 175, 205, 255});

    const Rectangle hostBox{74, 240, 360, 42};
    const Rectangle nameBox{74, 300, 360, 42};
    const Rectangle placeBox{74, 360, 360, 42};
    DrawText("SERVER ADDRESS", 74, 220, 12, Color{160, 175, 198, 255});
    DrawRectangleRounded(hostBox, 0.12F, 6, app.editingHost ? Color{39, 54, 77, 255} : Color{27, 38, 57, 255});
    DrawText(app.host.c_str(), 88, 252, 18, RAYWHITE);
    DrawText("PLAYER NAME", 74, 282, 12, Color{160, 175, 198, 255});
    DrawRectangleRounded(nameBox, 0.12F, 6, app.editingName ? Color{39, 54, 77, 255} : Color{27, 38, 57, 255});
    DrawText(app.playerName.c_str(), 88, 312, 18, RAYWHITE);
    DrawText("PLACE ID", 74, 342, 12, Color{160, 175, 198, 255});
    DrawRectangleRounded(placeBox, 0.12F, 6, app.editingPlace
        ? Color{39, 54, 77, 255} : Color{27, 38, 57, 255});
    DrawText(app.placeId.c_str(), 88, 372, 18, RAYWHITE);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const Vector2 mouse = GetMousePosition();
        app.editingHost = CheckCollisionPointRec(mouse, hostBox);
        app.editingName = CheckCollisionPointRec(mouse, nameBox);
        app.editingPlace = CheckCollisionPointRec(mouse, placeBox);
    }
    if (app.editingHost || app.editingName || app.editingPlace) {
        int key = GetCharPressed();
        while (key > 0) {
            std::string& value = app.editingHost ? app.host :
                (app.editingName ? app.playerName : app.placeId);
            const std::size_t limit = app.editingHost ? 80U :
                (app.editingName ? 24U : 64U);
            if (key >= 32 && key <= 126 && value.size() < limit) {
                value.push_back(static_cast<char>(key));
            }
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE)) {
            std::string& value = app.editingHost ? app.host :
                (app.editingName ? app.playerName : app.placeId);
            if (!value.empty()) value.pop_back();
        }
    }

    if (button(Rectangle{74, 430, 360, 54}, "PLAY LOCAL")) beginLocalGame(app);
    if (button(Rectangle{74, 498, 360, 54}, "JOIN SERVER", Color{34, 105, 85, 255})) beginOnlineGame(app);
    DrawText(app.status.c_str(), 74, height - 52, 16, Color{180, 195, 216, 255});
    DrawText("Dedicated server TCP port: 27015", 74, height - 28, 12, Color{115, 135, 165, 255});
}

void drawPause(App& app) {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.68F));
    const int center = GetScreenWidth() / 2;
    DrawText("PAUSED", center - MeasureText("PAUSED", 38) / 2, 170, 38, RAYWHITE);
    if (button(Rectangle{static_cast<float>(center - 150), 250, 300, 52}, "RESUME")) {
        app.screen = Screen::Playing;
        DisableCursor();
    }
    if (button(Rectangle{static_cast<float>(center - 150), 318, 300, 52}, "MAIN MENU", Color{90, 60, 70, 255})) {
        disconnect(app);
        app.screen = Screen::Menu;
        EnableCursor();
    }
}

} // namespace

int main(int argc, char** argv) {
    using namespace blockverse;
    std::filesystem::path scenePath{"Projects/StarterWorld.bvxscene"};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "BLOCKVERSE Player " << Version::major << '.' << Version::minor
                      << '.' << Version::patch << "\nUsage: blockverse_player [--scene FILE]\n";
            return 0;
        }
        if (arg == "--scene" && i + 1 < argc) scenePath = argv[++i];
        else {
            std::cerr << "Unknown or incomplete option: " << arg << '\n';
            return 2;
        }
    }

    Scene scene{"BLOCKVERSE World"};
    std::ifstream input(scenePath);
    if (!input) {
        std::cerr << "Unable to open scene: " << scenePath << '\n';
        return 3;
    }
    std::string error;
    if (!SceneSerializer::load(scene, input, &error)) {
        std::cerr << "Unable to load scene: " << error << '\n';
        return 4;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1440, 900, "BLOCKVERSE Player");
    if (!IsWindowReady()) return 5;
    SetTargetFPS(120);
    SetExitKey(KEY_NULL);
    // Keep the OS cursor free in the main menu. Do not repeatedly toggle
    // cursor mode every frame: that can cause cursor recentering/jitter.
    EnableCursor();

    App app;
    Camera3D camera{};
    camera.up = Vector3{0.0F, 1.0F, 0.0F};
    camera.fovy = 60.0F;
    camera.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.05F);

        if (app.screen == Screen::Playing) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                app.screen = Screen::Paused;
                EnableCursor();
            } else {
                // Third-person camera: rotate only while the right mouse button is held.
                // Keep the cursor visible and free the rest of the time.
                if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
                    const Vector2 mouse = GetMouseDelta();
                    app.yaw += mouse.x * 0.0035F;
                    app.cameraPitch = std::clamp(app.cameraPitch - mouse.y * 0.0025F, -0.15F, 0.75F);
                }

                Vector3 forward{std::sin(app.yaw), 0.0F, std::cos(app.yaw)};
                // The camera looks along +Z at yaw=0, so screen-right is -X.
                Vector3 right{-std::cos(app.yaw), 0.0F, std::sin(app.yaw)};
                Vector3 movement{0.0F, 0.0F, 0.0F};
                if (IsKeyDown(KEY_W)) { movement.x += forward.x; movement.z += forward.z; }
                if (IsKeyDown(KEY_S)) { movement.x -= forward.x; movement.z -= forward.z; }
                if (IsKeyDown(KEY_D)) { movement.x += right.x; movement.z += right.z; }
                if (IsKeyDown(KEY_A)) { movement.x -= right.x; movement.z -= right.z; }
                const float length = std::sqrt(movement.x * movement.x + movement.z * movement.z);
                if (length > 0.001F) {
                    const float speed = IsKeyDown(KEY_LEFT_SHIFT) ? 8.0F : 5.0F;
                    app.position.x += movement.x / length * speed * dt;
                    app.position.z += movement.z / length * speed * dt;
                }

                if (IsKeyPressed(KEY_SPACE) && app.position.y <= 0.001F) app.verticalVelocity = 6.0F;
                app.verticalVelocity -= 18.0F * dt;
                app.position.y += app.verticalVelocity * dt;
                if (app.position.y < 0.0F) {
                    app.position.y = 0.0F;
                    app.verticalVelocity = 0.0F;
                }

                if (app.online) {
                    processNetwork(app);
                    app.moveSendTimer += dt;
                    if (app.connected && app.moveSendTimer >= 0.05F) {
                        app.moveSendTimer = 0.0F;
                        std::ostringstream move;
                        move.precision(5);
                        move << "MOVE " << app.position.x << ' ' << app.position.y
                             << ' ' << app.position.z << ' ' << app.yaw;
                        if (!sendLine(app.socket, move.str())) {
                            disconnect(app);
                            app.status = "Lost connection to server.";
                            app.screen = Screen::Paused;
                            EnableCursor();
                        }
                    }
                }
            }
        }

        const float cameraDistance = 6.0F;
        const float horizontalDistance = cameraDistance * std::cos(app.cameraPitch);
        camera.target = Vector3{app.position.x, app.position.y + 1.15F, app.position.z};
        camera.position = Vector3{
            camera.target.x - std::sin(app.yaw) * horizontalDistance,
            camera.target.y + std::sin(app.cameraPitch) * cameraDistance + 1.0F,
            camera.target.z - std::cos(app.yaw) * horizontalDistance
        };

        BeginDrawing();
        ClearBackground(Color{13, 18, 29, 255});
        if (app.screen == Screen::Menu) {
            drawMenu(app);
        } else {
            BeginMode3D(camera);
            DrawPlane(Vector3{0.0F, -0.04F, 0.0F}, Vector2{500.0F, 500.0F},
                      Color{35, 43, 58, 255});
            DrawGrid(100, 1.0F);

            for (const Entity& entity : scene.entities()) {
                const Mat4 model = entity.transform().matrix();
                const Color tint = entity.isActive()
                    ? Color{80, 145, 210, 255} : Color{100, 105, 115, 255};
                rlPushMatrix();
                rlMultMatrixf(model.data().data());
                DrawCubeV(Vector3{0.0F, 0.0F, 0.0F},
                          Vector3{1.0F, 1.0F, 1.0F}, tint);
                DrawCubeWiresV(Vector3{0.0F, 0.0F, 0.0F},
                               Vector3{1.0F, 1.0F, 1.0F}, Color{18, 23, 33, 255});
                rlPopMatrix();
            }

            drawCharacter(app.position, app.yaw, Color{70, 165, 255, 255});
            for (const RemotePlayer& remote : app.remotePlayers) {
                drawCharacter(remote.position, remote.yaw, Color{255, 170, 90, 255});
            }
            EndMode3D();

            DrawRectangle(0, 0, GetScreenWidth(), 64, Fade(Color{7, 11, 19, 255}, 0.92F));
            DrawText("BLOCKVERSE", 20, 12, 24, RAYWHITE);
            DrawText(app.online ? (app.connected ? "ONLINE" : "CONNECTING") : "LOCAL",
                     22, 39, 11, app.online ? Color{90, 220, 160, 255} : Color{120, 175, 245, 255});
            DrawText("WASD Move  |  Hold RMB: Rotate Camera  |  Space Jump  |  Shift Run  |  ESC Pause",
                     20, GetScreenHeight() - 26, 14, Color{185, 198, 218, 255});
            const std::string players = "Players: " + std::to_string(app.remotePlayers.size() + 1);
            DrawText(players.c_str(), GetScreenWidth() - 150, 18, 16, RAYWHITE);

            if (app.screen == Screen::Paused) drawPause(app);
        }
        EndDrawing();
    }

    disconnect(app);
    CloseWindow();
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
