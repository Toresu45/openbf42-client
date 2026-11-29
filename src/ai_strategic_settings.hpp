// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>
namespace bf {
// AISettings +24, +28 and +34 consumed by decision, scheduler and spawn passes.
struct AiStrategicTurnSettings {
    float botSkill = .75f, updateFrequency = 35.f;
    uint8_t respawnAllowed = 1;
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
}
