// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sound_effects.hpp"
#include "binary.hpp"
namespace bf {
void AiSoundEffects::enqueue(const std::array<float,3>& position,int32_t attack,int32_t defence){
    demand(!failed_,"Partially dispatched AIMain effects cannot be resumed after an admission failure");
    pending_.push_back({position,attack,defence});
}
void AiSoundEffects::play(const AiMainClock& clock,const double& budget,const AiSoundEffectsServices& services){
    demand(!failed_,"Partially dispatched AIMain effects cannot be replayed");
    try{
        const double started=clock.updateTime();
        const double deadline=budget+started; // Original reads referenced budget AFTER own-clock query.
        while(!pending_.empty()){
            // Retail erases/deletes the node before reading its POD payload.
            // Preserve the value across removal; do not reproduce use-after-free.
            const auto effect=pending_.front();pending_.pop_front();
            if(services.playMaterial)services.playMaterial(effect);
            else {
                demand(bool(services.materialManager),"AIMain effects require actual MaterialManager association");
                const auto* materials=services.materialManager();
                demand(materials&&materials->source&&materials->getEffectTemplate,
                    "AIMain effects require actual material effect selector");
                const auto* definition=materials->getEffectTemplate(uint32_t(effect.attackMaterial),uint32_t(effect.defenceMaterial),1.f);
                // The actual Game global is loaded after material selection, even
                // when that selector returns no template. Game reads Setup's effect
                // disable byte before its own null-template gate.
                demand(bool(services.game),"AIMain effects require actual Game association");
                const auto* game=services.game();
                demand(game&&game->source&&game->playEffect,"AIMain effects require actual Game::playEffect consumer");
                game->playEffect(effect.position,definition,{0,1,0});
            }
            // At least the first queued effect runs, even with zero/negative
            // budget. Equality and unordered comparisons continue the loop.
            if(deadline<clock.updateTime())break;
        }
        pending_.clear(); // Retail discards every remaining effect after cutoff.
    }catch(...){failed_=true;throw;}
}
}
