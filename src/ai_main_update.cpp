// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_update.hpp"
#include "binary.hpp"
#include "ai_lod_manager.hpp"
#include "ai_bot_capacity.hpp"
#include "ai_sound_effects.hpp"
#include "ai_main_tail.hpp"
namespace bf {
double AiMainActionState::botBudget(double base)const{
    return strategicEnabled?(.95*base)*botQuotient:.95*base;
}
void AiMainActionState::setSystemQuotient(double value){
    //72f7e8 is !LT against zero; the other branch stores <=1. Together these
    // retail branches admit every double, including unordered. No clamp.
    systemQuotient=value;
}
void AiMainActionState::setComponentQuotients(uint32_t bots,uint32_t strategic){
    const uint32_t total=bots+strategic;
    if(total){botQuotient=double(bots)/double(total);strategicQuotient=double(strategic)/double(total);}
}
AiMainAfterBotManager originalAiMainActionPrefix(AiMainActionState& state,AiMainClock& clock,
    const AiMainActionSources& sources){
    const double delta=clock.timeIncrease();
    const double budget=state.systemQuotient*delta;
    clock.beginAction(); // Counter, then frequency; after the delta/budget read.
    if(state.strategicEnabled){
        const uint32_t side=state.nextStrategicSide;
        const double share=(.95*budget)*state.strategicQuotient;
        demand(side<sources.strategicSides.size(),"Native guard: AIMain strategic cursor exceeds its two original slots");
        auto* selected=sources.selectStrategicSide?sources.selectStrategicSide(side):sources.strategicSides[side];
        demand(selected,"Native guard: AIMain action dereferences absent selected SAI");
        originalAiUpdateStrategicSchedule(selected->schedule,float(share),selected->stableBotElapsed,selected->providers,selected->liveRoster);
        demand(bool(sources.numberOfSides),"AIMain action requires actual AISettings number of sides");
        const uint32_t count=sources.numberOfSides();
        demand(count!=0,"Native guard: AIMain strategic cursor divides by zero sides");
        // The cursor is read again AFTER the settings call, not retained from
        // selecting the side. The original unsigned addition wraps first.
        state.nextStrategicSide=(state.nextStrategicSide+1u)%count;
    }
    auto* projectiles=sources.projectileSlots;
    demand(projectiles,"Native guard: AIMain action dereferences absent collision-handler projectile owner");
    projectiles->update();
    // Strategic enablement and the bot quotient are fresh reads after the SAI
    // and projectile phases. The entry's base budget remains captured.
    const double botBudget=state.botBudget(budget);
    auto* manager=sources.botManager;
    demand(manager&&sources.botProviders,"AIMain action requires its actual BotManager and phase bindings");
    manager->action(botBudget,*sources.botProviders);
    return {budget};
}
namespace {
template<class F> auto& published(const F& source,const char* message){
    demand(bool(source),message);auto* value=source();demand(value,message);return *value;
}
}
int originalAiMainActionContinuation(AiMainAfterBotManager prefix,const AiMainClock& ownClock,
    const AiMainContinuationSources& sources){
    published(sources.publishedLod,"AIMain requires the published LOD manager for player updates").updatePlayers();
    auto& botsLod=published(sources.publishedLod,"AIMain requires the freshly published LOD manager for bot updates");
    demand(sources.lodBots,"AIMain requires actual LOD bot bindings");
    botsLod.updateBots(*sources.lodBots);
    auto& radio=published(sources.publishedRadio,"AIMain requires the published radio owner");
    radio.update([&]{return published(sources.publishedSettings,"AIRadio requires the actual AISettings count").maximumBots();},
        [&]{return published(sources.publishedTimer,"AIRadio requires the current AI timer").gameTime();});
    const double elapsed=published(sources.publishedTimer,"AIMain requires its current elapsed timer").updateTime();
    //72fbd0 is !GT: equality and unordered continue, only ordered GT exits.
    if(elapsed>prefix.actionBudget)return 1;
    const double remaining=prefix.actionBudget-
        published(sources.publishedTimer,"AIMain requires the freshly published remaining-budget timer").updateTime();
    demand(sources.effects&&sources.effectsServices,"AIMain requires its concrete pending-effects owner and bindings");
    sources.effects->play(ownClock,remaining,*sources.effectsServices);
    demand(sources.tail&&sources.tailServices,"AIMain requires its actual debug and attached-camera state");
    originalAiMainActionTail(*sources.tail,ownClock,*sources.tailServices);
    return 1;
}
int originalAiMainAction(AiMainActionState& state,AiMainClock& clock,const AiMainActionSources& prefix,
    const AiMainContinuationSources& continuation){
    const auto afterBots=originalAiMainActionPrefix(state,clock,prefix);
    return originalAiMainActionContinuation(afterBots,clock,continuation);
}
}
