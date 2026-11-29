// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_action.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
namespace {
AiPlayerActionPayload neutral(){return originalAiPlayerAction({});}
}
PlayerAction originalAiAction(const AiPlayerInput& input){return {originalAiPlayerAction(input),std::nullopt};}
std::array<uint8_t,24> encodePlayerAction(const PlayerAction& action){
    demand(action.index.has_value(),"Original AI action tail has no established value");
    std::array<uint8_t,24> out{};
    auto word=[&](size_t at,uint32_t value){for(unsigned i=0;i<4;++i)out[at+i]=uint8_t(value>>(24-i*8));};
    for(size_t i=0;i<6;++i){out[i*2]=uint8_t(action.payload.axes[i]>>8);out[i*2+1]=uint8_t(action.payload.axes[i]);}
    word(12,uint32_t(action.payload.buttons));word(16,uint32_t(action.payload.buttons>>32));word(20,*action.index);return out;
}
PlayerAction decodePlayerAction(const std::array<uint8_t,24>& data){
    auto word=[&](size_t at){uint32_t out=0;for(unsigned i=0;i<4;++i)out=(out<<8)|data[at+i];return out;};
    PlayerAction out;for(size_t i=0;i<6;++i)out.payload.axes[i]=uint16_t(unsigned(data[i*2])<<8|data[i*2+1]);
    out.payload.buttons=uint64_t(word(12))|(uint64_t(word(16))<<32);out.index=word(20);return out;
}
AiPlayerInput originalServerActionInput(const AiPlayerActionPayload& action){
#pragma STDC FP_CONTRACT OFF
    AiPlayerInput out;
    for(unsigned i=0;i<6;++i){
        // fixedToFloat 0x8919fc: double divide/fmsub/multiply, then frsp.
        const double ratio=double(action.axes[i])/4095.0;
        const float decoded=float(16.0*std::fma(2.0,ratio,-1.0));
        const float scaled=100.f*decoded;
        // floatToInt 0x891998 truncates BEFORE adding .5 and truncating again.
        // In particular this is not round(), floor(x+.5), or symmetric round.
        const float truncated=float(int32_t(scaled));
        const int32_t integer=int32_t(.5f+truncated);
        out.values[i]=float(integer)/100.f;out.enabled|=uint64_t(1)<<i;
    }
    for(unsigned id:{24u,25u,14u,15u,16u,17u,18u,19u,20u,21u,22u,8u,23u,9u,10u,13u,12u,28u,29u,48u,27u,26u,30u,31u,32u,33u,11u}){
        out.enabled|=uint64_t(1)<<id;out.values[id]=(action.buttons&(uint64_t(1)<<(id-8)))?1.f:0.f;
    }
    return out;
}
uint32_t ServerPlayerAction::requireIndex()const{demand(index.has_value(),"Original AI action tail cannot supply a deterministic combat seed");return *index;}
PlayerActionBuffer::PlayerActionBuffer(){
    // Ctor sets last=-1, then calls clear(0), then sets ONLY previous tail=-1.
    clear(0);previous_.index=0xffffffffu;
}
void PlayerActionBuffer::clear(uint32_t index){queued_.clear();next_=last_=index;previous_={neutral(),index};}
const PlayerAction& PlayerActionBuffer::add(const AiPlayerActionPayload& payload){
    demand(next_.has_value(),"Client add cannot invent an index after an unknown supplied action tail");
    queued_.push_back({payload,*next_});*next_+=1;return queued_.back();
}
void PlayerActionBuffer::pushBack(PlayerAction action){next_=action.index;queued_.push_back(std::move(action));}
size_t PlayerActionBuffer::olderThan(int32_t confirmed)const{
    if(queued_.empty())return 0;
    demand(queued_.front().index.has_value(),"Remote action has no sequence number");
    if(int32_t(*queued_.front().index)>confirmed)return 0;
    size_t count=0;
    for(const auto& action:queued_){
        demand(action.index.has_value(),"Remote action has no sequence number");
        if(*action.index==uint32_t(confirmed))break;
        ++count;
    }
    return count;
}
void PlayerActionBuffer::discardPrefix(size_t count){
    demand(count<=queued_.size(),"Invalid action prefix");
    queued_.erase(queued_.begin(),queued_.begin()+count);
}
ServerPlayerAction PlayerActionBuffer::consume(){
    ServerPlayerAction out;
    if(!queued_.empty()){
        previous_=queued_.front();queued_.pop_front();last_=previous_.index;
        out.input=originalServerActionInput(previous_.payload);out.index=last_;out.fromQueue=true;
    }else{
        // Original decodes the retained payload, then clears all55 values while
        // retaining the enabled mask. It does not repeat a held fire/move input.
        out.input=originalServerActionInput(previous_.payload);out.input.values.fill(0);
        if(last_)out.index=*last_==0xffffffffu?0u:*last_+1u;
        // The empty branch never writes back last_, so repeated gaps retain it.
    }
    return out;
}
}
