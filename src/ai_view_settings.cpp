// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_view_settings.hpp"
#include "ai_bot_construction.hpp"
#include "player_render_view.hpp"
#include "binary.hpp"
#include <locale>
#include <sstream>

namespace bf {
void AiViewSettings::setViewDistance(float value,const AiViewSettingsServices& services){
    distance_=value;source_.reset(); // This store precedes all global reads.
    demand(bool(services.publishedBotManager),"AI view distance lacks the actual published BotManager association");
    auto* manager=services.publishedBotManager(); // Captured once,7259c8.
    if(manager){
        demand(bool(manager->registeredCount),"AI view distance lacks the actual registered-bot count");
        for(uint32_t index=0;index<manager->registeredCount();++index){
            demand(bool(manager->registeredBot),"AI view distance lacks registered-bot lookup");
            auto* bot=manager->registeredBot(index);
            demand(bot,"AI view distance reached a null registered BotMain");
            // v+c8 ->6ff54c is isDeactivated, the existing +5d flag. It is
            // neither isDead (which inspects a player) nor virtual-bot state.
            if(bot->lifecycle.forcedDead)continue;
            const float currentDistance=distance_; //725a20, before AIPlayer6707a4.
            auto* player=bot->player().getBFPlayer();
            demand(player,"AI view distance reached an unbound registered AIPlayer");
            demand(bool(services.playerRenderView),"AI view distance lacks BFPlayer RenderView ownership");
            auto* view=services.playerRenderView(*player);
            demand(view,"AI view distance reached a null BFPlayer RenderView");
            view->setViewDistance(currentDistance);
        }
    }
    demand(bool(services.publishedLodDistances),"AI view distance lacks the actual published AILODManager association");
    auto* lod=services.publishedLodDistances(); // Separate, post-loop read.
    if(!lod)return;
    const float basic=lod->basicDistance(),initial=lod->initialDistance();
    // Original f31 retains the incoming argument even if a nested setter
    // changed +1c. PPC ble/bge test !GT/!LT, preserving unordered branches.
    if(basic>value)lod->setBasicDistance(value);
    else if(basic<value&&basic<initial)lod->setBasicDistance(value<initial?value:initial);
}

AiStartupCommandResult AiViewSettings::dispatch(const AiStartupCommand& command,const AiViewSettingsServices& services){
    if(canonical(command.name)!="aisettings.setviewdistance")return {};
    try{
        demand(command.args.size()==1,"AISettings.setViewDistance requires one float argument");
        // The actual wrapper75e938 uses istringstream>>float, accepting a
        // numeric prefix; it does not call stof or require full consumption.
        // Failed/overflowing classic-locale conversion is a native admission
        // guard: original shared conversion scratch/failure state is not yet
        // owned by the bounded startup console.
        std::istringstream input(command.args[0]);input.imbue(std::locale::classic());
        float value=0;input>>value;
        demand(!input.fail(),"Unresolved original AI view-distance float conversion failure");
        try{setViewDistance(value,services);}catch(...){source_=command.source;throw;}
        source_=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& error){return {AiStartupCommandStatus::Rejected,error.what()};}
}
}
