// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_pathfinding_setup.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace bf { namespace {
std::string lower(std::string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
float number(const std::string& s){size_t n=0;float f=std::stof(s,&n);demand(n==s.size()&&std::isfinite(f),"Native AI guard: invalid numeric argument");return f;}
uint32_t integer(const std::string& s){size_t n=0;long long v=std::stoll(s,&n);demand(n==s.size()&&v>=INT32_MIN&&v<=UINT32_MAX,"Native AI guard: invalid 32-bit argument");return uint32_t(v);}
bool boolean(const std::string& s){demand(s=="0"||s=="1","Unsupported AI boolean spelling (admitted: 0/1)");return s=="1";}
void count(const AiStartupCommand& c,size_t n){demand(c.args.size()==n,"Incorrect AI command argument count");}
AiStartupCommandResult applied(){return {AiStartupCommandStatus::Applied,{}};}
std::vector<std::array<float,2>> points(const std::string& s){
    std::vector<std::array<float,2>> out;size_t begin=0;
    do{const auto end=s.find(',',begin);const auto item=s.substr(begin,end==std::string::npos?end:end-begin);const auto split=item.find('/');
        demand(split!=std::string::npos&&item.find('/',split+1)==std::string::npos,"Invalid AI spawn point (expected x/z)");
        out.push_back({number(item.substr(0,split)),number(item.substr(split+1))});
        if(end==std::string::npos)break;begin=end+1;
    }while(true);return out;
}
}
AiStartupCommandResult AiWorldMapSettings::dispatch(const AiStartupCommand& c){
    if(lower(c.name)!="aisettings.setworldmapsize")return {};
    try{count(c,2);const float a=number(c.args[0]),b=number(c.args[1]);x=a;z=b;return applied();}
    catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
AiWorldMapBits originalAiWorldMapBits(const AiWorldMapSettings& p){
    // AIMain 0x72f2dc..0x72f334: log(double), frsp on every log, fdivs,
    // fadds(0.1f), then fctiwz. This is not ceil/log2 or integer bit_width.
    auto bits=[](float f){demand(std::isfinite(f)&&f>0,"Native AI guard: positive finite world size required");
        const float divisor=float(std::log(2.0)),value=float(std::log(double(f)));
        const float rounded=float(float(value/divisor)+0.1f);
        demand(rounded>=0&&rounded<31,"Native AI guard: world map bits outside supported range");return uint32_t(rounded);};
    return {bits(p.x),bits(p.z)};
}
AiPathfindingSetup::AiPathfindingSetup(Vfs& v,std::string prefix,const AiWorldMapSettings& settings)
    :vfs_(v),prefix_(std::move(prefix)),bits_(originalAiWorldMapBits(settings)){}
AiPathfindingSetup::AiPathfindingSetup(Vfs& v,std::string prefix,uint32_t xBits,uint32_t zBits)
    :vfs_(v),prefix_(std::move(prefix)),bits_{xBits,zBits}{
    demand(xBits<31&&zBits<31,"Native AI guard: prepared MapPos bits outside supported range");
}
int AiPathfindingSetup::vehicleIndex(const std::string& name)const{
    for(size_t n=0;n<vehicles_.size();++n)if(vehicles_[n].name==name)return int(n);return -1;
}
bool AiPathfindingSetup::isVehicleUsed(int vehicle)const{
    if(vehicle==-1)return true;
    demand(vehicle>=0&&size_t(vehicle)<vehicles_.size(),"Native AI guard: Mobile search type outside catalog");
    // addSearchType's admitted native declaration links a local map and its
    // strategic catalog entry together. A missing strategic file keeps the
    // constructed map; this tests the declaration, not file-load success.
    return vehicles_[size_t(vehicle)].strategic.has_value();
}
bool AiPathfindingSetup::isValidPosition(int vehicle,std::array<float,2> point)const{
    if(vehicle==-1)return true;
    auto coordinate=[](float f){demand(std::isfinite(f)&&double(f)>=double(INT32_MIN)&&double(f)<=double(INT32_MAX),
        "Native AI guard: Mobile position outside signed conversion range");return uint32_t(int32_t(f));};
    const auto x=coordinate(point[0]),z=coordinate(point[1]);
    // 0x72bfb8 tests unscaled truncated coordinates against MapPos masks first.
    // AIMain supplies scale1, so the later fmuls/fctiwz yields the same words.
    if(x>=(1u<<bits_.x)||z>=(1u<<bits_.z))return false;
    demand(isVehicleUsed(vehicle)&&loaded_,"Native AI guard: Mobile validity requires actual loaded local map");
    const auto& search=strategic_.at(*vehicles_[size_t(vehicle)].strategic);
    const auto& map=loaded_->local.at(search.map);
    return map.level(search.level).pixel(x,z)==0;
}
bool AiPathfindingSetup::addSearchType(const std::string& name,uint32_t map,uint32_t level){
    if(map>=maps_.size()){
        if(map==UINT32_MAX)vehicles_.push_back({name,std::nullopt,5,0,{}});return false;
    }
    if(level<maps_[map].map.firstLevel)return false;
    std::vector<uint32_t> costs;for(uint32_t n=0;n<=maps_[map].map.lastLevel;++n)costs.push_back(maps_[map].map.lastLevel-n);
    for(size_t n=0;n<strategic_.size();++n)if(strategic_[n].map==map&&strategic_[n].level==level){
        vehicles_.push_back({name,n,5,level,std::move(costs)});return false;
    }
    const auto n=strategic_.size();strategic_.push_back({name,map,level});vehicles_.push_back({name,n,5,level,std::move(costs)});
    loaded_.reset();return true;
}
void AiPathfindingSetup::loadMaps(){
    std::vector<AiLocalMapDefinition> declarations;for(const auto& m:maps_)declarations.push_back(m.map);
    // A failed strategic file open retains all local maps and every preceding
    // strategic load. Later strategic maps keep their original ctor state.
    std::string missing;loaded_.reset();
    loaded_=AiNavigationMaps::load(vfs_,prefix_,bits_.x,bits_.z,declarations,strategic_,&missing);
    if(!missing.empty())throw std::runtime_error(missing);
}
AiSearchResult AiPathfindingSetup::strategicSearch(int resource,size_t vehicle,AiMapPosition start,AiMapPosition goal,float tolerance,double budget,const std::function<double()>& clock,bool resume){
    demand(resources_&&loaded_,"AI strategic search requires actual maps and resource pool");
    demand(vehicle<vehicles_.size()&&vehicles_[vehicle].strategic,"Native AI guard: search type has no strategic map");
    const auto index=*vehicles_[vehicle].strategic;const auto& type=strategic_.at(index);
    const auto& local=loaded_->local.at(type.map).level(type.level);
    auto valid=[&](AiMapPosition p){return p.x<(1u<<bits_.x)&&p.z<(1u<<bits_.z)&&local.pixel(p.x,p.z)==0;};
    if(!valid(start)||!valid(goal))return AiSearchResult::Failed;
    AiStrategicSearch query(loaded_->strategic.at(index),start,goal,tolerance);
    return resources_->resource(resource).perform(query,resume,budget,clock);
}
AiLocalSearchVehicle AiPathfindingSetup::localVehicle(size_t vehicle)const{
    demand(loaded_.has_value()&&vehicle<vehicles_.size()&&vehicles_[vehicle].strategic,"Native AI guard: local vehicle requires loaded search type");
    const auto& definition=vehicles_[vehicle];const auto& type=strategic_.at(*definition.strategic);
    auto snapshot=AiLocalSearchVehicle::original(loaded_->local.at(type.map),type.level);snapshot.setLevelCosts(definition.localLevelCosts);
    snapshot.strategicMap=&loaded_->strategic.at(*definition.strategic);return snapshot;
}
AiSearchResult AiPathfindingSetup::localSearch(int resource,size_t vehicle,AiMapPosition start,AiMapPosition goal,float tolerance,const AiLocalTerrain& terrain,double budget,const std::function<double()>& clock,bool resume){
    demand(resources_,"AI local search requires actual resource pool");auto snapshot=localVehicle(vehicle);
    auto valid=[&](AiMapPosition p){return p.x<(1u<<bits_.x)&&p.z<(1u<<bits_.z)&&snapshot.map->level(snapshot.minimumLevel).pixel(p.x,p.z)==0;};
    if(!valid(start)||!valid(goal))return AiSearchResult::Failed;
    if(resume)return resources_->resource(resource).resume(budget,clock);
    AiLocalSearch query(std::move(snapshot),terrain,start,goal,tolerance);
    return resources_->resource(resource).perform(query,false,budget,clock);
}
AiSearchResult AiPathfindingSetup::restrictedLocalSearch(int resource,size_t vehicle,AiMapPosition& start,AiMapPosition goal,float tolerance,
    const std::vector<AiLocalRestriction>& restrictions,const AiLocalTerrain& terrain,double budget,const std::function<double()>& clock,bool resume,AiLocalProjectionTrace* trace){
    // 0x72cefc skips ALL fresh query initialization on resume. The retained
    // AStar clone keeps its old restrictions even if the caller's list changes.
    if(resume||restrictions.empty())return localSearch(resource,vehicle,start,goal,tolerance,terrain,budget,clock,resume);
    demand(resources_,"AI restricted local search requires actual resource pool");auto snapshot=localVehicle(vehicle);
    auto valid=[&](AiMapPosition p){return p.x<(1u<<bits_.x)&&p.z<(1u<<bits_.z)&&snapshot.map->level(snapshot.minimumLevel).pixel(p.x,p.z)==0;};
    if(!valid(start)||!valid(goal))return AiSearchResult::Failed;
    auto query=AiLocalSearch::restricted(std::move(snapshot),terrain,start,goal,tolerance,restrictions,trace);
    if(!query)return AiSearchResult::Failed;
    return resources_->resource(resource).perform(*query,false,budget,clock);
}
AiStartupCommandResult AiPathfindingSetup::dispatch(const AiStartupCommand& c){
    const auto name=lower(c.name);const auto& a=c.args;
    try{
        if(name=="ai.addsearchmap"){
            demand(a.size()>=8&&a.size()<=10,"Incorrect addSearchMap argument count");AiSearchMapSetup m;
            m.map={a[0],a.size()>8?integer(a[8]):0,a.size()>9?integer(a[9]):2};
            m.water=boolean(a[1]);m.waterDepth=number(a[2]);m.maxSlope=number(a[3]);m.brush=number(a[4]);m.lowClip=number(a[5]);m.highClip=number(a[6]);m.considerAiTypes=boolean(a[7]);
            demand(m.map.firstLevel<=m.map.lastLevel&&m.map.lastLevel<25,"Native AI guard: invalid map-level allocation");
            maps_.push_back(std::move(m));loaded_.reset();return applied();
        }
        if(name=="ai.addsearchtype"){
            // Console wrapper 0x774528: one, two or three arguments. Omitted
            // map AND minimum level are UINT_MAX (not zero). A null-map type
            // still occupies its authored vehicle-number slot.
            demand(a.size()>=1&&a.size()<=3,"Incorrect addSearchType argument count");
            addSearchType(a[0],a.size()>1?integer(a[1]):UINT32_MAX,a.size()>2?integer(a[2]):UINT32_MAX);return applied();
        }
        if(name=="ai.setmapspawnpoints"){
            count(c,2);const auto index=integer(a[0]);auto p=points(a[1]);if(index<maps_.size())maps_[index].spawnPoints=std::move(p);return applied();
        }
        if(name=="ai.setsmoothing"||name=="ai.setsmoothinglevel"){
            count(c,2);const auto index=integer(a[0]);auto value=integer(a[1]);
            if(index<vehicles_.size()&&vehicles_[index].strategic){auto& vehicle=vehicles_[index];
                if(name=="ai.setsmoothing")vehicle.smoothing=value;
                else {const auto& type=strategic_[*vehicle.strategic];value=std::max(value,type.level);value=std::min(value,maps_[type.map].map.lastLevel);vehicle.smoothingLevel=value;}}
            return applied();
        }
        if(name=="ai.loadmaps"){count(c,0);loadMaps();return applied();}
        if(name=="ai.numastarresources"&&resources_){count(c,1);resources_->resize(integer(a[0]));return applied();}
        // Do not mark ai.init, unbound resource service or authored misspellings as
        // handled: their missing native consumers must remain visible.
        return {};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}
