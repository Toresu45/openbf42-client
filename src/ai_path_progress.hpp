// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_astar.hpp"
#include "scene.hpp"
#include <deque>
namespace bf {
enum class AiBotPathPhase : int {Strategic=0,Local=1,Ready=2,Failed=3};
// Same reset for constructor-backed paths (whose coordinates may be unwritten) and navigation paths.
template<class Path>void originalAiResetPath(Path& p){
    p.strategic.clear();p.local.clear();p.phase=AiBotPathPhase::Failed;p.flags=0;p.reached=0;p.advanceOffset=0;
}
// Native projection of the proven Path fields, initialized to resetPathfinding
// state. Not the full BotMain constructor or cache validator.
struct AiBotPath {
    // The original MapPos constructors write nothing. Standalone callers of
    // the navigation API historically start with zeroed coordinates instead.
    enum class InitialFields { Zeroed, Constructor };
    explicit AiBotPath(InitialFields = InitialFields::Zeroed);
    AiBotPathPhase phase=AiBotPathPhase::Failed;
    uint32_t reached=0,flags=0;
    int advanceOffset=0;
    std::optional<AiMapPosition> target,encodedStart,encodedGoal; // +10,+1c,+28
    std::optional<AiMapPosition> previous;
    std::array<float,2> targetXZ{}; // +40
    std::optional<double> searchBudget; // +48
    std::optional<AiMapPosition> completedStrategicPoint; // +50
    float targetTolerance=0;std::optional<float> segmentTolerance; // +5c,+60
    std::optional<AiMapPosition> segmentGoal; // +64
    std::deque<AiMapPosition> strategic,local;
    // Original IPathBuffer destination depends on Path+0xc, not point.layer.
    void pushBack(AiMapPosition);
    void reset();
};
uint32_t originalAiCheckAgainstPath(const AiBotPath&,V3 worldSphereCenter,float radius);
void originalAiStepInPath(AiBotPath&,bool isActive);
bool originalAiReachedEndOfPath(const AiBotPath&);
struct AiPathPhysicalProviders {
    std::function<V3()> sphereLocalOffset,position;
    std::function<const M4&()> transformation;
    std::function<float()> smallestRadius;
};
float originalAiPathRemovalDistance(float& cached,const AiPathPhysicalProviders&);
struct AiPathProgressStorage {
    explicit AiPathProgressStorage(AiBotPath::InitialFields fields=AiBotPath::InitialFields::Zeroed)
        :paths{AiBotPath(fields),AiBotPath(fields),AiBotPath(fields),AiBotPath(fields)}{}
    std::array<AiBotPath,4> paths;
    int activeCache=0,resource=-1;
    std::optional<int> previousCache;
    float maximumRemovalDistance=0;
    size_t activeIndex=0;
};
class AiPathProgress {
    AiAStarPool& resources_;
    std::unique_ptr<AiPathProgressStorage> owned_;
    explicit AiPathProgress(AiAStarPool&,std::unique_ptr<AiPathProgressStorage>,AiPathProgressStorage*);
    AiPathProgressStorage& storage_;
    static size_t index(int cache);
public:
    std::array<AiBotPath,4>& paths;
    int& activeCache;
    int& resource;
    std::optional<int>& previousCache;
    float& maximumRemovalDistance;
    explicit AiPathProgress(AiAStarPool&);
    AiPathProgress(AiAStarPool&,AiPathProgressStorage&);
    AiPathProgress(const AiPathProgress&)=delete;
    AiBotPath& active(){return paths.at(index(activeCache));}
    const AiBotPath& active()const{return paths.at(index(activeCache));}
    // Changes between2/3 release an acquired resource even though both select
    // the same path buffer. Entering4 remembers the prior cache only once.
    void setActiveCache(int);
    // BotMain::updatePath: live Physical center/radius -> four path checks,
    // capture active result, then step all four. Pops at most one per cache.
    bool update(const AiPathPhysicalProviders&);
    // getMaxPathPosRemovalDistance: reuse a positive stored value; otherwise
    // recompute from actual Physical sphere offset/transform/radius.
    float removalDistance(const AiPathPhysicalProviders&);
};
}
