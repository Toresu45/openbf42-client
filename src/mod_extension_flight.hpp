// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mod_extension.hpp"
#include "passive_vehicle_physics.hpp"
#include "vehicle_turret.hpp"

namespace bf {
inline void applyLocalAircraftControlExtension(ModExtensionRuntime* runtime,const VehicleDynamics& vehicle,
        VehicleTurretInput& input,uint8_t enabled,float seconds){
    if(!runtime||!runtime->handles("vehicleForces")||!enabled)return;
    const auto& body=vehicle.body;
    const auto& axes=vehicle.graph.nodes.front()->object.worldTransform().columns;
    const auto spin=body.angular.velocity;
    bf::ModExtensionEvent sample;
    sample.strings["phase"]="control";
    sample.strings["root"]=vehicle.graph.model.nodes.front().name;
    sample.numbers={{"pilot",1},{"seconds",seconds},{"pitch",input.pitch},{"roll",input.roll},{"yaw",input.yaw},
        {"throttle",input.throttle},{"spinRight",simd_dot(spin,axes[0].xyz)},{"spinUp",simd_dot(spin,axes[1].xyz)},
        {"spinForward",simd_dot(spin,axes[2].xyz)},{"upY",axes[1].y},{"verticalSpeed",body.linear.velocity.y},
        {"verticalAcceleration",body.linear.acceleration.y},{"gravity",vehicle.parameters.gravity},
        {"gravityModifier",vehicle.parameters.gravityModifier}};
    for(const auto& command:runtime->dispatch("vehicleForces",sample)){
        auto op=command.strings.find("op");
        if(op==command.strings.end()||op->second!="aircraftInput")continue;
        const auto copy=[&](unsigned bit,const char* key,float& dest){
            const auto it=command.numbers.find(key);
            if((enabled&(1u<<bit))&&it!=command.numbers.end()&&std::isfinite(it->second)&&std::abs(it->second)<=1)
                dest=float(it->second);
        };
        copy(0,"yaw",input.yaw);copy(1,"pitch",input.pitch);copy(2,"roll",input.roll);copy(3,"throttle",input.throttle);
    }
}

inline PassiveVehiclePhysics::PropellerFactory localPropellerFactory(ModExtensionRuntime* runtime){
    if(!runtime||!runtime->handles("vehicleForces"))return {};
    return [runtime](const VehicleModel& model)->PassiveVehiclePhysics::PropellerStep{
        ModExtensionEvent request;
        request.strings={{"phase","selectPropellers"},{"root",model.nodes.front().name}};
        const auto selected=runtime->dispatch("vehicleForces",request);
        if(selected.size()!=1||selected.front().strings.find("op")==selected.front().strings.end()||
            selected.front().strings.at("op")!="replacePropellers")return {};
        return [runtime,state=ModExtensionEvent{}](const PassiveVehiclePhysics& flight,const VehicleTurretInput& pilot,
                bool running,float water,float seconds) mutable -> std::optional<std::vector<PassiveVehicleForce>> {
            const auto& pose=flight.graph.nodes.front()->object.worldTransform();
            const V3 origin=pose.columns[3].xyz;
            ModExtensionEvent event=state;
            event.strings={{"phase","propellers"},{"root",flight.graph.model.nodes.front().name}};
            auto& n=event.numbers;
            n["seconds"]=seconds;n["running"]=running;n["water"]=water;n["height"]=origin.y;
            n["pitch"]=pilot.pitch;n["yaw"]=pilot.yaw;n["roll"]=pilot.roll;n["throttle"]=pilot.throttle;
            n["verticalSpeed"]=flight.body.linear.velocity.y;
            const V3 velocity=flight.body.linear.velocity,spin=flight.body.angular.velocity;
            for(unsigned i=0;i<3;++i){
                const std::string suffix(1,"XYZ"[i]);const V3 axis=pose.columns[i].xyz;
                n["vel"+suffix]=simd_dot(velocity,axis);n["spin"+suffix]=simd_dot(spin,axis);
                n["up"+suffix]=axis.y;
            }
            const auto commands=runtime->dispatch("vehicleForces",event);
            std::vector<PassiveVehicleForce> forces;
            std::optional<ModExtensionEvent> next;
            for(const auto& command:commands){
                const auto kind=command.strings.find("op");if(kind==command.strings.end())return {};
                if(kind->second=="propellerState"){if(next)return {};next=command;continue;}
                if(kind->second!="forceAtPoint")return {};
                const auto value=[&](const char* key){
                    auto it=command.numbers.find(key);return it!=command.numbers.end()?float(it->second):NAN;
                };
                const V3 arm{value("x"),value("y"),value("z")},force{value("fx"),value("fy"),value("fz")};
                if(!simd::all(simd::isfinite(arm))||!simd::all(simd::isfinite(force)))return {};
                const auto transform=[&](V3 v){return pose.columns[0].xyz*v.x+pose.columns[1].xyz*v.y+pose.columns[2].xyz*v.z;};
                forces.push_back({origin+transform(arm),transform(force),true,false});
            }
            if(!next)return {};
            state.numbers=std::move(next->numbers);return forces;
        };
    };
}
}
