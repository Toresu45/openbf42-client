// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
namespace bf {
// InformationKnown's base snapshot/update operations. This does not substitute
// the own-side Real plugin factories for the distinct Known factories.
struct AiKnownInformationServices {
    std::function<int()> objectSide; // actual AIObject virtual+28
    std::function<bool()> primaryObject; // AIObject virtual+6c
    // The retail float virtual is called with the IAITimer double still in
    // f1. Preserve that register value until each original single operation.
    std::array<std::function<void(double)>,6> pluginUpdates;
    // Required when actual published Unit bit3 is present; original first
    // updates Physical0, then calculates Unit factor, then updates all slots.
    std::function<void()> physicalUnitPreliminary;
    std::function<uint32_t(int)> objectInformation; // AIObject virtual+58
    std::function<void(int,bool,uint32_t)> addAndUpdateGrid;
};
class AiKnownInformation {
    ObjectNode* object_;
    int observerSide_,observedSide_;
    uint32_t types_,flags_=0x40;
    float observedTime_,degeneration_,allowedTimeDiff_,basicTemperature_,temperature_,refreshTime_=-1;
    std::array<float,3> position_{};
    // The retail constructor leaves the matrix unwritten until first refresh.
    std::optional<simd::float4x4> transform_;
public:
    AiKnownInformation(ObjectNode&,const AiTemplateDefinition&,int observerSide,float createdTime,
        const std::function<int()>& actualSide);
    // Call only after the original Known factories have published their actual
    // Information IDs. Object plugin IDs are different (Physical1 -> Info0).
    void publishPlugin(unsigned informationType);
    ObjectNode& object()const{return *object_;}
    int sort()const{return 1;} // 0x8dc9f8
    uint32_t types()const{return types_;} uint32_t flags()const{return flags_;}
    int side()const{return observedSide_;} int observerSide()const{return observerSide_;}
    const std::array<float,3>& position()const{return position_;}
    const simd::float4x4& transformation()const;
    simd::float3 facing()const;
    bool hasTransformation()const{return transform_.has_value();}
    float lastObservation()const{return observedTime_;}
    float lastRefresh()const{return refreshTime_;}
    float temperature()const{return temperature_;}
    void setTemperature(float value){temperature_=value;}
    float basicTemperature()const{return basicTemperature_;}
    float security(float time)const;
    float securityAt(double originalTimeRegister)const;
    float security(const std::function<double()>& originalTimer)const;
    void setTime(double,const AiKnownInformationServices&);
    // Exact 0x6686fc overload, including its two refresh calls and reciprocal
    // timestamp formula. It is not an intuitive inverse of security().
    void setTime(double time,float security,const AiKnownInformationServices&,
        const std::function<double()>& originalTimer);
};
}
