// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace bf {
// GameServer::loadBots 0x3e5688. This returns the original name-list script;
// it neither starts AIMain nor creates players. Starting-mode integers remain
// explicit until the caller has the corresponding Setup/menu mode producer.
std::optional<std::string> originalAiNameScript(const std::string& levelPrefix,
    bool isAiLevel,int startingMode);

struct AiPopulationState {
    bool isAiLevel=false,autoSpawnBots=false;
    int playerCount=0,maxPlayers=0,maxBots=0,botCount=0;
};
// gameStatusPlaying 0x3f81d4..0x3f82cc (also first-playing). Re-read these
// values after each create/activate pair; a bulk quota loses original ordering.
bool originalAiNeedsPlayer(const AiPopulationState&);

// PlayerManager::getTeamToAddPlayer 0x33610. Counts include all players with
// team 1/2. Final equality or unordered comparison consumes original rand().
int originalAiTeamToAdd(uint32_t team1,uint32_t team2,float weight1,float weight2,
    const std::function<uint32_t()>& random);
}
