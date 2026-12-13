// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <memory>

namespace bf {
// Recovered Game +0x6c state used by all three SimpleObject AI/portal gates.
// This is a shared live state projection, not the rest of Game construction,
// settings persistence, server/client ownership or mod/startup execution.
class ObjectGameContext {
public:
    struct FreeCameraSpeeds {float base=1.f,slow=.1f,fast=10.f;};
    // The three FreeCameraTemplate console properties are shared by all cameras.
    std::shared_ptr<FreeCameraSpeeds> freeCameraSpeeds=std::make_shared<FreeCameraSpeeds>();
    // Game::Game writes false. Mode selection does not independently derive or
    // reset this flag: the actual game.isAiLevel command supplies later writes.
    bool getIsAiLevel()const{return isAiLevel_;}
    void setIsAiLevel(bool value){isAiLevel_=value;source_.reset();}
    const std::optional<AiStartupSource>& isAiLevelSource()const{return source_;}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    // Game551d40/551e40 insert into ordered maps without replacing duplicates.
    const std::map<int32_t,std::string>& teamSkins()const{return teamSkins_;}
    const std::map<int32_t,std::string>& kitTemplates()const{return kitTemplates_;}
    const std::string& teamSkin(int32_t team)const;
    // Simple constructor checks game first, then the actual IAIMain global,
    // then the authored name. Missing providers fail only when reached. This
    // does not create/initialize an AI manager or resolve a named component.
    bool admitsAiComponent(const std::function<bool()>& aiMainPresent,
        const std::function<bool()>& hasAuthoredAiName)const;
private:
    bool isAiLevel_=false;
    std::optional<AiStartupSource> source_;
    std::map<int32_t,std::string> teamSkins_,kitTemplates_;
};
}
