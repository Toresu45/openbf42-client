// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <optional>
namespace bf {
// Camera::setVehicleFOV 0x16418c. The saved angle belongs to this camera;
// the override latch survives a switch to a different camera on the view.
inline void originalCameraVehicleFov(std::optional<float> pcoFov,float& current,float& saved,bool& active){
    if(pcoFov&&(!active||current!=0)&&*pcoFov!=0&&current!=*pcoFov){
        saved=current;
        current=*pcoFov;
        active=true;
    }
    if(active&&(!pcoFov||current!=*pcoFov)&&current!=saved){
        current=saved;
        active=false;
    }
}
}
