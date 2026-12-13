// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "console_arguments.hpp"
#include "ai_startup.hpp"
#include "passive_vehicle_forces.hpp"
#include <array>

namespace bf {
struct ObjectNode;
struct ObjectTemplateDeclaration;

struct ObjectRotationalTemplate149 {
    V3 minimum{0,0,0},maximum{0,0,0},pivot{0,0,0};
    V3 maximumSpeed{1,1,1},acceleration{.1f,.1f,.1f},constantSpeed{0,0,0};
    std::array<unsigned,3> input{55,55,55};
    bool automaticReset=false,rememberExcess=false;
    bool automaticYawStabilization=false,automaticPitchStabilization=false;
    float lesserYawAtSpeed=0;
};
struct ObjectRotationalConstruction149 {
    V3 angles{0,0,0},speeds{0,0,0},inputs{0,0,0},excess{0,0,0};
    V3 field13c{0,0,1}; // Three constructor slots overwritten on an initial network rotation.
    bool firstUpdate=true,allClipped=false;
};
ObjectRotationalConstruction149 originalConstructRotational149(ObjectNode&);
PassiveVehicleWing originalConstructWing149(const ObjectTemplateDeclaration&);
bool applyOriginalRotationalProperty149(ObjectTemplateDeclaration&,const std::string& property,const AiStartupCommand&,
                                        std::map<std::string,OriginalConsoleBoolArgument>&);
}
