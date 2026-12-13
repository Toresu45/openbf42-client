// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_sound_dispatch.hpp"
namespace bf {
struct AiEncounterWorld;
struct AiBotFiringState;
class AiInfantryEncounterHearing {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    explicit AiInfantryEncounterHearing(AiEncounterWorld&);
    ~AiInfantryEncounterHearing();
    void bind(size_t actorIndex,const AiBotFiringState&);
    AiSoundDispatchResult dispatch(double hearingBudget);
    size_t update(size_t actorIndex,double memoryBudget);
    AiBotHearingMemory& memory(size_t actorIndex);
};
}
