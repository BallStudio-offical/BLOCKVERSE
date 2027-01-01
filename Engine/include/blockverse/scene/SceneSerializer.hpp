#pragma once

#include <iosfwd>
#include <string>

namespace blockverse {
class Scene;

class SceneSerializer final {
public:
    // The current scene format stores names, active state, IDs and transforms.
    // Components are rejected until their own serialization contract is defined.
    [[nodiscard]] static bool save(
        const Scene& scene, std::ostream& output, std::string* error = nullptr);

    // Loading is transactional: the destination scene changes only on success.
    [[nodiscard]] static bool load(
        Scene& scene, std::istream& input, std::string* error = nullptr);
};
} // namespace blockverse
