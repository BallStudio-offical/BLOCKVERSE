#pragma once

#define BLOCKVERSE_VERSION_MAJOR 0
#define BLOCKVERSE_VERSION_MINOR 1
#define BLOCKVERSE_VERSION_PATCH 0

namespace blockverse {
struct Version final {
    static constexpr int major = BLOCKVERSE_VERSION_MAJOR;
    static constexpr int minor = BLOCKVERSE_VERSION_MINOR;
    static constexpr int patch = BLOCKVERSE_VERSION_PATCH;
};
} // namespace blockverse
