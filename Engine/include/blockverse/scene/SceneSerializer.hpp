#pragma once

#include <iosfwd>
#include <string>

namespace blockverse {
class Scene;

class SceneSerializer final {
public:
    // Version 2 stores registered component payloads as quoted text.
    // Version 1 remains readable for scenes created by earlier BLOCKVERSE builds.
    [[nodiscard]] static bool save(
        const Scene& scene, std::ostream& output, std::string* error = nullptr);

    // Loading is transactional: the destination scene changes only on success.
    [[nodiscard]] static bool load(
        Scene& scene, std::istream& input, std::string* error = nullptr);
};
} // namespace blockverse
