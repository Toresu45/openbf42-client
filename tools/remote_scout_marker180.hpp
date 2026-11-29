// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_vehicle_correction176.hpp"
#include "remote_game_world.hpp"
namespace bf {
inline void receiveScoutMarkerFixture180(RemoteGameWorld& world,uint16_t id,unsigned sequence,
        V3 eye,V3 target,uint8_t player,int team){
    net::NetworkBitWriter bits(64);bits.writeUnsigned(0xf6,8);
    vehiclefixture176::writeVector(bits,eye);bits.writeBool(false);
    vehiclefixture176::writeVector(bits,target);bits.writeUnsigned(sequence%16,4);
    bits.writeUnsigned(player,8);bits.writeUnsigned(team,2);
    net::NetworkGhostBatch packet;packet.simulationFrame=400+sequence;
    packet.records.push_back({net::NetworkGhostRecord::Action::Update,id,true,{bits.bytes(),bits.bitSize()}});
    world.applyGhosts(packet);
}
}
