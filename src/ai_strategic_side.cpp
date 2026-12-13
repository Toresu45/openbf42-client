// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_side.hpp"
#include "ai_strategic_map.hpp"
#include "ai_strategic_runtime.hpp"
#include "binary.hpp"

namespace bf {
namespace {
uint32_t sideMask(int side){
    const unsigned amount=static_cast<unsigned>(side)&63u;
    return amount<32u ? 1u<<amount : 0u;
}
}

AiStrategicSide::AiStrategicSide(int side,int,int,std::array<float,2> minimum,
        std::array<float,2> maximum,const AiStrategicSideServices& services)
    :side_(side),friendlyMask_(sideMask(side)),enemyMask_(side==1 ? 4u : 2u){
    // C1 ignores the two dimensions passed through ISAI::create.
    map_=std::make_unique<AiStrategicSideMap>(side,1,1,minimum,maximum,nullptr);

    constexpr std::array<const char*,4> names={"Idle","MoveTo","Avoid","Fire"};
    for(size_t i=0;i<names.size();++i){
        demand(bool(services.behaviorManager),"SAI requires the published behavior manager");
        const auto* manager=services.behaviorManager();
        demand(manager,"SAI named behavior lookup reached a missing manager");
        behaviorIds_[i]=manager->behavior(names[i]);
    }

    const auto [idle,moveTo,avoid,fire]=behaviorIds_;
    const std::array<int,4> boosted={idle,moveTo,fire,fire};
    const std::array<int,4> ordered={idle,moveTo,fire,moveTo};
    std::array<std::shared_ptr<std::vector<float>>,4> modifiers;
    for(size_t i=0;i<modifiers.size();++i){
        demand(bool(services.behaviorCount),"SAI modifiers require the current settings behavior count");
        const int count=services.behaviorCount();
        demand(count>=0 && count<=0x3fffffff,"SAI modifier allocation exceeds the original address range");
        modifiers[i]=std::make_shared<std::vector<float>>(size_t(count),1.0f);
        const int index=boosted[i];
        demand(index>=0 && index<count,"SAI behavior ID outside the allocated modifier array");
        (*modifiers[i])[size_t(index)]=1.3f;
    }
    for(size_t i=0;i<orders_.size();++i)
        orders_[i]={std::move(modifiers[i]),static_cast<uint8_t>(ordered[i])};

    demand(bool(services.hasActiveRenderer),"SAI requires the actual Setup renderer byte");
    demand(!services.hasActiveRenderer(),"SAI active renderer requires the original map texture and overlay backend");
    demand(bool(services.maximumBots),"SAI roster requires the current settings maximum bot count");
    const int capacity=services.maximumBots();
    demand(capacity>=0 && capacity<=0x3fffffff,"SAI stable slot allocation exceeds the original address range");
    // Both append helpers already zero all allocated slots. C1 then reloads
    // the settings singleton and count for EVERY iteration of a second clear.
    roster_.emplace(size_t(capacity));
    for(int i=0;i<services.maximumBots();++i)
        demand(i<capacity,"SAI late maximum bot count exceeded its allocated stable slots");
}
AiStrategicSide::~AiStrategicSide()=default;

bool AiStrategicSide::updateMap(float scaledBudget,const AiStrategicMapUpdateSources& sources){
    mapUpdated_=map_->update(scaledBudget,sources);
    return mapUpdated_;
}

namespace {
// Array positions are the original AI strategy conditional names.
enum Conditional : size_t {
    Ticket=17, ControlPoint, Time, StartTime, Attacks, Defences,
    FriendlyAreas, NeutralAreas, HostileAreas, Flank, Base, Close, Centre,
    Remote, Route, Bridge, North, West, South, East, FrontFlank, FrontBase,
    FrontClose, FrontCentre, FrontRemote, FrontNeutral, Front, Safe,
    EnemyObject, Unreachable
};

bool hasNeighbourStatus(const std::vector<const AiStrategicAreaRuntime*>& neighbours,
        int status,int team){
    for(const auto* neighbour:neighbours){
        demand(neighbour,"SAI neighbour status requires the actual strategic object");
        if(neighbour->tacticalStatus(team)==status)return true;
    }
    return false;
}

void accumulateAreaFlags(AiStrategyValues& values,uint32_t flags,bool onFront){
    // 0x626744 onward. Route/bridge are tested and incremented twice each.
    constexpr std::array<unsigned,13> bits={1,3,4,2,5,15,12,15,12,17,18,19,20};
    constexpr std::array<Conditional,13> target={
        Flank,Base,Close,Centre,Remote,Route,Bridge,Route,Bridge,North,West,South,East
    };
    for(size_t i=0;i<target.size();++i){
        if(!(flags & (1u<<bits[i])))continue;
        values[target[i]]+=1.f;
        if(i<5 && onFront)values[FrontFlank+i]+=1.f;
    }
}
}

void AiStrategicSide::updateStates(AiStrategyValues& friendly,AiStrategyValues& enemy,
        const AiStrategicStateSources& services)const{
    const int opposingSide=side_==1 ? 2 : 1;
    demand(bool(services.tickets),"SAI states require the published environment ticket result");
    friendly[Ticket]=static_cast<float>(services.tickets(side_));
    enemy[Ticket]=static_cast<float>(services.tickets(opposingSide));
    demand(bool(services.numberOfControlPoints),"SAI states require the environment control point count");
    friendly[ControlPoint]=static_cast<float>(services.numberOfControlPoints(side_));
    enemy[ControlPoint]=static_cast<float>(services.numberOfControlPoints(opposingSide));
    auto gameTime=[&]{
        demand(bool(services.publishedTimer),"SAI states require the published game timer");
        const auto* timer=services.publishedTimer();
        demand(timer,"SAI state clock lookup reached a missing timer");
        return timer->gameTime();
    };
    friendly[Time]=static_cast<float>(gameTime());
    enemy[Time]=static_cast<float>(gameTime());

    const auto& containers=strategies_.entries();
    const size_t current=strategies_.currentIndex();
    if(current==containers.size()){
        friendly[StartTime]=0.f;
    }else{
        demand(current<containers.size(),"SAI strategy cursor outside original container");
        const auto* storage=containers.data();
        const double now=gameTime();
        demand(storage==containers.data() && current<containers.size(),
            "SAI strategy container invalidated during its clock read");
        friendly[StartTime]=static_cast<float>(now-containers[current].started);
    }
    enemy[StartTime]=0.f;
    friendly[Attacks]=static_cast<float>(attacks_.size());
    friendly[Defences]=static_cast<float>(defences_.size());
    // Feature counts Flank..FrontRemote accumulate on the arrays prepared by
    // SAIMap. This function clears only the following eight conditional pairs.
    for(auto lane:{FriendlyAreas,NeutralAreas,HostileAreas,Front,FrontNeutral,
                   EnemyObject,Safe,Unreachable}){
        friendly[lane]=0.f;
        enemy[lane]=0.f;
    }

    std::set<int> enemyAttacks,enemyDefences;
    demand(bool(services.strategicAreas),"SAI states require the published strategic-object manager");
    const auto* areas=services.strategicAreas();
    demand(areas,"SAI state update reached a missing strategic-object inventory");
    for(const auto* area:*areas){
        demand(area,"SAI state update reached an unbound strategic-object kind");
        const int status=area->tacticalStatus(side_);
        demand(status>=0 && status<=2,"SAI area status outside the recovered 0/1/2 branches");
        AiStrategyValues* selected=nullptr;
        bool onFront=false;
        if(status==2){
            friendly[NeutralAreas]+=1.f;
            enemy[NeutralAreas]+=1.f;
            if(hasNeighbourStatus(area->neighbouringObjects,0,side_))friendly[FrontNeutral]+=1.f;
            if(hasNeighbourStatus(area->neighbouringObjects,1,side_))enemy[FrontNeutral]+=1.f;
        }else{
            selected=status==0 ? &friendly : &enemy;
            auto& opposing=status==0 ? enemy : friendly;
            (*selected)[FriendlyAreas]+=1.f;
            opposing[HostileAreas]+=1.f;
            onFront=hasNeighbourStatus(area->neighbours,1-status,side_);
            (*selected)[onFront ? Front : Safe]+=1.f;
            opposing[onFront ? EnemyObject : Unreachable]+=1.f;
        }
        const size_t index=static_cast<size_t>(side_-1); // tacticalStatus checked the side.
        if(!area->assignedUnits[index].empty()){
            demand(area->objectId.has_value(),"SAI assigned area lacks its manager-published ID");
            (area->firstAssignedStrength[index] ? enemyAttacks : enemyDefences).insert(*area->objectId);
        }
        if(selected)accumulateAreaFlags(*selected,area->objectTypeFlags,onFront);
    }
    enemy[Attacks]=static_cast<float>(enemyAttacks.size());
    enemy[Defences]=static_cast<float>(enemyDefences.size());
}
}
