// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_physical_runtime.hpp"
#include "ai_mobile_runtime.hpp"
#include "soldier_preview.hpp"
#include "soldier_template_geometry.hpp"
#include "collision_geometry.hpp"
#include "vehicle_damage.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiPhysicalTemplateState::AiPhysicalTemplateState(std::shared_ptr<const AiTemplatePlugin> p):declaration(std::move(p)){
    demand(declaration&&declaration->type=="Physical"&&declaration->slot==1&&!declaration->retired,"Missing original Physical plugin declaration");
}
AiPhysicalGeometry originalAiSoldierPhysicalGeometry(){
    const auto& geometry=originalSoldierTemplateGeometry();
    return {geometry.bounds,geometry.radius};
}
struct AiSoldierPhysical::Impl {
    SoldierPreview* actor;
    std::shared_ptr<AiPhysicalTemplateState> physical;
    std::optional<float> initialHealth;
    struct Information {AiLiveInformationWorld* world;const AiLiveInformation* info;std::function<double()> time;float modifier=0;};
    std::map<uint32_t,Information> records;
    Impl(SoldierPreview& s,std::shared_ptr<AiPhysicalTemplateState> p):actor(&s),physical(std::move(p)){}
    ObjectNode& object()const{return actor->state().object;}
    void validate()const{
        demand(physical&&physical->declaration&&physical->declaration->type=="Physical"&&!physical->declaration->retired,"Physical plugin declaration lost");
        demand(actor->healthEnabled()&&actor->obstacleArmor(),"Soldier Physical requires actual Armor");
        // BFEnvironment::getFirstGeometry accepts a direct root geometry before
        // traversing children. SoldierPreview's configured root is the actual
        // SkeletonCollisionMesh, whose template bounds ignore instance offset.
        demand(object().templateClass==0x9493&&object().geometry&&object().geometry->vertices&&object().geometry->radius,
            "Soldier Physical requires actual configured SkeletonCollisionMesh");
    }
    float usableHealth()const{validate();const auto& armor=*actor->obstacleArmor();return armor.hitpoints-armor.parameters.criticalDamage;}
    void initialize(){
        validate();initialHealth=physical->maximumHealth;
        if(!physical->initialized){
            physical->maximumHealth=usableHealth();physical->mass=actor->collisionMass();
            const auto geometry=originalAiSoldierPhysicalGeometry();const auto size=geometry.bounds.maximum-geometry.bounds.minimum;
            const float xy=size.x*size.y;physical->volume=size.z*xy;
            physical->radius=object().geometry->radius();
            demand(physical->radius==geometry.radius,"Native guard: unexpected Soldier geometry radius provider");
            physical->initialized=true;
        }
    }
    Information& resolve(uint32_t h){auto i=records.find(h);demand(i!=records.end(),"Physical Information is absent");
        demand(i->second.world->lookup(h)==i->second.info&&i->second.info->object==&object(),"Physical Information lost actual actor generation");return i->second;}
    float health(uint32_t h){resolve(h);return usableHealth()/physical->maximumHealth;}
    void update(uint32_t h){auto& value=resolve(h);const float fraction=health(h);
        // IPIPhysicalReal::setTime0x66b00c ignores the passed time value. The
        // double .5 fmadd is rounded to float after original SCurve evaluation.
        value.modifier=.5f;const float curve=originalAiSCurve(fraction);
        value.modifier=float(std::fma(.5,double(curve),double(value.modifier)));
    }
};
AiSoldierPhysical::AiSoldierPhysical(SoldierPreview& actor,std::shared_ptr<AiPhysicalTemplateState> physical):impl(std::make_shared<Impl>(actor,std::move(physical))){impl->validate();}
AiLiveObjectPlugin AiSoldierPhysical::livePlugin(AiLiveInformationWorld& world,std::function<double()> time){
    demand(bool(time),"Physical Information requires original AI timer");AiLiveObjectPlugin result;auto source=impl;
    result.initialize=[source]{source->initialize();};
    // Physical inherits the actual empty AIObjectPlugIn positionChanged body
    // (vtable word0x942a14 ->0x8dbb48), not a fabricated missing consumer.
    result.positionChanged=[]{};
    result.createInformation=[source,&world,time=std::move(time)](uint32_t h)->std::optional<AiLiveInformationPlugin>{
        demand(source->initialHealth.has_value()&&source->physical->initialized,"Physical factory preceded object initialization");
        const auto* info=world.lookup(h);demand(info&&info->object==&source->object(),"Physical factory received another actor's Information");
        demand(!source->records.count(h),"Duplicate Physical Information generation");source->records.emplace(h,Impl::Information{&world,info,time,0});
        // Object/template Physical is slot1, but Information Physical is type0.
        AiLiveInformationPlugin plugin;plugin.slot=0;plugin.update=[source,h](float){source->update(h);};
        plugin.destroy=[source,h]{demand(source->records.erase(h)==1,"Physical Information destroyed twice");};return plugin;
    };return result;
}
bool AiSoldierPhysical::initialized()const{return impl->initialHealth.has_value();}
std::optional<float> AiSoldierPhysical::healthAtObjectInit()const{return impl->initialHealth;}
size_t AiSoldierPhysical::informationCount()const{return impl->records.size();}
bool AiSoldierPhysical::hasInformation(uint32_t h)const{auto i=impl->records.find(h);return i!=impl->records.end()&&i->second.world->lookup(h)==i->second.info;}
bool AiSoldierPhysical::hasInformation(const AiLiveInformation& value)const{auto i=impl->records.find(value.handle);return i!=impl->records.end()&&i->second.info==&value&&i->second.world->lookup(value.handle)==&value;}
bool AiSoldierPhysical::hasPhysicsEnabled(uint32_t h)const{
    impl->resolve(h);return !impl->actor->state().sleeping();
}
bool AiSoldierPhysical::enablePhysics(uint32_t h,int side){
    const auto& record=impl->resolve(h);const auto* owner=record.world->attached(impl->object());
    demand(owner,"Physical lost its actual AI object owner");
    if(owner->side!=side)return false;
    impl->actor->setPhysicsAwake();return true;
}
bool AiSoldierPhysical::disablePhysics(uint32_t h,int side){
    const auto& record=impl->resolve(h);const auto* owner=record.world->attached(impl->object());
    demand(owner,"Physical lost its actual AI object owner");
    if(owner->side!=side)return false;
    impl->actor->setPhysicsSleepiness(-1);return true;
}
float AiSoldierPhysical::health(uint32_t h)const{return impl->health(h);}
bool AiSoldierPhysical::touchingLand(uint32_t h,const AiSoldierMobile& mobile,V3& point)const{
    const auto& record=impl->resolve(h);demand(mobile.hasInformation(*record.info),"Touching-land Mobile belongs to another actor generation");
    if(!impl->actor->state().sleeping())return impl->actor->responseIntersectsTerrain(point);
    return !mobile.currentPositionValid(h);
}
float AiSoldierPhysical::maximumHealth(uint32_t h)const{impl->resolve(h);return impl->physical->maximumHealth;}
int AiSoldierPhysical::strengthType(uint32_t h)const{impl->resolve(h);return impl->physical->declaration->strengthType;}
float AiSoldierPhysical::mass(uint32_t h)const{impl->resolve(h);return impl->physical->mass;}
float AiSoldierPhysical::volume(uint32_t h)const{impl->resolve(h);return impl->physical->volume;}
float AiSoldierPhysical::radius(uint32_t h)const{impl->resolve(h);return impl->physical->radius;}
V3 AiSoldierPhysical::sphereLocalOffset(uint32_t h)const{const auto bounds=localBounds(h);return (bounds.minimum+bounds.maximum)*.5f;}
float AiSoldierPhysical::smallestRadius(uint32_t h)const{
    const auto bounds=localBounds(h);const V3 center=(bounds.minimum+bounds.maximum)*.5f;float square=0;
    // LocalBoundingBox::calcRadius0x834f14..83523c: center rounded to single,
    // visit eight corners in z/y/x bit order, subtract center in single, then
    // y*y + fused x*x + fused z*z. Despite its name this encloses the box.
    for(unsigned corner=0;corner<8;++corner){const V3 p={
        (corner&4)?bounds.maximum.x:bounds.minimum.x,
        (corner&2)?bounds.maximum.y:bounds.minimum.y,
        (corner&1)?bounds.maximum.z:bounds.minimum.z};
        const V3 delta=p-center;const float next=std::fma(delta.z,delta.z,std::fma(delta.x,delta.x,delta.y*delta.y));
        if(next>square)square=next;
    }return float(std::sqrt(double(square)));
}
float AiSoldierPhysical::modifier(uint32_t h){auto& information=impl->resolve(h);(void)information.time();impl->update(h);return information.modifier;}
GeometryBounds AiSoldierPhysical::localBounds(uint32_t h)const{impl->resolve(h);impl->validate();return originalAiSoldierPhysicalGeometry().bounds;}
}
