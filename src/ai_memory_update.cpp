// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_memory_update.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiMemoryUpdateResult originalAiUpdateMemory(const double& budget,AiBotHearingMemory& hearing,
    AiBotVisionMemory& vision,AiIncomingFireMemory& fire,const AiMemoryUpdateServices& p){
    AiMemoryUpdateResult result;
    // Retail double at0x7e6e30 is .1f promoted, not the double literal .1.
    // Hearing does not consume/subtract from the separate visual budget.
    result.hearingVisits=hearing.update(double(.1f)*budget,p.hearing);
    result.vision=vision.revisitBudgeted(budget,p.vision);
    result.sight=vision.classify(p.botSide,p.information);
    fire.update(p.currentPhysicalStrengthType,p.aiTime);
    return result;
}
}
