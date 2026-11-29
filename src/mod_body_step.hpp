// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mod_extension.hpp"
#include "vehicle_dynamics.hpp"
#include <cmath>
namespace bf {
// Version-one vehicleStep operates on an ordinary hosted rigid body, directly
// before its native integrator. The selected mod supplies any additional forces.
inline void applyModBodyStep(ModExtensionRuntime& runtime,size_t instance,VehicleDynamics& vehicle,float dt){
    const auto& world=vehicle.graph.nodes.front()->object.worldTransform();
    const simd::float3x3 basis{world.columns[0].xyz,world.columns[1].xyz,world.columns[2].xyz};
    const auto localVelocity=simd_mul(simd_transpose(basis),vehicle.body.linear.velocity);
    ModExtensionEvent event;
    event.strings["root"]=vehicle.graph.model.name;
    event.numbers={{"instance",double(instance)},{"dt",dt},{"mass",vehicle.parameters.mass},{"frame",vehicle.frames},
        {"vx",localVelocity.x},{"vy",localVelocity.y},{"vz",localVelocity.z},
        {"rightY",basis.columns[0].y},{"upY",basis.columns[1].y},{"forwardY",basis.columns[2].y}};
    for(const auto& command:runtime.dispatch("vehicleStep",event)){
        const auto& n=command.numbers;
        if(command.strings.at("op")!="accelerateAt"||!n.count("x")||!n.count("y")||!n.count("z")||
                !n.count("px")||!n.count("py")||!n.count("pz"))continue;
        const V3 acceleration=simd_mul(basis,V3{float(n.at("x")),float(n.at("y")),float(n.at("z"))});
        const V3 arm=simd_mul(basis,V3{float(n.at("px")),float(n.at("py")),float(n.at("pz"))});
        if(!std::isfinite(simd_length(arm))||!std::isfinite(simd_length(acceleration))||simd_length_squared(acceleration)==0)continue;
        vehicle.body.sleepiness=vehicle.parameters.framesBeforeSleep;
        vehicle.body.angular.addAcceleration(vehicle.body.linear,arm,acceleration);
    }
}
}
