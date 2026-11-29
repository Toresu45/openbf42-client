// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_potential_obstacles.hpp"
#include "ai_known_information.hpp"
#include "ai_bot_construction.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf { namespace {
template<class F,class... A>auto call(const F& f,A&&... args)->decltype(f(std::forward<A>(args)...)){
    demand(bool(f),"Missing original AI obstacle provider");return f(std::forward<A>(args)...);
}
V3 rotated(const M4& m,V3 p){V3 r{};for(unsigned i=0;i<3;++i)r[i]=std::fma(m.columns[2][i],p.z,std::fma(m.columns[0][i],p.x,m.columns[1][i]*p.y));return r;}
float lengthSquared(V3 p){return std::fma(p.z,p.z,std::fma(p.x,p.x,p.y*p.y));}
}
float originalAiSubSpheres2d(const std::function<GeometryBounds()>& bounds,
    const std::function<V3()>& center,const std::function<float()>& radius,std::vector<std::array<float,2>>& out){
    const auto first=call(bounds),second=call(bounds);
    const float x=first.minimum.x,z=first.minimum.z,dx=second.maximum.x-x,dz=second.maximum.z-z;
    const bool alongZ=dx<dz;const float longSide=alongZ?dz:dx,shortSide=alongZ?dx:dz;
    if(dx!=dz&&shortSide!=0){
        const float ratio=longSide/shortSide;
        demand(std::isfinite(ratio)&&double(ratio)>=INT32_MIN&&double(ratio)<INT32_MAX,"Native guard: obstacle subdivision outside signed range");
        const int32_t count=int32_t(ratio);
        if(count>1){
            const float step=longSide/float(count+1);float current=alongZ?z:x;
            const float other=std::fma(.5f,shortSide,alongZ?x:z);
            for(int32_t i=0;i<count;++i){current+=step;out.push_back(alongZ?std::array<float,2>{other,current}:std::array<float,2>{current,other});}
            return step;
        }
    }
    // Both lfs instructions load the X word. Do not silently repair retail.
    const float secondCoordinate=call(center).x;const float firstCoordinate=call(center).x;
    out.push_back({firstCoordinate,secondCoordinate});return call(radius);
}
AiPotentialObstacles::AiPotentialObstacles(AiPathProgress& progress,AiPathPlanner& planner,AiPotentialObstacleProviders providers)
    :paths_(progress.paths),restrictions_(planner.restrictions),obstaclesChanged_(planner.obstaclesChanged),
     providers_(std::move(providers)){}
AiPotentialObstacles::AiPotentialObstacles(AiBotMainOwner& bot,AiPotentialObstacleProviders providers)
    :bot_(&bot),paths_(bot.paths),restrictions_(bot.restrictions),obstaclesChanged_(bot.obstaclesChanged),
     providers_(std::move(providers)){}
std::map<uint32_t,AiPotentialObstacle>& AiPotentialObstacles::mutableRecords(){return bot_?bot_->potentialObstacles:ownedRecords_;}
const std::map<uint32_t,AiPotentialObstacle>& AiPotentialObstacles::records()const{return bot_?bot_->potentialObstacles:ownedRecords_;}
uint32_t AiPotentialObstacles::currentHandle()const{return bot_?bot_->currentEquipment:equipment;}
uint32_t AiPotentialObstacles::trackedHandle()const{return bot_?bot_->plan.changedTarget:trackedObstacle;}
const M4& AiObstacleInformation::transformation()const{return information?information->transformation():known->transformation();}
std::array<float,3> AiObstacleInformation::position()const{return information?information->position():known->position();}
uint32_t AiObstacleInformation::types()const{return information?information->types:known->types();}
V3 AiObstacleInformation::facing()const{return information?information->transformation().columns[2].xyz:known->facing();}
uint32_t AiPotentialObstacles::spawnerHandle(const AiObstacleInformation& o)const{
    const int side=call(providers_.side);if(o.spawnerInformation)return o.spawnerInformation(side);
    const auto* spawner=call(o.spawner);return spawner?call(spawner->sideInformation,side):UINT32_MAX;
}
const AiObstacleInformation* AiPotentialObstacles::resolve(uint32_t h)const{
    const auto* value=call(providers_.resolve,h);
    demand(!value||((bool(value->information)!=bool(value->known))&&value->handle()==h),"AI obstacle provider returned a different generation");return value;
}
uint32_t AiPotentialObstacles::primaryTarget()const{
    auto h=trackedHandle();const auto* target=resolve(h);
    if(target&&!call(target->isPrimary)){
        const int side=call(providers_.side);
        h=call(target->primaryObject)?call(call(target->primaryObject)->sideInformation,side):UINT32_MAX;
    }return h;
}
void AiPotentialObstacles::changed(){
    obstaclesChanged_=true;for(unsigned i=0;i<3;++i)paths_[i].flags|=4u;
}
bool AiPotentialObstacles::add(uint32_t handle){
    const uint32_t target=primaryTarget();const auto* obstacle=resolve(handle);if(!obstacle)return false;
    if(call(obstacle->spawnerHolding)){
        const auto holder=spawnerHandle(*obstacle);
        if(holder==currentHandle())return false;
    }
    if(!obstacle->physical)return false;
    if(call(obstacle->isPrimary)){if(target==handle)return false;}
    else{
        const int side=call(providers_.side);
        const auto h=call(obstacle->primaryObject)?call(call(obstacle->primaryObject)->sideInformation,side):UINT32_MAX;
        if(target==h)return false;
    }
    auto* object=call(obstacle->object);if(!object)return false;auto* root=&object->root();
    const auto* current=resolve(currentHandle());if(!current||!current->physical)return false;
    auto* own=call(current->object);if(!own||own==root)return false;
    // A newly observed enemy can precede its first throttled Known matrix.
    // Retry on a later acquisition instead of building circles from unwritten bytes.
    if((obstacle->known&&!obstacle->known->hasTransformation())||
       (current->known&&!current->known->hasTransformation()))return false;
    // Original does these otherwise-unused calls even for a duplicate handle.
    (void)call(current->physical->sphereLocalOffset);(void)current->transformation();(void)current->position();
    const float ownRadius=call(current->physical->smallestRadius);
    auto [entry,inserted]=mutableRecords().try_emplace(handle);if(!inserted)return true;
    auto& record=entry->second;record.time=float(call(providers_.time));record.radius=call(obstacle->physical->smallestRadius);
    const auto offset=call(obstacle->physical->sphereLocalOffset);const auto& matrix=obstacle->transformation();
    record.position=rotated(matrix,offset)+matrix.columns[3].xyz;
    changed();const auto circles=call(obstacle->physical->subSpheres);record.pointRadius=circles.radius;
    for(auto point:circles.points){
        const auto& transform=obstacle->transformation();
        const auto world=rotated(transform,V3{point[0],0,point[1]})+transform.columns[3].xyz;
        record.points.push_back({world.x,world.z});restrictions_.push_back({world.x,world.z,ownRadius+record.pointRadius});
    }return true;
}
void AiPotentialObstacles::update(){
    auto& entries=mutableRecords();
    if(entries.empty()){restrictions_.clear();return;}
    const auto* current=resolve(currentHandle());if(!current||!current->physical||!current->mobile)return;
    uint32_t held=UINT32_MAX;
    if(call(current->spawnerHolding))held=spawnerHandle(*current);
    if(providers_.goal)call(providers_.goal->setInvalid,false);
    const auto target=primaryTarget();
    const auto offset=call(current->physical->sphereLocalOffset);const auto rotatedOffset=rotated(current->transformation(),offset);
    const auto position=current->position();const V3 center=rotatedOffset+V3{position[0],position[1],position[2]};
    const float ownRadius=call(current->physical->smallestRadius),ageLimit=call(providers_.maximumAge);
    const float speedLimit=1.2000000476837158f*call(providers_.maximumSpeed);
    size_t written=0;
    for(auto i=entries.begin();i!=entries.end();){
        const auto handle=i->first;auto& record=i->second;const auto* obstacle=resolve(handle);float speed=0;
        if(obstacle&&obstacle->mobile)speed=float(std::sqrt(double(lengthSquared(call(obstacle->mobile->speed)))));
        // fsubs rounds the double timer minus retained float timestamp once.
        const float age=float(call(providers_.time)-double(record.time));
        bool keep=handle!=UINT32_MAX&&handle==held;
        if(!keep&&obstacle&&handle!=target&&!(speed>speedLimit)){
            keep=true;
            if(!(age<=ageLimit)){
                const float distance=lengthSquared(record.position-center);
                const float range=std::fma(5.f,call(current->mobile->maximumSpeed),ownRadius);
                if(!(distance<=range*range))keep=false;
            }
        }
        if(!keep){if(handle==trackedHandle())changed();i=entries.erase(i);continue;}
        for(auto point:record.points){
            const AiLocalRestriction restriction{point[0],point[1],record.pointRadius+ownRadius};
            if(written==restrictions_.size())restrictions_.push_back(restriction);else restrictions_[written]=restriction;
            if(!(current->types()&0x10)&&providers_.goal&&!call(providers_.goal->invalid)){
                V3 goal{};if(!call(providers_.goal->position,goal))call(providers_.goal->setInvalid,true);
                else{const float radius=restriction.radius-call(providers_.goal->radius);
                    if(radius>=0){const float dx=goal.x-point[0],dz=goal.z-point[1];
                        if(std::fma(dx,dx,dz*dz)<radius*radius)call(providers_.goal->setInvalid,true);
                    }
                }
            }++written;
        }++i;
    }restrictions_.resize(written);
}
void AiPotentialObstacles::appendHandles(std::vector<uint32_t>& out)const{for(const auto& item:records())out.push_back(item.first);}
}
