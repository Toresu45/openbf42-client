// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_navigation_layer.hpp"
#include "binary.hpp"
#include <list>
namespace bf {
int originalAiStrategicLayer(const AiStrategicMap& strategic,const AiCellMap& minimum,
    AiMapPosition position,AiStrategicLayerTrace* trace){
    if(trace)*trace={};
    const auto& layout=minimum.layout();
    demand((1u<<layout.worldXBits)==(strategic.width()<<6)&&(1u<<layout.worldZBits)==(strategic.height()<<6),
        "Strategic layer query has mismatched original map dimensions");
    auto blocked=[&](uint32_t x,uint32_t z){if(trace)++trace->minimumMapQueries;return minimum.pixel(x,z)!=0;};
    if(blocked(position.x,position.z))return -1;
    const auto info=strategic.info().pixel(position.x,position.z);
    if(info!=3)return int(info);
    const auto& cell=strategic.cell(position.x,position.z);
    if(!(cell.packed[0]&0x40))return 3;
    if(trace)trace->flooded=true;
    const uint32_t originX=position.x&~63u,originZ=position.z&~63u;
    const uint32_t targetX=cell.packed[6]&63u,targetZ=cell.packed[7]&63u;
    // Retail clears the same static4096-bit scratch buffer for every query.
    // Private scratch preserves its cleared contents without shared mutable state.
    std::array<uint32_t,128> visited{};
    auto seen=[&](uint32_t x,uint32_t z){const auto bit=x+(z<<6);return (visited[bit>>5]>>(bit&31))&1u;};
    std::list<std::pair<uint32_t,uint32_t>> queue;
    auto enqueue=[&](uint32_t x,uint32_t z){
        if(!blocked(originX+x,originZ+z)){queue.emplace_back(x,z);if(trace)++trace->enqueued;}
    };
    enqueue(position.x&63u,position.z&63u); // Original repeats initial min-map query.
    while(!queue.empty()){
        const auto [x,z]=queue.front();
        // Mark on visit, not insertion: duplicate entries are retained. A newly
        // visited front is popped by the next loop, after its neighbors enqueue.
        if(seen(x,z)){queue.pop_front();if(trace)++trace->popped;continue;}
        const auto bit=x+(z<<6);visited[bit>>5]|=1u<<(bit&31);
        if(trace)trace->visited.push_back({originX+x,0,originZ+z});
        if(x==targetX&&z==targetZ)return 3;
        for(const auto [nextX,nextZ]:std::array<std::pair<uint32_t,uint32_t>,4>{{{x-1,z},{x+1,z},{x,z-1},{x,z+1}}})
            if(nextX<64&&nextZ<64&&!seen(nextX,nextZ))enqueue(nextX,nextZ);
    }
    return -1;
}
}
