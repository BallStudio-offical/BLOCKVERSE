#include "blockverse/assets/AssetManager.hpp"
#include "blockverse/core/FixedStepClock.hpp"
#include "blockverse/math/Mat4.hpp"
#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec2.hpp"
#include "blockverse/math/Vec3.hpp"
#include "blockverse/scene/Camera.hpp"
#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
int failures = 0;

class HealthComponent final : public blockverse::Component {
public:
    explicit HealthComponent(int initialHealth) : value(initialHealth) {}
    int value;
};

bool near(float lhs, float rhs, float epsilon = 0.0001F) {
    return std::abs(lhs - rhs) <= epsilon;
}

bool near(double lhs, double rhs, double epsilon = 0.0001) {
    return std::abs(lhs - rhs) <= epsilon;
}

void expect(bool condition, std::string_view message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    } else {
        std::cout << "[PASS] " << message << '\n';
    }
}
} // namespace

int main() {
    using namespace blockverse;

    const Vec2 screenVector{3.0F, 4.0F};
    expect(near(screenVector.length(), 5.0F), "Vec2 length");

    const Vec3 a{1.0F, 2.0F, 3.0F};
    const Vec3 b{2.0F, 3.0F, 4.0F};
    expect(a + b == Vec3{3.0F, 5.0F, 7.0F}, "Vec3 addition");
    expect(b - a == Vec3{1.0F, 1.0F, 1.0F}, "Vec3 subtraction");
    expect(a.dot(b) == 20.0F, "Vec3 dot product");
    expect(a.cross(b) == Vec3{-1.0F, 2.0F, -1.0F}, "Vec3 cross product");
    expect(near(Vec3{0.0F, 3.0F, 4.0F}.normalized().length(), 1.0F),
           "Vec3 normalization");

    const Quaternion quarterTurn =
        Quaternion::fromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> * 0.5F);
    const Vec3 rotated = quarterTurn.rotate({1.0F, 0.0F, 0.0F});
    expect(near(rotated.x, 0.0F) && near(rotated.y, 0.0F) && near(rotated.z, -1.0F),
           "Quaternion rotates a vector");
    expect(Quaternion::fromAxisAngle({}, 1.0F).w == 1.0F,
           "Quaternion handles a zero axis safely");

    const Mat4 translated = Mat4::translation({3.0F, 4.0F, 5.0F});
    const Vec3 translatedPoint = translated.transformPoint({1.0F, 1.0F, 1.0F});
    expect(translatedPoint == Vec3{4.0F, 5.0F, 6.0F}, "Mat4 transforms a point");
    const Mat4 composed = translated * Mat4::scale({2.0F, 2.0F, 2.0F});
    expect(composed.transformPoint({1.0F, 0.0F, 0.0F}) == Vec3{5.0F, 4.0F, 5.0F},
           "Mat4 composes transformations");
    const Mat4 view = Mat4::lookAt({0.0F, 0.0F, 5.0F}, {}, {0.0F, 1.0F, 0.0F});
    const Vec3 viewOrigin = view.transformPoint({});
    expect(near(viewOrigin.z, -5.0F), "Mat4 creates a look-at view matrix");
    const Mat4 projection = Mat4::perspective(
        std::numbers::pi_v<float> / 3.0F, 16.0F / 9.0F, 0.1F, 100.0F);
    expect(projection(3, 2) == -1.0F, "Mat4 creates a perspective projection");

    Transform modelTransform;
    modelTransform.position = {1.0F, 2.0F, 3.0F};
    modelTransform.scale = {2.0F, 1.0F, 1.0F};
    expect(modelTransform.matrix().transformPoint({1.0F, 0.0F, 0.0F}) ==
               Vec3{3.0F, 2.0F, 3.0F},
           "Transform builds a model matrix");

    Camera camera;
    camera.setPosition({0.0F, 0.0F, 5.0F});
    const Vec3 cameraSpacePoint = camera.viewMatrix().transformPoint({0.0F, 0.0F, 4.0F});
    expect(near(cameraSpacePoint.z, -1.0F), "Camera creates a view matrix from position");
    expect(camera.projectionMatrix()(3, 2) == -1.0F,
           "Camera exposes a perspective projection");
    camera.setOrientation(quarterTurn);
    expect(near(camera.forward().x, -1.0F) && near(camera.forward().z, 0.0F),
           "Camera orientation updates its forward direction");
    bool invalidCameraRejected = false;
    try {
        camera.setPerspective(1.0F, 0.0F, 0.1F, 100.0F);
    } catch (const std::invalid_argument&) {
        invalidCameraRejected = true;
    }
    expect(invalidCameraRejected, "Camera rejects an invalid projection");

    FixedStepClock clock{0.01, 0.25, 8};
    const FixedStepResult halfStep = clock.advance(0.025);
    expect(halfStep.fixedSteps == 2, "Fixed-step clock emits deterministic steps");
    expect(near(halfStep.interpolationAlpha, 0.5), "Fixed-step clock reports interpolation alpha");
    const FixedStepResult longFrame = clock.advance(1.0);
    expect(longFrame.fixedSteps == 8, "Fixed-step clock caps catch-up work");
    expect(longFrame.droppedTimeSeconds > 0.8, "Fixed-step clock accounts for dropped time");
    expect(clock.accumulatedSeconds() < clock.fixedStepSeconds(),
           "Fixed-step clock keeps its accumulator bounded");
    bool negativeDeltaRejected = false;
    try {
        (void)clock.advance(-0.1);
    } catch (const std::invalid_argument&) {
        negativeDeltaRejected = true;
    }
    expect(negativeDeltaRejected, "Fixed-step clock rejects negative frame time");

    Scene scene{"Test Scene"};
    Entity& first = scene.createEntity("First");
    const EntityId firstId = first.id();
    expect(scene.entityCount() == 1, "Scene creates an entity");
    expect(scene.findEntity(firstId) != nullptr, "Scene finds an entity by ID");
    expect(scene.findEntity(firstId)->name() == "First", "Entity keeps its name");

    first.transform().position = {4.0F, 5.0F, 6.0F};
    expect(scene.findEntity(firstId)->transform().position == Vec3{4.0F, 5.0F, 6.0F},
           "Entity transform can be changed");

    auto& health = first.addComponent<HealthComponent>(100);
    expect(health.value == 100, "Entity adds a typed component");
    expect(first.getComponent<HealthComponent>() != nullptr, "Entity finds a component by type");
    expect(first.getComponent<HealthComponent>()->value == 100, "Component data remains accessible");
    expect(first.componentCount() == 1, "Entity reports component count");
    expect(first.removeComponent<HealthComponent>(), "Entity removes a component by type");
    expect(first.getComponent<HealthComponent>() == nullptr, "Removed component is no longer available");
    expect(!first.removeComponent<HealthComponent>(), "Removing a missing component returns false");

    Entity& second = scene.createEntity("Second");
    expect(second.id() != firstId, "Entity IDs are unique within a scene");
    expect(scene.destroyEntity(firstId), "Scene destroys an existing entity");
    expect(!scene.destroyEntity(firstId), "Scene reports a missing entity");
    expect(scene.entityCount() == 1, "Scene count updates after deletion");

    scene.clear();
    expect(scene.entityCount() == 0, "Scene clears all entities");

    Scene source{"World with spaces"};
    Entity& savedEntity = source.createEntity("Player \"One\"");
    const EntityId savedId = savedEntity.id();
    savedEntity.setActive(false);
    savedEntity.transform().position = {1.25F, -2.5F, 3.75F};
    savedEntity.transform().rotation = {0.1F, 0.2F, 0.3F};
    savedEntity.transform().scale = {2.0F, 3.0F, 4.0F};

    std::stringstream serialized;
    std::string serializationError;
    expect(SceneSerializer::save(source, serialized, &serializationError),
           "Scene serializer saves a scene");

    Scene restored{"Before Load"};
    expect(SceneSerializer::load(restored, serialized, &serializationError),
           "Scene serializer loads a scene");
    expect(restored.name() == "World with spaces", "Scene serializer restores scene name");
    const Entity* restoredEntity = restored.findEntity(savedId);
    expect(restoredEntity != nullptr, "Scene serializer preserves entity IDs");
    expect(restoredEntity != nullptr && restoredEntity->name() == "Player \"One\"",
           "Scene serializer preserves quoted entity names");
    expect(restoredEntity != nullptr && !restoredEntity->isActive(),
           "Scene serializer preserves active state");
    expect(restoredEntity != nullptr &&
               restoredEntity->transform().position == Vec3{1.25F, -2.5F, 3.75F},
           "Scene serializer preserves position");
    expect(restoredEntity != nullptr &&
               restoredEntity->transform().scale == Vec3{2.0F, 3.0F, 4.0F},
           "Scene serializer preserves scale");
    Entity& nextEntity = restored.createEntity("After Load");
    expect(nextEntity.id() > savedId, "Scene serializer restores the next entity ID");

    Scene unsupported{"Unsupported"};
    unsupported.createEntity("With Component").addComponent<HealthComponent>(50);
    std::stringstream unsupportedOutput;
    expect(!SceneSerializer::save(unsupported, unsupportedOutput, &serializationError),
           "Scene serializer refuses unsupported component data");

    std::stringstream malformed{
        "BLOCKVERSE_SCENE 1\nSCENE \"Broken\"\nENTITY 7 1 \"Bad\"\nTRANSFORM invalid\n"};
    const std::string preservedName = restored.name();
    expect(!SceneSerializer::load(restored, malformed, &serializationError),
           "Scene serializer rejects malformed input");
    expect(restored.name() == preservedName,
           "Failed scene loading leaves the destination unchanged");

    const std::filesystem::path assetRoot =
        std::filesystem::temp_directory_path() / "blockverse_assetmanager_tests";
    std::error_code filesystemError;
    std::filesystem::remove_all(assetRoot, filesystemError);
    std::filesystem::create_directories(assetRoot / "assets" / "textures", filesystemError);
    expect(!filesystemError, "Asset tests create a temporary project");

    if (!filesystemError) {
        {
            std::ofstream textFile{assetRoot / "assets" / "textures" / "example.txt"};
            textFile << "BLOCKVERSE asset";
        }
        {
            std::ofstream binaryFile{
                assetRoot / "assets" / "textures" / "payload.bin", std::ios::binary};
            const char payload[] = {'A', '\0', 'B'};
            binaryFile.write(payload, static_cast<std::streamsize>(sizeof(payload)));
        }

        AssetManager assets{assetRoot};
        const auto resolved = assets.resolve("assets/textures/example.txt", &serializationError);
        expect(resolved.has_value(), "Asset manager resolves a project-relative file");

        const auto textAsset = assets.readText("assets/textures/example.txt", &serializationError);
        expect(textAsset.has_value() && *textAsset == "BLOCKVERSE asset",
               "Asset manager reads a text asset");

        const auto binaryAsset = assets.readBinary("assets/textures/payload.bin", &serializationError);
        expect(binaryAsset.has_value() && binaryAsset->size() == 3,
               "Asset manager reads binary asset bytes");
        expect(binaryAsset.has_value() &&
                   (*binaryAsset)[1] == std::byte{0},
               "Asset manager preserves embedded zero bytes");

        expect(!assets.resolve("../outside.txt", &serializationError).has_value(),
               "Asset manager rejects traversal outside the project");
        expect(!assets.resolve((assetRoot / "assets" / "textures" / "example.txt").string(),
                               &serializationError).has_value(),
               "Asset manager rejects absolute paths");
        expect(!assets.resolve("missing.asset", &serializationError).has_value(),
               "Asset manager reports missing assets");

        const std::string invalidPath{"bad\0path", 8};
        expect(!assets.resolve(invalidPath, &serializationError).has_value(),
               "Asset manager rejects embedded null characters");
    }

    std::filesystem::remove_all(assetRoot, filesystemError);
    expect(!filesystemError, "Asset tests clean up their temporary project");

    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All BLOCKVERSE core tests passed.\n";
    return EXIT_SUCCESS;
}
