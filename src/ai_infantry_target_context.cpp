// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_target_context.hpp"
#include "ai_infantry_encounter_internal.hpp"
#include "ai_spawn_selection.hpp"
namespace bf {
AiInfantryTargetContext::AiInfantryTargetContext(AiEncounterWorld& w,SoldierPlayerOwner& p,AiBotVisionMemory& v)
    :AiInfantryTargetInformation(w.live,w.primary,w.knowledge,w.actors,p),world_(w),vision_(v){}
AiInfantryTargetInformation::AiInfantryTargetInformation(AiLiveInformationWorld& live,AiSoldierPrimaryWorld& primary,
        AiSoldierKnowledge& knowledge,const ServerSoldierActors& actors,SoldierPlayerOwner& p)
    :live_(live),primary_(primary),knowledge_(knowledge),actors_(actors),observer_(p){
    auto* s=p.soldier();demand(s&&!s->seated()&&actors_.owns(*s),"Missing on-foot Fire observer");
    auto& root=s->state().object;const auto* real=live_.information(root);
    demand(real&&primary_.identity(root)&&live_.isPrimary(root),"Fire observer has no PrimaryReal");
    const auto handle=ownHandle_=real->handle;
    auto& physical=primary_.physical(root);auto& mobile=primary_.mobile(root);auto& unit=primary_.unit(root);
    self_.real=real;self_.health=[&physical,handle]{return physical.health(handle);};
    self_.strengthType=[&physical,handle]{return physical.strengthType(handle);};
    self_.mobile=AiFireTargetMobile{[&mobile,handle]{return mobile.speed(handle);},[&mobile,handle]{return mobile.positionEstimate(handle);},
        [&mobile,handle]{return mobile.speedMagnitude(handle);},[&mobile,handle]{return mobile.maximumSpeed(handle);}};
    self_.unit=[&unit,handle]()->const AiInformationUnitState&{return unit.information(handle);};
    self_.radius=[&physical,handle]{return physical.radius(handle);};
    bindUnitObject(self_,root,handle);
}
SoldierPlayerOwner* AiInfantryTargetInformation::owner(uint32_t h)const{
    const auto* k=knowledge_.world().lookup(h);
    if(!k||k->observerSide()!=observer_.player.team)return nullptr;
    auto* p=actors_.crewPlayer(k->object());
    if(!p)return nullptr;
    auto* soldier=p->soldier();
    return soldier&&!soldier->seated()&&&soldier->state().object==&k->object()?p:nullptr;
}
const AiChangeInformation* AiInfantryTargetInformation::information(uint32_t h){
    if(h==ownHandle_)return live_.lookup(h)==self_.real?&self_:nullptr;
    const auto* k=knowledge_.world().lookup(h);
    if(!k){known_.erase(h);return nullptr;}
    auto& target=known_[h];if(target.known==k)return &target;
    auto& root=k->object();
    demand(primary_.identity(root)&&live_.isPrimary(root),"Unsupported Fire target AI hierarchy");
    auto& physical=knowledge_.physical(h);auto& mobile=knowledge_.mobile(h);auto& unit=knowledge_.unit(h);
    target.known=k;target.knownHandle=h;
    target.health=[&physical]{return physical.health();};target.strengthType=[&physical]{return physical.strengthType();};
    target.mobile=AiFireTargetMobile{[&mobile]{return mobile.speed();},[&mobile]{return mobile.positionEstimate();},
        [&mobile]{return mobile.speedMagnitude();},[&mobile]{return mobile.maximumSpeed();}};
    target.unit=[&unit]()->const AiInformationUnitState&{return unit.state();};
    target.radius=[&physical]{return physical.radius();};
    bindUnitObject(target,root,h);return &target;
}
void AiInfantryTargetInformation::bindUnitObject(AiChangeInformation& target,ObjectNode& root,uint32_t h){
    const auto* real=live_.information(root);
    demand(real,"Missing original soldier Unit object");
    auto& unit=primary_.unit(root);const uint32_t id=real->handle;
    target.unitProperty=[&unit,id]()->const AiUnitProperty&{return unit.property(id);};
    target.primaryInformation=[this,&root](int side){return knowledge_.world().getInformation(root,side);};
    target.isPrimary=[this,&root]{return live_.isPrimary(root);};
    target.unitIsOccupied=[this,&root]{return actors_.occupied(root);};
    target.occupied=[this,h](int side){return originalAiChangeVehicleOccupied(h,side,[this](uint32_t id){return information(id);});};
    target.occupiedObject=[&root](int){
        // 0x662788 enters the BFSoldier branch and checks the parent at +0x50.
        demand(!root.parent,"Mounted Fire target requires the ancestor PCO relation");
        return UINT32_MAX;
    };
    // Primary construction admitted only an authored hierarchy with no secondary AI.
    target.childrenCursor=[] {return 0u;};target.nextChild=[](uint32_t&,int){return UINT32_MAX;};
}
const AiFireTargetInformation* AiInfantryTargetContext::resolve(uint32_t h){return information(h);}
void AiInfantryTargetContext::classify(){
    classified_=vision_.classify([this]{return observer_.player.team;},[this](uint32_t h)->std::optional<AiVisionSideInformation>{
        if(auto* known=world_.knowledge.world().lookup(h))return AiVisionSideInformation{[known]{return known->side();}};
        if(auto* real=world_.live.lookup(h))return AiVisionSideInformation{[real]{return real->side;}};
        return {};
    });
}
void AiInfantryTargetInformation::bindInformation(AiFireTargetServices& services){
    services.current=[this]{return information(ownHandle_);};services.resolve=[this](uint32_t h){return information(h);};
    services.armament=&primary_.armament(*self_.real->object);
    services.currentUnitProperty=self_.unitProperty;
    services.armourClassValues=[]()->const auto&{static const auto values=originalAiArmourClassValues();return values;};
    // addBot and addUnspawnedBot pass r9=0; BotMain C1 stores it at +2c.
    services.harmlessThreshold=[]{return 0;};
}
void AiInfantryTargetContext::bind(AiFireTargetServices& services){
    bindInformation(services);
    services.enemies=[this]()->const auto&{return classified_.enemies;};
    services.time=world_.clock;services.terrainHeight=world_.navTerrain.height;
    services.waterHeight=[this](float,float){return world_.terrain.waterLevel;};
}
const AiCoverSelectionInformation* AiInfantryTargetContext::cover(uint32_t h){
    return coverInformation(h,world_.sight,{});
}
const AiCoverSelectionInformation* AiInfantryTargetInformation::coverInformation(uint32_t h,
        AiInfantryEncounterSight& sight,const AiHardwareCoverLookup& hardware){
    auto* r=live_.lookup(h);
    if(r)if(auto* c=sight.coverInfo(*r))return c;
    auto* k=knowledge_.world().lookup(h);if(!r&&!k)return nullptr;
    if(hardware)if(auto* candidate=hardware(h,r?*r->object:k->object()))return candidate;
    auto& result=coverViews_[h];
    if(r){
        auto& p=primary_.physical(*r->object);
        result.real=r;result.physical=AiCoverSelectionPhysical{[&p,h]{return p.localBounds(h);},[&p,h]{return p.radius(h);}};
        if(h==ownHandle_)static_cast<AiFireTargetInformation&>(result)=self_;
    }else{
        auto* info=information(h);demand(info,"Missing Known Soldier Cover candidate");
        static_cast<AiFireTargetInformation&>(result)=*info;
        auto& p=knowledge_.physical(h);result.physical=AiCoverSelectionPhysical{[&p]{return p.localBounds();},[&p]{return p.radius();}};
    }
    return &result;
}
const AiTakeCoverInformation* AiInfantryTargetInformation::danger(uint32_t h){
    const auto* source=information(h);if(!source)return nullptr;
    auto& result=dangers_[h];static_cast<AiFireTargetInformation&>(result)=*source;
    result.unitIsOccupied=source->unitIsOccupied;
    if(source->real){
        auto& root=*source->real->object;
        result.lastFiredWeapon=[this,&root,h]{return originalAiWeaponDefinition(primary_.armament(root).lastFiredWeapon(h));};
        result.sector=[this,&root,h]{return primary_.mobile(root).sector(h,[this](ObjectNode& o,int side)->std::optional<uint32_t>{
            if(!live_.attached(o))return {};
            return live_.getSharedInformation(o,side).handle;});};
    }else{
        result.lastFiredWeapon=[this,h]{return originalAiWeaponDefinition(knowledge_.armament(h).lastFiredWeapon());};
        result.sector=[this,h]{return knowledge_.mobile(h).sector();};
    }
    return &result;
}
void AiInfantryTargetInformation::bindInformation(AiInfantryTakeCoverBehaviorServices& s){
    s.current=[this]{return danger(ownHandle_);};s.resolve=[this](uint32_t h){return danger(h);};
    s.side=[this]{return observer_.player.team;};
}
void AiInfantryTargetContext::bind(AiInfantryTakeCoverBehaviorServices& s){
    bindInformation(s);
    s.time=world_.clock;s.terrainHeight=world_.navTerrain.height;
    s.enemies=[this]()->const auto&{return classified_.enemies;};
    bindCoverSelection(s,world_.sight,world_.paths,*world_.grids);
}
void AiInfantryTargetInformation::bindCoverSelection(AiInfantryTakeCoverBehaviorServices& s,AiInfantryEncounterSight& sight,
        const AiPathfindingSetup& navigation,AiEnvironmentGrids& grids,AiHardwareCoverLookup hardware){
    auto resolve=[this,&sight,hardware=std::move(hardware)](uint32_t h){return coverInformation(h,sight,hardware);};
    s.resolveSector=resolve;s.sight=&sight.queryWorld();
    s.objectAiIdentity=[&sight](const AiFireTargetInformation& i){return sight.objectIdentity(i.real?*i.real->object:i.known->object());};
    auto& selection=coverSelection_;s.selection=&selection;
    selection.current=[this,resolve]{return resolve(ownHandle_);};selection.resolve=resolve;
    selection.side=s.side;selection.navigation=&navigation;
    selection.grid=[&grids](int side,bool unit)->AiInformationGrid&{return grids.grid(side,unit);};
    selection.gridInformation=[this,resolve](void* p)->const AiCoverSelectionInformation&{
        if(auto* r=live_.identify(p))return *resolve(r->handle);
        auto* k=knowledge_.world().identify(p);demand(k,"Missing grid candidate");
        return *resolve(knowledge_.world().getInformation(k->object(),k->observerSide()));
    };
    selection.actualMobileProperty=[this]()->const AiMobileProperty&{
        return primary_.mobile(*self_.real->object).property(ownHandle_);};
}
void AiInfantryTargetContext::bind(AiInfantryTakeCoverPlanServices& s){
    s.navigation=&world_.paths;s.terrainHeight=world_.navTerrain.height;
    s.conditions.aim.resolve=[this](uint32_t h)->const AiFireTargetInformation*{
        if(const auto* actor=information(h))return actor;
        return cover(h);
    };
    s.conditions.objectRadius=[this](uint32_t h){
        auto* c=cover(h);demand(c,"Missing frustum candidate");
        return (c->real?c->real->object:&c->known->object())->boundingRadius({});
    };
    s.conditions.primaryInformation=[this](uint32_t h,int side)->const AiFireTargetInformation*{
        if(auto* r=world_.live.lookup(h)){
            if(world_.sight.coverInfo(*r))return cover(world_.live.getSharedInformation(*r->object,side).handle);
            return information(world_.knowledge.world().getInformation(*r->object,side));
        }
        if(auto* k=world_.knowledge.world().lookup(h))return information(world_.knowledge.world().getInformation(k->object(),side));
        return nullptr;
    };
    s.conditions.sight=&world_.sight.queryWorld();s.conditions.objectAiIdentity=[this](ObjectNode& o){return world_.sight.objectIdentity(o);};
    s.resolveCover=[this](uint32_t h)->std::optional<AiTakeCoverObjectAdmission>{
        const auto* c=cover(h);if(!c)return {};return AiTakeCoverObjectAdmission{bool(c->physical),bool(c->cover),c->cover};};
    world_.sight.bindCoverSampling(s);
}

}
