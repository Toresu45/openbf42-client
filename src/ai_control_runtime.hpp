// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
namespace bf {
class SoldierPreview;struct SoldierVisualDefinition;
struct AiControlTemplateState {
    std::shared_ptr<const AiTemplatePlugin> declaration;
    AiControlProperty values;
    bool initialized=false;
    simd::float4x4 relative=matrix_identity_float4x4; // template+80
    std::optional<simd::float4x4> reverseProduct; // +c0; absent until actual camera admitted
    explicit AiControlTemplateState(std::shared_ptr<const AiTemplatePlugin>);
    // Original first matching camera, in stable CameraID order. Absence keeps
    // the initialization byte false. Both getters are read twice on success.
    void initialize(const std::function<simd::float4x4()>& objectTransform,
                    const std::optional<std::function<simd::float4x4()>>& firstCamera);
};
// Pure original angle consumers, independent of rendering/shake/projection.
simd::float3 originalAiCameraRelativeRotation(const simd::float4x4& base,const simd::float4x4& camera);
// Retail getCameraBasePos deliberately uses a different product from baseTransform.
simd::float3 originalAiCameraBasePosition(const simd::float4x4& relative,const simd::float4x4& body);
bool originalAiValidateCameraDirection(const AiControlProperty&,const simd::float4x4& base,
    simd::float3 direction,bool yaw=true,bool pitch=true);
bool originalAiValidateCameraPosition(const AiControlProperty&,const simd::float4x4& base,simd::float3 target);
// Actual own-side ControlInfo object/template/Information slot5. The original
// Information update and inherited object positionChanged bodies are empty.
// No idle/control values are invented; getters read actual soldier camera pose.
class AiSoldierControl {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    AiSoldierControl(SoldierPreview&,const SoldierVisualDefinition&,std::shared_ptr<AiControlTemplateState>);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&);
    bool initialized()const;
    bool hasInformation(uint32_t)const;
    bool hasInformation(const AiLiveInformation&)const;
    size_t informationCount()const;
    simd::float4x4 cameraTransformation(uint32_t)const;
    simd::float3 poseCameraPosition(uint32_t,int originalSoldierPose)const;
    simd::float4x4 cameraBaseTransformation(uint32_t)const;
    simd::float3 cameraBasePosition(uint32_t)const;
    simd::float3 cameraRelativeRotation(uint32_t)const;
    bool validateDirection(uint32_t,simd::float3,bool yaw=true,bool pitch=true)const;
    bool validatePosition(uint32_t,simd::float3)const;
    const AiControlProperty& property(uint32_t)const;
    AiCameraBasis cameraBasis(uint32_t)const;
};
}
