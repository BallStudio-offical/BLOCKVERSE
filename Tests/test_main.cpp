#include "blockverse/assets/AssetManager.hpp"
#include "blockverse/core/FixedStepClock.hpp"
#include "blockverse/math/Mat4.hpp"
#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec2.hpp"
#include "blockverse/math/Vec3.hpp"
#include "blockverse/network/Matchmaker.hpp"
#include "blockverse/scene/Camera.hpp"
#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/ComponentRegistry.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
int failures = 0;

class HealthComponent final : public blockverse::Component {
public:
    explicit HealthComponent(int initialHealth = 0) : value(initialHealth) {}

    [[nodiscard]] std::string_view typeId() const noexcept override {
        return "test.health";
    }

    [[nodiscard]] bool serialize(std::ostream& output,
                                 std::string* error = nullptr) const override {
        output << value;
        if (!output) {
            if (error != nullptr) {
                *error = "Unable to write health value.";
            }
            return false;
        }
        if (error != nullptr) {
            error->clear();
        }
        return true;
    }

    [[nodiscard]] bool deserialize(std::istream& input,
                                   std::string* error = nullptr) override {
        int loadedValue = 0;
        if (!(input >> loadedValue) || loadedValue < 0) {
            if (error != nullptr) {
                *error = "Health value must be a non-negative integer.";
            }
            return false;
        }
        value = loadedValue;
        if (error != nullptr) {
            error->clear();
        }
        return true;
    }

    int value;
};

class UnregisteredComponent final : public blockverse::Component {
public:
    [[nodiscard]] std::string_view typeId() const noexcept override {
        return "test.unregistered";
    }

    [[nodiscard]] bool serialize(std::ostream& output,
                                 std::string* error = nullptr) const override {
        output << "test";
        if (!output && error != nullptr) {
            *error = "Unable to write test payload.";
        }
        return static_cast<bool>(output);
    }

    [[nodiscard]] bool deserialize(std::istream& input,
                                   std::string* error = nullptr) override {
        std::string value;
        if (!(input >> value) || value != "test") {
            if (error != nullptr) {
                *error = "Unexpected test component payload.";
            }
            return false;
        }
        return true;
    }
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

    std::string registryError;
    ComponentRegistry& componentRegistry = ComponentRegistry::instance();
    expect(componentRegistry.registerType(
               "test.health", [] { return std::make_unique<HealthComponent>(); }, &registryError),
           "Component registry accepts a valid factory");
    expect(!componentRegistry.registerType(
               "test.health", [] { return std::make_unique<HealthComponent>(); }, &registryError),
           "Component registry rejects duplicate type IDs");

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
    savedEntity.addComponent<HealthComponent>(73);

    std::stringstream serialized;
    std::string serializationError;
    expect(SceneSerializer::save(source, serialized, &serializationError),
           "Scene serializer saves a scene with components");
    expect(serialized.str().find("BLOCKVERSE_SCENE 2") == 0,
           "Scene serializer writes format version 2");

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
    expect(restoredEntity != nullptr && restoredEntity->componentCount() == 1,
           "Scene serializer restores component count");
    expect(restoredEntity != nullptr &&
               restoredEntity->getComponent<HealthComponent>() != nullptr &&
               restoredEntity->getComponent<HealthComponent>()->value == 73,
           "Scene serializer restores typed component data");
    Entity& nextEntity = restored.createEntity("After Load");
    expect(nextEntity.id() > savedId, "Scene serializer restores the next entity ID");

    std::stringstream versionOne{
        "BLOCKVERSE_SCENE 1\nSCENE \"Legacy World\"\n"
        "ENTITY 4 1 \"Old Player\"\n"
        "TRANSFORM 0 1 0 0 0 0 1 1 1\nEND_ENTITY\nEND_SCENE\n"};
    Scene legacyScene{"Legacy"};
    expect(SceneSerializer::load(legacyScene, versionOne, &serializationError),
           "Scene serializer remains compatible with version 1 files");
    expect(legacyScene.name() == "Legacy World" && legacyScene.entityCount() == 1,
           "Version 1 scene data remains readable");

    Scene unsupported{"Unsupported"};
    unsupported.createEntity("With Component").addComponent<UnregisteredComponent>();
    std::stringstream unsupportedOutput;
    expect(!SceneSerializer::save(unsupported, unsupportedOutput, &serializationError),
           "Scene serializer rejects unregistered component types");
    expect(unsupportedOutput.str().empty(),
           "Failed component serialization does not write partial scene data");

    std::stringstream unknownComponent{
        "BLOCKVERSE_SCENE 2\nSCENE \"Unknown\"\n"
        "ENTITY 1 1 \"Entity\"\nTRANSFORM 0 0 0 0 0 0 1 1 1\n"
        "COMPONENT \"test.missing\" \"42\"\nEND_ENTITY\nEND_SCENE\n"};
    const std::string preservedName = restored.name();
    expect(!SceneSerializer::load(restored, unknownComponent, &serializationError),
           "Scene serializer rejects unknown component types");
    expect(restored.name() == preservedName,
           "Unknown components do not partially replace the loaded scene");

    std::stringstream malformed{
        "BLOCKVERSE_SCENE 1\nSCENE \"Broken\"\nENTITY 7 1 \"Bad\"\nTRANSFORM invalid\n"};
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


    using namespace blockverse::network;
    const std::vector<PublicServer> publicServers{
        {"empty", "parkour-main", "127.0.0.1", 27015, 0, 12, 8, "eu", "0.1", true},
        {"full", "parkour-main", "127.0.0.1", 27016, 12, 12, 5, "eu", "0.1", true},
        {"other-place", "prison-escape", "127.0.0.1", 27017, 3, 12, 2, "eu", "0.1", true},
        {"closed", "parkour-main", "127.0.0.1", 27018, 2, 12, 1, "eu", "0.1", false},
        {"eu-1", "parkour-main", "127.0.0.1", 27019, 3, 12, 35, "eu", "0.1", true},
        {"us-1", "parkour-main", "127.0.0.1", 27020, 7, 12, 12, "us", "0.1", true},
        {"eu-2", "parkour-main", "127.0.0.1", 27021, 5, 12, 18, "eu", "0.1", true}
    };
    const MatchmakingResult defaultMatch = Matchmaker::choose("parkour-main", publicServers);
    expect(defaultMatch.action == MatchmakingResult::Action::JoinExisting &&
               defaultMatch.server && defaultMatch.server->id == "us-1",
           "Matchmaker chooses lowest-latency eligible non-full server");
    MatchmakingPreferences regionPreference;
    regionPreference.preferredRegion = "eu";
    const MatchmakingResult regionalMatch =
        Matchmaker::choose("parkour-main", publicServers, regionPreference);
    expect(regionalMatch.server && regionalMatch.server->id == "eu-2",
           "Matchmaker prioritizes preferred region before latency");
    MatchmakingPreferences populatedPreference;
    populatedPreference.strategy = ServerSelectionStrategy::MostPlayers;
    populatedPreference.preferredRegion = "eu";
    const MatchmakingResult populatedMatch =
        Matchmaker::choose("parkour-main", publicServers, populatedPreference);
    expect(populatedMatch.server && populatedMatch.server->id == "eu-2",
           "Matchmaker supports most-populated server strategy");
    MatchmakingPreferences pingLimit;
    pingLimit.maximumPingMs = 10;
    const MatchmakingResult noLowPingMatch =
        Matchmaker::choose("parkour-main", publicServers, pingLimit);
    expect(noLowPingMatch.action == MatchmakingResult::Action::CreateNew &&
               !noLowPingMatch.server,
           "Matchmaker requests a new instance when every eligible server exceeds ping limit");
    expect(Matchmaker::choose("missing-place", publicServers).action ==
               MatchmakingResult::Action::CreateNew,
           "Matchmaker requests a new instance when a place has no servers");

    const MatchmakingResult isolatedPlaceMatch =
        Matchmaker::choose("parkour-main", publicServers);
    expect(isolatedPlaceMatch.server &&
               isolatedPlaceMatch.server->placeId == "parkour-main" &&
               isolatedPlaceMatch.server->id != "other-place",
           "A place never joins another place's servers, even inside the same experience");
    expect(hasPlatformAdminPrivileges(PermissionRole::PlatformAdmin) &&
               !hasPlatformAdminPrivileges(PermissionRole::Player),
           "Only platform administrators receive elevated platform privileges");

    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All BLOCKVERSE core tests passed.\n";
    return EXIT_SUCCESS;
}
