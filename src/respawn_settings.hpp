// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_lifecycle.hpp"
#include "ai_startup.hpp"
namespace bf {
// Ordered console projection for the world-owned server clock. Host setup
// runs before level scripts; command writes may replace those initial values.
AiStartupCommandResult applyRespawnSetting(RespawnClock&,const AiStartupCommand&);
RespawnClock loadRespawnSettings(Vfs&,const std::string& levelPrefix,
    const std::string& modeScript,RespawnClock initial={});
}
