// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_capacity.hpp"
#include "binary.hpp"
namespace bf {
void AiBotCapacitySettings::setMaximumBots(int32_t count){
    maximum_=count;source_.reset();
    // 725384 writes before construction; AIRadio72861c reads that new value
    // once. Publish only after its actual allocation/initialization succeeds.
    radios_.push_back(std::make_unique<AiRadioRuntime>(maximumBots()));
}
AiStartupCommandResult AiBotCapacitySettings::dispatch(const AiStartupCommand& command){
    if(canonical(command.name)!="aisettings.setmaxnbots")return {};
    try{
        demand(command.args.size()==1,"AISettings.setMaxNBots requires one signed integer");
        size_t used=0;const auto count=std::stoll(command.args[0],&used);
        demand(used==command.args[0].size()&&count>=INT32_MIN&&count<=INT32_MAX,
            "Native max-bot setter requires a signed 32-bit integer");
        // Source remains visible for a reached allocation guard after store.
        try{setMaximumBots(int32_t(count));}catch(...){source_=command.source;throw;}
        source_=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}
