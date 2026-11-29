// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_sensing.hpp"
#include "ai_hearing_memory.hpp"
#include "ai_fire_memory.hpp"
namespace bf {
struct AiMemoryUpdateServices {
    AiHearingServices hearing;
    AiVisionMemoryPassServices vision;
    std::function<int()> botSide;
    std::function<std::optional<AiVisionSideInformation>(uint32_t)> information;
    std::function<std::optional<int>()> currentPhysicalStrengthType;
    std::function<double()> aiTime;
};
struct AiMemoryUpdateResult {
    size_t hearingVisits=0;
    AiVisionMemoryPassResult vision;
    AiBotVisionMemory::Classified sight;
};
// BotMain::updateMemory0x6fdc38. Actual visibility/hierarchy services remain
// required. This is not the enclosing sense/think scheduler or first sightings.
// Published sight pointers borrow vision records until a later mutation.
AiMemoryUpdateResult originalAiUpdateMemory(const double& budget,AiBotHearingMemory&,
    AiBotVisionMemory&,AiIncomingFireMemory&,const AiMemoryUpdateServices&);
}
