// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_area_registry.hpp"
#include "ai_pathfinding_setup.hpp"
#include "ai_interpreter_setup.hpp"
#include "binary.hpp"
#include "conquest.hpp"
#include <cmath>

namespace bf {
namespace {
using Status=AiStartupCommandStatus;
AiStartupCommandResult applied(){return {Status::Applied,{}};}
void arity(const std::vector<std::string>& args,size_t n){
    demand(args.size()==n,"Incorrect strategic area argument count");
}
float number(const std::string& text){
    size_t end=0;const float value=std::stof(text,&end);
    demand(end==text.size()&&std::isfinite(value),"Invalid strategic area coordinate/value");
    return value;
}
int integer(const std::string& text){
    size_t end=0;const int value=std::stoi(text,&end);
    demand(end==text.size(),"Invalid strategic area integer");return value;
}
AiSpawnPosition position(const std::string& text){
    auto slash=text.find('/');
    demand(slash!=std::string::npos,"Expected strategic area position x/z");
    return {number(text.substr(0,slash)),number(text.substr(slash+1))};
}
int landingDirection(const std::string& value){
    constexpr std::array<const char*,4> names={"XMin","ZMin","XMax","ZMax"};
    for(size_t i=0;i<names.size();++i)
        if(value==names[i] || value=="LZ"+std::string(names[i]) || value==std::to_string(i))return int(i);
    return 4; // 723f28 also returns Undefined for an unrecognized token.
}
uint32_t mask(int bit){
    const auto shift=static_cast<uint32_t>(bit)&63;
    return shift<32 ? uint32_t(1)<<shift : 0;
}
}

int originalAiStrategicObjectType(const std::string& value){
    // 0x722224, exact std::string comparisons, including unused enum slots.
    static constexpr const char* names[]={nullptr,"Flank","Centre","Base","Close","Remote","AirSpawner",
        "LandSpawner","NavalSpawner","SoldierSpawner","StrongPoint","ChokePoint","Bridge","AirField",
        "SupplyPoint","Route","ControlPoint","North","West","South","East",nullptr,"Front","Safe","Enemy",nullptr,"Neutral"};
    for(size_t i=1;i<std::size(names);++i)if(names[i]&&value==names[i])return int(i);
    return 27;
}

int originalAiFindStrategicControlPoint(const ConquestCatalog& catalog,AiSpawnPosition corner,AiSpawnPosition centre){
    for(size_t i=0;i<catalog.points.size();++i){
        const auto p=catalog.points[i].position;
        if(p.x<corner[0]||p.z<corner[1])continue;
        const float highX=centre[0]+(centre[0]-corner[0]),highZ=centre[1]+(centre[1]-corner[1]);
        if(p.x>highX||p.z>highZ)continue;
        return int(i);
    }
    return -1;
}
const AiPathfindingSetup& AiStrategicAreaRegistry::pathfinding()const{
    auto* path=sources_.pathfinding ? sources_.pathfinding() : nullptr;
    demand(path!=nullptr,"Missing original pathfinding instance for strategic area");return *path;
}
const AiStrategicAreaRegistry::Area* AiStrategicAreaRegistry::named(const std::string& name)const{
    auto it=names_.find(name);return it==names_.end() ? nullptr : it->second;
}
const AiStrategicAreaRegistry::LandingZone* AiStrategicAreaRegistry::landingZoneAt(AiSpawnPosition p)const{
    // AILandingZoneManager::isInsideLandingZone tests every registered rectangle in creation order.
    for(const auto& zone:zones_){
        if(p[0]<zone->minimum[0]||p[1]<zone->minimum[1])continue;
        if(p[0]>zone->maximum[0]||p[1]>zone->maximum[1])continue;
        return zone.get();
    }
    return nullptr;
}
AiInterpreterSetup& AiStrategicAreaRegistry::settings()const{
    auto* owner=sources_.settings ? sources_.settings() : nullptr;
    demand(owner!=nullptr,"Missing original AISettings instance for strategic area");return *owner;
}
const std::vector<std::string>& AiStrategicAreaRegistry::vehicleGroups()const{return settings().vehicleGroups();}
AiStartupCommandResult AiStrategicAreaRegistry::create(const std::vector<std::string>& args){
    demand(args.size()==4||args.size()==5,"Incorrect strategic area create argument count");
    const auto corner=position(args[1]),centre=position(args[2]);
    const float temperature=number(args[3]);
    if(names_.count(args[0])){active_=nullptr;return applied();} // manager returns false, invalidating active
    auto spatial=originalAiStrategicAreaSpatial(corner,centre,temperature);
    std::vector<AiSpawnPosition> positions(pathfinding().maps().size());
    for(size_t i=0;i<pathfinding().maps().size();++i)positions.at(i)=centre;
    auto owner=std::make_unique<Area>(args[0],std::move(spatial),int(vehicleGroups().size()));
    auto& area=*owner;
    area.orderPositions=std::move(positions);
    for(auto& objects:area.groupWeightedObjects)objects.resize(area.runtime.groupDirty[0].size());
    for(auto& connections:area.groupConnections)connections.resize(area.runtime.groupDirty[0].size());
    for(auto& distances:area.groupDistances)distances.resize(area.runtime.groupDirty[0].size());
    if(!categories_.empty()){
        auto it=categoryIndex_.find(args.size()==5 ? args[4] : "");
        demand(it!=categoryIndex_.end(),"Original strategic category lookup has no registered entry");
        area.category=it->second;
    }
    area.runtime.objectId=int(inventory_.size());
    owners_.push_back(std::move(owner));
    inventory_.push_back(&area.runtime);
    for(size_t i=0;i<categorySlots_.size();++i)
        categorySlots_[i].push_back(i==size_t(area.category) ? &area.runtime : nullptr);
    names_.emplace(area.name,&area);
    active_=&area;
    return applied();
}

AiStartupCommandResult AiStrategicAreaRegistry::dispatch(const AiStartupCommand& c){
    const auto name=canonical(c.name);const auto& args=c.args;
    try{
        if(name=="aisettings.createvehiclegroup"||name=="aisettings.addvehicletovehiclegroup")
            return settings().dispatch(c);
        if(name=="ailandingzone.createlandingzone"){
            arity(args,4);
            auto zone=std::make_unique<LandingZone>();
            zone->name=args[0];zone->id=int(zones_.size());
            zone->minimum=position(args[1]);zone->maximum=position(args[2]);
            zone->direction=landingDirection(args[3]);
            for(size_t n=0;n<2;++n)if(zone->minimum[n]>zone->maximum[n])std::swap(zone->minimum[n],zone->maximum[n]);
            auto* current=zone.get();
            zones_.push_back(std::move(zone));
            activeZone_=current;
            zoneNames_.emplace(current->name,current); // insert retains the first duplicate mapping
            return applied();
        }
        if(name.rfind("aistrategicarea.",0)!=0)return {};
        const auto verb=name.substr(16);
        if(verb=="create")return create(args);
        if(verb=="createnewcategory"){
            arity(args,1);const auto index=int(categories_.size());
            categories_.push_back(args[0]);categoryIndex_.emplace(args[0],index);
            categorySlots_.emplace_back(inventory_.size(),nullptr);return applied();
        }
        if(verb=="attachlandingzone"){
            arity(args,1);
            auto found=zoneNames_.find(args[0]);
            if(found==zoneNames_.end())return applied(); // native diagnostic string discarded by wrapper
            demand(active_,"Cannot attach a landing zone without the active area");
            active_->landingZones.push_back(found->second);
            return applied();
        }
        if(verb=="addlandingzoneunit"){
            arity(args,1);
            const int type=settings().vehicle(args[0]);
            demand(active_,"Cannot register a landing zone unit without the active area");
            active_->landingZoneUsers|=mask(type);
            return applied();
        }
        if(verb=="setactive"){
            arity(args,1);auto it=names_.find(args[0]);active_=it==names_.end() ? nullptr : it->second;return applied();
        }
        if(verb=="setorderposition"){
            arity(args,2);const auto point=position(args[1]);
            if(!active_)return applied();
            demand(bool(sources_.pathfinding),"Missing original published pathfinding lookup");
            auto* path=sources_.pathfinding();
            if(!path)return applied();
            const int index=path->vehicleIndex(args[0]);
            if(index!=-1&&pathfinding().isValidPosition(index,point)&&size_t(index)<pathfinding().maps().size())
                active_->orderPositions.at(size_t(index))=point;
            return applied(); // typed console handled the call, even when the method returned false
        }
        if(verb=="addneighbour"){
            arity(args,1);auto it=names_.find(args[0]);
            if(it==names_.end())return applied();
            demand(active_!=nullptr,"Original addNeighbour has no active area");
            active_->runtime.neighbours.push_back(&it->second->runtime);
            it->second->runtime.neighbouringObjects.push_back(&active_->runtime);return applied();
        }
        if(verb=="addobjecttypeflag"){
            arity(args,1);const auto flag=originalAiStrategicObjectType(args[0]);
            if(!active_||flag==27)return applied();
            active_->runtime.objectTypeFlags|=mask(flag);
            if(flag==16){
                demand(bool(sources_.controlPointAt),"Missing original BFEnvironment control point lookup");
                const auto& spatial=active_->runtime.spatial;
                active_->runtime.controlPointId=sources_.controlPointAt(spatial.corner,spatial.sidePosition[0]);
            }
            return applied();
        }
        if(verb!="setside"&&verb!="settakeable"&&verb!="vehiclesearchradius"&&
           verb!="addallowedvehiclegroup"&&verb!="addexpelledunit")return {};
        arity(args,verb=="settakeable" ? 2 : 1);
        demand(active_!=nullptr,"Missing active strategic area");
        if(verb=="setside"){
            const int side=integer(args[0]);
            if(side==1||side==2){
                active_->initialStatuses={side==1 ? 0 : 1,side==1 ? 1 : 0};
                for(size_t i=0;i<2;++i)active_->runtime.sides[i].status=active_->initialStatuses[i];
            }else active_->initialStatuses={2,2};
        }else if(verb=="settakeable"){
            const int side=integer(args[0]);
            demand(side==1||side==2,"Invalid strategic area takeable side");
            demand(args[1]=="0"||args[1]=="1","Invalid strategic area takeable boolean");
            active_->runtime.takeable[size_t(side-1)]=args[1]=="1";
        }else if(verb=="vehiclesearchradius"){
            active_->runtime.spatial.vehicleSearchRadius=number(args[0]);
        }else if(verb=="addallowedvehiclegroup"){
            const auto bit=mask(settings().vehicleGroup(args[0]));
            if(active_->allowedGroups==UINT32_MAX)active_->allowedGroups=0;
            active_->allowedGroups|=bit;
        }else{
            active_->expelledUnits|=mask(settings().vehicle(args[0]));
        }
        return applied();
    }catch(const std::exception& e){return {Status::Rejected,e.what()};}
}
}
