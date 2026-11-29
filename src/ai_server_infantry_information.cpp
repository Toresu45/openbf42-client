// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_infantry_information.hpp"
#include "ai_infantry_encounter_sight.hpp"
#include "ai_cover_selection.hpp"
#include "ai_server_vehicle_positions.hpp"
namespace bf {
uint32_t AiServerInfantryInformation::handle(void* entry)const{
    if(auto* real=world_.information().identify(entry))return real->handle;
    auto& observers=world_.knowledge().world();auto* info=observers.identify(entry);
    demand(info,"Strategic view requires a published Information generation");
    const auto h=observers.getInformation(info->object(),info->observerSide());
    demand(observers.lookup(h)==info,"Observer lost the published strategic Information");
    return h;
}
AiKnownInformation& AiServerInfantryInformation::known(uint32_t h)const{
    auto* info=world_.knowledge().world().lookup(h);
    demand(info,"Strategic view lost its Known generation");return *info;
}
ObjectNode& AiServerInfantryInformation::object(uint32_t h)const{
    if(auto* real=world_.information().lookup(h))return *real->object;
    return known(h).object();
}
AiServerVehiclePositions* AiServerInfantryInformation::vehicle(ObjectNode& node)const{
    return vehicles_?vehicles_(node):nullptr;
}
uint32_t AiServerInfantryInformation::secondary(uint32_t h,int& cursor,int side)const{
    auto& node=object(h);auto* hull=vehicle(node);
    if(hull){
        auto& position=hull->position(node);
        if(position.isPrimary()&&cursor>=0&&size_t(cursor)<position.secondaries.size()){
            auto* child=position.secondaries[size_t(cursor++)];
            return child?hull->informationForSide(child->object,side):UINT32_MAX;
        }
    }
    // A soldier and admitted scenery have proven empty arrays. The base
    // iterator of a SecondaryReal also returns null and writes -1.
    cursor=-1;return UINT32_MAX;
}
const AiInformationUnitState& AiServerInfantryInformation::strengths(uint32_t h)const{
    auto& node=object(h);auto* hull=vehicle(node);
    if(world_.information().lookup(h)){
        if(hull)return hull->unit(node).information(h);
        return world_.primary().unit(node).information(h);
    }
    if(hull)return hull->knownUnit(h);
    return world_.knowledge().unit(h).state();
}
AiAreaInformation AiServerInfantryInformation::area(void* entry){
    return areaFor(handle(entry));
}
AiAreaInformation AiServerInfantryInformation::areaFor(uint32_t h){
    auto* real=world_.information().lookup(h);auto& node=object(h);
    AiAreaInformation view;
    view.types=real?real->types:known(h).types();view.flags=real?real->flags:known(h).flags();
    view.temperature=real?real->temperature:known(h).temperature();
    view.security=[this,h]{if(world_.information().lookup(h))return 1.f;
        return known(h).security([this]{return world_.time();});};
    view.side=[this,h]{if(auto* r=world_.information().lookup(h))return r->side;return known(h).side();};
    view.nextSecondary=[this,h](int& cursor,int side){return secondary(h,cursor,side);};
    view.firstSecondary=[this,h](int& cursor,int side){cursor=0;return secondary(h,cursor,side);};
    if(auto* hull=vehicle(node)){
        auto& position=hull->position(node);
        if(view.flags&1u)view.physicalStrengthType=[this,h]{
            auto& n=object(h);auto* v=vehicle(n);demand(v,"Vehicle Physical lost its owner");
            if(world_.information().lookup(h))return v->physical(n).strengthType(h);
            return v->physical(n).objectStrengthType();
        };
        if(!(view.flags&8u))return view;
        demand(bool(position.definition.plugins[3]),"Vehicle Unit Information lacks its object plugin");
        view.occupied=[this,h]{
            auto& n=object(h);auto* v=vehicle(n);demand(v&&occupiedPco_,"Vehicle Unit lacks its live PCO occupancy source");
            const auto& graph=v->graph();
            for(auto* parent=&n;parent;parent=parent->parent){
                auto index=graph.findIndex(*parent);
                if(index&&graph.model.nodes[*index].type=="playercontrolobject")return occupiedPco_(*parent);
            }
            throw std::runtime_error("Vehicle Unit has no original player-control object ancestor");
        };
    }else if(world_.primary().identity(node)){
        view.occupied=[this,h]{return occupied_(object(h));};
        view.physicalStrengthType=[this,h]{if(auto* r=world_.information().lookup(h))return world_.primary().physical(*r->object).strengthType(h);
            return world_.knowledge().physical(h).strengthType();};
    }else{
        auto* cover=real&&sight_?sight_->coverInfo(*real):nullptr;
        demand(cover&&!(view.flags&8u),"Strategic Information lacks its actual object-plugin bindings");
        view.physicalStrengthType=cover->strengthType;return view;
    }
    view.battleStrength=[this,h]()->const auto&{return strengths(h).battle;};
    view.strategicStrength=[this,h]()->const auto&{return strengths(h).strategic;};
    return view;
}
const AiStrategicInformation* AiServerInfantryInformation::unit(void* entry){
    if(!entry)return nullptr;
    const auto h=handle(entry);auto view=areaFor(h);
    auto& unit=units_[h];unit.unitType=bool(view.types&8);
    unit.side=view.side;unit.security=view.security;unit.occupied=view.occupied;
    unit.battleStrengths=view.battleStrength;unit.physicalStrengthType=view.physicalStrengthType;
    unit.firstSecondaryIterator=[this,h]{
        auto& n=object(h);auto* v=vehicle(n);
        return v&&!v->position(n).isPrimary()?-1:0;
    };
    unit.nextSecondary=[this,h](int& cursor,int side)->const AiStrategicInformation*{
        return this->unit(world_.information().handles().lookup(secondary(h,cursor,side)));
    };
    return &unit;
}
const AiSoundEmitter* AiServerInfantryInformation::sound(ObjectNode& root){
    if(!world_.primary().identity(root))return nullptr;
    const auto* info=world_.information().information(root);
    demand(info,"Occupied soldier lacks entered Information");const auto h=info->handle;
    auto it=sound_.try_emplace(h,h,world_.information(),world_.primary(),world_.knowledge()).first;
    return &it->second.source;
}
const AiHearingInformation* AiServerInfantryInformation::hearing(uint32_t h){
    const auto* r=world_.information().lookup(h);
    const auto* k=r?nullptr:world_.knowledge().world().lookup(h);
    if(!r&&!k){heard_.erase(h);return nullptr;}
    auto& node=r?*r->object:k->object();
    auto* hardware=vehicle(node);
    const auto* source=hardware?&hardware->sound(node):sound(node);
    demand(source,"Hosted hearing requires the emitting or listening equipment's AI object");
    const auto* generation=world_.information().handles().lookup(h);
    auto& record=heard_[h];if(record.generation==generation)return &record.view;
    record={};record.generation=generation;
    auto& v=record.view;v.handle=h;v.types=r?r->types:k->types();const auto flags=r?r->flags:k->flags();
    v.position=[r,k]{auto p=r?r->position():k->position();return V3{p[0],p[1],p[2]};};
    v.actualObjectPosition=[&node]{return node.worldPosition();};
    if(k)v.setConfidenceTime=[this,h](double t,float c){world_.knowledge().world().setTime(h,t,c);};
    else v.setConfidenceTime=[this,&node](double t,float){world_.information().updateInformationTime(node,float(t));};
    if(flags&4u){
        v.mobile=&record.mobile;
        record.mobile.objectTemplate=[this,hardware,&node]()->const AiMobileProperty&{
            return hardware?hardware->mobile().objectProperty():world_.primary().mobile(node).objectProperty();};
        record.mobile.speedMagnitude=[this,hardware,&node,h,r]{
            if(hardware){
                if(r)return hardware->mobile().speedMagnitude(h);
                const auto p=hardware->knownVelocity(h);return float(std::sqrt(double(std::fma(p.z,p.z,std::fma(p.x,p.x,p.y*p.y)))));
            }
            return r?world_.primary().mobile(node).speedMagnitude(h):world_.knowledge().mobile(h).speedMagnitude();
        };
        // IPIMobileKnown forwards sound radius to its source. Speed above is observed.
        record.mobile.soundSphereRadius=[source]{return source->mobile()->soundSphereRadius();};
    }
    if(flags&0x10u)v.lastFiredWeapon=[source]{return source->armament()->lastFiredWeapon();};
    if(v.types&0x400000u)v.actualSoldierPose=[this,&node]{
        return int(originalAiObjectSoldierPose(true,int(world_.primary().actor(node).pose())));};
    return &v;
}
void AiServerInfantryInformation::bind(AiHostInformationServices& out){
    out.types=[this](void* p){if(auto* r=world_.information().identify(p))return r->types;
        auto* k=world_.knowledge().world().identify(p);demand(k,"Unknown Information types");return k->types();};
    out.security=[this](void* p)->double{if(world_.information().identify(p))return 1.;
        auto* k=world_.knowledge().world().identify(p);demand(k,"Unknown Information security");return k->security([this]{return world_.time();});};
    out.unit=[this](void* p){return unit(p);};
    out.areaInformation=[this](void* p){return area(p);};
    out.position=[this](void* p){if(auto* r=world_.information().identify(p))return r->position();
        auto* k=world_.knowledge().world().identify(p);demand(k,"Unknown Information position");return k->position();};
    out.basicTemperature=[this](void* p){if(auto* r=world_.information().identify(p))return r->basicTemperature;
        auto* k=world_.knowledge().world().identify(p);demand(k,"Unknown basic temperature");return k->basicTemperature();};
    out.mobileMaxSpeed=[this](void* p){
        const auto h=handle(p);auto& n=object(h);auto* v=vehicle(n);
        if(auto* r=world_.information().lookup(h)){
            if(v)return v->mobile().maximumSpeed(h);
            return world_.primary().mobile(*r->object).maximumSpeed(h);
        }
        if(v){demand(known(h).flags()&4u,"Known vehicle lacks Mobile Information");
            return v->mobile().objectProperty().maxSpeed;}
        return world_.knowledge().mobile(h).maximumSpeed();
    };
    out.setTemperature=[this](void* p,float value){if(auto* r=world_.information().identify(p)){
            world_.information().setTemperature(r->handle,r,value);return;}
        auto* k=world_.knowledge().world().identify(p);demand(k,"Unknown temperature destination");k->setTemperature(value);};
}
}
