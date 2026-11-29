// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_physics.hpp"
#include "spring_effects140.hpp"
namespace bf {
struct ObjectSpringTemplate151 {
    V3 positionalFixation{0,0,0};
    V3 axisFixation{0,1,0};
    float strength=1, damping=.5f;
};
struct ObjectSpring151 {
    VehicleSpring suspension;
    SpringEffectContacts contacts;
    bool occupied=false; // Spring +0x10d, updated by station transition messages 2 and 3.
    float wheelSpeed=0; // PhysicsSpring +0xdc, copied in the network sample.
    explicit ObjectSpring151(const ObjectSpringTemplate151& d)
        :suspension{V3{0,0,0},V3{0,0,0},d.strength,d.damping}{}
};
}
