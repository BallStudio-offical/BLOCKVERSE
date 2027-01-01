#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blockverse {

class AssetManager final {
public:
    explicit AssetManager(std::filesystem::path projectRoot);

    [[nodiscard]] const std::filesystem::path& projectRoot() const noexcept {
        return projectRoot_;
    }

    // Asset paths are project-relative and must point to an existing regular file.
    // Canonicalization prevents traversal through both ".." and directory symlinks.
    [[nodiscard]] std::optional<std::filesystem::path> resolve(
        std::string_view assetPath, std::string* error = nullptr) const;

    [[nodiscard]] std::optional<std::vector<std::byte>> readBinary(
        std::string_view assetPath, std::string* error = nullptr) const;

    [[nodiscard]] std::optional<std::string> readText(
        std::string_view assetPath, std::string* error = nullptr) const;

private:
    [[nodiscard]] bool isInsideProject(const std::filesystem::path& path) const noexcept;

    std::filesystem::path projectRoot_;
};

} // namespace blockverse
