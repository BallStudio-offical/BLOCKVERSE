#pragma once

#include "blockverse/scene/Entity.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace blockverse {
class SceneSerializer;

class Scene final {
public:
    explicit Scene(std::string name = "Untitled");

    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    void setName(std::string name);

    Entity& createEntity(std::string name = "Entity");
    [[nodiscard]] bool destroyEntity(EntityId id);
    [[nodiscard]] Entity* findEntity(EntityId id) noexcept;
    [[nodiscard]] const Entity* findEntity(EntityId id) const noexcept;

    [[nodiscard]] std::size_t entityCount() const noexcept { return entities_.size(); }
    [[nodiscard]] const std::vector<Entity>& entities() const noexcept { return entities_; }

    void clear() noexcept;

private:
    friend class SceneSerializer;

    std::string name_;
    EntityId nextEntityId_{1};
    std::vector<Entity> entities_;
};
} // namespace blockverse
