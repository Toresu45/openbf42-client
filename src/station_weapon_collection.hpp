// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
namespace bf {
// collectWeapons / internalCollect (0x15a720 / 0x15a59c). Both kinds of
// terminal object cut off traversal, including a weapon's own children.
enum class StationWeaponBranch { Children, Weapon, OtherStation };
template<class Classify,class Visit>
void originalCollectStationWeapons(const ObjectNode& station,const CollisionTraversalContext& traversal,
                                  const Classify& classify,const Visit& visit){
    const auto children=[&](auto& self,const ObjectNode& parent,unsigned depth)->void{
        demand(depth<256,"Native guard: cyclic station weapon hierarchy");
        for(auto* child=parent.child(traversal);child;child=child->sibling){
            switch(classify(*child)){
                case StationWeaponBranch::Weapon:visit(*child);break;
                case StationWeaponBranch::Children:self(self,*child,depth+1);break;
                case StationWeaponBranch::OtherStation:break;
            }
        }
    };
    children(children,station,0);
}
}
