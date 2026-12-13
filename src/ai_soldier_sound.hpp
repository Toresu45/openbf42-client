// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_knowledge.hpp"
#include "ai_sound_dispatch.hpp"
namespace bf {
inline std::optional<AiHearingWeapon> originalAiHearingWeapon(std::shared_ptr<AiHandWeapon> weapon){
    if(!weapon)return {};
    return AiHearingWeapon{[weapon]{return weapon->timeOfFiring();},[weapon]{return weapon->definition().soundSphereRadius;}};
}
// BotManager's emitter always reads the actual object-side plugins, even when
// its subsequent per-listener event is delivered using a Known generation.
class AiSoldierSoundEmitter {
    AiSoundMobile mobile_;
    AiSoundArmament armament_;
public:
    AiSoundEmitter source;
    AiSoldierSoundEmitter(uint32_t h,AiLiveInformationWorld& live,AiSoldierPrimaryWorld& primary,AiSoldierKnowledge& known){
        auto info=[&live,h]() -> const AiLiveInformation& {
            const auto* i=live.lookup(h);demand(i,"Soldier sound emitter generation was removed");return *i;
        };
        source.side=[info]{return info().side;};
        source.armament=[this]{return &armament_;};source.mobile=[this]{return &mobile_;};
        armament_.lastFiredWeapon=[info,h,&primary]{return originalAiHearingWeapon(primary.armament(*info().object).lastFiredWeapon(h));};
        mobile_.soundSphereRadius=[info,h,&primary]{return primary.mobile(*info().object).soundSphereRadius(h);};
        source.positionStorage=[info]() -> AiSoundPositionStorage {
            const auto* matrix=&info().object->worldTransform();return [matrix]{return matrix->columns[3].xyz;};
        };
        source.informationForSide=[info,&known](int side){return known.world().getInformation(*info().object,side);};
    }
    AiSoldierSoundEmitter(const AiSoldierSoundEmitter&)=delete;
};
}
