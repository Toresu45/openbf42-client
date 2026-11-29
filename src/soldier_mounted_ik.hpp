// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_body_presentation.hpp"
#include "vehicle_weapons.hpp"
namespace bf {
// AnimatedBundle::updateIk0xc5874, expressed in soldier-object coordinates.
SkeletalPose::IkTarget mountedSoldierIkTarget(V3 position,const M4& authoredRotation,
    const M4& targetObjectWorld,const M4& soldierObjectWorld);
class MountedSoldierIkBindings {
    std::vector<size_t> visualOrder,afterSubtree;
public:
    enum class Phase {BeforeBody,AfterBody};
    struct Binding {
        size_t weaponNode,targetNode,controlNode;
        std::string bone;
        V3 position;
        M4 rotation;
        std::optional<M4> targetRelative; // Omitted rigid child, relative to targetNode.
    };
    std::vector<Binding> bindings;
    std::vector<std::string> issues;
    // Resolve AnimatedBundle-derived declarations in source/child order.
    // The weapon catalogue supplies omitted rigid effect anchors when present;
    // plain AnimatedBundle producers require no weapon or firing state.
    MountedSoldierIkBindings(const VehicleModel&,const VehicleWeaponCatalog&);
    // The soldier is appended below attachmentNode. Run both phases around
    // its body transform: preorder weapons later than that subtree update
    // persistent handles for the NEXT transform. No control owner means no
    // occupied player/soldier.
    // admitted supplies real visual-update admission, not fire/input state.
    // Targets persist if the weapon is skipped. Clear on BFSoldier::enter.
    using ApplyTarget=std::function<bool(const std::string&,const SkeletalPose::IkTarget&)>;
    size_t update(const ApplyTarget&,std::optional<size_t> occupiedControl,size_t attachmentNode,Phase,
        const M4& soldierObjectWorld,const std::function<M4(size_t)>& nodeWorld,
        const std::function<bool(size_t)>& admitted) const;
};
}
