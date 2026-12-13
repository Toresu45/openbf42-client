// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_player_input.hpp"
#include <cmath>
#include <stdexcept>
namespace bf {
bool AiPlayerInput::admits(unsigned id) const {return id<values.size()&&(enabled&(uint64_t(1)<<id));}
float AiPlayerInput::get(unsigned id) const {return admits(id)?values[id]:0.f;}
bool AiPlayerInput::test(unsigned id) const {return admits(id)&&values[id]>.5f;}
void originalAiInfantryResetControls(AiPlayerInput& in,bool movement,bool look,bool actions) {
    auto clear=[&](unsigned id){if(in.admits(id))in.values[id]=0.f;};
    if(movement)for(auto id:{0u,2u,1u,3u,4u,5u})clear(id);
    if(look)for(auto id:{4u,5u})clear(id);
    if(actions)for(auto id:{8u,23u,14u,15u,16u,10u,24u})clear(id);
}
void originalAiPreparePlayerAction(AiPlayerInput& in,bool clearActions) {
    if(clearActions)for(auto id:{28u,8u,23u,24u})if(in.admits(id))in.values[id]=0.f;
}
AiPlayerActionPayload originalAiPlayerAction(const AiPlayerInput& in) {
    AiPlayerActionPayload out;
    for(unsigned i=0;i<out.axes.size();++i) {
        float normalized=in.get(i)/16.f;
        // Retail unordered comparisons leave NaN for its platform-specific
        // integer conversion. Do not invent a maximum input for that case.
        if(std::isnan(normalized))throw std::invalid_argument("Native AI action guard: NaN axis has no admitted integer conversion");
        if(normalized>1.f)normalized=1.f;
        if(normalized< -1.f)normalized=-1.f;
        const float shifted=1.f+normalized;
        const float half=float(double(shifted)*.5);
        const float scaled=half*4095.f;
        out.axes[i]=uint16_t(uint32_t(scaled)); // original truncation toward zero
    }
    for(unsigned id=8;id<=33;++id)if(in.test(id))out.buttons|=uint64_t(1)<<(id-8);
    if(in.test(48)) {
        out.buttons|=uint64_t(1)<<40;
        out.originalUnsupportedButtonWarning=true;
    }
    return out;
}
}
