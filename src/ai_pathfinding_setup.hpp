// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_navigation.hpp"
#include "ai_startup.hpp"
#include "ai_astar.hpp"
#include "ai_local_search.hpp"
#include <optional>
namespace bf {
// AISettings constructor and setWorldMapSize. AIMain snapshots these values
// before constructing AIPathfinding; later settings writes do not resize maps.
struct AiWorldMapSettings {
    float x=0,z=0;
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
struct AiWorldMapBits {uint32_t x=0,z=0;};
AiWorldMapBits originalAiWorldMapBits(const AiWorldMapSettings&);
struct AiSearchMapSetup {
    AiLocalMapDefinition map;
    bool water=false,considerAiTypes=false;
    // Original addSearchMap argument order. Preserved for original map
    // generation/search consumers; loading never regenerates retail data.
    float waterDepth=0,maxSlope=0,brush=0,lowClip=0,highClip=0;
    std::vector<std::array<float,2>> spawnPoints;
};
struct AiVehicleSearchSetup {
    std::string name;
    std::optional<size_t> strategic; // shared by aliases; null for map=-1
    uint32_t smoothing=5,smoothingLevel=0;
    std::vector<uint32_t> localLevelCosts;
};
// The actual navigation subcomponent only. Construct at AIMain's recovered
// navigation-construction phase, not as a successful stand-in for ai.init.
// Behavior/strategy startup remains unsupported here. The optional AStar pool
// is a real consumer with caller-owned shared random streams.
class AiPathfindingSetup {
    Vfs& vfs_;std::string prefix_;AiWorldMapBits bits_;
    std::vector<AiSearchMapSetup> maps_;
    std::vector<AiSearchTypeDefinition> strategic_;
    std::vector<AiVehicleSearchSetup> vehicles_;
    std::optional<AiNavigationMaps> loaded_;
    AiAStarPool* resources_=nullptr;
    float obstacleMaxSpeed_=1,obstacleMaxAge_=10;
public:
    AiPathfindingSetup(Vfs&,std::string levelPrefix,const AiWorldMapSettings&);
    // Main already established the shared MapPos bits before constructing
    // children. This path consumes those fields without repeating log/settings.
    AiPathfindingSetup(Vfs&,std::string levelPrefix,uint32_t worldXBits,uint32_t worldZBits);
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    // Return value is original addSearchType's NEW unique-map result. False
    // can still append a valid alias or null-map vehicle, not an error.
    bool addSearchType(const std::string&,uint32_t map,uint32_t level);
    void loadMaps();
    void bindAStarResources(AiAStarPool& pool){resources_=&pool;}
    // Original constructor +2c/+30 and direct float getter/setter methods.
    // Console command dispatch is a separate, not yet recovered binding.
    float potentialObstacleMaxSpeed()const{return obstacleMaxSpeed_;}
    float potentialObstacleMaxAge()const{return obstacleMaxAge_;}
    void setPotentialObstacleMaxSpeed(float value){obstacleMaxSpeed_=value;}
    void setPotentialObstacleMaxAge(float value){obstacleMaxAge_=value;}
    // 0x72cfd0: both original positions must be in bounds and pass the
    // selected search type's minimum local map. Layer producers remain caller
    // responsibility; no nearest-point/terrain-height substitution occurs.
    AiSearchResult strategicSearch(int resource,size_t vehicle,AiMapPosition start,
        AiMapPosition goal,float tolerance,double budget,const std::function<double()>& clock,bool resume=false);
    AiLocalSearchVehicle localVehicle(size_t vehicle)const;
    // Original budgeted local entry: validates both unmodified endpoints in
    // the minimum map before touching the resource/timer, even when resuming.
    AiSearchResult localSearch(int resource,size_t vehicle,AiMapPosition start,
        AiMapPosition goal,float tolerance,const AiLocalTerrain&,double budget,
        const std::function<double()>& clock,bool resume=false);
    AiSearchResult restrictedLocalSearch(int resource,size_t vehicle,AiMapPosition& start,
        AiMapPosition goal,float tolerance,const std::vector<AiLocalRestriction>&,
        const AiLocalTerrain&,double budget,const std::function<double()>& clock,
        bool resume=false,AiLocalProjectionTrace* = nullptr);
    const auto& maps()const{return maps_;}
    const auto& strategicTypes()const{return strategic_;}
    const auto& vehicles()const{return vehicles_;}
    const auto& loaded()const{return loaded_;}
    AiWorldMapBits bits()const{return bits_;}
    // Original case-sensitive first-name match, -1 when absent.
    int vehicleIndex(const std::string&)const;
    // Original Mobile initialization/position notifications. The -1 sentinel
    // succeeds without a map or coordinate read. Otherwise the admitted catalog
    // resolves the original local-map pointer and its minimum level; MapPos uses
    // AIMain's recovered unit scale, with float coordinates truncated to int32.
    bool isVehicleUsed(int vehicle)const;
    bool isValidPosition(int vehicle,std::array<float,2> worldXZ)const;
};
}
