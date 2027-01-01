#include "blockverse/math/Vec3.hpp"
#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/Scene.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
int failures = 0;

class HealthComponent final : public blockverse::Component {
public:
    explicit HealthComponent(int initialHealth) : value(initialHealth) {}
    int value;
};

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

    const Vec3 a{1.0F, 2.0F, 3.0F};
    const Vec3 b{2.0F, 3.0F, 4.0F};
    expect(a + b == Vec3{3.0F, 5.0F, 7.0F}, "Vec3 addition");
    expect(b - a == Vec3{1.0F, 1.0F, 1.0F}, "Vec3 subtraction");
    expect(a.dot(b) == 20.0F, "Vec3 dot product");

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
