// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_soldier_armament_runtime.hpp"
#include "player_ownership.hpp"
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
void originalAiInitializeFireArm(AiWeaponTemplate& definition,VehicleWeaponState& firearm,AiUnitWeapon& unit,
        const AiHandWeaponWorld::ProjectileInitializer& projectile){
    demand(definition.activationInput&&definition.fireInput,"AI weapon template lacks authored activation/fire inputs");
    if(!definition.initialized){
        demand(bool(projectile),"AI weapon requires actual projectile initialization provider");
        const auto sample=projectile(firearm.definition());float drag=0,gravity=0;int material=-1;
        if(sample){
            demand(std::isfinite(sample->mass)&&sample->mass!=0,"AI projectile mass is unavailable");
            const float squared=sample->boundingRadius*sample->boundingRadius;
            const float area=0x1.921fb6p+1f*squared;
            const float numerator=sample->drag*area;drag=numerator/sample->mass;
            gravity=sample->gravityModifier;material=sample->material;
        }
        const int ammo=firearm.totalAmmo();
        const int magazines=ammo<0?-1:int(firearm.magazineCount());
        const uint32_t product=uint32_t(firearm.totalAmmo())*uint32_t(magazines);
        const int signedProduct=product<=uint32_t(std::numeric_limits<int>::max())?int(product):int(int64_t(product)-0x100000000LL);
        originalAiInitializeWeaponTemplate(definition,drag,gravity,firearm.definition().velocity,
            material,firearm.totalAmmo(),signedProduct);
    }
    unit.activationInput=*definition.activationInput;unit.fireInput=*definition.fireInput;
    unit.battleStrength=definition.battleStrength;unit.healing=definition.healing;
}
struct AiHandWeapon::Impl {
    HandWeaponState* item=nullptr;std::shared_ptr<AiWeaponTemplate> definition;
    AiUnitWeapon unit;VehicleWeaponState::FireCallback callback;
    std::function<double()> time;float firedAt=-1,refillRemainder=0;
    HandWeaponState& live()const{demand(item,"AI IWeapon backing item was destroyed");return *item;}
    void initialize(const AiHandWeaponWorld::ProjectileInitializer& projectile){
        originalAiInitializeFireArm(*definition,live().firearms(),unit,projectile);
    }
};
AiHandWeapon::AiHandWeapon(std::shared_ptr<Impl> p):impl(std::move(p)){}
VehicleWeaponState& AiHandWeapon::firearm()const{return impl->live().firearms();}
const HandWeaponState& AiHandWeapon::item()const{return impl->live();}
const AiWeaponTemplate& AiHandWeapon::definition()const{impl->live();return *impl->definition;}
AiUnitWeapon& AiHandWeapon::unit(){
    impl->live();demand(impl->definition->activationInput&&impl->definition->fireInput,"AI weapon inputs unavailable");
    // The original interface returns its current shared template; console
    // changes must not leave the native narrow view with stale fields.
    impl->unit.activationInput=*impl->definition->activationInput;impl->unit.fireInput=*impl->definition->fireInput;
    impl->unit.battleStrength=impl->definition->battleStrength;impl->unit.healing=impl->definition->healing;return impl->unit;
}
bool AiHandWeapon::ready()const{return impl->live().originalReady();}
float AiHandWeapon::timeOfFiring()const{impl->live();return impl->firedAt;}
bool AiHandWeapon::fakeFire()const{return impl->live().firearms().fakeFire();}
float originalAiWeaponDeviation(const AiWeaponTemplate& d,float skill,float stamp,float penalty,float time){
    demand(std::isfinite(skill)&&std::isfinite(stamp)&&std::isfinite(penalty)&&std::isfinite(time),"Unsupported nonfinite original AI skill/time");
    const float inverseSkill=1.f-skill;const float elapsed=time-stamp;
    float correction=std::fma(inverseSkill,d.deviationCorrectionTime,-elapsed);if(!(correction>0))correction=0;
    const float scaled=correction*d.inverseDeviationCorrectionTime;
    const float dynamic=std::fma(.25f,inverseSkill,scaled)*d.deviation;
    const float remainingSkill=std::fma(-.75f,skill,1.f);
    return std::fma(penalty,remainingSkill,dynamic);
}
void AiHandWeapon::setBotSkill(float skill,float stamp,float penalty,const HandWeaponDeviationInput& input){
    impl->live().setAiDeviation(originalAiWeaponDeviation(*impl->definition,skill,stamp,penalty,float(impl->time())),input);
}
bool AiHandWeapon::update(){impl->live();return true;}
uint32_t originalAiWeaponRefillRounds(float amount,int ammunition,float& remainder){
    const float accumulated=std::fma(amount,float(ammunition),remainder);
    demand(std::isfinite(accumulated),"Unsupported nonfinite original AI ammunition accumulation");
    const float whole=float(std::floor(double(accumulated)));
    // PowerPC __cvt_fp2unsigned0x7a4420 clamps below zero/at 2^32.
    const uint32_t count=whole<0?0u:double(whole)>=4294967296.?0xffffffffu:uint32_t(whole);
    remainder=accumulated-float(count);
    return count;
}
void AiHandWeapon::refillAmmo(float amount,const AiWeaponRefillCallbacks& callbacks){
    auto& item=impl->live();demand(impl->definition->initialized,"AI refill requires initialized WeaponTemplate");
    const auto count=originalAiWeaponRefillRounds(amount,impl->definition->ammunition,impl->refillRemainder);
    (void)item.firearms().reloadAmmo(count,[&]{
        demand(bool(callbacks.forwardReloadMessage),"Missing actual AI weapon reload-message consumer");
        callbacks.forwardReloadMessage();
    },[&]{
        demand(bool(callbacks.refillSound),"Missing actual AI weapon refill-sound consumer");
        callbacks.refillSound();
    });
}
float AiHandWeapon::refillRemainder()const{impl->live();return impl->refillRemainder;}
struct AiHandWeaponWorld::Impl {
    const AiTemplateRegistry* objects;AiWeaponTemplateRegistry* templates;
    ProjectileInitializer projectile;std::function<double()> time;
    std::map<const HandWeaponState*,std::shared_ptr<AiHandWeapon>> components;
};
AiHandWeaponWorld::AiHandWeaponWorld(const AiTemplateRegistry& objects,AiWeaponTemplateRegistry& templates,
    ProjectileInitializer projectile,std::function<double()> time):impl(std::make_shared<Impl>()){
    demand(bool(time),"AI IWeapon requires original IAITimer");impl->objects=&objects;impl->templates=&templates;impl->projectile=std::move(projectile);impl->time=std::move(time);
}
AiHandWeaponWorld::~AiHandWeaponWorld(){clear();}
std::shared_ptr<AiHandWeapon> AiHandWeaponWorld::initialize(HandWeaponState& item){
    demand(!impl->components.count(&item),"AI IWeapon initialized twice on the same actual item");
    const auto named=item.definition().properties.find("aitemplate");
    if(named==item.definition().properties.end()||named->second.empty()){impl->components.emplace(&item,nullptr);return {};}
    // SimpleObject checks AITemplateManager BEFORE WeaponTemplateManager.
    demand(!impl->objects->definition(named->second),"HandFireArms declares an AIObject template; its component factory is not admitted");
    auto definition=impl->templates->named(named->second);
    if(!definition){impl->components.emplace(&item,nullptr);return {};}
    auto state=std::make_shared<AiHandWeapon::Impl>();state->item=&item;state->definition=std::move(definition);state->time=impl->time;
    std::weak_ptr<AiHandWeapon::Impl> weak=state;
    // Registration precedes the initialized-byte check and temporary object.
    state->callback=item.firearms().addFireCallback([weak]{if(auto value=weak.lock()){
        value->live();const float time=float(value->time());demand(std::isfinite(time),"Nonfinite original AI fire time");value->firedAt=time;
    }});
    state->initialize(impl->projectile);
    state->unit.getAmmo=[weak]{auto value=weak.lock();demand(bool(value),"AI IWeapon component was removed");return value->live().firearms().totalAmmo();};
    state->unit.update=[weak]{auto value=weak.lock();demand(bool(value),"AI IWeapon component was removed");value->live();}; // original returns true without mutation
    auto component=std::shared_ptr<AiHandWeapon>(new AiHandWeapon(state));impl->components.emplace(&item,component);return component;
}
std::shared_ptr<AiHandWeapon> AiHandWeaponWorld::query(const HandWeaponState& item)const{
    const auto found=impl->components.find(&item);demand(found!=impl->components.end(),"Actual item missed original AI component construction/init");return found->second;
}
std::optional<std::array<int,6>> AiHandWeaponWorld::strengths(const HandWeaponState& item)const{auto component=query(item);return component?std::optional<std::array<int,6>>(component->definition().battleStrength):std::nullopt;}
bool AiHandWeaponWorld::remove(const HandWeaponState& item){const auto i=impl->components.find(&item);if(i==impl->components.end())return false;
    if(i->second){i->second->impl->callback.reset();i->second->impl->item=nullptr;}impl->components.erase(i);return true;}
void AiHandWeaponWorld::clear(){for(auto& [item,component]:impl->components){(void)item;if(component){component->impl->callback.reset();component->impl->item=nullptr;}}impl->components.clear();}
size_t AiHandWeaponWorld::size()const{return impl->components.size();}
AiArmamentTemplateState::AiArmamentTemplateState(std::shared_ptr<const AiTemplatePlugin> p):declaration(std::move(p)){
    demand(declaration&&declaration->type=="Armament"&&declaration->slot==4&&declaration->armament&&!declaration->retired,"Missing original Armament declaration");values=*declaration->armament;
}
struct AiSoldierArmament::Impl {
    AiSoldierBinding binding;std::shared_ptr<AiArmamentTemplateState> shared;
    AiHandWeaponWorld* weaponWorld;AiSoldierUnit* unit;bool hasUnit=false,initialized=false;
    int requestedActive=0;
    std::vector<std::shared_ptr<AiHandWeapon>> slots=std::vector<std::shared_ptr<AiHandWeapon>>(8);
    std::vector<std::weak_ptr<std::function<void()>>> weaponsChanged;
    std::vector<AiUnitWeapon*> weapons=std::vector<AiUnitWeapon*>(8,nullptr);
    struct Record {AiLiveInformationWorld* world;const AiLiveInformation* identity;};std::map<uint32_t,Record> records;
    ObjectNode& object()const{return binding.actor->state().object;}
    const SoldierInventory* inventory()const{demand(bool(binding.inventory),"Soldier Armament lacks actual actor weapon-list association");return binding.inventory();}
    void initialize(){
        demand(binding.actor&&object().templateClass==0x9493&&shared&&!shared->declaration->retired,"Armament lost actual Soldier/declaration");
        demand(!hasUnit||unit,"ITUnit Armament requires the actual Unit object plugin");
        AiUnitObject source;source.playerControlObject=source.soldier=true;
        std::vector<std::shared_ptr<AiHandWeapon>> registered;
        if(const auto* held=inventory();held&&held->kit())for(int slot:held->kit()->priority){
            auto item=held->items().find(slot);if(item==held->items().end())continue;
            auto component=weaponWorld->query(*item->second);
            if(component){demand(component->definition().initialized,"Armament template traversal encountered uninitialized original IWeapon");source.weapons.push_back(&component->unit());registered.push_back(component);}
        }
        const auto ordered=originalAiArmamentSlots(source);
        std::fill(slots.begin(),slots.end(),nullptr);std::copy(ordered.begin(),ordered.end(),weapons.begin());
        for(size_t i=0;i<8;++i)for(const auto& component:registered)if(ordered[i]==&component->unit()){slots[i]=component;break;}
        // All admitted original HandFireArms components completed their own
        // SimpleObject init. AITemplateArmament tests initialized byte+2 (NOT
        // isThrown byte+3), so no temporary traversal object is created here.
        if(!shared->values.initialized)shared->values.initialized=true;
        originalAiArmamentBattleStrength(hasUnit?&unit->armamentUnit():nullptr,ordered);initialized=true;
        // Own-side updateWeapons is empty; Known marks its lazy rebuild bit.
        for(auto i=records.begin();i!=records.end();){if(i->second.world->lookup(i->first)!=i->second.identity)i=records.erase(i);else ++i;}
        for(auto i=weaponsChanged.begin();i!=weaponsChanged.end();){if(auto callback=i->lock()){(*callback)();++i;}else i=weaponsChanged.erase(i);}
    }
    const Record& resolve(uint32_t handle)const{const auto i=records.find(handle);demand(i!=records.end(),"Armament Information absent");
        demand(i->second.world->lookup(handle)==i->second.identity&&i->second.identity->object==&object(),"Armament Information lost actual actor generation");return i->second;}
};
AiSoldierArmament::AiSoldierArmament(AiSoldierBinding binding,std::shared_ptr<AiArmamentTemplateState> shared,AiHandWeaponWorld& weapons,
    AiSoldierUnit* unit,bool hasUnit):impl(std::make_shared<Impl>()){
    demand(binding.actor,"Armament requires an actual Soldier");impl->binding=std::move(binding);impl->shared=std::move(shared);impl->weaponWorld=&weapons;impl->unit=unit;impl->hasUnit=hasUnit;
}
AiSoldierArmament::AiSoldierArmament(SoldierPlayerOwner& owner,std::shared_ptr<AiArmamentTemplateState> shared,AiHandWeaponWorld& weapons,
    AiSoldierUnit* unit,bool hasUnit):AiSoldierArmament(AiSoldierBinding::owned(owner),std::move(shared),weapons,unit,hasUnit){}
AiLiveObjectPlugin AiSoldierArmament::livePlugin(AiLiveInformationWorld& world){AiLiveObjectPlugin out;const auto source=impl;
    out.initialize=[source]{source->initialize();};out.positionChanged=[]{};
    out.createInformation=[source,&world](uint32_t handle)->std::optional<AiLiveInformationPlugin>{
        demand(source->initialized,"Armament factory preceded object initialization");const auto* info=world.lookup(handle);
        demand(info&&info->object==&source->object(),"Armament factory received another actor's Information");
        demand(source->records.emplace(handle,Impl::Record{&world,info}).second,"Duplicate Armament Information");
        AiLiveInformationPlugin p;p.slot=4;
        p.update=[source,handle](float){source->resolve(handle);}; // setTime(float)->setTime(): original empty
        p.destroy=[source,handle]{demand(source->records.erase(handle)==1,"Armament Information destroyed twice");};return p;
    };return out;
}
void AiSoldierArmament::updateObject(){impl->initialize();}
AiSoldierArmament::WeaponsChanged AiSoldierArmament::observeWeaponsChanged(std::function<void()> callback){
    demand(bool(callback),"Missing Known weapons-change consumer");auto token=std::make_shared<std::function<void()>>(std::move(callback));impl->weaponsChanged.emplace_back(token);return token;
}
M4 AiSoldierArmament::fireTransformation(uint32_t h,int slot)const{
    const auto item=weapon(h,slot);demand(bool(item),"Fire pose requested for absent actual weapon");
    const auto& pose=item->item().objectPose();
    if(!pose.initialized())throw std::runtime_error(
        "Known firearm snapshot lacks persistent actual weapon-object pose: "+item->item().definition().name);
    // 0xeaf28 walks the actual weapon parent chain. Deselected items are
    // detached even when they remain in this soldier's registered weapon list;
    // their fireInCameraDof flag cannot borrow the current player's camera.
    if(pose.attachment()==HandWeaponObjectPose::Attachment::Soldier){
        demand(pose.parent()==&impl->object(),"HandFireArms pose belongs to another soldier generation");
        if(item->item().firearms().definition().fireInCameraDof){
            demand(bool(impl->binding.player),"Fire pose lacks actual actor/player association");
            const auto* player=impl->binding.player();
            if(player){
                demand(player->soldier() && &player->soldier()->state().object==&impl->object(),"Fire pose player belongs to another soldier generation");
                return impl->binding.actor->cameraObjectWorld();
            }
        }
    }
    return pose.worldTransform();
}
V3 AiSoldierArmament::firePosition(uint32_t h,int slot)const{return fireTransformation(h,slot).columns[3].xyz;}
bool AiSoldierArmament::initialized()const{return impl->initialized;}
const std::vector<AiUnitWeapon*>& AiSoldierArmament::weapons(uint32_t handle)const{impl->resolve(handle);return impl->weapons;}
std::shared_ptr<AiHandWeapon> AiSoldierArmament::weapon(uint32_t handle,int slot)const{impl->resolve(handle);return slot<0||slot>=8?nullptr:impl->slots[size_t(slot)];}
std::shared_ptr<AiHandWeapon> AiSoldierArmament::lastFiredWeapon(uint32_t handle)const{impl->resolve(handle);float newest=-1;std::shared_ptr<AiHandWeapon> selected;
    for(const auto& item:impl->slots)if(item&&newest<item->timeOfFiring()){newest=item->timeOfFiring();selected=item;}return selected;
}
int AiSoldierArmament::activeWeapon(uint32_t handle)const{impl->resolve(handle);const auto* inventory=impl->inventory();return std::max(-1,(inventory?inventory->selectedIndex():0)-1);}
void AiSoldierArmament::setActiveWeapon(uint32_t handle,int slot,int side){
    const auto& record=impl->resolve(handle);if(record.identity->side!=side)return;
    impl->requestedActive=slot>=0&&size_t(slot)<impl->slots.size()?slot:0;
}
int AiSoldierArmament::requestedActiveWeapon(uint32_t handle)const{impl->resolve(handle);return impl->requestedActive;}
bool AiSoldierArmament::isAntiAircraft(uint32_t handle)const{impl->resolve(handle);return impl->shared->values.isAntiAircraft;}
void AiSoldierArmament::rearm(uint32_t handle,float amount,int side,
    const std::function<AiWeaponRefillCallbacks(const HandWeaponState&)>& callbacks){
    const auto& record=impl->resolve(handle);if(side!=record.identity->side)return;
    for(const auto& item:impl->slots)if(item){demand(bool(callbacks),"Missing actual AI weapon refill callback provider");item->refillAmmo(amount,callbacks(item->item()));}
}
bool AiSoldierArmament::hasInformation(const AiLiveInformation& info)const{const auto i=impl->records.find(info.handle);return i!=impl->records.end()&&i->second.identity==&info&&i->second.world->lookup(info.handle)==&info;}
size_t AiSoldierArmament::informationCount()const{return impl->records.size();}
}
