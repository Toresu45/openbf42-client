// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_actor_world143.hpp"
#include "remote_game_world.hpp"
#include "rotational_networkable150.hpp"
#include "spring_networkable151.hpp"
#include "engine_networkable150.hpp"
#include "firearm_networkable151.hpp"
#include "object_simple_owner136.hpp"

namespace bf::turretfixture {
// Normal server angle properties for the requested installed station's axes.
inline net::NetworkGhostPayload angles(RemoteGameWorld& world,uint16_t id,const std::array<ObjectNode*,2>& axes,
        uint16_t yaw,uint16_t pitch){
    const auto& groups=world.network().descriptors().at(id)->properties();
    unsigned packed=0;net::NetworkBitWriter bits(1024);
    for(const auto& group:groups){
        const auto& first=group.front();auto* part=first.vehiclePart();
        if(first.simpleObject())bits.writeUnsigned(0,11);
        else if(first.position())continue;
        else if(dynamic_cast<EngineNetworkable150*>(part)){bits.writeUnsigned(0,10);bits.writeUnsigned(0,32);}
        else if(dynamic_cast<SpringNetworkable151*>(part))bits.writeBool(false);
        else if(dynamic_cast<FirearmNetworkable151*>(part))bits.writeUnsigned(0,2);
        else if(dynamic_cast<RotationalNetworkable150*>(part)){
            unsigned mask=0;
            for(const auto& ref:group)for(unsigned i=0;i<2;++i)if(ref.associatedObject()==axes[i])mask|=1u<<i;
            packed|=mask;bits.writeUnsigned(mask,7);
            if(mask&1)bits.writeUnsigned(yaw,16);
            if(mask&2)bits.writeUnsigned(pitch,16);
        }else throw std::runtime_error("Unknown component in installed turret fixture");
    }
    demand(packed==3,"Driver descriptor does not transmit turret yaw and pitch");
    return net::NetworkGhostPayload{bits.bytes(),bits.bitSize()};
}
}
