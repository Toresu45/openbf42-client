// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_pathfinding_setup.hpp"
#include <array>
#include <memory>
#include <vector>
namespace bf {
using AiCurveTable=std::array<float,101>;
struct AiMapPosPreparation {
    std::array<uint32_t,3> bits{},size{},mask{};
    std::array<float,3> scale{},inverseScale{};
};
// Caller-owned shared globals prepared before Main constructs its children.
// This is neither the Main singleton nor a replacement for its construction.
class AiMainPreparationState {
    std::vector<std::unique_ptr<AiCurveTable>> allocations_;
    AiCurveTable *sCurve_=nullptr,*jCurve_=nullptr,*decliningCurve_=nullptr;
    AiMapPosPreparation map_;
    bool sized_=false;
    AiCurveTable* allocateTable();
public:
    AiMainPreparationState()=default;
    AiMainPreparationState(const AiMainPreparationState&)=delete;
    AiMainPreparationState& operator=(const AiMainPreparationState&)=delete;
    // Actual order: SCurve, JCurve, DecleiningSlopeCurve. Every call allocates
    // anew, publishes each pointer, then fills its 101 entries. Original init
    // does not free prior arrays; native host ownership retains them until this
    // shared state is destroyed, rather than inventing a retail shutdown call.
    void initializeCurves();
    const AiCurveTable& sCurve()const;
    const AiCurveTable& jCurve()const;
    const AiCurveTable& decliningCurve()const;
    size_t retainedCurveAllocations()const{return allocations_.size();}
    // 0x652d1c and 0x652d9c are separate original phases. Main's size call is
    // (preparedX,32,preparedZ); do not silently replace its Y size with 2^32.
    void setMapSizeInBits(uint32_t x,uint32_t y,uint32_t z);
    void configureMap(AiWorldMapBits bits){setMapSizeInBits(bits.x,32,bits.z);}
    void setMapScale(float x,float y,float z);
    const AiMapPosPreparation& mapPos()const{return map_;}
    AiWorldMapBits worldMapBits()const;
};
}
