// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_clock.hpp"
#include "ai_bot_projectile_slots.hpp"
#include "ai_strategic_schedule.hpp"
#include <array>
namespace bf {
class AiLodManager;
struct AiLodBotServices;
class AiRadioRuntime;
class AiBotCapacitySettings;
class AiSoundEffects;
struct AiSoundEffectsServices;
struct AiMainTailState;
struct AiMainTailServices;
// AIMain's action-policy subgroup, not a complete AIMain or an initialized
// singleton. These are actual constructor values. GameServer's isInitialised
// gate and tick must precede entry, through the same captured real Main owner.
struct AiMainActionState {
    double systemQuotient=.2,botQuotient=.875,strategicQuotient=.125;
    uint8_t strategicEnabled=0;
    uint32_t nextStrategicSide=0;
    double botBudget(double baseBudget)const;
    void setSystemQuotient(double);
    void setComponentQuotients(uint32_t bots,uint32_t strategic);
};
// A binding to a real side scheduler and its existing stable slot view. This
// neither creates a SAI nor replaces unresolved strategic phases with success.
struct AiMainStrategicSide {
    AiStrategicSchedule& schedule;
    const std::vector<float*>& stableBotElapsed;
    const AiStrategicScheduleProviders& providers;
    const AiStrategicRoster* liveRoster=nullptr;
};
struct AiMainActionSources {
    std::array<AiMainStrategicSide*,2> strategicSides{};
    std::function<uint32_t()> numberOfSides;
    // The enclosing actual owner's child associations are read only at their
    // original phases, after any preceding strategic/timer callbacks.
    AiBotProjectileSlots* projectileSlots=nullptr;
    AiBotRuntime* botManager=nullptr;
    const AiBotRuntimeProviders* botProviders=nullptr;
    // A constructed Main resolves its selected SAI and roster at the call site,
    // after beginAction. Static subgroup callers can still bind the slots above.
    std::function<AiMainStrategicSide*(uint32_t cursor)> selectStrategicSide;
};
// A completed prefix, never the original action's success return. The caller
// must still perform LOD players, LOD bots, radio and the budget-dependent
// sound/debug/attached-camera tail. An exception leaves earlier effects intact;
// restarting this prefix would begin another action, not resume that failure.
struct AiMainAfterBotManager {double actionBudget;};
AiMainAfterBotManager originalAiMainActionPrefix(AiMainActionState&,AiMainClock&,
    const AiMainActionSources&);
// Actual published owners are looked up at their original call sites. The
// two LOD phases and separate timer reads must not share an entry snapshot.
// Child associations remain late reads, preserving earlier partial effects on
// a missing reached input. None of these bindings admits Main initialization.
struct AiMainContinuationSources {
    std::function<AiLodManager*()> publishedLod;
    const AiLodBotServices* lodBots=nullptr;
    std::function<AiRadioRuntime*()> publishedRadio;
    std::function<AiBotCapacitySettings*()> publishedSettings;
    std::function<AiMainClock*()> publishedTimer;
    AiSoundEffects* effects=nullptr;
    const AiSoundEffectsServices* effectsServices=nullptr;
    AiMainTailState* tail=nullptr;
    const AiMainTailServices* tailServices=nullptr;
};
// Return1 is the original action return, including its over-budget exit. The
// own Main clock is distinct from the separately published IAITimer used for
// radio and the two remaining-budget queries. Checkpoints may call this after
// a real completed prefix; never replay it after a partial failure.
int originalAiMainActionContinuation(AiMainAfterBotManager,const AiMainClock& ownClock,
    const AiMainContinuationSources&);
int originalAiMainAction(AiMainActionState&,AiMainClock&,const AiMainActionSources&,
    const AiMainContinuationSources&);
}
