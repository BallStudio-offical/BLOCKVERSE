#include "blockverse/scene/Scene.hpp"

#include <algorithm>
#include <utility>

namespace blockverse {

Scene::Scene(std::string name)
    : name_(std::move(name)) {}

void Scene::setName(std::string name) {
    name_ = std::move(name);
}

Entity& Scene::createEntity(std::string name) {
    entities_.emplace_back(nextEntityId_++, std::move(name));
    return entities_.back();
}

bool Scene::destroyEntity(EntityId id) {
    const auto it = std::find_if(
        entities_.begin(),
        entities_.end(),
        [id](const Entity& entity) { return entity.id() == id; }
    );

    if (it == entities_.end()) {
        return false;
    }

    entities_.erase(it);
    return true;
}

Entity* Scene::findEntity(EntityId id) noexcept {
    const auto it = std::find_if(
        entities_.begin(),
        entities_.end(),
        [id](const Entity& entity) { return entity.id() == id; }
    );
    return it == entities_.end() ? nullptr : &(*it);
}

const Entity* Scene::findEntity(EntityId id) const noexcept {
    const auto it = std::find_if(
        entities_.begin(),
        entities_.end(),
        [id](const Entity& entity) { return entity.id() == id; }
    );
    return it == entities_.end() ? nullptr : &(*it);
}

void Scene::clear() noexcept {
    entities_.clear();
}

} // namespace blockverse
