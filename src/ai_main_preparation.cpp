// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_preparation.hpp"
#include "ai_steering.hpp"
#include "ai_infantry_fire_target.hpp"
#include "retail_ai_curves.hpp"
#include <stdexcept>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
const AiCurveTable& requireTable(const AiCurveTable* values){
    if(!values)throw std::logic_error("Original Main curve has not been initialized");
    return *values;
}
uint32_t shiftedOne(uint32_t bits){
    // PPC slw consumes the low six count bits; bit 5 makes the result zero.
    const uint32_t count=bits&63u;return count<32u?uint32_t(1u<<count):0u;
}
}
AiCurveTable* AiMainPreparationState::allocateTable(){
    std::unique_ptr<AiCurveTable> values(new AiCurveTable);
    allocations_.push_back(std::move(values));return allocations_.back().get();
}
void AiMainPreparationState::initializeCurves(){
    sCurve_=allocateTable();*sCurve_=originalAiSCurveValues();
    jCurve_=allocateTable();*jCurve_=retailGameplayTables().preparation;
    decliningCurve_=allocateTable();*decliningCurve_=originalAiFireDecliningCurveValues();
}
const AiCurveTable& AiMainPreparationState::sCurve()const{return requireTable(sCurve_);}
const AiCurveTable& AiMainPreparationState::jCurve()const{return requireTable(jCurve_);}
const AiCurveTable& AiMainPreparationState::decliningCurve()const{return requireTable(decliningCurve_);}
void AiMainPreparationState::setMapSizeInBits(uint32_t x,uint32_t y,uint32_t z){
    map_.bits[0]=x;const uint32_t sizeX=shiftedOne(x);
    map_.bits[1]=y;const uint32_t sizeY=shiftedOne(y),sizeZ=shiftedOne(z);
    map_.bits[2]=z;
    map_.size[0]=sizeX;map_.size[1]=sizeY;map_.size[2]=sizeZ;
    map_.mask[0]=sizeX-1u;map_.mask[1]=sizeY-1u;map_.mask[2]=sizeZ-1u;
    sized_=true;
}
void AiMainPreparationState::setMapScale(float x,float y,float z){
    map_.scale[0]=x;const double inverseX=1.0/double(x);
    map_.scale[1]=y;const double inverseY=1.0/double(y);
    map_.scale[2]=z;const double inverseZ=1.0/double(z);
    const float roundedX=float(inverseX),roundedY=float(inverseY),roundedZ=float(inverseZ);
    map_.inverseScale[0]=roundedX;map_.inverseScale[1]=roundedY;map_.inverseScale[2]=roundedZ;
}
AiWorldMapBits AiMainPreparationState::worldMapBits()const{
    if(!sized_)throw std::logic_error("Main MapPos size has not been prepared");
    return {map_.bits[0],map_.bits[2]};
}
}
