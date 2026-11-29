// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_lifecycle.hpp"
#include "object_graph.hpp"
namespace bf {
// Bounded declaration projection, not a CON interpreter. Only the established
// geometry/child/AI-free FreeCamera declaration is admitted. A caller chooses
// the source and template; no scan or name-based AI inference is performed.
class PlayerFreeCameraDefinition {
    std::string name_,source_,networkable_;
    PlayerFreeCameraDefinition()=default;
public:
    static PlayerFreeCameraDefinition load(Vfs&,const std::string& source,const std::string& name);
    static PlayerFreeCameraDefinition parse(const std::string& source,const std::string& text,const std::string& name);
    const std::string& name()const{return name_;}
    const std::string& source()const{return source_;}
    const std::string& networkable()const{return networkable_;}
};
// Actual independently owned camera identity/pose projection used by the
// recovered BFPlayer controlled-IObject query. It is NOT a registered physics,
// collision, network or spectator camera. Those general creation services are
// not supplied by this owner. ObjectNode contains only the structural pose
// fields needed by this admitted manager boundary; do not route it into a grid.
class PlayerFreeCamera {
    PlayerFreeCameraDefinition definition_;
    ObjectNode object_;
    SoldierDeathCamera death_;
public:
    PlayerFreeCamera(PlayerFreeCameraDefinition,const M4& originalCreationWorld);
    PlayerFreeCamera(const PlayerFreeCamera&)=delete;
    PlayerFreeCamera& operator=(const PlayerFreeCamera&)=delete;
    ObjectNode& object(){return object_;}
    const ObjectNode& object()const{return object_;}
    const PlayerFreeCameraDefinition& definition()const{return definition_;}
    // FreeCamera::init publishes its actual camera and PCO entry0.
    int pcoPosition()const{return 0;}
    bool hasAiObject()const{return false;} // Established by admitted declaration.
    static void validateDeath(const M4& controlledWorld,V3 controlledVelocity);
    void beginDeath(const M4& controlledWorld,V3 controlledVelocity);
    // Captured state only. No local-render camera updates or spectating are
    // executed for an independent bot by this identity owner.
    bool hasDeathPose()const{return death_.active;}
};
}
