// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "engine_networkable150.hpp"
#include "object_simple_owner136.hpp"
#include "firearm_networkable151.hpp"
#include "player_network_registration.hpp"
#include "remote_game_world.hpp"
#include "rotational_networkable150.hpp"
#include "spring_networkable151.hpp"
#include <algorithm>
#include <cstring>

namespace bf::trackfixture {
// A remote driver's normal vehicle descriptor, including groups with no changes.
// The first RPM and steering delta deliberately leaves its ring's gear at zero.
struct AudioMotion {V3 position,velocity;ObjectNode* turret=nullptr;unsigned yaw=32768,frame=1;bool running=false;};
inline net::NetworkGhostPayload driverPayload(RemoteGameWorld& world,uint16_t id,unsigned throttle,unsigned turn,
                  ObjectNode* compressedWheel=nullptr,float compression=0,std::optional<unsigned> health={},const AudioMotion* motion=nullptr){
    const auto& descriptor=*world.network().descriptors().at(id);
    net::NetworkBitWriter sample(1024);
    auto vector=[&](V3 value){
        sample.writeUnsigned(0,2);
        for(unsigned i=0;i<3;++i){float axis=value[i];uint32_t raw;std::memcpy(&raw,&axis,4);sample.writeUnsigned(raw,32);}
    };
    for(const auto& group:descriptor.properties()){
        const auto& ref=group.front();auto* part=ref.vehiclePart();
        if(ref.simpleObject()){
            auto* object=ref.associatedObject();
            const bool withHealth=health&&object==world.network().objects().at(id);
            const bool moving=motion&&object==world.network().objects().at(id);
            sample.writeUnsigned((withHealth?0x12:2)|(moving?4:0),11);vector(moving?motion->position:object->worldPosition());
            if(moving)vector(motion->velocity);
            if(withHealth){
                const unsigned maximum=unsigned(world.simpleOwner(*object)->directArmorState()->maxHitpoints);
                unsigned bits=1;while((uint64_t(1)<<bits)-1<maximum+1u)++bits;
                sample.writeUnsigned(*health,bits);
            }
        }else if(ref.position())continue;
        else if(dynamic_cast<EngineNetworkable150*>(part)){
            sample.writeUnsigned(1|128|256,10);sample.writeBool(motion?motion->running:true);
            sample.writeUnsigned(throttle,12);sample.writeUnsigned(turn,12);sample.writeUnsigned(7,32);
        }else if(dynamic_cast<SpringNetworkable151*>(part)){
            const bool selected=compressedWheel&&std::any_of(group.begin(),group.end(),
                [&](const auto& member){return member.associatedObject()==compressedWheel;});
            sample.writeBool(selected);
            if(selected){auto pos=compressedWheel->relativeTransform().columns[3].xyz;pos.y+=compression;vector(pos);vector(V3{0,0,0});}
        }else if(dynamic_cast<RotationalNetworkable150*>(part)){
            const bool turning=motion&&std::any_of(group.begin(),group.end(),[&](const auto& r){return r.associatedObject()==motion->turret;});
            sample.writeUnsigned(turning?8:0,7);if(turning)sample.writeUnsigned(motion->yaw,16);
        }
        else if(dynamic_cast<FirearmNetworkable151*>(part))sample.writeUnsigned(0,2);
        else throw std::runtime_error("Unexpected component in tracked vehicle fixture");
    }
    return {sample.bytes(),sample.bitSize()};
}
inline void drive(RemoteGameWorld& world,uint16_t id,unsigned throttle,unsigned turn,
                  ObjectNode* compressedWheel=nullptr,float compression=0,std::optional<unsigned> health={},const AudioMotion* motion=nullptr){
    auto payload=driverPayload(world,id,throttle,turn,compressedWheel,compression,health,motion);
    net::NetworkGhostBatch update;update.simulationFrame=motion?motion->frame:1;
    net::NetworkGhostRecord record;record.networkId=id;record.initial=compressedWheel!=nullptr||(motion&&motion->frame==1);
    record.action=net::NetworkGhostRecord::Action::Update;
    record.state=std::move(payload);update.records.push_back(std::move(record));world.applyGhosts(update);
}
}
