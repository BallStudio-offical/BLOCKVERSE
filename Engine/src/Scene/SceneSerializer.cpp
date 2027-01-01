#include "blockverse/scene/SceneSerializer.hpp"

#include "blockverse/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_set>

namespace blockverse {
namespace {
constexpr unsigned int kSceneFormatVersion = 1;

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
    for (const Entity& entity : scene.entities_) {
        if (entity.componentCount() != 0) {
            return fail(error, "Scene contains components; this format version cannot serialize them yet.");
        }
        if (!isFinite(entity.transform())) {
            return fail(error, "Scene contains a non-finite transform.");
        }
    }

    const std::streamsize previousPrecision = output.precision();
    output << std::setprecision(std::numeric_limits<float>::max_digits10);
    output << "BLOCKVERSE_SCENE " << kSceneFormatVersion << '\n';
    output << "SCENE " << std::quoted(scene.name_) << '\n';

    for (const Entity& entity : scene.entities_) {
        const Transform& transform = entity.transform();
        output << "ENTITY " << entity.id() << ' '
               << (entity.isActive() ? 1 : 0) << ' '
               << std::quoted(entity.name()) << '\n';
        output << "TRANSFORM "
               << transform.position.x << ' ' << transform.position.y << ' ' << transform.position.z << ' '
               << transform.rotation.x << ' ' << transform.rotation.y << ' ' << transform.rotation.z << ' '
               << transform.scale.x << ' ' << transform.scale.y << ' ' << transform.scale.z << '\n';
        output << "END_ENTITY\n";
    }

    output << "END_SCENE\n";
    output.precision(previousPrecision);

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
    if (version != kSceneFormatVersion) {
        return fail(error, "Unsupported scene format version.");
    }

    std::string sceneName;
    if (!(input >> token >> std::quoted(sceneName)) || token != "SCENE") {
        return fail(error, "Missing or invalid scene name.");
    }

    Scene candidate{std::move(sceneName)};
    std::unordered_set<EntityId> seenIds;
    bool foundEnd = false;

    while (input >> token) {
        if (token == "END_SCENE") {
            foundEnd = true;
            break;
        }
        if (token != "ENTITY") {
            return fail(error, "Expected ENTITY or END_SCENE.");
        }

        EntityId id = 0;
        int active = 0;
        std::string entityName;
        if (!(input >> id >> active >> std::quoted(entityName))) {
            return fail(error, "Invalid entity declaration.");
        }
        if (id == 0 || id == std::numeric_limits<EntityId>::max()) {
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

        if (!(input >> token) || token != "END_ENTITY") {
            return fail(error, "Missing END_ENTITY record.");
        }

        Entity& entity = candidate.entities_.emplace_back(id, std::move(entityName));
        entity.setActive(active == 1);
        entity.transform() = transform;
        candidate.nextEntityId_ = std::max(candidate.nextEntityId_, id + 1);
    }

    if (!foundEnd) {
        return fail(error, "Scene ended before END_SCENE.");
    }

    if (input >> token) {
        return fail(error, "Unexpected data after END_SCENE.");
    }

    scene = std::move(candidate);
    if (error != nullptr) {
        error->clear();
    }
    return true;
}
} // namespace blockverse
