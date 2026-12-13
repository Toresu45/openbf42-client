// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_graph.hpp"
#include "station_weapon_collection.hpp"
namespace bf {
// collectWeapons 0x15a720 / internalCollect 0x15a59c. A seated BFSoldier
// exposes IPlayerControlObject itself, including when it has an equipped Kit.
template<class Visit>
void forEachMountedWeapon(const VehicleCollisionGraph& graph,size_t owner,const Visit& visit){
    originalCollectStationWeapons(graph.nodes.at(owner)->object,graph.context,[&](ObjectNode& object){
        if(object.templateClass==0x9493)return StationWeaponBranch::OtherStation;
        const auto& type=graph.model.nodes[graph.index(object)].type;
        if(type=="firearms"||type=="handfirearms"||type=="firearmsbundle")return StationWeaponBranch::Weapon;
        return type=="playercontrolobject"?StationWeaponBranch::OtherStation:StationWeaponBranch::Children;
    },[&](ObjectNode& object){
        const auto node=graph.index(object);visit(node,graph.model.nodes[node].type);
    });
}
}
