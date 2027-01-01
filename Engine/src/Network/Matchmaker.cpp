#include "blockverse/network/Matchmaker.hpp"

#include <algorithm>

namespace blockverse::network {

MatchmakingResult Matchmaker::choose(
    std::string_view placeId,
    const std::vector<PublicServer>& servers,
    const MatchmakingPreferences& preferences) {

    std::vector<const PublicServer*> candidates;
    candidates.reserve(servers.size());

    for (const PublicServer& server : servers) {
        // Product rule: a public instance is joinable only after at least
        // one player has joined, and while it still has a free slot.
        if (server.placeId != placeId || server.players < 1 ||
            server.maxPlayers == 0 || server.players >= server.maxPlayers ||
            !server.acceptingPlayers) {
            continue;
        }
        if (preferences.maximumPingMs &&
            server.pingMs > *preferences.maximumPingMs) {
            continue;
        }
        if (preferences.requiredVersion &&
            server.version != *preferences.requiredVersion) {
            continue;
        }
        candidates.push_back(&server);
    }

    if (candidates.empty()) {
        return {MatchmakingResult::Action::CreateNew, std::nullopt,
                "No eligible non-empty server has a free player slot."};
    }

    const auto regionPenalty = [&preferences](const PublicServer* server) {
        return preferences.preferredRegion &&
               server->region != *preferences.preferredRegion ? 1U : 0U;
    };

    const auto less = [&](const PublicServer* lhs, const PublicServer* rhs) {
        const auto lhsRegion = regionPenalty(lhs);
        const auto rhsRegion = regionPenalty(rhs);
        if (lhsRegion != rhsRegion) return lhsRegion < rhsRegion;

        switch (preferences.strategy) {
        case ServerSelectionStrategy::MostPlayers:
            if (lhs->players != rhs->players) return lhs->players > rhs->players;
            if (lhs->pingMs != rhs->pingMs) return lhs->pingMs < rhs->pingMs;
            return lhs->id < rhs->id;
        case ServerSelectionStrategy::LeastPlayers:
            if (lhs->players != rhs->players) return lhs->players < rhs->players;
            if (lhs->pingMs != rhs->pingMs) return lhs->pingMs < rhs->pingMs;
            return lhs->id < rhs->id;
        case ServerSelectionStrategy::LowestLatency:
        default:
            if (lhs->pingMs != rhs->pingMs) return lhs->pingMs < rhs->pingMs;
            if (lhs->players != rhs->players) return lhs->players > rhs->players;
            return lhs->id < rhs->id;
        }
    };

    const auto best = *std::min_element(candidates.begin(), candidates.end(), less);
    return {MatchmakingResult::Action::JoinExisting, *best,
            "Selected the best eligible server using the configured preferences."};
}

} // namespace blockverse::network
