// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_environment_grids.hpp"
#include "binary.hpp"
#include <limits>
namespace bf { namespace {
int32_t integer(const std::string& s){
    size_t used=0;const auto value=std::stoll(s,&used);
    demand(used==s.size()&&value>=INT32_MIN&&value<=INT32_MAX,
        "Native settings admission requires a signed 32-bit integer");return int32_t(value);
}
}
void WorldMapSizeState::set(int32_t value,const InitializeGrid& initialize){
    // PPC fsubs rounds to float BEFORE fctiwz. Large odd integer values do
    // not survive unchanged in the integer WorldPref mirrors.
    const float rounded=float(value);
    demand(double(rounded)>=double(INT32_MIN)&&double(rounded)<2147483648.,
        "Native guard: original world-size fctiwz outside signed range");
    source_.reset();x_=rounded;integerX_=int32_t(rounded);z_=rounded;integerZ_=integerX_;
    demand(bool(initialize),"Console.worldSize requires actual ObjectManager grid initialization");
    initialize({{0,0},{x_,z_},7,{0,200,2000}});
}
AiStartupCommandResult WorldMapSizeState::dispatch(const AiStartupCommand& command,const InitializeGrid& initialize){
    const auto name=canonical(command.name);
    if(name!="console.worldsize"&&name!="console.setworldsize")return {};
    try{
        demand(command.args.size()==1,"Console.worldSize requires one signed integer setter argument");
        const auto value=integer(command.args[0]);
        // Keep source available during the actual dependent manager phase.
        set(value,[&](const WorldMapGridInitialization& p){source_=command.source;
            demand(bool(initialize),"Console.worldSize requires actual ObjectManager grid initialization");initialize(p);});
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
AiStartupCommandResult AiEnvironmentGridSettings::dispatch(const AiStartupCommand& command){
    const auto name=canonical(command.name);
    if(name!="aisettings.setnsides"&&name!="aisettings.setinformationgriddimension")return {};
    try{
        demand(command.args.size()==1,"AI grid setting requires one signed integer argument");
        const auto value=integer(command.args[0]);
        if(name=="aisettings.setnsides"){setSides(value);sidesSource_=command.source;}
        else{setDimension(value);dimensionSource_=command.source;}
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
AiEnvironmentGrids::AiEnvironmentGrids(const AiEnvironmentGridSources& sources,
    const AiInformationGridProviders& providers){
    demand(bool(sources.sideCount),"Missing original AISettings side-count getter");
    for(int32_t side=0;;++side){
        const auto count=sources.sideCount();
        // PPC addi wraps before the signed comparison. Keep its INT_MAX edge.
        const int64_t limit=count==INT32_MAX?int64_t(INT32_MIN):int64_t(count)+1;
        if(int64_t(side)>=limit)break;
        for(unsigned primary=0;primary<2;++primary){
            const bool capture=bool(sources.captureInformationGridDimension);
            const auto captured=capture?sources.captureInformationGridDimension():std::function<int32_t()>{};
            const auto& dimension=capture?captured:sources.informationGridDimension;
            demand(bool(sources.worldSizeX)&&bool(sources.worldSizeZ),"Missing original WorldPref size fields");
            const float x=sources.worldSizeX(),z=sources.worldSizeZ();
            demand(bool(dimension),"Missing original AISettings grid-dimension getter");
            // First virtual+38 return is held in r20 (height); second is r5
            // (width). Both WorldPref loads precede the first getter call.
            const auto height=dimension();
            const auto width=dimension();
            AiEnvironmentGridShape shape{width,height,{0,0},{x,z}};
            auto grid=std::make_unique<AiInformationGrid>(width,height,shape.origin,shape.extent,providers);
            grids_[primary].push_back({shape,std::move(grid)});
        }
        demand(side<INT32_MAX,"Native guard: original BFEnvironment side iteration overflow");
    }
}
AiEnvironmentGrids::~AiEnvironmentGrids(){
    releaseEntries();
}
void AiEnvironmentGrids::releaseEntries(){
    // Original subgroup teardown visits primary=true first, then false,
    // increasing side order. Native grid owners release their own containers.
    for(auto& entry:grids_[1])entry.grid.reset();
    for(auto& entry:grids_[0])entry.grid.reset();
}
const AiEnvironmentGridShape& AiEnvironmentGrids::shape(int side,bool primary)const{
    demand(side>=0&&size_t(side)<grids_[size_t(primary)].size(),"Native guard: BFEnvironment grid side outside allocated array");
    return grids_[size_t(primary)][size_t(side)].shape;
}
AiInformationGrid& AiEnvironmentGrids::grid(int side,bool primary){
    shape(side,primary);auto& grid=grids_[size_t(primary)][size_t(side)].grid;
    demand(bool(grid),"Native guard: BFEnvironment grid already destroyed");return *grid;
}
const AiInformationGrid& AiEnvironmentGrids::grid(int side,bool primary)const{
    shape(side,primary);const auto& grid=grids_[size_t(primary)][size_t(side)].grid;
    demand(bool(grid),"Native guard: BFEnvironment grid already destroyed");return *grid;
}
}
