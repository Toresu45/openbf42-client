// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_mobile_runtime.hpp"
#include "soldier_preview.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
struct AiObjectMobile::Impl {
    ObjectNode& owner;const uint32_t templateClass;
    const simd::float3& linear;const simd::float3& angular;
    std::function<ObjectNode*()> findEngine;ObjectNode* engine=nullptr;
    std::shared_ptr<const AiTemplatePlugin> declaration;const AiPathfindingSetup* navigation;
    AiMobilePortalServices portals;AiMobilePortalCallback portalCallback;
    bool initialized=false,released=false,valid=false;simd::float3 lastValid{};
    std::optional<uint32_t> portal;
    struct Information {AiLiveInformationWorld* world;const AiLiveInformation* info;std::function<double()> time;};
    std::map<uint32_t,Information> records;
    Impl(ObjectNode& o,const simd::float3& v,const simd::float3& w,std::function<ObjectNode*()> find,
        std::shared_ptr<const AiTemplatePlugin> p,const AiPathfindingSetup& n):owner(o),templateClass(o.templateClass),
        linear(v),angular(w),findEngine(std::move(find)),declaration(std::move(p)),navigation(&n){}
    ObjectNode& object()const{return owner;}
    const AiMobileProperty& properties()const{
        demand(declaration&&declaration->type=="Mobile"&&declaration->slot==2&&!declaration->retired&&declaration->mobile,
            "Missing original Mobile declaration");return *declaration->mobile;
    }
    void validate()const{(void)properties();demand(!released&&object().templateClass==templateClass,"Mobile lost its original object generation");}
    simd::float3 position()const{return object().worldTransform().columns[3].xyz;}
    void initialize(){
        validate();demand(!initialized,"Mobile object initialized twice");
        demand(portals.hasComponent&&portals.subscribe&&portals.unsubscribe,"Mobile requires real PortalPassing/PortalManager providers");
        if(portals.hasComponent(object())){portals.subscribe(0,object(),portalCallback);portals.subscribe(1,object(),portalCallback);}
        // The retained vector references belong to this object's PhysicsNode.
        // The initialization-time component query has no stored result.
        const int type=properties().vehicleNumber;
        if(navigation->isVehicleUsed(type)){lastValid=position();valid=navigation->isValidPosition(type,{lastValid.x,lastValid.z});}
        demand(bool(findEngine),"Mobile requires the actual engine search");
        engine=findEngine();initialized=true;
    }
    void positionChanged(){
        validate();demand(initialized,"Mobile notification preceded initialization");
        const float z=position().z,x=position().x;
        if(navigation->isValidPosition(properties().vehicleNumber,{x,z})){lastValid=position();valid=true;}
    }
    Information& resolve(uint32_t h){validate();auto i=records.find(h);demand(i!=records.end(),"Mobile Information is absent");
        demand(i->second.world->lookup(h)==i->second.info&&i->second.info->object==&object(),"Mobile Information lost actual actor generation");return i->second;}
    const simd::float3& velocity(bool angular=false)const{
        // PhysicsNode369c0/36a30 returns the global zero vector for children.
        // It does not return carrier speed or transform local speed to world.
        static const simd::float3 zero{};if(object().parent)return zero;
        return angular?this->angular:linear;
    }
};
AiSoldierMobile::AiSoldierMobile(SoldierPreview& actor,std::shared_ptr<const AiTemplatePlugin> declaration,const AiPathfindingSetup& navigation)
    :AiObjectMobile(actor.state().object,actor.state().physics.velocity,actor.state().angularVelocity,
        []()->ObjectNode*{return nullptr;},std::move(declaration),navigation){
    // getEngineFromChildsAndSiblings prunes a BFSoldier before visiting kit.
    demand(actor.state().object.templateClass==0x9493,"Soldier Mobile requires the original BFSoldier class");
}
AiObjectMobile::AiObjectMobile(ObjectNode& owner,const simd::float3& linear,const simd::float3& angular,
    std::function<ObjectNode*()> findEngine,std::shared_ptr<const AiTemplatePlugin> declaration,const AiPathfindingSetup& navigation)
    :impl(std::make_shared<Impl>(owner,linear,angular,std::move(findEngine),std::move(declaration),navigation)){
    impl->validate();std::weak_ptr<Impl> weak=impl;
    impl->portalCallback=[weak](unsigned type,uint32_t portal){if(auto state=weak.lock()){
        if(state->released)return;
        if(type==0)state->portal=portal;else if(type==1)state->portal=UINT32_MAX;
        else demand(false,"Unwanted event sent to Mobile portal callback");
    }};
}
AiLiveObjectPlugin AiObjectMobile::livePlugin(AiLiveInformationWorld& world,std::function<double()> time,AiMobilePortalServices portals){
    demand(bool(time),"Mobile Information requires original AI timer");
    demand(portals.hasComponent&&portals.subscribe&&portals.unsubscribe,"Mobile requires real PortalPassing/PortalManager providers");
    demand(!impl->initialized,"Mobile providers changed after initialization");impl->portals=std::move(portals);auto source=impl;AiLiveObjectPlugin out;
    out.initialize=[source]{source->initialize();};out.positionChanged=[source]{source->positionChanged();};
    out.createInformation=[source,&world,time=std::move(time)](uint32_t h)->std::optional<AiLiveInformationPlugin>{
        demand(source->initialized&&!source->released,"Mobile factory preceded object initialization");
        const auto* info=world.lookup(h);demand(info&&info->object==&source->object(),"Mobile factory received another actor's Information");
        demand(!source->records.count(h),"Duplicate Mobile Information generation");source->records.emplace(h,Impl::Information{&world,info,time});
        AiLiveInformationPlugin plugin;plugin.slot=2;
        auto key=std::make_shared<uint32_t>(h);
        plugin.update=[source,key](float){(void)source->resolve(*key);}; // original body is blr.
        plugin.destroy=[source,key]{demand(source->records.erase(*key)==1,"Mobile Information destroyed twice");};
        plugin.rebindHandle=[source,key](uint32_t destination){auto node=source->records.extract(*key);demand(!node.empty(),"Mobile migration lost retained record");node.key()=destination;demand(source->records.insert(std::move(node)).inserted,"Mobile destination collision");*key=destination;};return plugin;
    };return out;
}
ObjectNode* AiObjectMobile::engine()const{impl->validate();demand(impl->initialized,"Mobile engine search has not run");return impl->engine;}
bool AiObjectMobile::initialized()const{return impl->initialized&&!impl->released;}
size_t AiObjectMobile::informationCount()const{return impl->records.size();}
bool AiObjectMobile::hasInformation(uint32_t h)const{auto i=impl->records.find(h);return i!=impl->records.end()&&i->second.world->lookup(h)==i->second.info;}
bool AiObjectMobile::hasInformation(const AiLiveInformation& value)const{auto i=impl->records.find(value.handle);return i!=impl->records.end()&&i->second.info==&value&&i->second.world->lookup(value.handle)==&value;}
bool AiObjectMobile::currentPositionValid(uint32_t h)const{impl->resolve(h);const auto p=impl->position();return impl->navigation->isValidPosition(impl->properties().vehicleNumber,{p.x,p.z});}
const AiMobileProperty& AiObjectMobile::property(uint32_t h)const{impl->resolve(h);return impl->properties();}
int AiObjectMobile::searchType(uint32_t h)const{impl->resolve(h);return impl->properties().vehicleNumber;}
float AiObjectMobile::maximumSpeed(uint32_t h)const{impl->resolve(h);return impl->properties().maxSpeed;}
simd::float3 AiObjectMobile::speed(uint32_t h)const{impl->resolve(h);return impl->velocity();}
simd::float3 AiObjectMobile::rotationalSpeed(uint32_t h)const{impl->resolve(h);return impl->velocity(true);}
float AiObjectMobile::speedMagnitude(uint32_t h)const{const auto p=speed(h);return float(std::sqrt(double(std::fma(p.z,p.z,std::fma(p.x,p.x,p.y*p.y)))));}
float AiObjectMobile::soundSphereRadius(uint32_t h)const{
    impl->resolve(h);return objectSoundSphereRadius();
}
const AiMobileProperty& AiObjectMobile::objectProperty()const{impl->validate();demand(initialized(),"Mobile observation before init");return impl->properties();}
simd::float3 AiObjectMobile::objectSpeed(bool angular)const{(void)objectProperty();return impl->velocity(angular);}
bool AiObjectMobile::objectPositionValid()const{const auto& m=objectProperty();const auto p=impl->position();return impl->navigation->isValidPosition(m.vehicleNumber,{p.x,p.z});}
bool AiObjectMobile::objectLastValidPosition(simd::float3& output)const{(void)objectProperty();if(!impl->valid)return false;output=impl->lastValid;return true;}
std::optional<uint32_t> AiObjectMobile::objectPortal()const{(void)objectProperty();return impl->portal;}
float AiObjectMobile::objectSoundSphereRadius()const{
    const auto v=objectSpeed();const float magnitude=float(std::sqrt(double(std::fma(v.z,v.z,std::fma(v.x,v.x,v.y*v.y)))));const auto& p=impl->properties();if(magnitude>=p.maxSpeed)return p.soundSphereRadius[1];
    const float ratio=magnitude/p.maxSpeed;return std::fma(1.f-ratio,p.soundSphereRadius[0],ratio*p.soundSphereRadius[1]);
}
bool AiObjectMobile::validPosition(uint32_t h,simd::float3& output)const{impl->resolve(h);if(!impl->valid)return false;output=impl->lastValid;return true;}
void AiObjectMobile::setValidPosition(simd::float3 point){impl->validate();impl->valid=true;impl->lastValid=point;}
simd::float3 AiObjectMobile::positionEstimate(uint32_t h)const{const auto p=impl->resolve(h).info->position();return {p[0],p[1],p[2]};}
simd::float3 AiObjectMobile::positionEstimate(uint32_t h,float targetTime)const{
    auto& record=impl->resolve(h);auto out=positionEstimate(h);const auto& velocity=impl->velocity();
    const float delta=float(double(targetTime)-record.time());
    // The original copies position before clock read and loads the previously
    // obtained velocity pointer after it; separate fmuls/fadds, never fmadds.
    for(unsigned n=0;n<3;++n){const float amount=velocity[n]*delta;out[n]=out[n]+amount;}return out;
}
void AiObjectMobile::refresh(uint32_t h){(void)impl->resolve(h).time();}
std::optional<uint32_t> AiObjectMobile::lastPassedPortal(uint32_t h)const{impl->resolve(h);return impl->portal;}
uint32_t AiObjectMobile::sector(uint32_t h,const std::function<std::optional<uint32_t>(ObjectNode&,int)>& information)const{
    return sectorForSide(h,impl->resolve(h).info->side,information);
}
uint32_t AiObjectMobile::sectorForSide(uint32_t h,int side,const std::function<std::optional<uint32_t>(ObjectNode&,int)>& information)const{
    impl->resolve(h);return objectSector(side,information);
}
uint32_t AiObjectMobile::objectSector(int side,const std::function<std::optional<uint32_t>(ObjectNode&,int)>& information)const{
    (void)objectProperty();
    if(!impl->portals.hasComponent(impl->object()))return UINT32_MAX;
    demand(bool(impl->portals.sector),"Mobile sector requires actual PortalPassing provider");
    auto* sector=impl->portals.sector(impl->object());if(!sector)return UINT32_MAX;
    demand(bool(information),"Mobile sector requires original sector AI component/side Information lookup");
    const auto handle=information(*sector,side);return handle.value_or(UINT32_MAX);
}
void AiObjectMobile::releaseObject(){
    demand(impl->records.empty(),"Mobile object removed before its Information");if(impl->released)return;
    if(impl->initialized&&!impl->portals.hasComponent(impl->object())){
        impl->portals.unsubscribe(0,impl->object(),impl->portalCallback);impl->portals.unsubscribe(1,impl->object(),impl->portalCallback);
    }impl->released=true;
}
}
