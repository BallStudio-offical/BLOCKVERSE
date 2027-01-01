#include "raylib.h"
#include "rlgl.h"

#include "blockverse/core/Version.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
struct Editor {
    blockverse::Scene scene{"Untitled Place"};
    std::filesystem::path scenePath{"Projects/StarterWorld.bvxscene"};
    blockverse::EntityId selected{0};
    bool editingName{false};
    bool dirty{false};
    std::string status{"Ready"};
    float cameraYaw{0.78F};
    float cameraPitch{0.48F};
    float cameraDistance{15.0F};
};

Color entityColor(blockverse::EntityId id, bool active) {
    if (!active) return Color{100, 105, 118, 255};
    static constexpr Color palette[] = {
        Color{75, 155, 235, 255}, Color{235, 150, 75, 255},
        Color{100, 205, 145, 255}, Color{185, 125, 235, 255},
        Color{230, 105, 140, 255}, Color{220, 205, 95, 255}
    };
    return palette[id % (sizeof(palette) / sizeof(palette[0]))];
}

blockverse::Entity* selectedEntity(Editor& editor) {
    return editor.scene.findEntity(editor.selected);
}

void saveScene(Editor& editor) {
    std::ofstream output(editor.scenePath, std::ios::trunc);
    if (!output) {
        editor.status = "Save failed: cannot create file.";
        return;
    }
    std::string error;
    if (!blockverse::SceneSerializer::save(editor.scene, output, &error)) {
        editor.status = "Save failed: " + error;
        return;
    }
    editor.dirty = false;
    editor.status = "Saved: " + editor.scenePath.filename().string();
}

void addEntity(Editor& editor) {
    auto& entity = editor.scene.createEntity("Part");
    if (const auto* previous = selectedEntity(editor)) {
        entity.transform().position = previous->transform().position;
        entity.transform().position.x += 2.0F;
    } else {
        entity.transform().position = {0.0F, 0.5F, 0.0F};
    }
    editor.selected = entity.id();
    editor.dirty = true;
    editor.status = "Added a new Part.";
}

void drawButton(Rectangle rect, const char* text, bool hovered) {
    DrawRectangleRounded(rect, 0.15F, 6,
        hovered ? Color{57, 105, 158, 255} : Color{35, 57, 84, 255});
    DrawRectangleRoundedLines(rect, 0.15F, 6, Color{85, 125, 170, 255});
    DrawText(text, static_cast<int>(rect.x + 12),
             static_cast<int>(rect.y + (rect.height - 18) / 2.0F), 18, RAYWHITE);
}

bool clicked(Rectangle rect) {
    return CheckCollisionPointRec(GetMousePosition(), rect) &&
           IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void drawHierarchy(Editor& editor) {
    const int height = GetScreenHeight();
    DrawRectangle(0, 56, 250, height - 90, Color{20, 27, 40, 255});
    DrawText("EXPLORER", 18, 72, 15, Color{145, 185, 230, 255});

    const Rectangle addRect{14, 102, 104, 34};
    const Rectangle deleteRect{128, 102, 108, 34};
    drawButton(addRect, "+  Part", CheckCollisionPointRec(GetMousePosition(), addRect));
    drawButton(deleteRect, "Delete", CheckCollisionPointRec(GetMousePosition(), deleteRect));
    if (clicked(addRect)) addEntity(editor);
    if (clicked(deleteRect)) {
        if (editor.selected != 0 && editor.scene.destroyEntity(editor.selected)) {
            editor.selected = 0;
            editor.dirty = true;
            editor.status = "Object deleted.";
        }
    }

    int y = 154;
    for (const auto& entity : editor.scene.entities()) {
        const Rectangle row{8, static_cast<float>(y), 234, 30};
        const bool selected = entity.id() == editor.selected;
        if (selected) DrawRectangleRounded(row, 0.12F, 5, Color{43, 76, 115, 255});
        else if (CheckCollisionPointRec(GetMousePosition(), row))
            DrawRectangleRounded(row, 0.12F, 5, Color{31, 44, 64, 255});
        DrawCircle(23, y + 15, 5, entity.isActive()
            ? Color{95, 180, 255, 255} : Color{110, 115, 125, 255});
        DrawText(entity.name().c_str(), 36, y + 7, 15,
                 selected ? RAYWHITE : Color{190, 200, 216, 255});
        if (clicked(row)) editor.selected = entity.id();
        y += 34;
        if (y > height - 58) break;
    }
}

void drawInspector(Editor& editor) {
    const int width = GetScreenWidth();
    DrawRectangle(width - 280, 56, 280, GetScreenHeight() - 90, Color{20, 27, 40, 255});
    DrawText("PROPERTIES", width - 260, 72, 15, Color{145, 185, 230, 255});
    auto* entity = selectedEntity(editor);
    if (!entity) {
        DrawText("Select an object", width - 260, 112, 16, Color{150, 165, 185, 255});
        return;
    }

    const int x = width - 260;
    int y = 112;
    DrawText("NAME", x, y, 11, Color{135, 155, 180, 255});
    y += 18;
    DrawRectangleRounded(Rectangle{static_cast<float>(x), static_cast<float>(y), 236, 34},
                         0.12F, 5, editor.editingName
                             ? Color{45, 63, 88, 255} : Color{29, 40, 58, 255});
    DrawText(entity->name().c_str(), x + 10, y + 8, 15, RAYWHITE);
    if (clicked(Rectangle{static_cast<float>(x), static_cast<float>(y), 236, 34}))
        editor.editingName = true;
    y += 52;

    const auto& t = entity->transform();
    DrawText("TRANSFORM", x, y, 12, Color{145, 185, 230, 255});
    y += 24;
    auto property = [&](const char* label, float a, float b, float c) {
        DrawText(label, x, y, 13, Color{155, 170, 192, 255});
        DrawText(TextFormat("%.2f   %.2f   %.2f", a, b, c),
                 x + 58, y, 13, RAYWHITE);
        y += 26;
    };
    property("Position", t.position.x, t.position.y, t.position.z);
    property("Rotation", t.rotation.x, t.rotation.y, t.rotation.z);
    property("Scale", t.scale.x, t.scale.y, t.scale.z);

    const Rectangle activeRect{static_cast<float>(x), static_cast<float>(y + 8), 236, 34};
    drawButton(activeRect, entity->isActive() ? "Enabled  [click to disable]" :
                                               "Disabled [click to enable]",
               CheckCollisionPointRec(GetMousePosition(), activeRect));
    if (clicked(activeRect)) {
        entity->setActive(!entity->isActive());
        editor.dirty = true;
    }
}

void updateEditor(Editor& editor, float dt) {
    if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_S)) saveScene(editor);
    if (IsKeyPressed(KEY_ESCAPE)) editor.editingName = false;

    if (editor.editingName) {
        if (IsKeyPressed(KEY_ENTER)) editor.editingName = false;
        int key = GetCharPressed();
        while (key > 0) {
            if (key >= 32 && key <= 126) {
                if (auto* entity = selectedEntity(editor); entity && entity->name().size() < 48) {
                    entity->setName(entity->name() + static_cast<char>(key));
                    editor.dirty = true;
                }
            }
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE)) {
            if (auto* entity = selectedEntity(editor); entity && !entity->name().empty()) {
                std::string name = entity->name();
                name.pop_back();
                entity->setName(std::move(name));
                editor.dirty = true;
            }
        }
        return;
    }

    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        const Vector2 delta = GetMouseDelta();
        editor.cameraYaw -= delta.x * 0.004F;
        editor.cameraPitch = std::clamp(editor.cameraPitch + delta.y * 0.004F, 0.08F, 1.35F);
    }
    editor.cameraDistance = std::clamp(
        editor.cameraDistance - GetMouseWheelMove() * 1.2F, 4.0F, 70.0F);

    auto* entity = selectedEntity(editor);
    if (!entity) return;
    auto& t = entity->transform();
    const float step = IsKeyDown(KEY_LEFT_SHIFT) ? 5.0F * dt : 2.0F * dt;
    bool changed = false;
    if (IsKeyDown(KEY_LEFT)) { t.position.x -= step; changed = true; }
    if (IsKeyDown(KEY_RIGHT)) { t.position.x += step; changed = true; }
    if (IsKeyDown(KEY_UP)) { t.position.z -= step; changed = true; }
    if (IsKeyDown(KEY_DOWN)) { t.position.z += step; changed = true; }
    if (IsKeyDown(KEY_PAGE_UP)) { t.position.y += step; changed = true; }
    if (IsKeyDown(KEY_PAGE_DOWN)) { t.position.y -= step; changed = true; }
    if (IsKeyDown(KEY_Q)) { t.rotation.y -= step; changed = true; }
    if (IsKeyDown(KEY_E)) { t.rotation.y += step; changed = true; }
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
        t.scale.x += 0.1F; t.scale.y += 0.1F; t.scale.z += 0.1F; changed = true;
    }
    if ((IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) &&
        t.scale.x > 0.2F && t.scale.y > 0.2F && t.scale.z > 0.2F) {
        t.scale.x -= 0.1F; t.scale.y -= 0.1F; t.scale.z -= 0.1F; changed = true;
    }
    if (changed) editor.dirty = true;
}

} // namespace

int main(int argc, char** argv) {
    using namespace blockverse;
    Editor editor;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "BLOCKVERSE Studio " << Version::major << '.' << Version::minor
                      << '.' << Version::patch << "\nUsage: blockverse_studio [--scene FILE]\n";
            return 0;
        }
        if (arg == "--scene" && i + 1 < argc) editor.scenePath = argv[++i];
        else {
            std::cerr << "Unknown or incomplete option: " << arg << '\n';
            return 2;
        }
    }

    std::ifstream input(editor.scenePath);
    if (input) {
        std::string error;
        if (!SceneSerializer::load(editor.scene, input, &error)) {
            std::cerr << "Unable to load scene: " << error << '\n';
            return 3;
        }
        editor.status = "Loaded " + editor.scenePath.filename().string();
    } else {
        editor.scene.createEntity("Spawn Point");
        auto& player = editor.scene.createEntity("Player");
        player.transform().position = {0.0F, 1.0F, 0.0F};
        editor.selected = player.id();
        editor.dirty = true;
        editor.status = "Created a new scene.";
    }
    if (editor.selected == 0 && !editor.scene.entities().empty())
        editor.selected = editor.scene.entities().front().id();

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1500, 920, "BLOCKVERSE Studio");
    if (!IsWindowReady()) return 4;
    SetTargetFPS(120);
    SetExitKey(KEY_NULL);

    Camera3D camera{};
    camera.up = Vector3{0.0F, 1.0F, 0.0F};
    camera.fovy = 48.0F;
    camera.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.05F);
        updateEditor(editor, dt);

        const auto* selected = editor.scene.findEntity(editor.selected);
        Vector3 target{0.0F, 0.0F, 0.0F};
        if (selected) {
            const auto& p = selected->transform().position;
            target = Vector3{p.x, p.y, p.z};
        }
        const float horizontal = editor.cameraDistance * std::cos(editor.cameraPitch);
        camera.target = target;
        camera.position = Vector3{
            target.x + std::sin(editor.cameraYaw) * horizontal,
            target.y + std::sin(editor.cameraPitch) * editor.cameraDistance,
            target.z + std::cos(editor.cameraYaw) * horizontal
        };

        BeginDrawing();
        ClearBackground(Color{13, 18, 29, 255});
        BeginMode3D(camera);
        DrawPlane(Vector3{0.0F, -0.06F, 0.0F}, Vector2{500.0F, 500.0F},
                  Color{34, 42, 56, 255});
        DrawGrid(100, 1.0F);
        for (const Entity& entity : editor.scene.entities()) {
            const Mat4 model = entity.transform().matrix();
            const Color tint = entityColor(entity.id(), entity.isActive());
            rlPushMatrix();
            rlMultMatrixf(model.data().data());
            DrawCubeV(Vector3{0.0F, 0.0F, 0.0F},
                      Vector3{1.0F, 1.0F, 1.0F}, tint);
            DrawCubeWiresV(Vector3{0.0F, 0.0F, 0.0F},
                           Vector3{1.0F, 1.0F, 1.0F},
                           entity.id() == editor.selected ? RAYWHITE : Color{18, 23, 33, 255});
            EndMode3D();
            if (entity.id() == editor.selected) {
                DrawText("SELECTED", GetScreenWidth() / 2 - 40, 66, 12, Color{120, 190, 255, 255});
            }
            BeginMode3D(camera);
        }
        EndMode3D();

        DrawRectangle(0, 0, GetScreenWidth(), 56, Color{8, 12, 21, 245});
        DrawText("BLOCKVERSE", 18, 9, 22, RAYWHITE);
        DrawText("STUDIO", 20, 34, 10, Color{120, 185, 255, 255});
        const Rectangle saveRect{GetScreenWidth() - 124.0F, 10, 106, 36};
        drawButton(saveRect, editor.dirty ? "Save *" : "Save",
                   CheckCollisionPointRec(GetMousePosition(), saveRect));
        if (clicked(saveRect)) saveScene(editor);

        drawHierarchy(editor);
        drawInspector(editor);
        DrawRectangle(0, GetScreenHeight() - 34, GetScreenWidth(), 34, Color{8, 12, 21, 245});
        DrawText(editor.status.c_str(), 14, GetScreenHeight() - 24, 13, Color{185, 198, 218, 255});
        DrawText("RMB orbit | Wheel zoom | Arrows move | PgUp/PgDn height | Q/E rotate | +/- scale | Ctrl+S save",
                 390, GetScreenHeight() - 24, 12, Color{130, 150, 178, 255});
        EndDrawing();
    }

    if (editor.dirty) saveScene(editor);
    CloseWindow();
    return 0;
}
