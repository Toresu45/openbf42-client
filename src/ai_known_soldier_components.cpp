// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_known_soldier_components.hpp"
#include "binary.hpp"
#include "hand_weapon.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
struct Source {
    AiKnownInformation& parent;AiLiveInformationWorld& world;const AiLiveInformation* actual;
    uint32_t handle;std::function<double()> time;
    Source(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,std::function<double()> t)
        :parent(p),world(w),actual(&i),handle(i.handle),time(std::move(t)){validate();demand(bool(time),"Known component needs actual AI timer");}
    void validate()const{
        demand(world.lookup(handle)==actual,"Known component source Information generation removed");
        demand(actual->object==&parent.object(),"Known component source belongs to another object");
    }
};
float magnitude(simd::float3 v){return float(std::sqrt(double(std::fma(v.z,v.z,std::fma(v.x,v.x,v.y*v.y)))));}
}
struct AiKnownSoldierPhysical::Impl:Source {
    AiSoldierPhysical& physical;AiSoldierMobile& mobile;float health=0,modifier=0;
    simd::float3 landPoint{};std::optional<bool> land;
    Impl(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierPhysical& f,AiSoldierMobile& m,std::function<double()> t)
        :Source(p,w,i,std::move(t)),physical(f),mobile(m){
        demand(physical.hasInformation(i)&&mobile.hasInformation(i),"Known Physical needs matching actual Physical/Mobile factories");}
    void update(double){validate();
        // 66ad14: actual usable health / shared template maximum, then SCurve
        // and a double fmadd. Physical ignores the supplied time register.
        health=physical.health(handle);modifier=.5f;
        modifier=float(std::fma(.5,double(originalAiSCurve(health)),double(modifier)));
        land=physical.touchingLand(handle,mobile,landPoint);
    }
};
AiKnownSoldierPhysical::AiKnownSoldierPhysical(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,
    AiSoldierPhysical& f,AiSoldierMobile& m,std::function<double()> t):impl(std::make_shared<Impl>(p,w,i,f,m,std::move(t))){}
bool AiKnownSoldierPhysical::belongsTo(const AiKnownInformation& p)const{impl->validate();return &p==&impl->parent;}
void AiKnownSoldierPhysical::bind(AiKnownInformationServices& services){
    impl->validate();demand(!services.pluginUpdates[0],"Known Physical update slot already occupied");
    impl->parent.publishPlugin(0);auto s=impl;services.pluginUpdates[0]=[s](double time){s->update(time);};
}
void AiKnownSoldierPhysical::refresh(){impl->validate();impl->update(impl->time());}
float AiKnownSoldierPhysical::health()const{impl->validate();return impl->health;}
int AiKnownSoldierPhysical::strengthType()const{impl->validate();return impl->physical.strengthType(impl->handle);}
float AiKnownSoldierPhysical::modifier()const{impl->validate();return impl->modifier;}
bool AiKnownSoldierPhysical::touchingLand(simd::float3& point)const{impl->validate();demand(impl->land.has_value(),"Known land state is unwritten before first observation");point=impl->landPoint;return *impl->land;}
float AiKnownSoldierPhysical::maximumHealth()const{impl->validate();return impl->physical.maximumHealth(impl->handle);}
float AiKnownSoldierPhysical::mass()const{impl->validate();return impl->physical.mass(impl->handle);}
float AiKnownSoldierPhysical::volume()const{impl->validate();return impl->physical.volume(impl->handle);}
float AiKnownSoldierPhysical::radius()const{impl->validate();return impl->physical.radius(impl->handle);}
GeometryBounds AiKnownSoldierPhysical::localBounds()const{impl->validate();return impl->physical.localBounds(impl->handle);}
struct AiKnownSoldierMobile::Impl:Source {
    AiSoldierMobile& mobile;SectorInformation sectorInformation;
    simd::float3 velocity{},rotation{},validPoint{-1,-1,-1};
    std::optional<bool> valid;std::optional<float> observedTime;
    std::optional<uint32_t> sector,portal;
    Impl(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierMobile& m,std::function<double()> t,SectorInformation resolver)
        :Source(p,w,i,std::move(t)),mobile(m),sectorInformation(std::move(resolver)){
        demand(mobile.hasInformation(i),"Known Mobile needs matching actual Mobile factory");}
    void update(double time){validate();
        // 66a3ac: velocity, rotation, float time, actual sector with Known's
        // cached OBJECT side, portal, and valid-position flag/output, in order.
        velocity=mobile.speed(handle);rotation=mobile.rotationalSpeed(handle);observedTime=float(time);
        sector=mobile.sectorForSide(handle,parent.side(),sectorInformation);
        portal=mobile.lastPassedPortal(handle);valid=mobile.validPosition(handle,validPoint);
    }
};
AiKnownSoldierMobile::AiKnownSoldierMobile(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,
    AiSoldierMobile& m,std::function<double()> t,SectorInformation resolver):impl(std::make_shared<Impl>(p,w,i,m,std::move(t),std::move(resolver))){}
void AiKnownSoldierMobile::bind(AiKnownInformationServices& services){impl->validate();demand(!services.pluginUpdates[2],"Known Mobile update slot already occupied");impl->parent.publishPlugin(2);auto s=impl;services.pluginUpdates[2]=[s](double time){s->update(time);};}
void AiKnownSoldierMobile::refresh(){impl->validate();impl->update(impl->time());}
simd::float3 AiKnownSoldierMobile::speed()const{impl->validate();return impl->velocity;}
simd::float3 AiKnownSoldierMobile::rotationalSpeed()const{impl->validate();return impl->rotation;}
float AiKnownSoldierMobile::speedMagnitude()const{return magnitude(speed());}
bool AiKnownSoldierMobile::validPosition(simd::float3& p)const{impl->validate();demand(impl->valid.has_value(),"Known valid-position state is unwritten before first observation");if(!*impl->valid)return false;p=impl->validPoint;return true;}
std::optional<uint32_t> AiKnownSoldierMobile::lastPassedPortal()const{impl->validate();return impl->portal;}
uint32_t AiKnownSoldierMobile::sector()const{impl->validate();demand(impl->sector.has_value(),"Known sector is unwritten before first observation");return *impl->sector;}
simd::float3 AiKnownSoldierMobile::positionEstimate()const{impl->validate();return positionEstimateAt(impl->time());}
simd::float3 AiKnownSoldierMobile::positionEstimateAt(double time)const{impl->validate();demand(impl->observedTime.has_value(),"Known estimate is unwritten before first observation");
    return originalAiKnownMobileEstimate(impl->parent,impl->velocity,*impl->observedTime,time);
}
simd::float3 originalAiKnownMobileEstimate(const AiKnownInformation& observation,simd::float3 velocity,float observedTime,double time){
    const float security=observation.securityAt(time),delta=float(double(observedTime)-time),factor=delta*security;
    simd::float3 result;const auto& point=observation.position();
    // Retail subtracts requested time FROM cached time. Do not turn this
    // signed prediction into conventional forward extrapolation or an FMA.
    for(unsigned n=0;n<3;++n){const float offset=velocity[n]*factor;result[n]=offset+point[n];}return result;
}
float AiKnownSoldierMobile::soundSphereRadius()const{impl->validate();return impl->mobile.soundSphereRadius(impl->handle);}
float AiKnownSoldierMobile::maximumSpeed()const{impl->validate();return impl->mobile.maximumSpeed(impl->handle);}

}

namespace bf {
struct AiKnownHandWeapon::Impl {
    std::function<void()> validateSource;
    std::shared_ptr<AiHandWeapon> source;const AiWeaponTemplate* definition=nullptr;
    AiSoldierArmament* armament=nullptr;uint32_t handle=0;int slot=0;bool alive=true;
    float ammo=0,heat=0;bool ready=false;
    M4 transform;V3 position;std::vector<std::optional<int>> magazines;AiUnitWeapon unit;
    void validate()const{demand(alive,"Known weapon snapshot retired by original list rebuild");validateSource();}
    void update(bool constructing=false){validate();
        // 66cd50/66d06c: distinct virtual calls for matrix then position.
        transform=armament->fireTransformation(handle,slot);position=armament->firePosition(handle,slot);
        ammo=float(source->ammunition());
        if(ammo>0){
            const int count=source->item().firearms().definition().magazines;
            demand(count>=0,"Finite Known ammo has negative original magazine count");
            if(constructing||magazines.size()<size_t(count))magazines.resize(size_t(count));
            for(int i=0;i<count;++i){
                // Original re-queries mags() for every copied entry. Entries
                // past native's logical deque are unknown original backing data.
                const auto& rounds=source->magazineRounds();magazines[size_t(i)]=size_t(i)<rounds.size()?std::optional<int>(rounds[size_t(i)]):std::nullopt;
            }
        }else if(constructing)magazines.clear(); // update retains prior vector!
        ready=source->ready();heat=source->heat();
    }
};
AiKnownHandWeapon::AiKnownHandWeapon(std::shared_ptr<Impl> state):impl(std::move(state)){}
const AiWeaponTemplate& AiKnownHandWeapon::definition()const{impl->validate();return *impl->definition;}
int AiKnownHandWeapon::ammunition()const{impl->validate();demand(impl->ammo>=float(INT32_MIN)&&double(impl->ammo)<2147483648.,"Native guard: Known ammo conversion overflow");return int(impl->ammo);}
size_t AiKnownHandWeapon::magazines()const{impl->validate();return impl->magazines.size();}
const std::vector<std::optional<int>>& AiKnownHandWeapon::magazineRounds()const{impl->validate();return impl->magazines;}
bool AiKnownHandWeapon::ready()const{impl->validate();return impl->ready;}
float AiKnownHandWeapon::heat()const{impl->validate();return impl->heat;}
M4 AiKnownHandWeapon::transformation()const{impl->validate();return impl->transform;}
V3 AiKnownHandWeapon::position()const{impl->validate();return impl->position;}
struct AiKnownSoldierArmament::Impl:Source {
    AiSoldierArmament& armament;bool dirty=true;int active=0;
    std::vector<std::shared_ptr<AiKnownHandWeapon>> snapshots;
    std::vector<AiUnitWeapon*> units;
    AiSoldierArmament::WeaponsChanged changed;
    Impl(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierArmament& a,std::function<double()> t)
        :Source(p,w,i,std::move(t)),armament(a){demand(a.hasInformation(i),"Known Armament source belongs to another generation");}
    ~Impl(){retire();}
    void retire(){for(auto& weapon:snapshots)if(weapon)weapon->impl->alive=false;snapshots.clear();units.clear();}
    void rebuild(){validate();retire();
        const auto& source=armament.weapons(handle);snapshots.resize(source.size());units.resize(source.size(),nullptr);
        for(size_t i=0;i<source.size();++i){if(!source[i])continue;
            const auto actual=armament.weapon(handle,int(i));demand(bool(actual),"Actual firearm slot lacks its concrete IWeapon");
            auto cached=std::make_shared<AiKnownHandWeapon::Impl>();cached->validateSource=[this]{validate();};
            cached->source=actual;cached->definition=&actual->definition();cached->armament=&armament;cached->handle=handle;cached->slot=int(i);
            cached->unit=actual->unit();cached->update(true);
            std::weak_ptr<AiKnownHandWeapon::Impl> weak=cached;
            cached->unit.getAmmo=[weak]{auto s=weak.lock();demand(bool(s),"Known firearm removed");s->validate();demand(double(s->ammo)>=-2147483648.&&double(s->ammo)<2147483648.,"Native guard: Known ammo conversion overflow");return int(s->ammo);};
            cached->unit.update=[weak]{auto s=weak.lock();demand(bool(s),"Known firearm removed");s->update();};
            snapshots[i]=std::shared_ptr<AiKnownHandWeapon>(new AiKnownHandWeapon(cached));units[i]=&cached->unit;
        }
        active=armament.activeWeapon(handle);dirty=false;
    }
    void ensure(){validate();if(dirty)rebuild();}
    void update(double){ensure();for(const auto& weapon:snapshots)if(weapon)weapon->impl->update();}
};
AiKnownSoldierArmament::AiKnownSoldierArmament(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierArmament& a,std::function<double()> t)
    :impl(std::make_shared<Impl>(p,w,i,a,std::move(t))){
    impl->rebuild();std::weak_ptr<Impl> weak=impl;
    impl->changed=a.observeWeaponsChanged([weak]{if(auto s=weak.lock())s->dirty=true;});
}
bool AiKnownSoldierArmament::belongsTo(const AiKnownInformation& p)const{impl->validate();return &p==&impl->parent;}
void AiKnownSoldierArmament::bind(AiKnownInformationServices& p){impl->validate();demand(!p.pluginUpdates[4],"Known Armament update occupied");impl->parent.publishPlugin(4);auto s=impl;p.pluginUpdates[4]=[s](double t){s->update(t);};}
void AiKnownSoldierArmament::refresh(){impl->validate();impl->update(impl->time());}
void AiKnownSoldierArmament::updateWeapons(){impl->validate();impl->dirty=true;}
const std::vector<AiUnitWeapon*>& AiKnownSoldierArmament::weapons()const{impl->ensure();return impl->units;}
std::shared_ptr<const AiKnownHandWeapon> AiKnownSoldierArmament::weapon(int slot)const{impl->ensure();demand(slot>=0&&size_t(slot)<impl->snapshots.size(),"Native guard: original unchecked Known weapon index");return impl->snapshots[size_t(slot)];}
std::shared_ptr<AiHandWeapon> AiKnownSoldierArmament::lastFiredWeapon()const{impl->validate();return impl->armament.lastFiredWeapon(impl->handle);}
int AiKnownSoldierArmament::activeWeapon()const{impl->ensure();return impl->active;}
bool AiKnownSoldierArmament::isAntiAircraft()const{impl->validate();return impl->armament.isAntiAircraft(impl->handle);}
struct AiKnownSoldierUnit::Impl:Source {
    AiSoldierUnit& source;AiKnownSoldierPhysical& physical;AiKnownSoldierArmament* armament=nullptr;AiInformationUnitState state;
    Impl(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierUnit& u,AiKnownSoldierPhysical& f,std::function<double()> t)
        :Source(p,w,i,std::move(t)),source(u),physical(f){
        demand(u.hasInformation(i)&&(p.flags()&1u)&&f.belongsTo(p),"Known Unit requires matching source and prior Known Physical");
        originalAiInitializeInformationUnitAt(state,time,providers());
    }
    AiInformationUnitProviders providers(){validate();AiInformationUnitProviders p;p.hasArmament=bool(parent.flags()&16u);
        p.weapons=[this]()->const std::vector<AiUnitWeapon*>&{demand(armament,"Published Known Armament is not bound");return armament->weapons();};
        p.templateAmmunition=[this]{return source.templateAmmunition(handle);};
        p.physicalHealth=[this]{return physical.health();};p.unit=[this]()->const AiUnitRuntime&{return source.runtime();};return p;
    }
    void update(double t){originalAiUpdateInformationUnitAt(state,t,providers());}
    void preliminary(){validate();const float health=physical.health();const float first=float(std::fma(.5,double(originalAiSCurve(state.ammoFraction)),.25));state.factor=float(std::fma(.25,double(originalAiSCurve(health)),double(first)));}
};
AiKnownSoldierUnit::AiKnownSoldierUnit(AiKnownInformation& p,AiLiveInformationWorld& w,const AiLiveInformation& i,AiSoldierUnit& u,AiKnownSoldierPhysical& f,std::function<double()> t)
    :impl(std::make_shared<Impl>(p,w,i,u,f,std::move(t))){}
void AiKnownSoldierUnit::bind(AiKnownInformationServices& p){impl->validate();demand(!p.pluginUpdates[3]&&!p.physicalUnitPreliminary,"Known Unit consumer occupied");impl->parent.publishPlugin(3);auto s=impl;p.pluginUpdates[3]=[s](double t){s->update(t);};p.physicalUnitPreliminary=[s]{s->preliminary();};}
void AiKnownSoldierUnit::bindArmament(AiKnownSoldierArmament& a){impl->validate();demand(!impl->armament&&a.belongsTo(impl->parent),"Known Unit Armament already bound or belongs to another snapshot");impl->armament=&a;}
void AiKnownSoldierUnit::refresh(){impl->validate();impl->update(impl->time());}
void AiKnownSoldierUnit::preliminary(){impl->preliminary();}
const AiInformationUnitState& AiKnownSoldierUnit::state()const{impl->validate();return impl->state;}
}
