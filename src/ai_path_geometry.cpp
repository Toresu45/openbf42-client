// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_path_geometry.hpp"
#include "ai_navigation_layer.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
bool originalAiSameStrategicArea(const AiStrategicMap& map,AiMapPosition a,AiMapPosition b) {
    const auto& first=map.cell(a.x,a.z);
    if(&first!=&map.cell(b.x,b.z))return false;
    // 0x72be18 slw uses the low6 bits, returns zero for shifts32..63;
    // 0x72be1c shifts left4 in uint32. Preserve even unusual encoded layers.
    const auto shift=a.layer&63u;
    const uint32_t mask=shift<32?((uint32_t(1)<<shift)<<4):0;
    return (first.packed[8]&mask)!=0&&a.layer==b.layer;
}
AiMapPosition originalAiStrategicPosition(const AiStrategicMap& map,AiMapPosition encoded) {
    return map.position(encoded.x,encoded.z,encoded.layer);
}
bool originalAiEncodeMapPosition(const AiStrategicMap& map,const AiCellMap& minimum,
                                AiMapPosition input,AiMapPosition& output) {
    const auto layer=originalAiStrategicLayer(map,minimum,input);
    if(layer==-1)return false;
    output={input.x,uint32_t(layer),input.z};return true;
}
namespace {
int coordinate(float value) {
    // Native guard, not an original terrain/map rule. This also bounds the
    // original signed doubled-error arithmetic before entering its loop.
    demand(std::isfinite(value)&&std::abs(value)<=67108864.f,
           "Native AI guard: map trace coordinate outside safe integer range");
    return int(value); // original fctiwz, including (-1,0) ->0
}
bool valid(const AiCellMap& map,AiMapPoint p,AiMapLineTrace* trace) {
    const auto x=uint32_t(coordinate(p[0])),z=uint32_t(coordinate(p[1]));
    if(trace)trace->queried.push_back(p);
    const auto& layout=map.layout();
    demand(layout.worldXBits<31&&layout.worldZBits<31,"Native AI guard: invalid trace world dimensions");
    if(x>=(1u<<layout.worldXBits)||z>=(1u<<layout.worldZBits))return false;
    return map.pixel(x,z)==0;
}
// Bresenham<MapTracing>::modifiedLine0x8e896c. This is the retail modified
// traversal, including both corner-adjacent samples on exact ties, their order,
// a repeated integer start query and immediate predicate short-circuiting.
template<class Visit> void line(AiMapPoint start,AiMapPoint goal,const Visit& visit) {
    int x=coordinate(start[0]),z=coordinate(start[1]);
    int dx=coordinate(goal[0])-x,dz=coordinate(goal[1])-z;
    if(!visit(x,z))return;
    const int sx=dx<0?-1:1,sz=dz<0?-1:1;dx=std::abs(dx);dz=std::abs(dz);
    const int twiceX=dx*2,twiceZ=dz*2;
    if(twiceZ<twiceX) {
        int error=dx,previous=dx;
        for(int n=0;n<dx;++n) {
            error+=twiceZ;x+=sx;
            if(error>twiceX) {
                error-=twiceX;z+=sz;
                const auto sum=error+previous;
                if(sum<twiceX){if(!visit(x,z-sz))return;}
                else if(sum>twiceX){if(!visit(x-sx,z))return;}
                else{if(!visit(x,z-sz)||!visit(x-sx,z))return;}
            }
            if(!visit(x,z))return;
            previous=error;
        }
    } else {
        int error=dz,previous=dz;
        for(int n=0;n<dz;++n) {
            error+=twiceX;z+=sz;
            if(error>twiceZ) {
                error-=twiceZ;x+=sx;
                const auto sum=error+previous;
                if(sum<twiceZ){if(!visit(x-sx,z))return;}
                else if(sum>twiceZ){if(!visit(x,z-sz))return;}
                else{if(!visit(x-sx,z)||!visit(x,z-sz))return;}
            }
            if(!visit(x,z))return;
            previous=error;
        }
    }
}
}
bool originalAiMapTrace(const AiCellMap& map,AiMapPoint start,AiMapPoint goal,
                       AiMapPoint* output,AiMapLineTrace* trace) {
    if(trace)trace->queried.clear();
    if(!valid(map,start,trace)){if(output)*output=start;return false;}
    bool pass=false;AiMapPoint last{};
    line(start,goal,[&](int x,int z){const AiMapPoint p{float(x),float(z)};
        pass=valid(map,p,trace);if(pass)last=p;return pass;});
    if(output)*output=last;
    return pass;
}
bool originalAiMapTraceValidPoint(const AiCellMap& map,AiMapPoint start,AiMapPoint goal,
                                 AiMapPoint& output,AiMapLineTrace* trace) {
    if(trace)trace->queried.clear();
    if(valid(map,start,trace)){output=start;return true;}
    bool pass=false;AiMapPoint first{};
    line(start,goal,[&](int x,int z){const AiMapPoint p{float(x),float(z)};
        pass=valid(map,p,trace);if(pass)first=p;return !pass;});
    if(pass)output=first;
    return pass;
}
}
