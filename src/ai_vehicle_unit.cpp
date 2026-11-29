// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_unit.hpp"
#include "vehicle_registered_weapons.hpp"

namespace bf {
struct AiVehicleUnit::Impl {
    VehicleCollisionGraph& graph;
    size_t owner;
    std::shared_ptr<AiUnitTemplateState> shared;
    AiVehicleUnitServices services;
    struct Record {
        AiLiveInformationWorld& world;
        const AiLiveInformation& identity;
        AiInformationUnitState values;
    };
    std::map<uint32_t,Record> records;
    AiUnitRuntime unit;
    bool initialized=false;

    Impl(VehicleCollisionGraph& graph,size_t owner,std::shared_ptr<AiUnitTemplateState> shared,AiVehicleUnitServices services)
        :graph(graph),owner(owner),shared(std::move(shared)),services(std::move(services)){
        demand(graph.model.nodes.at(owner).type=="playercontrolobject","Vehicle Unit requires an actual PCO");
        validate();
    }
    void validate()const{
        demand(shared && shared->declaration && !shared->declaration->retired,"Vehicle Unit lost its shared declaration");
    }
    void initialize(){
        validate();
        AiUnitObject current;current.playerControlObject=true;
        current.visitRegisteredWeapons=[this](const AiUnitObject::WeaponVisitor& visit){
            forEachMountedWeapon(graph,owner,[&](size_t node,const std::string&){
                demand(bool(services.weapon),"Vehicle Unit requires IWeapon query for its registered weapon");
                visit(services.weapon(node));
            });
        };
        originalAiInitializeUnit(unit,shared->values,current);
        initialized=true;
    }
    Record& resolve(uint32_t h){
        auto i=records.find(h);
        demand(i!=records.end() && i->second.world.lookup(h)==&i->second.identity,"Vehicle Unit Information generation expired");
        return i->second;
    }
    AiInformationUnitProviders providers(uint32_t h){
        auto& record=resolve(h);
        AiInformationUnitProviders p;
        p.hasArmament=bool(record.identity.flags & 16u);
        if(p.hasArmament)p.weapons=[this,h]() -> const std::vector<AiUnitWeapon*>&{
            demand(bool(services.armamentWeapons),"Vehicle Unit requires its published Armament weapons");
            return services.armamentWeapons(h);
        };
        p.unit=[this]() -> const AiUnitRuntime& {return unit;};
        p.templateAmmunition=[this]{return uint32_t(shared->values.ammunition);};
        p.physicalHealth=[this,h]{
            demand(bool(services.physicalHealth),"Vehicle Unit requires its actual Information Physical");
            return services.physicalHealth(resolve(h).identity);
        };
        return p;
    }
    void setTime(uint32_t h,double time){
        auto& record=resolve(h);
        originalAiUpdateInformationUnitAt(record.values,time,providers(h));
    }
};
AiVehicleUnit::AiVehicleUnit(VehicleCollisionGraph& graph,size_t owner,std::shared_ptr<AiUnitTemplateState> shared,
        AiVehicleUnitServices services):impl_(std::make_shared<Impl>(graph,owner,std::move(shared),std::move(services))){}
void AiVehicleUnit::updateObject(){impl_->initialize();}
AiLiveObjectPlugin AiVehicleUnit::livePlugin(AiLiveInformationWorld& world,std::function<double()> time){
    demand(bool(time),"Vehicle Unit requires the AI timer");
    auto src=impl_;
    AiLiveObjectPlugin out;
    out.initialize=[src]{src->initialize();};
    out.positionChanged=[]{}; // inherited AIObjectPlugIn::positionChanged
    out.createInformation=[src,&world,time=std::move(time)](uint32_t h)->std::optional<AiLiveInformationPlugin>{
        const auto* info=world.lookup(h);
        demand(src->initialized && info && info->object==&src->graph.nodes[src->owner]->object,
            "Vehicle Unit factory requires its initialized PCO and live Information");
        demand(src->records.try_emplace(h,Impl::Record{world,*info,{}}).second,"Duplicate vehicle Unit generation");
        try{
            auto& record=src->resolve(h);
            originalAiInitializeInformationUnitAt(record.values,time,src->providers(h));
        }catch(...){src->records.erase(h);throw;}
        AiLiveInformationPlugin result;
        result.slot=3;
        auto key=std::make_shared<uint32_t>(h);
        result.update=[src,key](float t){src->setTime(*key,t);};
        result.destroy=[src,key]{demand(src->records.erase(*key)==1,"Vehicle Unit destroyed twice");};
        result.rebindHandle=[src,key](uint32_t destination){auto node=src->records.extract(*key);demand(!node.empty(),"Unit migration lost retained record");node.key()=destination;demand(src->records.insert(std::move(node)).inserted,"Unit destination collision");*key=destination;};
        return result;
    };
    return out;
}
void AiVehicleUnit::preliminary(uint32_t h){
    auto& record=impl_->resolve(h);
    const float health=impl_->providers(h).physicalHealth();
    record.values.factor=originalAiInformationUnitFactor(record.values.ammoFraction,health);
}
void AiVehicleUnit::setTime(uint32_t h,double time){impl_->setTime(h,time);}
const AiUnitRuntime& AiVehicleUnit::runtime()const{return impl_->unit;}
AiUnitRuntime& AiVehicleUnit::armamentUnit(){return impl_->unit;}
const AiInformationUnitState& AiVehicleUnit::information(uint32_t h)const{return impl_->resolve(h).values;}
const AiUnitProperty& AiVehicleUnit::objectProperty()const{impl_->validate();demand(impl_->initialized,"Unit property before init");return impl_->shared->values;}
const AiUnitProperty& AiVehicleUnit::property(uint32_t h)const{impl_->resolve(h);impl_->validate();return impl_->shared->values;}
bool AiVehicleUnit::hasInformation(const AiLiveInformation& info)const{
    auto i=impl_->records.find(info.handle);
    return i!=impl_->records.end() && &i->second.identity==&info && i->second.world.lookup(info.handle)==&info;
}
uint32_t AiVehicleUnit::templateAmmunition(uint32_t h)const{return uint32_t(property(h).ammunition);}
}
