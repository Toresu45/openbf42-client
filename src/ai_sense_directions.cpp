// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sense_directions.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <sstream>
#pragma clang fp contract(off)
namespace bf {
namespace {
constexpr float diagonal=0x1.6a09e6p-1f; // 0x8f0f30, stored at0x70665c..64
constexpr float quarterTurn=0x1.921fb6p+0f; // 0x8eff04
int originalWrap(int value){
    // Raw0x705fc0..5fec and0x706174..61a0 compute signed remainder,
    // then 4-remainder for negative values. In particular -1 becomes5.
    return value<0?4-(value%4):value%4;
}
float scoreAngle(float score){
    // Preserve the branch treatment of unordered values before acos.
    float value=0;
    if(0.f<=score){value=1;if(1.f>=score)value=score;}
    if(!(value<=1.f))value=1;
    else if(!(value>=-1.f))value=-1;
    return float(std::acos(double(value)));
}
void multiplyAge(AiSenseDirectionsState& state,int index,float factor){
    if(index==9&&state.scratch.capacity()){
        state.scratch.multiplyAddressWord(factor);return;
    }
    if(index<0||index>=int(state.ages.size()))
        throw AiSenseDirectionBoundsError(uint32_t(0x240+index*4),factor);
    state.ages[size_t(index)]=state.ages[size_t(index)]*factor;
}
void reduceGroup(AiSenseDirectionsState& state,int index,float score,float halfAngle,int base){
    const float angle=scoreAngle(score);
    float coverage=quarterTurn;
    const float previous=halfAngle-angle;
    if(previous<=0.f)coverage=coverage+previous;
    else multiplyAge(state,base+originalWrap(index-base-1),1.f-previous/quarterTurn);
    const float next=halfAngle-(quarterTurn-angle);
    if(next<=0.f)coverage=coverage+next;
    else multiplyAge(state,base+originalWrap(index-base+1),1.f-next/quarterTurn);
    multiplyAge(state,index,1.f-coverage/quarterTurn);
}
std::string boundsMessage(uint32_t offset,float factor){
    std::ostringstream out;
    out<<"Unresolved original updateSensingQuads write at BotMain+0x"<<std::hex<<offset
       <<" with age multiplier "<<std::dec<<factor<<"; refusing native pointer-storage mutation";
    return out.str();
}
}
const uint32_t* AiSenseScratchVector::data()const{
    if(!products_.empty())throw std::runtime_error("Original BotMain scratch pointer was multiplied during sensing; its allocation address is required");
    return allocation_.data();
}
void AiSenseScratchVector::reserve(size_t size){
    if(size<=capacity())return;
    (void)data();allocation_.reserve(size);
}
void AiSenseScratchVector::multiplyAddressWord(float factor){
    if(!capacity())throw AiSenseDirectionBoundsError(0x264,factor);
    uint32_t bits;std::memcpy(&bits,&factor,sizeof(bits));
    // Preserve every single-precision rounding step, even for equal factors.
    if(!products_.empty()&&products_.back().multiplierBits==bits&&
        products_.back().repetitions<std::numeric_limits<size_t>::max())++products_.back().repetitions;
    else products_.push_back({bits,1});
}
AiSenseDirectionBoundsError::AiSenseDirectionBoundsError(uint32_t address,float multiplier)
    :std::runtime_error(boundsMessage(address,multiplier)),offset(address),factor(multiplier){}
bool originalAiSenseDirectionPair(simd::float3 forward,AiSenseDirectionPair& out){
    float x=forward.x,z=forward.z;
    const float squared=std::fma(x,x,z*z);
    const float delta=squared-1.f;
    if(float(std::fabs(double(delta)))>=0x1p-23f){
        if(!(float(std::fabs(double(squared)))>=0x1p-46f))return false;
        const float root=float(std::sqrt(double(squared)));
        const float reciprocal=1.f/root;
        x=x*reciprocal;z=z*reciprocal;
    }
    const float diagonalA=std::fma(diagonal,x,diagonal*z);
    const float diagonalB=std::fma(diagonal,x,(-diagonal)*z);
    if(diagonalA>=0.f){
        if(diagonalB>=0.f){out.first=1;out.firstScore=diagonalA;}
        else {out.first=0;out.firstScore=-diagonalB;}
    }else{
        if(diagonalB>=0.f){out.first=2;out.firstScore=diagonalB;}
        else {out.first=3;out.firstScore=-diagonalA;}
    }
    // Keep the original multiplies even for zero and one coefficients.
    const float cardinalA=std::fma(0.f,x,1.f*z);
    const float cardinalB=std::fma(1.f,x,0.f*z);
    if(cardinalA>=0.f){
        if(cardinalB>=0.f){out.second=4;out.secondScore=cardinalA;}
        else {out.second=7;out.secondScore=-cardinalB;}
    }else{
        if(cardinalB>=0.f){out.second=5;out.secondScore=cardinalB;}
        else {out.second=6;out.secondScore=-cardinalA;}
    }
    return true;
}
bool originalAiUpdateSensingDirections(AiSenseDirectionsState& state,const AiSenseDirectionServices& services){
    if(!services.currentAngle)throw std::runtime_error("Missing original sense-angle table reader");
    const float halfAngle=.5f*services.currentAngle();
    if(!services.cameraForward)throw std::runtime_error("Missing AIPlayer camera forward provider");
    const simd::float3 forward=services.cameraForward();
    if(!services.aiTime)throw std::runtime_error("Missing original AI time provider");
    for(float& age:state.ages){
        const double now=services.aiTime();
        const float elapsed=float(now-double(state.lastTime));
        age=age+elapsed;
    }
    state.lastTime=float(services.aiTime());
    AiSenseDirectionPair directions;
    if(!originalAiSenseDirectionPair(forward,directions))return false;
    reduceGroup(state,directions.first,directions.firstScore,halfAngle,0);
    reduceGroup(state,directions.second,directions.secondScore,halfAngle,4);
    return true;
}
}
