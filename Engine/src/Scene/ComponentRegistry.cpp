#include "blockverse/scene/ComponentRegistry.hpp"

#include <exception>
#include <utility>

namespace blockverse {
namespace {
void setError(std::string* error, std::string message) {
    if (error != nullptr) {
        *error = std::move(message);
    }
}
} // namespace

ComponentRegistry& ComponentRegistry::instance() {
    static ComponentRegistry registry;
    return registry;
}

bool ComponentRegistry::registerType(
    std::string typeId, Factory factory, std::string* error) {
    if (typeId.empty()) {
        setError(error, "Component type ID cannot be empty.");
        return false;
    }
    if (!factory) {
        setError(error, "Component factory cannot be empty.");
        return false;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto [it, inserted] = factories_.emplace(std::move(typeId), std::move(factory));
        if (!inserted) {
            setError(error, "Component type is already registered: " + it->first);
            return false;
        }
    }

    if (error != nullptr) {
        error->clear();
    }
    return true;
}

bool ComponentRegistry::isRegistered(std::string_view typeId) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return factories_.find(std::string{typeId}) != factories_.end();
}

std::unique_ptr<Component> ComponentRegistry::create(
    std::string_view typeId, std::string* error) const {
    Factory factory;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto it = factories_.find(std::string{typeId});
        if (it == factories_.end()) {
            setError(error, "Component type is not registered: " + std::string{typeId});
            return nullptr;
        }
        factory = it->second;
    }

    try {
        std::unique_ptr<Component> component = factory();
        if (!component) {
            setError(error, "Component factory returned null: " + std::string{typeId});
            return nullptr;
        }
        if (component->typeId() != typeId) {
            setError(error, "Component factory returned a mismatched type ID.");
            return nullptr;
        }
        if (error != nullptr) {
            error->clear();
        }
        return component;
    } catch (const std::exception& exception) {
        setError(error, "Component factory failed: " + std::string{exception.what()});
    } catch (...) {
        setError(error, "Component factory failed with an unknown exception.");
    }
    return nullptr;
}

} // namespace blockverse
