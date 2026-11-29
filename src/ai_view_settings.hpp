// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>

namespace bf {
class AiBotMainOwner;
class SoldierPlayerOwner;
class PlayerRenderView;

// Only AILODManager's constructor-owned +1c/+20 distance subgroup. Its full
// constructor also updates players before singleton publication; this value
// owner must not be used as a substitute for that unrecovered admission path.
class AiLodViewDistanceState {
    float basic_,initial_;
public:
    explicit AiLodViewDistanceState(float initial):basic_(initial),initial_(initial){}
    float basicDistance()const{return basic_;}
    float initialDistance()const{return initial_;}
    void setBasicDistance(float value){basic_=value;} // 7372ec: only this store.
};

// A binding to the actual published IBotManager and its registered vector,
// not a second owned list and not the retained/unassigned BotMain pool.
struct AiViewBotManager {
    std::function<uint32_t()> registeredCount;
    std::function<AiBotMainOwner*(uint32_t)> registeredBot;
};
struct AiViewSettingsServices {
    // A present provider returning nullptr means an established absent global.
    // An absent provider means that global's producer has not been recovered.
    std::function<AiViewBotManager*()> publishedBotManager;
    // Resolve this actual BFPlayer's +74 owner, not the currently shown camera.
    std::function<PlayerRenderView*(SoldierPlayerOwner&)> playerRenderView;
    std::function<AiLodViewDistanceState*()> publishedLodDistances;
};

class AiViewSettings {
    float distance_=600; // AISettings724aa8: +1c from original float8f0538.
    std::optional<AiStartupSource> source_;
public:
    float viewDistance()const{return distance_;}
    const auto& source()const{return source_;}
    void setViewDistance(float,const AiViewSettingsServices&);
    AiStartupCommandResult dispatch(const AiStartupCommand&,const AiViewSettingsServices&);
};
}
