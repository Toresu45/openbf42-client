// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>
#include <functional>

namespace bf {
// Game's two original append-only first/second-name pools. The shared CON
// executor supplies declarations in order; no country-specific registrations.
class AiPopulationNames {
    std::array<std::vector<std::string>,2> first_,second_;
    bool randomNames_=false; // Game ctor +0xd0.
public:
    void addFirst(unsigned team,std::string);
    void addSecond(unsigned team,std::string);
    // Retail 0x88e4ec unconditionally writes 1, even for a false argument.
    void setRandomNames(bool){randomNames_=true;}
    bool randomNames()const{return randomNames_;}
    size_t firstCount(unsigned team)const;
    size_t secondCount(unsigned team)const;
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    // getRandomNameForTeam0x5533b8. lookup must query the actual player name
    // registry (original case-insensitive), not just names of living soldiers.
    // libc rand is shared with other original consumers, never privately seeded.
    std::string choose(unsigned team,const std::function<uint32_t()>& random,
        const std::function<bool(const std::string&)>& lookup)const;
};
class SoldierPlayerOwner;
struct AiAutomaticPopulationProviders {
    std::function<int()> playerCount,maxPlayers,maxBots,chooseTeam;
    // Capture current IBotManager before the max-bot settings read; query its
    // count afterwards, even if the global association changes in that read.
    std::function<std::function<int()>()> captureBotCount;
    std::function<std::string(unsigned)> name;
    std::function<int(const std::string&,int team)> createUnspawned;
    std::function<SoldierPlayerOwner*(int)> lookupPlayer;
    std::function<void(SoldierPlayerOwner&,int team,const std::string&)> activate;
};
// gameStatusPlaying0x3f81d4..82cc. Flags gate once; limits/counts are re-read
// at each original boundary. Creation, real lookup and AI activation stay
// ordered. Full BotManager activation is a required external consumer.
size_t originalAiPopulatePlaying(bool isAiLevel,bool autoSpawnBots,
    const AiAutomaticPopulationProviders&);
}
