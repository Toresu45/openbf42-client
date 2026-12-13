// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_control_runtime.hpp"
#include "vehicle_entry.hpp"

namespace bf {
class AiVehicleControl {
    struct Impl;
    std::shared_ptr<Impl> impl_;
public:
    AiVehicleControl(VehicleCollisionGraph&,const VehiclePosition&,std::shared_ptr<AiControlTemplateState>,
        std::function<int()> activeCameraIndex={});
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&);
    const AiControlProperty& property(uint32_t handle)const;
    bool hasInformation(const AiLiveInformation&)const;
    M4 cameraTransformation(uint32_t handle)const;
    M4 cameraBaseTransformation(uint32_t handle)const;
    V3 cameraBasePosition(uint32_t handle)const;
    V3 cameraRelativeRotation(uint32_t handle)const;
    bool validateDirection(uint32_t handle,V3 direction,bool yaw=true,bool pitch=true)const;
    bool validateObjectDirection(V3 direction)const;
    bool validatePosition(uint32_t handle,V3 position)const;
    AiCameraBasis cameraBasis(uint32_t handle)const;
};
}
