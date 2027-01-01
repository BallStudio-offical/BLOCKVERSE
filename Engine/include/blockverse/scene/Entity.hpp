#pragma once

#include "blockverse/scene/Transform.hpp"

#include <cstdint>
#include <string>
#include <utility>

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

private:
    EntityId id_;
    std::string name_;
    bool active_{true};
    Transform transform_{};
};

} // namespace blockverse
