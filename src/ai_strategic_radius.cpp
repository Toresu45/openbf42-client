// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_radius.hpp"
#include "ai_navigation_layer.hpp"
#include "binary.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
bool originalAiStrategicPositionsWithinRadius(const AiStrategicMap& map,
    const AiCellMap& minimum,AiMapPosition center,float radius,std::vector<AiMapPosition>& output){
    const uint32_t width=map.width()<<6,height=map.height()<<6;
    auto inBounds=[&](AiMapPosition p){return p.x<width&&p.z<height;};
    if(!inBounds(center))return false;
    // Outer72e16c ble is !GT, including unordered. This map-level overload
    // represents the same public wrapper's admission, not an inner-only call.
    if(!(radius>0.f))return true;
    const int initialLayer=originalAiStrategicLayer(map,minimum,center);
    if(initialLayer==-1)return true;
    const float radiusSquared=radius*radius;
    // Original stores bits in StrategicCell+0xc and clears the low nibble for
    // every output cell afterwards. A per-call overlay preserves traversal and
    // permits readonly authored maps. The initial root is deliberately unmarked.
    std::vector<uint8_t> visited(size_t(map.width())*map.height());
    for(uint32_t z=0;z<height;z+=64)for(uint32_t x=0;x<width;x+=64)
        demand(!(map.cell(x,z).packed[8]&15u),"Native strategic radius guard: temporary map visitation state is not clean");
    auto visit=[&](AiMapPosition p){auto& bits=visited[size_t(p.z>>6)*map.width()+(p.x>>6)];
        const auto bit=uint8_t(1u<<p.layer);if(bits&bit)return false;bits|=bit;return true;};
    struct Frame{AiMapPosition position;unsigned stage=0,nextLayer=0;};
    std::vector<Frame> stack{{{center.x,uint32_t(initialLayer),center.z}}};
    // Iterative stack preserves the original recursive DFS while avoiding a
    // host stack limit for large authored maps. Stages correspond to retail
    // +Z,+X,-Z,64-X blocks; failures in a taken block skip the rest of that layer.
    while(!stack.empty()){
        auto& f=stack.back();const auto p=f.position;
        if(f.stage==0){
            const auto anchor=map.position(p.x,p.z,p.layer);output.push_back(anchor);
            const uint32_t dx=center.x-anchor.x,dz=center.z-anchor.z;
            // mullw/add followed by signed int->float, including wrap semantics.
            const float distance=float(int32_t(dx*dx+dz*dz));
            if(distance>radiusSquared){stack.pop_back();continue;}
            f.stage=1;
        }
        if(f.nextLayer==4){stack.pop_back();continue;}
        const auto layer=f.nextLayer,bit=1u<<layer;
        const auto& cell=map.cell(p.x,p.z);
        auto nextLayer=[&]{++f.nextLayer;f.stage=1;};
        AiMapPosition child{};bool recurse=false;
        if(f.stage==1){
            f.stage=2;
            if((cell.word>>(p.layer*4))&bit){
                child={p.x,layer,p.z+64};
                if(!inBounds(child)||!visit(child)){nextLayer();continue;}
                recurse=true;
            }
        }else if(f.stage==2){
            f.stage=3;
            if(((cell.word>>16)>>(p.layer*4))&bit){
                child={p.x+64,layer,p.z};
                if(!inBounds(child)||!visit(child)){nextLayer();continue;}
                recurse=true;
            }
        }else if(f.stage==3){
            f.stage=4;child={p.x,layer,p.z-64};
            if(!inBounds(child)){nextLayer();continue;}
            const auto& neighbor=map.cell(child.x,child.z);
            const auto seen=visited[size_t(child.z>>6)*map.width()+(child.x>>6)];
            if(!(neighbor.packed[8]&(bit<<4))||(seen&bit)||!((neighbor.word>>(layer*4))&(1u<<p.layer))){nextLayer();continue;}
            (void)visit(child);recurse=true;
        }else{
            // 0x65609c subfic r26,r2,0x40: retail uses 64-X, NOT X-64.
            child={64u-p.x,layer,p.z};nextLayer();
            if(!inBounds(child))continue;
            const auto& neighbor=map.cell(child.x,child.z);
            const auto seen=visited[size_t(child.z>>6)*map.width()+(child.x>>6)];
            if(!(neighbor.packed[8]&(bit<<4))||(seen&bit)||!(((neighbor.word>>16)>>(layer*4))&(1u<<p.layer)))continue;
            (void)visit(child);recurse=true;
        }
        if(recurse)stack.push_back({child});
    }
    return true;
}
bool originalAiStrategicPositionsWithinRadius(const AiPathfindingSetup& setup,int searchType,
    AiMapPosition center,float radius,std::vector<AiMapPosition>& output){
    demand(searchType>=0&&size_t(searchType)<setup.vehicles().size(),"Native strategic radius guard: search type outside catalog");
    const auto bits=setup.bits();
    if(center.x>=(1u<<bits.x)||center.z>=(1u<<bits.z))return false;
    if(!(radius>0.f))return true;
    const auto vehicle=setup.localVehicle(size_t(searchType));
    demand(vehicle.strategicMap&&vehicle.map,"Native strategic radius guard: actual navigation maps required");
    return originalAiStrategicPositionsWithinRadius(*vehicle.strategicMap,vehicle.map->level(vehicle.minimumLevel),center,radius,output);
}
}
