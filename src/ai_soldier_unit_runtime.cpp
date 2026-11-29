// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_soldier_unit_runtime.hpp"
#include "ai_physical_runtime.hpp"
#include "player_ownership.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiSoldierBinding AiSoldierBinding::owned(SoldierPlayerOwner& owner){
    auto* actor=owner.soldier();demand(actor,"Soldier plugin requires an actual actor generation");
    return forActor(owner,*actor);
}
AiSoldierBinding AiSoldierBinding::forActor(SoldierPlayerOwner& owner,SoldierPreview& actual){
    auto current=[&owner,root=&actual.state().object]{
        return owner.soldier() && &owner.soldier()->state().object==root;
    };
    return {&actual,[&owner,current]{return current()?&owner:nullptr;},
        [&owner,current]{return current()?owner.hand.inventory.get():nullptr;},
        [&owner,current]{return current()?AiSoldierKitAssociation{owner.hand.inventory.get(),owner.hand.kitRoot}:AiSoldierKitAssociation{};}};
}
AiUnitTemplateState::AiUnitTemplateState(std::shared_ptr<const AiTemplatePlugin> p):declaration(std::move(p)){
    demand(declaration&&declaration->type=="Unit"&&declaration->slot==3&&declaration->unit&&!declaration->retired,
        "Missing original Unit plugin declaration");values=*declaration->unit;
}
struct AiSoldierUnit::Impl {
    AiSoldierBinding binding;
    std::shared_ptr<AiUnitTemplateState> shared;const AiKitRegistry* kits;AiSoldierUnitServices services;
    AiUnitRuntime unit;bool initialized=false;
    struct Information {
        AiLiveInformationWorld* world;const AiLiveInformation* identity;AiSoldierPhysical* physical;
        AiInformationUnitState state;
    };
    std::map<uint32_t,Information> records;
    Impl(AiSoldierBinding b,std::shared_ptr<AiUnitTemplateState> s,const AiKitRegistry& k,AiSoldierUnitServices p):
        binding(std::move(b)),shared(std::move(s)),kits(&k),services(std::move(p)){}
    ObjectNode& object()const{return binding.actor->state().object;}
    void validate()const{
        demand(binding.actor&&object().templateClass==0x9493,"Soldier Unit requires an actual BFSoldier generation");
        demand(shared&&shared->declaration&&shared->declaration->unit&&!shared->declaration->retired,"Unit declaration lost");
    }
    void initialize(){
        validate();AiUnitObject input;input.playerControlObject=input.soldier=true;
        std::vector<AiUnitWeapon> weapons;
        if(!shared->values.initialized){
            demand(bool(binding.inventory),"Soldier Unit lacks actual actor weapon-list association");
            if(const auto* inventory=binding.inventory();inventory&&inventory->kit()){
                const auto& kit=*inventory->kit();
                weapons.reserve(kit.priority.size());
                // pickupKit -> ItemContainer.addItem -> BFSoldier.addWeapon
                // appends in authored child order, not the numeric item map.
                for(const int slot:kit.priority){
                    const auto found=inventory->items().find(slot);if(found==inventory->items().end())continue;
                    demand(bool(services.weaponBattleStrength),"Soldier Unit requires original AI weapon component/template query");
                    const auto& item=*found->second;auto strength=services.weaponBattleStrength(item);
                    AiUnitWeapon weapon;weapon.supportsAiWeapon=bool(strength);
                    if(strength){weapon.battleStrength=*strength;weapon.getAmmo=[&item]{return item.firearms().totalAmmo();};}
                    weapons.push_back(std::move(weapon));
                }
                for(auto& weapon:weapons)input.weapons.push_back(&weapon);
            }
        }
        // Template traversal happens before the separate actor Kit lookup.
        // A real empty PCO still seals the shared template with zero ammo.
        if(!shared->values.initialized)originalAiInitializeUnitTemplate(shared->values,input);
        demand(bool(binding.kit),"Soldier Unit lacks actual actor Kit association");
        const auto kit=binding.kit();
        if(kit.object){
            demand(kit.object->templateClass==kitTemplateClass,"Soldier Unit Kit ID resolved an unsupported object template");
            demand(kit.inventory&&kit.inventory->kit(),"Soldier Unit Kit object lacks its actual definition projection");
            input.kitObjectWithSimpleTemplate=true;
            if(const auto* aiKit=kits->named(kit.inventory->kit()->aiTemplate))input.kitStrategicStrength=aiKit->strategicStrength;
        }
        originalAiInitializeUnit(unit,shared->values,input);initialized=true;
    }
    Information& resolve(uint32_t handle){
        const auto found=records.find(handle);demand(found!=records.end(),"Unit Information is absent");auto& record=found->second;
        demand(record.world->lookup(handle)==record.identity&&record.identity->object==&object(),"Unit Information lost actual actor generation");return record;
    }
    AiInformationUnitProviders providers(uint32_t handle){
        auto& record=resolve(handle);AiInformationUnitProviders p;
        p.hasArmament=(record.identity->flags&(1u<<4))!=0;
        if(p.hasArmament){
            p.weapons=[this,handle]()->const std::vector<AiUnitWeapon*>&{
                demand(bool(services.armamentWeapons),"Soldier Unit requires actual IPIArmament weapon vector");
                return services.armamentWeapons(handle);
            };
        }
        p.templateAmmunition=[this]{return uint32_t(shared->values.ammunition);};
        p.physicalHealth=[this,handle]{return resolve(handle).physical->health(handle);};
        p.unit=[this]()->const AiUnitRuntime&{return unit;};return p;
    }
    void update(uint32_t handle,float time){auto& record=resolve(handle);originalAiUpdateInformationUnit(record.state,time,providers(handle));}
};
AiSoldierUnit::AiSoldierUnit(AiSoldierBinding binding,std::shared_ptr<AiUnitTemplateState> shared,const AiKitRegistry& kits,AiSoldierUnitServices services):
    impl(std::make_shared<Impl>(std::move(binding),std::move(shared),kits,std::move(services))){impl->validate();}
AiSoldierUnit::AiSoldierUnit(SoldierPlayerOwner& owner,std::shared_ptr<AiUnitTemplateState> shared,const AiKitRegistry& kits,AiSoldierUnitServices services):
    AiSoldierUnit(AiSoldierBinding::owned(owner),std::move(shared),kits,std::move(services)){}
AiLiveObjectPlugin AiSoldierUnit::livePlugin(AiLiveInformationWorld& world,AiSoldierPhysical& physical,std::function<double()> time){
    demand(bool(time),"Unit Information requires original AI timer");AiLiveObjectPlugin plugin;auto source=impl;
    plugin.initialize=[source]{source->initialize();};
    // Unit inherits the empty AIObjectPlugIn::positionChanged (vtable0x942f00).
    plugin.positionChanged=[]{};
    plugin.createInformation=[source,&world,&physical,time=std::move(time)](uint32_t handle)->std::optional<AiLiveInformationPlugin>{
        demand(source->initialized,"Unit factory preceded object initialization");
        const auto* info=world.lookup(handle);demand(info&&info->object==&source->object(),"Unit factory received another actor's Information");
        demand((info->flags&1u)&&physical.hasInformation(*info),"Unit Information requires the same actor's preceding Physical type0");
        demand(!source->records.count(handle),"Duplicate Unit Information generation");
        source->records.emplace(handle,Impl::Information{&world,info,&physical,{}});
        try{
            auto& record=source->resolve(handle);
            originalAiInitializeInformationUnit(record.state,[&]{return float(time());},source->providers(handle));
        }catch(...){source->records.erase(handle);throw;}
        // AIObjectUnit::createInformationPlugIn ignores its real/known flag;
        // both paths construct IPIUnit, whose actual getType is3.
        AiLiveInformationPlugin out;out.slot=3;out.update=[source,handle](float value){source->update(handle,value);};
        out.destroy=[source,handle]{demand(source->records.erase(handle)==1,"Unit Information destroyed twice");};return out;
    };return plugin;
}
void AiSoldierUnit::updateObject(){impl->initialize();}
void AiSoldierUnit::preliminary(uint32_t handle){
    auto& record=impl->resolve(handle);const float health=record.physical->health(handle);
    record.state.factor=originalAiInformationUnitFactor(record.state.ammoFraction,health);
}
void AiSoldierUnit::setTime(uint32_t handle,double time){
    auto& record=impl->resolve(handle);originalAiUpdateInformationUnitAt(record.state,time,impl->providers(handle));
}
bool AiSoldierUnit::initialized()const{return impl->initialized;}
const AiUnitRuntime& AiSoldierUnit::runtime()const{return impl->unit;}
AiUnitRuntime& AiSoldierUnit::armamentUnit(){return impl->unit;}
const AiInformationUnitState& AiSoldierUnit::information(uint32_t handle)const{return impl->resolve(handle).state;}
const AiUnitProperty& AiSoldierUnit::property(uint32_t handle)const{impl->resolve(handle);impl->validate();return impl->shared->values;}
bool AiSoldierUnit::hasInformation(uint32_t handle)const{const auto i=impl->records.find(handle);return i!=impl->records.end()&&i->second.world->lookup(handle)==i->second.identity;}
bool AiSoldierUnit::hasInformation(const AiLiveInformation& info)const{const auto i=impl->records.find(info.handle);return i!=impl->records.end()&&i->second.identity==&info&&i->second.world->lookup(info.handle)==&info;}
uint32_t AiSoldierUnit::templateAmmunition(uint32_t h)const{impl->resolve(h);return uint32_t(impl->shared->values.ammunition);}
size_t AiSoldierUnit::informationCount()const{return impl->records.size();}
}
