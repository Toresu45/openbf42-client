// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_radio_runtime.hpp"
namespace bf {
// AISettings max-bot field and setMaxNBots' concrete AIRadio construction
// phase. Does not stand in for complete settings/global/Main ownership.
class AiBotCapacitySettings {
    int32_t maximum_=-1;
    std::optional<AiStartupSource> source_;
    // Retail repeated setters publish a new AIRadio without deleting the old
    // one. Keep old native owners alive; scoped cleanup avoids the retail leak.
    std::vector<std::unique_ptr<AiRadioRuntime>> radios_;
public:
    int32_t maximumBots()const{return maximum_;}
    const auto& source()const{return source_;}
    AiRadioRuntime* radio()const{return radios_.empty()?nullptr:radios_.back().get();}
    void setMaximumBots(int32_t);
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
}
