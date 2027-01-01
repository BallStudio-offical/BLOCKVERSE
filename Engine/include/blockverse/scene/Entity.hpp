#pragma once

#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/Transform.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace blockverse {
using EntityId = std::uint64_t;

class Entity final {
public:
    Entity(EntityId id, std::string name)
        : id_(id), name_(std::move(name)) {}

    [[nodiscard]] EntityId id() const noexcept { return id_; }
    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    void setName(std::string name) { name_ = std::move(name); }
    [[nodiscard]] bool isActive() const noexcept { return active_; }
    void setActive(bool active) noexcept { active_ = active; }
    [[nodiscard]] Transform& transform() noexcept { return transform_; }
    [[nodiscard]] const Transform& transform() const noexcept { return transform_; }

    template <typename T, typename... Args>
        requires std::derived_from<T, Component>
    T& addComponent(Args&&... args) {
        auto component = std::make_unique<T>(std::forward<Args>(args)...);
        T& result = *component;
        components_.push_back(std::move(component));
        return result;
    }

    Component& addComponent(std::unique_ptr<Component> component) {
        if (!component) {
            throw std::invalid_argument("Cannot attach a null component.");
        }
        Component& result = *component;
        components_.push_back(std::move(component));
        return result;
    }

    template <typename T>
        requires std::derived_from<T, Component>
    [[nodiscard]] T* getComponent() noexcept {
        for (const auto& component : components_) {
            if (auto* typed = dynamic_cast<T*>(component.get())) {
                return typed;
            }
        }
        return nullptr;
    }

    template <typename T>
        requires std::derived_from<T, Component>
    [[nodiscard]] const T* getComponent() const noexcept {
        for (const auto& component : components_) {
            if (const auto* typed = dynamic_cast<const T*>(component.get())) {
                return typed;
            }
        }
        return nullptr;
    }

    template <typename T>
        requires std::derived_from<T, Component>
    bool removeComponent() {
        const auto it = std::find_if(
            components_.begin(), components_.end(),
            [](const std::unique_ptr<Component>& component) {
                return dynamic_cast<T*>(component.get()) != nullptr;
            }
        );
        if (it == components_.end()) {
            return false;
        }
        components_.erase(it);
        return true;
    }

    [[nodiscard]] std::size_t componentCount() const noexcept {
        return components_.size();
    }

    [[nodiscard]] const std::vector<std::unique_ptr<Component>>& components() const noexcept {
        return components_;
    }

private:
    EntityId id_;
    std::string name_;
    bool active_{true};
    Transform transform_{};
    std::vector<std::unique_ptr<Component>> components_;
};
} // namespace blockverse
