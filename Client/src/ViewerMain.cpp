#include "raylib.h"
#include "rlgl.h"

#include "blockverse/core/Version.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

void printHelp() {
    std::cout
        << "BLOCKVERSE 3D Viewer " << blockverse::Version::major << '.'
        << blockverse::Version::minor << '.' << blockverse::Version::patch << '\n'
        << "Usage: blockverse_viewer [--load <scene.bvxscene>] [--help]\n\n"
        << "Without --load, the viewer searches for Projects/StarterWorld.bvxscene\n"
        << "and then StarterWorld.bvxscene in the current directory.\n\n"
        << "Controls:\n"
        << "  WASD        Move camera\n"
        << "  Mouse       Look around\n"
        << "  Mouse wheel Zoom\n"
        << "  F11         Toggle fullscreen\n"
        << "  ESC         Close viewer\n";
}

bool readScenePath(int argc, char* argv[], int& index, std::filesystem::path& path) {
    if (index + 1 >= argc) {
        std::cerr << "Missing file path after --load.\n";
        return false;
    }
    path = std::filesystem::path{argv[++index]};
    if (path.empty()) {
        std::cerr << "Scene path cannot be empty.\n";
        return false;
    }
    return true;
}

bool findDefaultScene(std::filesystem::path& path) {
    constexpr std::array<const char*, 2> candidates{{
        "Projects/StarterWorld.bvxscene",
        "StarterWorld.bvxscene"
    }};

    std::error_code error;
    for (const char* candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate, error) && !error) {
            path = candidate;
            return true;
        }
        error.clear();
    }
    return false;
}

Color colorForEntity(blockverse::EntityId id, bool active) {
    if (!active) {
        return Color{115, 120, 132, 255};
    }

    static constexpr std::array<Color, 6> palette{{
        Color{82, 166, 255, 255},
        Color{255, 166, 82, 255},
        Color{107, 214, 154, 255},
        Color{193, 139, 255, 255},
        Color{255, 117, 153, 255},
        Color{237, 211, 105, 255}
    }};
    return palette[static_cast<std::size_t>(id % palette.size())];
}

} // namespace

int main(int argc, char* argv[]) {
    using namespace blockverse;

    std::filesystem::path scenePath;
    bool customScenePath = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument{argv[index]};
        if (argument == "--help" || argument == "-h") {
            printHelp();
            return 0;
        }
        if (argument == "--load") {
            if (customScenePath || !readScenePath(argc, argv, index, scenePath)) {
                std::cerr << "--load may be provided only once.\n";
                return 2;
            }
            customScenePath = true;
            continue;
        }

        std::cerr << "Unknown argument: " << argument << '\n';
        printHelp();
        return 2;
    }

    if (!customScenePath && !findDefaultScene(scenePath)) {
        std::cerr
            << "No default scene found. Place Projects/StarterWorld.bvxscene "
            << "or StarterWorld.bvxscene in the current directory, or use --load.\n";
        return 3;
    }

    Scene scene{"BLOCKVERSE World"};
    std::ifstream sceneInput{scenePath};
    if (!sceneInput) {
        std::cerr << "Unable to open scene: " << scenePath.string() << '\n';
        return 3;
    }

    std::string loadError;
    if (!SceneSerializer::load(scene, sceneInput, &loadError)) {
        std::cerr << "Unable to load scene: " << loadError << '\n';
        return 4;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 800, "BLOCKVERSE | 3D World Viewer");
    if (!IsWindowReady()) {
        std::cerr << "Unable to initialize the BLOCKVERSE window.\n";
        return 5;
    }

    SetTargetFPS(120);
    SetExitKey(KEY_ESCAPE);

    Camera3D camera{};
    camera.position = Vector3{10.0F, 9.0F, 10.0F};
    camera.target = Vector3{0.0F, 0.0F, 0.0F};
    camera.up = Vector3{0.0F, 1.0F, 0.0F};
    camera.fovy = 45.0F;
    camera.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        UpdateCamera(&camera, CAMERA_FREE);

        if (IsKeyPressed(KEY_F11)) {
            ToggleFullscreen();
        }

        BeginDrawing();
        ClearBackground(Color{16, 19, 29, 255});

        BeginMode3D(camera);
        DrawPlane(
            Vector3{0.0F, -0.06F, 0.0F},
            Vector2{200.0F, 200.0F},
            Color{30, 35, 48, 255});
        DrawGrid(50, 1.0F);

        for (const Entity& entity : scene.entities()) {
            const Mat4 model = entity.transform().matrix();
            const Color tint = colorForEntity(entity.id(), entity.isActive());

            rlPushMatrix();
            rlMultMatrixf(model.data().data());
            DrawCubeV(Vector3{0.0F, 0.0F, 0.0F},
                      Vector3{1.0F, 1.0F, 1.0F}, tint);
            DrawCubeWiresV(Vector3{0.0F, 0.0F, 0.0F},
                           Vector3{1.0F, 1.0F, 1.0F},
                           Color{20, 23, 31, 255});
            rlPopMatrix();
        }
        EndMode3D();

        DrawRectangle(0, 0, GetScreenWidth(), 74, Color{9, 12, 20, 230});
        DrawText("BLOCKVERSE", 18, 12, 24, RAYWHITE);
        DrawText("3D WORLD VIEWER", 20, 40, 12, Color{130, 185, 255, 255});

        const std::string sceneLabel = "Scene: " + scene.name();
        const std::string objectLabel =
            "Objects: " + std::to_string(scene.entityCount());
        DrawText(sceneLabel.c_str(), 250, 18, 18, RAYWHITE);
        DrawText(objectLabel.c_str(), 250, 43, 14, Color{180, 190, 207, 255});

        DrawText("WASD: Move   Mouse: Look   Wheel: Zoom   F11: Fullscreen",
                 18, GetScreenHeight() - 28, 14, Color{185, 194, 210, 255});
        DrawFPS(GetScreenWidth() - 90, 18);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
