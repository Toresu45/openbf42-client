// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_clock.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <list>
namespace bf {
struct ObjectTemplateDeclaration;
struct AiQueuedSoundEffect {
    std::array<float,3> position;
    int32_t attackMaterial,defenceMaterial;
};
// Actual MaterialManager and Game interface bindings, with distinct retained
// source identities. No effect name, audible sound or successful delivery is
// synthesized when the actual selector/consumer is unavailable.
struct AiSoundEffectMaterialManager {
    const void* source=nullptr;
    std::function<const ObjectTemplateDeclaration*(uint32_t,uint32_t,float)> getEffectTemplate;
};
struct AiSoundEffectGame {
    const void* source=nullptr;
    // Game::playEffect receives the authored effect template (possibly null).
    // This can create particles as well as sound; it is not a mixer-only call.
    std::function<void(std::array<float,3>,const ObjectTemplateDeclaration*,std::array<float,3>)> playEffect;
};
struct AiSoundEffectsServices {
    std::function<const AiSoundEffectMaterialManager*()> materialManager;
    std::function<const AiSoundEffectGame*()> game;
    // The listen client already owns its material selector and effect presentation.
    std::function<void(const AiQueuedSoundEffect&)> playMaterial;
};
// AIMain+d8's actual FIFO value container. Its own Main clock is distinct from
// the global IAITimer reads performed by the enclosing action continuation.
class AiSoundEffects {
    std::list<AiQueuedSoundEffect> pending_;
    bool failed_=false;
public:
    void enqueue(const std::array<float,3>&,int32_t attackMaterial,int32_t defenceMaterial);
    void play(const AiMainClock&,const double& remainingBudget,const AiSoundEffectsServices&);
    const std::list<AiQueuedSoundEffect>& pending()const{return pending_;}
    bool failed()const{return failed_;}
};
}
