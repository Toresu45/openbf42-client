// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_inventory.hpp"
#include "skeletal_animation.hpp"
namespace bf {
struct SoldierKitVisualPart {
    std::string name,source,bone,mesh;
    size_t wornSlot=0;
    bool visible=true;
    V3 scale={1,1,1};
    Mesh geometry;
    M4 attachment=matrix_identity_float4x4;
    M4 relative=matrix_identity_float4x4; // Soldier-local, after bound update.
};
// Original KitPart and ActiveKitPart rigid root binding (copyLinksCount 0).
// EffectBundle children have their own state and geometry lifetime.
class SoldierKitVisualModel {
public:
    std::vector<SoldierKitVisualPart> parts;
    SoldierKitVisualModel(Vfs&,const SoldierKitDefinition&);
    void update(const SkeletalPose&,const SoldierInventory* owner=nullptr);
};
M4 soldierRigidPartRoot(const M4& boneAbsolute);
}
