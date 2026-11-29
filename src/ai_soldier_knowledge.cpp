// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_soldier_knowledge.hpp"
namespace bf {
struct AiSoldierKnowledge::Impl {
    struct Record {
        AiKnownInformation* information=nullptr;
        std::unique_ptr<AiKnownSoldierPhysical> physical;
        std::unique_ptr<AiKnownSoldierMobile> mobile;
        std::unique_ptr<AiKnownSoldierUnit> unit;
        std::unique_ptr<AiKnownSoldierArmament> armament;
    };
    AiLiveInformationWorld& live;AiSoldierPrimaryWorld& primary;
    AiSoldierKnowledgeServices services;
    std::map<uint32_t,std::weak_ptr<Record>> records;
    // Declared last: its callbacks retire all snapshots before services/maps.
    AiKnownInformationWorld known;
    Impl(AiLiveInformationWorld& l,AiSoldierPrimaryWorld& p,AiSoldierKnowledgeServices s):
        live(l),primary(p),services(std::move(s)),known(l,services.numberOfSides){}
    std::shared_ptr<Record> get(uint32_t handle)const {
        auto* info=known.lookup(handle);demand(info,"Soldier knowledge requires a current observer-side generation");
        const auto it=records.find(handle);demand(it!=records.end(),"Soldier knowledge has no concrete factories");
        auto record=it->second.lock();demand(record&&record->information==info,"Soldier knowledge component generation expired");return record;
    }
};
AiSoldierKnowledge::AiSoldierKnowledge(AiLiveInformationWorld& live,AiSoldierPrimaryWorld& primary,AiSoldierKnowledgeServices services):
    impl(std::make_unique<Impl>(live,primary,std::move(services))){}
AiSoldierKnowledge::~AiSoldierKnowledge()=default;
void AiSoldierKnowledge::attachEntered(ObjectNode& object){
    const auto* attachment=impl->live.attached(object);
    demand(impl->primary.identity(object)&&attachment&&attachment->side>0&&impl->live.initialized(object)&&impl->live.information(object),
        "Soldier knowledge attachment requires actual initialized team-assigned PrimaryReal");
    auto& services=impl->services;AiKnownInformationProviders p;
    p.time=services.time;p.addToGrid=services.addToGrid;p.removeFromGrid=services.removeFromGrid;
    p.safeRemoveFromGrid=services.safeRemoveFromGrid;p.addAndUpdateGrid=services.addAndUpdateGrid;
    // createInformation visits object slots 1..5. Physical publishes Info0,
    // Unit is constructed before Armament, and Known Control returns null.
    p.plugins[1]=[this,&object](AiKnownInformation& info,uint32_t handle)->std::optional<AiKnownOwnedPlugin>{
        const auto* source=impl->live.information(object);demand(source,"Known Soldier lost its own-side Real source");
        auto record=std::make_shared<Impl::Record>();record->information=&info;
        record->physical=std::make_unique<AiKnownSoldierPhysical>(info,impl->live,*source,
            impl->primary.physical(object),impl->primary.mobile(object),impl->services.time);
        // Replace an expired weak entry after failed construction or reuse.
        const auto old=impl->records.find(handle);demand(old==impl->records.end()||old->second.expired(),"Duplicate Soldier Known component generation");
        impl->records[handle]=record;
        return AiKnownOwnedPlugin{0,[record](AiKnownInformationServices& s){record->physical->bind(s);},
            [this,record,handle]{record->physical.reset();impl->records.erase(handle);}};
    };
    p.plugins[2]=[this,&object](AiKnownInformation& info,uint32_t handle)->std::optional<AiKnownOwnedPlugin>{
        auto record=impl->get(handle);const auto* source=impl->live.information(object);demand(source,"Known Mobile source missing");
        record->mobile=std::make_unique<AiKnownSoldierMobile>(info,impl->live,*source,impl->primary.mobile(object),impl->services.time,impl->services.sectorInformation);
        return AiKnownOwnedPlugin{2,[record](AiKnownInformationServices& s){record->mobile->bind(s);},[record]{record->mobile.reset();}};
    };
    p.plugins[3]=[this,&object](AiKnownInformation& info,uint32_t handle)->std::optional<AiKnownOwnedPlugin>{
        auto record=impl->get(handle);const auto* source=impl->live.information(object);demand(source&&record->physical,"Known Unit requires prior actual Physical");
        record->unit=std::make_unique<AiKnownSoldierUnit>(info,impl->live,*source,impl->primary.unit(object),*record->physical,impl->services.time);
        return AiKnownOwnedPlugin{3,[record](AiKnownInformationServices& s){record->unit->bind(s);},[record]{record->unit.reset();}};
    };
    p.plugins[4]=[this,&object](AiKnownInformation& info,uint32_t handle)->std::optional<AiKnownOwnedPlugin>{
        auto record=impl->get(handle);const auto* source=impl->live.information(object);demand(source&&record->unit,"Known Armament requires prior actual Unit");
        record->armament=std::make_unique<AiKnownSoldierArmament>(info,impl->live,*source,impl->primary.armament(object),impl->services.time);
        record->unit->bindArmament(*record->armament);
        return AiKnownOwnedPlugin{4,[record](AiKnownInformationServices& s){record->armament->bind(s);},[this,record,handle]{record->armament.reset();impl->records.erase(handle);}};
    };
    p.plugins[5]=[](AiKnownInformation&,uint32_t)->std::optional<AiKnownOwnedPlugin>{return {};}; // 0x658710
    impl->known.attachPrimary(object,std::move(p));
}
AiKnownInformationWorld& AiSoldierKnowledge::world(){return impl->known;}
const AiKnownInformationWorld& AiSoldierKnowledge::world()const{return impl->known;}
AiKnownSoldierPhysical& AiSoldierKnowledge::physical(uint32_t h)const{auto r=impl->get(h);demand(bool(r->physical),"Known Physical is not constructed");return *r->physical;}
AiKnownSoldierMobile& AiSoldierKnowledge::mobile(uint32_t h)const{auto r=impl->get(h);demand(bool(r->mobile),"Known Mobile is not constructed");return *r->mobile;}
AiKnownSoldierUnit& AiSoldierKnowledge::unit(uint32_t h)const{auto r=impl->get(h);demand(bool(r->unit),"Known Unit is not constructed");return *r->unit;}
AiKnownSoldierArmament& AiSoldierKnowledge::armament(uint32_t h)const{auto r=impl->get(h);demand(bool(r->armament),"Known Armament is not constructed");return *r->armament;}
}
