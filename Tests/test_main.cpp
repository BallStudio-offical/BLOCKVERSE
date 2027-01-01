#include "blockverse/math/Mat4.hpp"
#include "blockverse/math/Quaternion.hpp"
#include "blockverse/math/Vec2.hpp"
#include "blockverse/math/Vec3.hpp"
#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/Scene.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>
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

    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All BLOCKVERSE core tests passed.\n";
    return EXIT_SUCCESS;
}
