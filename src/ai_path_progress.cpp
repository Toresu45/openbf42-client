// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_path_progress.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf { namespace {
void validate(const AiPathPhysicalProviders& p,bool position){
    demand(p.sphereLocalOffset&&p.transformation&&p.smallestRadius&&(!position||p.position),"Path progression requires actual Physical sphere and Information transform providers");
}
V3 transformedOffset(const AiPathPhysicalProviders& p){
    const auto local=p.sphereLocalOffset();const auto& world=p.transformation();V3 out;
    for(unsigned i=0;i<3;++i)out[i]=std::fma(world.columns[2][i],local.z,std::fma(world.columns[0][i],local.x,float(world.columns[1][i]*local.y)));
    demand(std::isfinite(out.x)&&std::isfinite(out.y)&&std::isfinite(out.z),"Native path guard: nonfinite sphere offset");return out;
}
float offsetLength(V3 v){return float(std::sqrt(double(std::fma(v.z,v.z,std::fma(v.x,v.x,float(v.y*v.y))))));}
float removal(float radius,float offset){
    demand(std::isfinite(radius),"Native path guard: nonfinite Physical radius");
    const float d=radius-offset;return .99f*(.5f>=d?.5f:d);
}
}
AiBotPath::AiBotPath(InitialFields fields) {
    if(fields==InitialFields::Zeroed){
        target=encodedStart=encodedGoal=previous=completedStrategicPoint=segmentGoal=AiMapPosition{};
        searchBudget=0.;segmentTolerance=0.f;
    }
}
void AiBotPath::pushBack(AiMapPosition p){
    if(phase==AiBotPathPhase::Strategic)strategic.push_back(p);
    else if(phase==AiBotPathPhase::Local)local.push_back(p);
}
void AiBotPath::reset(){originalAiResetPath(*this);}
uint32_t originalAiCheckAgainstPath(const AiBotPath& path,V3 center,float radius){
    if(path.phase==AiBotPathPhase::Failed)return 0;
    demand(!path.local.empty(),"Native path guard: admitted path has no local point");
    demand(std::isfinite(center.x)&&std::isfinite(center.z)&&std::isfinite(radius),"Native path guard: nonfinite point/radius");
    const float x=float(int32_t(path.local.front().x)),z=float(int32_t(path.local.front().z));
    const float dx=center.x-x,dz=center.z-z;
    // PPC fmuls(dz,dz), then fmadds(dx,dx,...) and a STRICT radius test.
    if(!(std::fma(dx,dx,float(dz*dz))>=float(radius*radius)))return 1;
    int offset=path.advanceOffset;
    if(offset==0){if(path.local.size()<=1)return 0;offset=1;}
    demand(offset>=0&&size_t(offset)<path.local.size(),"Native path guard: forward point index outside actual path");
    const auto& next=path.local[size_t(offset)];
    const float nx=float(int32_t(next.x))-x,nz=float(int32_t(next.z))-z;
    return std::fma(dx,nx,float(dz*nz))>=0?2:0;
}
void originalAiStepInPath(AiBotPath& path,bool active){
    if(!path.reached||path.local.size()<=1)return;
    if(!(path.reached&2u)||!active||path.advanceOffset!=0){
        path.previous=path.local.front();path.local.pop_front();
        if(path.advanceOffset){demand(path.advanceOffset>0,"Native path guard: negative path advance offset");--path.advanceOffset;}
    }
    path.reached=0;
}
bool originalAiReachedEndOfPath(const AiBotPath& path){return path.phase==AiBotPathPhase::Ready&&path.local.size()==1&&!(path.flags&1u);}
size_t AiPathProgress::index(int cache){demand(cache>=0&&cache<=4,"Native path guard: invalid original cache");return cache<2?size_t(cache):cache==4?3:2;}
AiPathProgress::AiPathProgress(AiAStarPool& pool,std::unique_ptr<AiPathProgressStorage> owned,AiPathProgressStorage* borrowed)
    :resources_(pool),owned_(std::move(owned)),storage_(borrowed?*borrowed:*owned_),
    paths(storage_.paths),activeCache(storage_.activeCache),resource(storage_.resource),
    previousCache(storage_.previousCache),maximumRemovalDistance(storage_.maximumRemovalDistance){}
AiPathProgress::AiPathProgress(AiAStarPool& pool):AiPathProgress(pool,std::make_unique<AiPathProgressStorage>(),nullptr){}
AiPathProgress::AiPathProgress(AiAStarPool& pool,AiPathProgressStorage& storage):AiPathProgress(pool,nullptr,&storage){}
void AiPathProgress::setActiveCache(int cache){
    index(cache);index(activeCache);
    if(cache!=activeCache&&resource!=-1)resources_.release(resource);
    if(cache==4&&activeCache!=4)previousCache=activeCache;
    activeCache=cache;storage_.activeIndex=index(cache);
}
bool AiPathProgress::update(const AiPathPhysicalProviders& p){
    validate(p,true);index(activeCache);
    const auto offset=transformedOffset(p);const float length=offsetLength(offset);
    const auto pos=p.position();const V3 center={offset.x+pos.x,offset.y+pos.y,offset.z+pos.z};
    maximumRemovalDistance=removal(p.smallestRadius(),length);
    // The original re-reads radius for EACH cache, including failed caches.
    for(auto& path:paths)path.reached=originalAiCheckAgainstPath(path,center,p.smallestRadius());
    const bool reached=active().reached!=0;
    for(size_t n=0;n<paths.size();++n)originalAiStepInPath(paths[n],n==index(activeCache));
    return reached;
}
float originalAiPathRemovalDistance(float& cached,const AiPathPhysicalProviders& p){
    if(cached<=0){validate(p,false);const auto offset=transformedOffset(p);const float length=offsetLength(offset);cached=removal(p.smallestRadius(),length);}
    return cached;
}
float AiPathProgress::removalDistance(const AiPathPhysicalProviders& p){return originalAiPathRemovalDistance(maximumRemovalDistance,p);}
}
