#pragma once

#include "blockverse/scene/Component.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace blockverse {

class ComponentRegistry final {
public:
    using Factory = std::function<std::unique_ptr<Component>()>;

    [[nodiscard]] static ComponentRegistry& instance();

    // Register component factories during application startup, before loading projects.
    [[nodiscard]] bool registerType(std::string typeId, Factory factory,
                                    std::string* error = nullptr);

    [[nodiscard]] bool isRegistered(std::string_view typeId) const;
    [[nodiscard]] std::unique_ptr<Component> create(
        std::string_view typeId, std::string* error = nullptr) const;

private:
    ComponentRegistry() = default;

    mutable std::mutex mutex_;
    std::unordered_map<std::string, Factory> factories_;
};

} // namespace blockverse
