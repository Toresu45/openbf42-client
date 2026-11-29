// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_construction.hpp"
namespace bf {
// Each original console wrapper has its own return storage. ai.init is also
// used independently while the engine module is still being constructed.
class AiStrategyRegistry;
struct AiMainCommandResult {
    uint8_t hasValue = 0, boolean = 0;
    int32_t integer = 0;
    std::optional<float> floating;
};
AiStartupCommandResult originalAiBotScheduleSettings(const AiStartupCommand&,
    const std::function<AiBotScheduleConfig&()>&);
AiStartupCommandResult originalAiBotScheduleCommand(const AiStartupCommand&, const AiBotManagerGlobals*);
class AiMainLevelCommands {
    AiConsoleMainOwner& console_;
    const AiMainConstructionSources& sources_;
    AiMainCommandResult init_, create_, x_, y_, enabled_, addStrategy_, threshold_;
    std::function<const AiStrategyRegistry*()> strategies_;
    AiMainConstruction& currentMain() const;
public:
    AiMainLevelCommands(AiConsoleMainOwner& console, const AiMainConstructionSources& sources,
        std::function<const AiStrategyRegistry*()> strategies = {})
        : console_(console), sources_(sources), strategies_(std::move(strategies)) {}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    const AiMainCommandResult& dimensionResult(bool xAxis) const { return xAxis ? x_ : y_; }
    const AiMainCommandResult& thresholdResult() const { return threshold_; }
    const AiMainCommandResult& enabledResult() const { return enabled_; }
};
}
