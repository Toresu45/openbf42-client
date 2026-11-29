// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_information_grid.hpp"
#include "binary.hpp"
#include "ai_soldier_vision.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
namespace bf {
bool AiInformationGrid::Bounds::operator==(const Bounds& b)const{return x0==b.x0&&x1==b.x1&&z0==b.z0&&z1==b.z1;}
AiInformationGrid::AiInformationGrid(int w,int h,AiSpawnPosition origin,AiSpawnPosition extent,AiInformationGridProviders p):width_(w),height_(h),origin_(origin),extent_(extent),providers_(std::move(p)){
    demand(w>0&&h>0&&int64_t(w)*h<=1<<24,"Native guard: invalid Information grid dimensions");for(float v:extent)demand(std::isfinite(v)&&v>0,"Native guard: invalid Information grid extent");
    demand(bool(providers_.position)&&bool(providers_.largestRadius),"Missing original Information grid position/radius providers");cells_.resize(size_t(w)*h+1);
}
AiInformationGrid::Bounds AiInformationGrid::bounds(AiSpawnPosition lo,AiSpawnPosition hi)const{
    auto component=[](float p,float origin,float extent,int n){float v=float(n)*(p-origin);v/=extent;demand(std::isfinite(v)&&double(v)>=-2147483648.&&double(v)<2147483648.,"Native guard: invalid original fctiwz grid coordinate");int i=int(v);return std::min(n-1,std::max(0,i));};
    return {component(lo[0],origin_[0],extent_[0],width_),component(hi[0],origin_[0],extent_[0],width_),component(lo[1],origin_[1],extent_[1],height_),component(hi[1],origin_[1],extent_[1],height_)};
}
AiInformationGrid::Bounds AiInformationGrid::bounds(const Record& r)const{return bounds({r.position[0]-r.radius,r.position[1]-r.radius},{r.position[0]+r.radius,r.position[1]+r.radius});}
void AiInformationGrid::insertCells(Record& r){const auto b=bounds(r);for(int z=b.z0;z<=b.z1;++z)for(int x=b.x0;x<=b.x1;++x)cells_[size_t(z)*width_+x].push_front(&r);}
void AiInformationGrid::removeCells(Record& r,const Bounds& b){for(int z=b.z0;z<=b.z1;++z)for(int x=b.x0;x<=b.x1;++x){auto& cell=cells_[size_t(z)*width_+x];auto i=std::find(cell.begin(),cell.end(),&r);demand(i!=cell.end(),"Native guard: Information record missing from original cell");cell.erase(i);}}
void AiInformationGrid::moveRecord(Record& r,void* info){const auto old=bounds(r);const float z=providers_.position(info)[2];const float x=providers_.position(info)[0];r.position={x,z};const auto next=bounds(r);if(!(old==next)){removeCells(r,old);insertCells(r);}}
void AiInformationGrid::addNew(uint32_t handle,void*,const AiSpawnWorldPosition& position,float radius){auto r=std::make_unique<Record>();r->handle=handle;r->position={position[0],position[2]};r->radius=radius;insertCells(*r);records_.emplace(handle,std::move(r));}
void AiInformationGrid::addInfo(uint32_t h){void* info=providers_.handles.lookup(h);if(!info)return;const auto& position=providers_.position(info);const float radius=providers_.largestRadius(info);auto i=records_.find(h);if(i==records_.end())addNew(h,info,position,radius);else if((info=providers_.handles.lookup(h)))moveRecord(*i->second,info);}
void AiInformationGrid::updatePosition(uint32_t h){void* info=providers_.handles.lookup(h);if(!info)return;auto i=records_.find(h);demand(i!=records_.end(),"Native guard: update of unregistered Information");demand(bool(providers_.update),"Missing original Information update provider");providers_.update(info);moveRecord(*i->second,info);}
void AiInformationGrid::addAndUpdatePosition(uint32_t h){auto i=records_.find(h);void* info=providers_.handles.lookup(h);if(!info)return;if(i!=records_.end())moveRecord(*i->second,info);else{const auto& p=providers_.position(info);const float r=providers_.largestRadius(info);addNew(h,info,p,r);}}
void AiInformationGrid::removeInfo(uint32_t h){auto i=records_.find(h);demand(i!=records_.end(),"Native guard: removal of unregistered Information");removeCells(*i->second,bounds(*i->second));records_.erase(i);}
void AiInformationGrid::safeRemoveInfo(uint32_t h){if(records_.find(h)!=records_.end())removeInfo(h);}
void AiInformationGrid::withinCircle(AiSpawnPosition p,float radius,std::vector<uint32_t>& out,const Predicate& include)const{
    const auto b=bounds({p[0]-radius,p[1]-radius},{p[0]+radius,p[1]+radius});std::set<const Record*> visited;
    for(int z=b.z0;z<=b.z1;++z)for(int x=b.x0;x<=b.x1;++x)for(const auto* r:cells_[size_t(z)*width_+x]){
        if(!visited.insert(r).second)continue;void* info=providers_.handles.lookup(r->handle);if(!info||(include&&!include(info)))continue;
        const float dx=p[0]-r->position[0],dz=p[1]-r->position[1],sum=radius+r->radius;if(std::fma(dx,dx,dz*dz)<sum*sum)out.push_back(r->handle);
    }
}
void AiInformationGrid::withinFrustum(const AiGridFrustum& query,std::vector<uint32_t>& out,const Predicate& include)const{
    const auto b=bounds(query.low,query.high);
    std::set<const Record*> visited;
    for(int z=b.z0;z<=b.z1;++z)for(int x=b.x0;x<=b.x1;++x){
        for(const auto* record:cells_[size_t(z)*width_+x]){
            if(!visited.insert(record).second)continue;
            auto* info=providers_.handles.lookup(record->handle);
            if(!info||(include&&!include(info)))continue;
            const auto& p=providers_.position(info);
            if(query.frustum.containsSphere(V3{p[0],p[1],p[2]},record->radius))out.push_back(record->handle);
        }
    }
}
void AiInformationGrid::allInformation(std::vector<uint32_t>& out,const Predicate& include,const Predicate& remove){
    for(auto i=records_.begin();i!=records_.end();){if(include||remove){void* info=providers_.handles.lookup(i->first);if(!info||(remove&&remove(info))){removeCells(*i->second,bounds(*i->second));i=records_.erase(i);continue;}if(include&&!include(info)){++i;continue;}}out.push_back(i->first);++i;}
}
void AiInformationGrid::withinRectangle(AiSpawnPosition lo,AiSpawnPosition hi,std::vector<uint32_t>& out,const Predicate& include)const{
    const auto b=bounds(lo,hi);std::set<const Record*> visited;
    for(int z=b.z0;z<=b.z1;++z)for(int x=b.x0;x<=b.x1;++x)for(const auto* r:cells_[size_t(z)*width_+x]){
        if(!visited.insert(r).second)continue;
        void* info=providers_.handles.lookup(r->handle);if(!info||(include&&!include(info)))continue;
        // PPC bgt/blt reject only ordered separation; touching is included.
        if(r->position[0]-r->radius>hi[0]||r->position[0]+r->radius<lo[0]||
           r->position[1]-r->radius>hi[1]||r->position[1]+r->radius<lo[1])continue;
        out.push_back(r->handle);
    }
}
void originalAiKnownEmptyVehicleQuery(AiInformationGrid& neutral,AiInformationGrid& side,AiSpawnPosition p,float radius,std::vector<uint32_t>& out){neutral.withinCircle(p,radius,out);side.withinCircle(p,radius,out);}
}
