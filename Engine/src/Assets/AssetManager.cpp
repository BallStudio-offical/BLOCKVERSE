#include "blockverse/assets/AssetManager.hpp"

#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <system_error>

namespace blockverse {
namespace {
void setError(std::string* error, std::string message) {
    if (error != nullptr) {
        *error = std::move(message);
    }
}
} // namespace

AssetManager::AssetManager(std::filesystem::path projectRoot) {
    std::error_code error;
    projectRoot_ = std::filesystem::canonical(std::move(projectRoot), error);
    if (error) {
        throw std::invalid_argument(
            "Project root does not exist or cannot be resolved: " + error.message());
    }

    if (!std::filesystem::is_directory(projectRoot_, error) || error) {
        throw std::invalid_argument("Project root must be an existing directory.");
    }
}

bool AssetManager::isInsideProject(const std::filesystem::path& path) const noexcept {
    auto rootPart = projectRoot_.begin();
    auto pathPart = path.begin();

    for (; rootPart != projectRoot_.end(); ++rootPart, ++pathPart) {
        if (pathPart == path.end() || *rootPart != *pathPart) {
            return false;
        }
    }

    return true;
}

std::optional<std::filesystem::path> AssetManager::resolve(
    std::string_view assetPath, std::string* error) const {
    if (assetPath.empty()) {
        setError(error, "Asset path cannot be empty.");
        return std::nullopt;
    }
    if (assetPath.find('\0') != std::string_view::npos) {
        setError(error, "Asset path contains a null character.");
        return std::nullopt;
    }

    const std::filesystem::path relative{std::string{assetPath}};
    if (relative.is_absolute() || relative.has_root_name() || relative.has_root_directory()) {
        setError(error, "Asset paths must be relative to the project root.");
        return std::nullopt;
    }

    const std::filesystem::path normalized = relative.lexically_normal();
    if (normalized.empty() || normalized == ".") {
        setError(error, "Asset path must identify a file.");
        return std::nullopt;
    }

    std::error_code filesystemError;
    const std::filesystem::path resolved =
        std::filesystem::canonical(projectRoot_ / normalized, filesystemError);
    if (filesystemError) {
        setError(error, "Asset does not exist or cannot be resolved: " + filesystemError.message());
        return std::nullopt;
    }

    if (!isInsideProject(resolved)) {
        setError(error, "Asset path resolves outside the project root.");
        return std::nullopt;
    }

    if (!std::filesystem::is_regular_file(resolved, filesystemError) || filesystemError) {
        setError(error, "Asset path must resolve to a regular file.");
        return std::nullopt;
    }

    if (error != nullptr) {
        error->clear();
    }
    return resolved;
}

std::optional<std::vector<std::byte>> AssetManager::readBinary(
    std::string_view assetPath, std::string* error) const {
    const auto resolved = resolve(assetPath, error);
    if (!resolved) {
        return std::nullopt;
    }

    std::ifstream input{*resolved, std::ios::binary | std::ios::ate};
    if (!input) {
        setError(error, "Unable to open asset for reading.");
        return std::nullopt;
    }

    const std::streamoff length = input.tellg();
    if (length < 0 ||
        static_cast<unsigned long long>(length) >
            static_cast<unsigned long long>(std::numeric_limits<std::streamsize>::max())) {
        setError(error, "Asset size is invalid or exceeds the supported stream size.");
        return std::nullopt;
    }

    std::vector<std::byte> data(static_cast<std::size_t>(length));
    input.seekg(0, std::ios::beg);
    if (!data.empty()) {
        input.read(reinterpret_cast<char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
    }

    if (!input) {
        setError(error, "Failed while reading asset data.");
        return std::nullopt;
    }

    if (error != nullptr) {
        error->clear();
    }
    return data;
}

std::optional<std::string> AssetManager::readText(
    std::string_view assetPath, std::string* error) const {
    const auto data = readBinary(assetPath, error);
    if (!data) {
        return std::nullopt;
    }

    std::string text;
    if (!data->empty()) {
        text.assign(reinterpret_cast<const char*>(data->data()), data->size());
    }

    if (error != nullptr) {
        error->clear();
    }
    return text;
}

} // namespace blockverse
