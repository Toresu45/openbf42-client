// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_navigation.hpp"
#include <functional>
#include <memory>
#include <optional>

namespace bf {
// Two DIFFERENT original global streams. AStar construction uses libc rand;
// SearchNode equal-cost comparison uses ref2::Rand::getUniform. Callers must
// supply their shared streams, not seed a private navigation generator.
struct AiAStarRandom {
    std::function<uint32_t()> cRandom;
    std::function<float()> uniform;
};
struct AiSearchBounds {int32_t minX=0,minZ=0,maxX=0,maxZ=0;};
struct AiStrategicStep {AiMapPosition position;int32_t cost=0,estimate=0;unsigned direction=0;};
// SearchNode::data is independent of MapPos's middle word: local searches
// store the level in data and raw floating terrain height bits in MapPos.
struct AiSearchPoint {AiMapPosition position;int32_t data=0,estimate=0;};
struct AiSearchSuccessor {AiSearchPoint point;float cost=0;};
class AiAStarQuery {
public:
    virtual ~AiAStarQuery()=default;
    virtual std::unique_ptr<AiAStarQuery> clone()const=0;
    virtual AiSearchPoint initializeGoal()=0;
    virtual AiSearchPoint initializeStart()=0;
    virtual bool reached(AiSearchPoint&)const=0;
    virtual std::vector<AiSearchSuccessor> successors(const AiSearchPoint&)const=0;
    virtual size_t maximumNeighbors()const=0;
    virtual int32_t maximumIterations()const=0;
};
// 0x64cbf8 / 0x8d8ab0. Inputs are ORIGINAL strategic layer IDs, not world Y.
// Equal lower/upper bounds disable that axis. The map must outlive the search.
class AiStrategicSearch : public AiAStarQuery {
    const AiStrategicMap* map_;
    AiMapPosition start_,goal_;
    AiSearchBounds bounds_;
    int32_t tolerance_;
public:
    AiStrategicSearch(const AiStrategicMap&,AiMapPosition start,AiMapPosition goal,
        float tolerance,AiSearchBounds={});
    AiMapPosition start()const{return start_;}
    AiMapPosition goal()const{return goal_;}
    int32_t estimate(AiMapPosition)const;
    bool isGoal(AiMapPosition)const;
    std::optional<AiStrategicStep> successor(AiMapPosition,unsigned direction)const;
    std::unique_ptr<AiAStarQuery> clone()const override;
    AiSearchPoint initializeGoal()override{return {goal_,0,0};}
    AiSearchPoint initializeStart()override{return {start_,0,estimate(start_)};}
    bool reached(AiSearchPoint& p)const override{return isGoal(p.position);}
    std::vector<AiSearchSuccessor> successors(const AiSearchPoint&)const override;
    size_t maximumNeighbors()const override{return 32;}
    int32_t maximumIterations()const override{return 16892;}
};
enum class AiSearchResult {Failed,Pending,Found};
struct AiAStarStatistics {
    size_t allocated=0,open=0,expanded=0,tieComparisons=0;
    int32_t iterationsLeft=0;
    uint32_t edgeCostSum=0,edgeCount=0;
};
class AiAStar {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    explicit AiAStar(AiAStarRandom);
    ~AiAStar();
    AiAStar(const AiAStar&)=delete;AiAStar& operator=(const AiAStar&)=delete;
    // 0x649ea0: deadline is clock()+budget, tested before EACH expansion;
    // equality times out. Resume retains the original cloned query.
    AiSearchResult perform(const AiAStarQuery&,bool resume,double budget,
        const std::function<double()>& clock);
    // Local outer entry skips query initialization on resume (0x72cefc).
    AiSearchResult resume(double budget,const std::function<double()>& clock);
    // 0x64a61c: truncation keeps the START prefix, not the last N nodes.
    std::vector<AiMapPosition> copyPath(size_t capacity,std::vector<int32_t>* data=nullptr)const;
    // 0x64a500: IPathBuffer uses node.data as Y, then releases all nodes.
    std::vector<AiMapPosition> consumePath();
    void restore();
    AiAStarStatistics statistics()const;
};
// 0x72d1a0/0x72d43c/0x72d4f8. FIFO acquisition/release, with busy resources
// surviving a shrink until returned. IDs are invalidated to -1 on release.
class AiAStarPool {
    struct Entry {std::unique_ptr<AiAStar> search;bool busy=false;};
    AiAStarRandom random_;size_t count_=0;
    std::vector<Entry> entries_;std::vector<int> free_;
public:
    explicit AiAStarPool(AiAStarRandom);
    void resize(uint32_t count);
    size_t size()const{return count_;}
    bool require(int& id);
    void release(int& id);
    AiAStar& resource(int id);
};
}
