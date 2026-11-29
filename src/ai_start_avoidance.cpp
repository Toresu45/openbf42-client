// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_start_avoidance.hpp"
#include "ai_navigation_layer.hpp"
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Missing original start-avoidance provider");return f(std::forward<A>(a)...);
}
V3 position(const AiLiveInformation& info){const auto p=info.position();return {p[0],p[1],p[2]};}
float dot(AiMapPoint a,AiMapPoint b){return std::fma(a[0],b[0],float(a[1]*b[1]));}
AiMapPoint sub(AiMapPoint a,AiMapPoint b){return {a[0]-b[0],a[1]-b[1]};}
AiMapPoint mul(AiMapPoint a,float b){return {a[0]*b,a[1]*b};}
AiMapPoint add(AiMapPoint a,AiMapPoint b){return {a[0]+b[0],a[1]+b[1]};}
float length(AiMapPoint p){return float(std::sqrt(double(dot(p,p))));}
V3 rotated(const M4& m,V3 p){V3 r{};for(unsigned i=0;i<3;++i)r[i]=std::fma(m.columns[2][i],p.z,std::fma(m.columns[0][i],p.x,float(m.columns[1][i]*p.y)));return r;}
uint32_t word(float v){demand(std::isfinite(v)&&double(v)>=double(INT32_MIN)&&double(v)<2147483648.,"Native start-avoidance guard: invalid MapPos conversion");return uint32_t(int32_t(v));}
}
std::optional<AiMapPosition> originalAiNearStrategicPosition(const AiPathfindingSetup& setup,int type,
    AiMapPosition input,const std::function<float()>& uniform,AiNearStrategicTrace* trace){
    if(trace)*trace={};
    if(type==-1)return input; // original isValidPosition MapPos sentinel
    demand(type>=0,"Native near-strategic guard: invalid search type");
    const auto vehicle=setup.localVehicle(size_t(type));const auto& map=*vehicle.strategicMap;
    const auto& minimum=vehicle.map->level(vehicle.minimumLevel);
    const uint32_t width=1u<<setup.bits().x,height=1u<<setup.bits().z;
    if(input.x<width&&input.z<height&&minimum.pixel(input.x,input.z)==0)return input;
    if(input.x>=width||input.z>=height){
        if(int32_t(input.x)<0)input.x=0;else if(input.x>width)input.x=width-1;
        if(int32_t(input.z)<0)input.z=0;else if(input.z>height)input.z=height-1;
    }
    // Retail's strict >size clamp leaves ==size out of bounds. Do not repair
    // that edge by silently clamping it; reject before its invalid memory read.
    demand(input.x<width&&input.z<height,"Native near-strategic guard: original exact-size coordinate is out of bounds");
    auto nearest=[&](AiMapPosition cell)->AiMapPosition{
        uint32_t best=UINT32_MAX;AiMapPosition result{};const auto count=map.positionCount(cell.x,cell.z);
        demand(count>0,"Native near-strategic guard: candidate has no anchors");
        for(unsigned layer=0;layer<count;++layer){const auto p=map.position(cell.x,cell.z,layer);
            const uint32_t distance=uint32_t(std::abs(int32_t(p.x)-int32_t(input.x)))+uint32_t(std::abs(int32_t(p.z)-int32_t(input.z)));
            if(distance<best){best=distance;result=p;}}
        return result;
    };
    if(map.positionCount(input.x,input.z)){
        const int layer=originalAiStrategicLayer(map,minimum,input);
        if(layer!=-1)return map.position(input.x,input.z,unsigned(layer));
        return nearest(input);
    }
    int32_t left=int32_t(input.x&~63u),right=left,top=int32_t(input.z&~63u),bottom=top;unsigned mask=0;
    std::vector<AiMapPosition> candidates;
    auto append=[&](int32_t x,int32_t z){if(map.positionCount(uint32_t(x),uint32_t(z)))candidates.push_back({uint32_t(x),0,uint32_t(z)});};
    while(candidates.empty()){
        if(left-64<0)mask|=1;else left-=64;
        if(top-64<0)mask|=2;else top-=64;
        if(right+64>=int32_t(width))mask|=4;else right+=64;
        if(bottom+64>=int32_t(height))mask|=8;else bottom+=64;
        if(trace){++trace->rings;trace->boundaryMask=mask;}
        if(mask==15)break;
        for(int32_t z=top;z<=bottom;z+=64){append(left,z);append(right,z);}
        for(int32_t x=left+64;x<=right-64;x+=64){append(x,top);append(x,bottom);}
    }
    if(trace)trace->candidates=candidates;if(candidates.empty())return {};
    const float draw=call(uniform);demand(std::isfinite(draw)&&draw>=0&&draw<=1,"Native near-strategic guard: shared uniform outside original range");
    const float scaled=draw*float(candidates.size());uint32_t selected=uint32_t(scaled);
    if(selected>=candidates.size())selected=uint32_t(candidates.size()-1);
    return nearest(candidates[selected]);
}
AiStartAvoidance::AiStartAvoidance(const AiPathfindingSetup& setup,const std::map<uint32_t,AiPotentialObstacle>& obstacles,AiStartAvoidanceProviders p)
    :setup_(setup),obstacles_(obstacles),providers_(std::move(p)){}
int AiStartAvoidance::searchType()const{return call(providers_.searchType);}
bool AiStartAvoidance::valid(AiMapPoint p)const{return setup_.isValidPosition(searchType(),p);}
bool AiStartAvoidance::trace(AiMapPoint a,AiMapPoint b)const{
    const int type=searchType();demand(type>=0,"Native start-avoidance guard: trace requires an admitted map");
    const auto vehicle=setup_.localVehicle(size_t(type));return originalAiMapTrace(vehicle.map->level(vehicle.minimumLevel),a,b);
}
bool AiStartAvoidance::traceValid(AiMapPoint a,AiMapPoint b,AiMapPoint& out)const{
    const int type=searchType();demand(type>=0,"Native start-avoidance guard: inverted trace requires an admitted map");
    const auto vehicle=setup_.localVehicle(size_t(type));return originalAiMapTraceValidPoint(vehicle.map->level(vehicle.minimumLevel),a,b,out);
}
bool AiStartAvoidance::resolve(std::vector<V3>& out)const{
    out.clear();const auto* current=call(providers_.information);demand(current,"Native start-avoidance guard: current Information expired");
    out.push_back(position(*current));if(!(current->types&0x400000u)||obstacles_.empty())return true;
    return specialized(*current,out);
}
bool AiStartAvoidance::specialized(const AiLiveInformation& current,std::vector<V3>& out)const{
    // Information+4 is the authored type word. Plugin/Real flags live at+10.
    const auto offset=call(providers_.physical.sphereLocalOffset);
    const auto rotatedOffset=rotated(current.transformation(),offset);
    const auto center=position(current)+rotatedOffset;
    const auto currentPosition=position(current);const AiMapPoint origin{currentPosition.x,currentPosition.z};
    const float ownRadius=call(providers_.physical.smallestRadius);
    const bool originValid=valid(origin);
    auto selected=obstacles_.end();float nearest=std::numeric_limits<float>::max();
    for(auto i=obstacles_.begin();i!=obstacles_.end();++i){
        const auto* information=call(providers_.resolve,i->first);
        demand(!information||information->handle()==i->first,"Start-avoidance resolved another Information generation");
        if(!information||(information->types()&0x400000u))continue;
        const auto delta=center-i->second.position;const float distance=std::fma(delta.z,delta.z,std::fma(delta.x,delta.x,float(delta.y*delta.y)));
        const float radius=i->second.radius+ownRadius;
        if(distance<float(radius*radius)&&distance<nearest){selected=i;nearest=distance;}
    }
    if(selected==obstacles_.end())return true;
    const auto* obstacle=call(providers_.resolve,selected->first);demand(obstacle&&obstacle->handle()==selected->first,"Native start-avoidance guard: selected Information expired");
    (void)obstacle->position(); // original live query discarded before snapshot reads
    const AiMapPoint stored{selected->second.position.x,selected->second.position.z};
    const float radius=1.f+(selected->second.radius+ownRadius);
    const auto facing3=call(providers_.facing,*obstacle);AiMapPoint facing{facing3.x,facing3.z};
    const float facingLength=length(facing);if(facingLength<1e-5f)return false;
    facing=mul(facing,1.f/facingLength);
    const AiMapPoint centerXZ{center.x,center.z},offsetXZ{rotatedOffset.x,rotatedOffset.z};
    auto projected=[&](AiMapPoint direction){const auto boundary=add(stored,mul(direction,radius));const float distance=dot(direction,sub(boundary,centerXZ));return add(centerXZ,mul(direction,distance));};
    const bool naval=(obstacle->types()&0x40u)!=0;AiMapPoint destination;
    if(naval)destination=projected(facing);
    else{
        const auto& transform=obstacle->transformation();AiMapPoint lateral{transform.columns[0].x,transform.columns[0].z};
        const float lateralLength=length(lateral);if(lateralLength<1e-5f)return false;
        lateral=mul(lateral,1.f/lateralLength);if(dot(lateral,sub(centerXZ,stored))<0)lateral=mul(lateral,-1.f);
        destination=projected(lateral);
    }
    AiMapPoint candidate=sub(destination,offsetXZ);bool candidateValid;
    if(originValid&&!naval){
        if(!trace(origin,candidate)){
            destination=projected(facing);candidate=sub(destination,offsetXZ);
            if(!trace(origin,candidate))return false;
        }
        candidateValid=true;
    }else candidateValid=valid(candidate);
    out.push_back(V3{candidate[0],0,candidate[1]});if(candidateValid)return true;
    // The near-strategic input is the SPHERE-center destination, not candidate.
    const AiMapPosition nearInput{word(destination[0]),0,word(destination[1])};
    const int nearType=searchType();const auto near=call(providers_.nearStrategicPosition,nearType,nearInput);
    demand(near.has_value(),"Native start-avoidance guard: original near-strategic call produced no initialized output");
    const AiMapPoint anchor{float(int32_t(near->x)),float(int32_t(near->z))};
    const auto fromAnchor=sub(stored,anchor);
    // Retail compares squared distance to the UNSQUARED expanded radius.
    if(dot(fromAnchor,fromAnchor)<radius)return false;
    auto towardObstacle=sub(stored,destination),towardAnchor=sub(anchor,destination);
    if(dot(towardObstacle,towardAnchor)>=0){
        AiMapPoint tangent{towardObstacle[1],-towardObstacle[0]};
        if(dot(tangent,towardAnchor)<0)tangent=mul(tangent,-1.f);
        const float inverse=1.f/length(tangent);demand(std::isfinite(inverse),"Native start-avoidance guard: degenerate tangent");
        tangent=mul(tangent,inverse);auto bend=add(destination,mul(tangent,radius));candidate=sub(bend,offsetXZ);
        out.push_back(V3{candidate[0],0,candidate[1]});if(valid(candidate))return true;
        const float magnitude=dot(towardAnchor,towardAnchor);towardObstacle=mul(towardObstacle,inverse);
        if(!(float(std::fabs(double(float(magnitude-1.f))))<0x1p-23f)){
            if(float(std::fabs(double(magnitude)))<0x1p-46f)towardAnchor={0,0};
            else towardAnchor=mul(towardAnchor,1.f/float(std::sqrt(double(magnitude))));
        }
        if(dot(towardObstacle,towardAnchor)>0.86602f){
            bend=add(bend,mul(mul(towardObstacle,2.f),radius));candidate=sub(bend,offsetXZ);
            out.push_back(V3{candidate[0],0,candidate[1]});
        }
    }
    demand(!out.empty(),"Native start-avoidance guard: missing partially appended start");
    AiMapPoint firstValid{0,0};const auto last=out.back();
    if(!traceValid({last.x,last.z},anchor,firstValid))return false;
    out.push_back(V3{firstValid[0],0,firstValid[1]});return true;
}
}
