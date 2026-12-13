// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animated_bundle_model.hpp"
#include "vehicle_model.hpp"
namespace bf {
struct ConquestFlagDraw {const Mesh* mesh=nullptr;M4 relative=matrix_identity_float4x4;V3 scale={1,1,1};bool animated=false;};
// ControlPoint's first-child team-geometry selection and ordinary inherited
// AnimatedBundle visual clock. No unsupported vertical flag interpolation.
class ConquestFlagModel {
    struct Animated {
        size_t node;
        AnimationInstance state;
        AnimatedBundleModel model;
        const Mesh* rigid=nullptr;
        Animated(size_t,Vfs&,SoldierVisualPart,const AnimationStates&,int);
    };
    const VehicleModels* catalog;
    const VehicleModels::ControlPointRender* definition;
    Vfs* assets;
    std::vector<std::unique_ptr<Animated>> animated;
    std::vector<ConquestFlagDraw> draws_;
    int currentTeam=INT32_MIN;
    bool firstVisible=true;
    V3 firstScale={1,1,1};
    void selectTeam(int);
    bool visible(size_t) const;
public:
    ConquestFlagModel(Vfs&,const VehicleModels&,const std::string& templateName,const AnimationStates&);
    void updateVisual(float seconds,int team,const AnimationRandom&);
    const std::vector<ConquestFlagDraw>& draws() const{return draws_;}
};
}
