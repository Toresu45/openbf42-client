// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_ghost.hpp"
namespace bf {
class SoldierPreview;
struct RootSoldierFrame;
namespace net {
struct SoldierBaseline150 {
    std::array<float,3> position{},velocity{},acceleration{},friction{};
};
struct SoldierWireContext150 {
    std::array<float,3> origin{};
    bool fullPrecision=false;
    std::optional<SoldierBaseline150> baseline;
    // Absolute maxima from the soldier template's two head-rotation ranges.
    std::optional<float> verticalLookLimit,horizontalLookLimit;
    std::optional<uint32_t> animationStateCount,maximumHitpoints;
};
struct SoldierUpdate150 {
    uint16_t mask=0;
    bool onMovingObject=false;
    std::optional<std::array<float,3>> position,velocity,acceleration,friction;
    std::optional<std::array<float,4>> rotation;
    std::optional<float> verticalLook,horizontalLook;
    std::optional<uint32_t> lowerState,upperState,hitpoints,field3c8;
    std::optional<uint16_t> motionBytes,stateBits;
    std::optional<bool> itemFlag;
};
SoldierUpdate150 readSoldierNetworkUpdate150(NetworkBitReader&,const SoldierWireContext150&);
// setNetUpdate 68d7c: simulation changes on the immediate branch, after
// the ring has merged sparse packet fields with its previous sample.
class SoldierMotionReceiver150 {
    struct Sample {
        SoldierBaseline150 vectors;
        std::array<float,4> rotation{0,0,0,1};
        float timestamp=0;
    };
    SoldierPreview& soldier_;
    std::array<Sample,16> samples_;
    size_t newest_=0,count_=0;
public:
    explicit SoldierMotionReceiver150(SoldierPreview&);
    // Kinematic branch only. The descriptor owner handles kit/animation/health
    // events and the global moving-deck flag before admitting their masks.
    void receive(NetworkBitReader&,const SoldierWireContext150&,float timestamp,bool initial,
        uint8_t* managerMovingObjectFlag=nullptr);
    const SoldierBaseline150& latestBaseline()const{return samples_[newest_].vectors;}
};
void applySoldierNetworkMotion150(RootSoldierFrame&,const SoldierUpdate150&,
    const std::array<float,3>& sampledPosition,const std::array<float,4>& sampledRotation);
}
}
