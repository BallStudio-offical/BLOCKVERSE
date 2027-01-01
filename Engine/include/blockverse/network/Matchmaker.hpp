#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blockverse::network {

using PlaceId = std::string;
using ServerId = std::string;
using UserId = std::string;

enum class ServerSelectionStrategy {
    LowestLatency,
    MostPlayers,
    LeastPlayers
};

struct PublicServer final {
    ServerId id;
    PlaceId placeId;
    std::string address;
    std::uint16_t port{0};
    std::uint32_t players{0};
    std::uint32_t maxPlayers{0};
    std::uint32_t pingMs{0};
    std::string region;
    std::string version;
    bool acceptingPlayers{true};
};

struct MatchmakingPreferences final {
    ServerSelectionStrategy strategy{ServerSelectionStrategy::LowestLatency};
    std::optional<std::string> preferredRegion;
    std::optional<std::uint32_t> maximumPingMs;
    std::optional<std::string> requiredVersion;
};

struct MatchmakingResult final {
    enum class Action { JoinExisting, CreateNew };
    Action action{Action::CreateNew};
    std::optional<PublicServer> server;
    std::string reason;
};

// This is a deterministic candidate selector. The service that owns the server
// directory must reserve a slot atomically after selection to avoid overbooking.
class Matchmaker final {
public:
    [[nodiscard]] static MatchmakingResult choose(
        std::string_view placeId,
        const std::vector<PublicServer>& servers,
        const MatchmakingPreferences& preferences = {});
};

enum class PermissionRole {
    Player,
    PlatformAdmin
};

// Servers have no owner role. All ordinary users share Player permissions;
// elevated moderation permissions are granted only by the platform.
[[nodiscard]] constexpr bool hasPlatformAdminPrivileges(PermissionRole role) noexcept {
    return role == PermissionRole::PlatformAdmin;
}

} // namespace blockverse::network
