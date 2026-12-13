// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_game_world.hpp"
#include "rotational_networkable150.hpp"
#include "spring_networkable151.hpp"
#include "engine_networkable150.hpp"
#include "firearm_networkable151.hpp"
#include "player_network_registration.hpp"
#include <cstring>
namespace bf::flightfixture {
inline void correct(RemoteGameWorld& world,uint16_t id,uint32_t frame,uint32_t ack,V3 position,V3 velocity){
    const auto& descriptor=*world.network().descriptors().at(id);
    net::NetworkBitWriter bits(4096);
    const auto vector=[&](V3 v){bits.writeUnsigned(0,2);
        for(unsigned i=0;i<3;++i){const float f=v[i];uint32_t raw;std::memcpy(&raw,&f,sizeof(raw));bits.writeUnsigned(raw,32);}};
    for(const auto& group:descriptor.properties()){
        const auto& ref=group.front();auto* part=ref.vehiclePart();
        if(ref.simpleObject()){
            const bool root=ref.associatedObject()==world.network().objects().at(id);
            bits.writeUnsigned(root?0xee:0,11);
            if(root){vector(position);vector(velocity);vector(V3{});vector(V3{});vector(V3{});bits.writeBool(false);}
        }else if(ref.position())continue;
        else if(dynamic_cast<EngineNetworkable150*>(part)){
            bits.writeUnsigned(1|128,10);bits.writeBool(true);bits.writeUnsigned(3300,12);bits.writeUnsigned(0,32);
        }else if(dynamic_cast<SpringNetworkable151*>(part))bits.writeBool(false);
        else if(dynamic_cast<RotationalNetworkable150*>(part))bits.writeUnsigned(0,7);
        else if(dynamic_cast<FirearmNetworkable151*>(part))bits.writeUnsigned(0,2);
        else throw std::runtime_error("Unrecognized aircraft fixture component");
    }
    net::NetworkGhostBatch correction;correction.simulationFrame=frame;
    auto& control=correction.control.emplace();control.networkId=id;control.inputSequence=ack;control.state={bits.bytes(),bits.bitSize()};
    world.applyGhosts(correction);
}
}
