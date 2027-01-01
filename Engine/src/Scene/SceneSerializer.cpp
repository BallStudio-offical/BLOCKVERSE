#include "blockverse/scene/SceneSerializer.hpp"

#include "blockverse/scene/ComponentRegistry.hpp"
#include "blockverse/scene/Scene.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace blockverse {
namespace {
constexpr unsigned int kCurrentSceneFormatVersion = 2;

bool fail(std::string* error, const std::string& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

bool isFinite(const Transform& transform) {
    const auto finite = [](const Vec3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    };
    return finite(transform.position) && finite(transform.rotation) && finite(transform.scale);
}
} // namespace

bool SceneSerializer::save(const Scene& scene, std::ostream& output, std::string* error) {
    std::ostringstream buffer;
    buffer << std::setprecision(std::numeric_limits<float>::max_digits10);
    buffer << "BLOCKVERSE_SCENE " << kCurrentSceneFormatVersion << '\n';
    buffer << "SCENE " << std::quoted(scene.name_) << '\n';

    const ComponentRegistry& registry = ComponentRegistry::instance();

    for (const Entity& entity : scene.entities_) {
        if (!isFinite(entity.transform())) {
            return fail(error, "Scene contains a non-finite transform.");
        }

        const Transform& transform = entity.transform();
        buffer << "ENTITY " << entity.id() << ' '
               << (entity.isActive() ? 1 : 0) << ' '
               << std::quoted(entity.name()) << '\n';
        buffer << "TRANSFORM "
               << transform.position.x << ' ' << transform.position.y << ' ' << transform.position.z << ' '
               << transform.rotation.x << ' ' << transform.rotation.y << ' ' << transform.rotation.z << ' '
               << transform.scale.x << ' ' << transform.scale.y << ' ' << transform.scale.z << '\n';

        for (const auto& component : entity.components()) {
            const std::string typeId{component->typeId()};
            if (typeId.empty()) {
                return fail(error, "A component has an empty stable type ID.");
            }
            if (!registry.isRegistered(typeId)) {
                return fail(error, "Component type is not registered: " + typeId);
            }

            std::ostringstream payload;
            std::string componentError;
            if (!component->serialize(payload, &componentError) || !payload) {
                const std::string reason = componentError.empty()
                    ? "component serialization failed"
                    : componentError;
                return fail(error, "Unable to serialize component " + typeId + ": " + reason);
            }

            buffer << "COMPONENT " << std::quoted(typeId) << ' '
                   << std::quoted(payload.str()) << '\n';
        }

        buffer << "END_ENTITY\n";
    }

    buffer << "END_SCENE\n";
    if (!buffer) {
        return fail(error, "Failed while preparing scene data.");
    }

    output << buffer.str();
    if (!output) {
        return fail(error, "Failed while writing scene data.");
    }
    if (error != nullptr) {
        error->clear();
    }
    return true;
}

bool SceneSerializer::load(Scene& scene, std::istream& input, std::string* error) {
    std::string token;
    unsigned int version = 0;
    if (!(input >> token >> version) || token != "BLOCKVERSE_SCENE") {
        return fail(error, "Invalid scene header.");
    }
    if (version != 1 && version != kCurrentSceneFormatVersion) {
        return fail(error, "Unsupported scene format version.");
    }

    std::string sceneName;
    if (!(input >> token >> std::quoted(sceneName)) || token != "SCENE") {
        return fail(error, "Missing or invalid scene name.");
    }

    Scene candidate{std::move(sceneName)};
    std::unordered_set<EntityId> seenIds;
    const ComponentRegistry& registry = ComponentRegistry::instance();
    bool foundEnd = false;

    while (input >> token) {
        if (token == "END_SCENE") {
            foundEnd = true;
            break;
        }
        if (token != "ENTITY") {
            return fail(error, "Expected ENTITY or END_SCENE.");
        }

        std::string idText;
        int active = 0;
        std::string entityName;
        if (!(input >> idText >> active >> std::quoted(entityName))) {
            return fail(error, "Invalid entity declaration.");
        }

        EntityId id = 0;
        const auto conversion = std::from_chars(
            idText.data(), idText.data() + idText.size(), id);
        if (conversion.ec != std::errc{} ||
            conversion.ptr != idText.data() + idText.size() ||
            id == 0 || id == std::numeric_limits<EntityId>::max()) {
            return fail(error, "Entity ID is outside the supported range.");
        }
        if (active != 0 && active != 1) {
            return fail(error, "Entity active flag must be 0 or 1.");
        }
        if (!seenIds.insert(id).second) {
            return fail(error, "Duplicate entity ID in scene.");
        }

        if (!(input >> token) || token != "TRANSFORM") {
            return fail(error, "Missing TRANSFORM record.");
        }

        Transform transform;
        if (!(input >> transform.position.x >> transform.position.y >> transform.position.z
                    >> transform.rotation.x >> transform.rotation.y >> transform.rotation.z
                    >> transform.scale.x >> transform.scale.y >> transform.scale.z)) {
            return fail(error, "Invalid transform data.");
        }
        if (!isFinite(transform)) {
            return fail(error, "Transform contains a non-finite number.");
        }

        Entity& entity = candidate.entities_.emplace_back(id, std::move(entityName));
        entity.setActive(active == 1);
        entity.transform() = transform;
        candidate.nextEntityId_ = std::max(candidate.nextEntityId_, id + 1);

        bool foundEntityEnd = false;
        while (input >> token) {
            if (token == "END_ENTITY") {
                foundEntityEnd = true;
                break;
            }
            if (token != "COMPONENT") {
                return fail(error, "Expected COMPONENT or END_ENTITY.");
            }
            if (version < 2) {
                return fail(error, "Component records are not supported in scene format version 1.");
            }

            std::string componentType;
            std::string payloadText;
            if (!(input >> std::quoted(componentType) >> std::quoted(payloadText))) {
                return fail(error, "Invalid component record.");
            }

            std::string componentError;
            std::unique_ptr<Component> component = registry.create(componentType, &componentError);
            if (!component) {
                return fail(error, "Unable to create component " + componentType + ": " + componentError);
            }

            std::istringstream payload{payloadText};
            if (!component->deserialize(payload, &componentError)) {
                const std::string reason = componentError.empty()
                    ? "component payload is invalid"
                    : componentError;
                return fail(error, "Unable to deserialize component " + componentType + ": " + reason);
            }

            std::string trailingPayload;
            if (payload >> trailingPayload) {
                return fail(error, "Component payload contains unexpected trailing data: " + componentType);
            }

            entity.addComponent(std::move(component));
        }

        if (!foundEntityEnd) {
            return fail(error, "Entity ended before END_ENTITY.");
        }
    }

    if (!foundEnd) {
        return fail(error, "Scene ended before END_SCENE.");
    }

    if (input >> token) {
        return fail(error, "Unexpected data after END_SCENE.");
    }
    if (input.bad()) {
        return fail(error, "Failed while reading scene data.");
    }

    scene = std::move(candidate);
    if (error != nullptr) {
        error->clear();
    }
    return true;
}
} // namespace blockverse
