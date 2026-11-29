// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "aircraft_controls.hpp"
#include "ship_vehicle_engine.hpp"
#include <type_traits>
#include <variant>

namespace bf {
struct ObjectTemplateDeclaration;
struct ObjectEngineTemplate149 {
    int type=0;
    float torque=60,differential=10,noPropellerEffectAtSpeed=100;
    float gearUp=.7f,gearDown=.3f,gearChangeTime=1;
    unsigned gears=1;
    float heatIncrement=-1,coolingFactor=0;
    int heatBarType=4;bool inverseHeatBar=false;
};
struct ObjectEngineState {
    std::variant<AircraftEngine,ShipVehicleEngine,CarEngine> drive;
    CarEngine& state(){
        return std::visit([](auto& part)->CarEngine&{
            if constexpr(std::is_same_v<std::decay_t<decltype(part)>,CarEngine>)return part;
            else return part.state;
        },drive);
    }
};
ObjectEngineState originalConstructEngine149(const ObjectTemplateDeclaration&);
}
