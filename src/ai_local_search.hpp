// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_astar.hpp"
namespace bf {
// Vehicle's actual local map and search levels. Costs are indexed by level,
// not relative to minimumLevel; the retail constructor fills maxLevel..0.
struct AiLocalSearchVehicle {
    const AiLocalMap* map=nullptr;
    uint32_t minimumLevel=0,maximumLevel=0;
    std::vector<uint32_t> levelCosts;
    const AiStrategicMap* strategicMap=nullptr;
    static AiLocalSearchVehicle original(const AiLocalMap&,uint32_t minimumLevel);
    int32_t landLevel(AiMapPosition&)const;
    void setLevelCosts(const std::vector<uint32_t>&);
};
struct AiLocalTerrainSample {float height=0,normalY=0;};
struct AiLocalTerrain {
    // Original global terrain virtual +0x44 for endpoints, +0x54 for edges.
    // Both receive float(MapPos.x/z) directly, without a new coordinate scale.
    std::function<float(float,float)> height;
    std::function<AiLocalTerrainSample(float,float)> heightAndNormal;
};
struct AiLocalRestriction {float x=0,z=0,radius=0;};
struct AiLocalOctagon {int32_t x=0,z=0,radius=0,diagonal=0;};
// Optional observation of the original projection, never a decision input.
struct AiLocalProjectionTrace {
    bool requested=false,succeeded=false;
    uint32_t rings=0,boundaryMask=0;
    size_t mapQueries=0;
    std::vector<AiMapPosition> candidates,rayRejected,survivors;
};
// Original normal, circle-restricted normal and strategic local queries.
class AiLocalSearch : public AiAStarQuery {
    AiLocalSearchVehicle vehicle_;
    AiLocalTerrain terrain_;
    AiMapPosition start_,goal_,originalGoal_,goalCell_{};
    int32_t startLevel_=-1,goalLevel_=-1,tolerance_=0,diagonalTolerance_=0;
    AiSearchBounds bounds_{};
    bool bounded_=false;
    int32_t strategicGoalLayer_=-1;
    std::vector<AiLocalOctagon> restrictions_;
    bool append(const AiSearchPoint&,uint32_t level,int dx,int dz,std::vector<AiSearchSuccessor>&,bool* restricted=nullptr)const;
    bool resolveStart(const std::vector<AiLocalRestriction>&,AiLocalProjectionTrace*);
    void lower(const AiSearchPoint&,int dx,int dz,std::vector<AiSearchSuccessor>&)const;
    void split(const AiSearchPoint&,int dx,int dz,std::vector<AiSearchSuccessor>&)const;
    void direction(const AiSearchPoint&,int dx,int dz,std::vector<AiSearchSuccessor>&)const;
public:
    AiLocalSearch(AiLocalSearchVehicle,AiLocalTerrain,AiMapPosition start,AiMapPosition goal,float tolerance);
    static AiLocalSearch strategic(AiLocalSearchVehicle,AiLocalTerrain,AiMapPosition start,AiMapPosition goal,AiSearchBounds);
    // 0x64ac98: null means goal admission failed. Projection failure still
    // returns a usable query with unchanged start, exactly as retail does.
    // Successful projection writes the caller's start BEFORE AStar cloning.
    static std::optional<AiLocalSearch> restricted(AiLocalSearchVehicle,AiLocalTerrain,
        AiMapPosition& start,AiMapPosition goal,float tolerance,
        const std::vector<AiLocalRestriction>&,AiLocalProjectionTrace* = nullptr);
    bool restricts(AiMapPosition)const;
    const auto& restrictions()const{return restrictions_;}
    std::unique_ptr<AiAStarQuery> clone()const override;
    AiSearchPoint initializeGoal()override;
    AiSearchPoint initializeStart()override;
    int32_t estimate(AiMapPosition)const;
    bool reached(AiSearchPoint&)const override;
    std::vector<AiSearchSuccessor> successors(const AiSearchPoint&)const override;
    size_t maximumNeighbors()const override;
    int32_t maximumIterations()const override{return 16382;}
    int32_t strategicGoalLayer()const{return strategicGoalLayer_;}
};
}
