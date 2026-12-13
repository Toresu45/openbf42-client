// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_armor_equipment166.hpp"
#include "object_engine149.hpp"
#include "object_firearm_life151.hpp"
#include "object_graph.hpp"
#include "object_spring151.hpp"
#include "passive_vehicle_forces.hpp"
#include "vehicle_damage.hpp"

namespace bf {
bool originalFirearmPassesArmorMessage166(ObjectFirearmLife151& gun){
    // Armor::status invokes handleMessage with a null player. This write
    // precedes the +0x204 guard even when the original immediately returns.
    gun.localHumanOrigin=false;
    if(gun.messageLocked)return false;
    const auto& times=gun.timerOwner();
    if(times.ejectRemaining>0||times.reloadRemaining>0||times.overheatRemaining>0)return false;
    // +0x23c is the receiving gun's own period, even for linked timers.
    if(times.fireRemaining>0&&times.fireRemaining<=gun.firePeriod)return false;
    return !gun.delayedFirePending;
}
bool originalHandleLeafArmorMessage166(unsigned message,const ArmorState* nearest,ObjectNode& object,
    const CollisionTraversalContext& traversal,std::array<uint8_t,2>& destroyedBytes,bool hasPhysics,
    ObjectSpring151* spring,PassiveVehicleWing* wing,PassiveVehicleFloater* floater){
    const bool sending=nearest&&nearest->sendingMessage;
    // Spring::handleMessage (0x4f668) returns directly on 21 even when a
    // different Armor hid the sender. Other armor messages call Bundle.
    if(spring&&message==21){
        if(sending){
            destroyedBytes[0]=1;
            spring->suspension.damping*=.25f;
            spring->suspension.strength*=.25f;
        }
        return true;
    }
    if(!wing&&!floater)return false;
    if(!hasPhysics||!sending)return true;
    // Wing (0x517d0) and FloatingBundle (0x42168) do not call Bundle here.
    if(message==21){
        destroyedBytes[0]=1;
    }else if(message==19){
        destroyedBytes[1]=0;
        if(wing)wing->restoreLift();
    }else if(message==20){
        destroyedBytes[1]=1;
        auto& root=object.root();
        const auto rootPosition=root.worldPosition();
        const auto ownPosition=object.worldPosition();
        const float radius=root.boundingRadius(traversal);
        if(wing)wing->critical(ownPosition,rootPosition,radius,nearest->lastHitPlace);
        else floater->startSinking(rootPosition,ownPosition,radius);
    }
    return true;
}

void originalHandleEngineArmorMessage166(ObjectEngineState& engine,unsigned message,
    const ArmorState* nearest,bool occupiedNearestPco){
    auto& drive=engine.state();
    const bool sending=nearest&&nearest->sendingMessage;
    // Engine::handleMessage (0x41778) checks the PCO independently of the
    // nearest Armor. An occupied engine may resume even if disabled stayed set.
    if(message==19){
        if(sending)drive.disabled=false;
        if(occupiedNearestPco)drive.running=true;
    }else if(message==20||message==21){
        drive.running=false;
        if(sending)drive.disabled=true;
    }
}
}
