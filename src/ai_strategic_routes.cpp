// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_routes.hpp"
#include "ai_strategic_area_registry.hpp"
#include "ai_strategic_turn.hpp"
#include "ai_bot_construction.hpp"
#include <cmath>
#include <deque>
namespace bf {
namespace {
using Area = AiStrategicAreaRegistry::Area;
using Runtime = AiStrategicAreaRuntime;
uint32_t groupBit(int group) {
    const unsigned shift = unsigned(group) & 63u;
    return shift < 32 ? (1u << shift) : 0;
}
void groupRoutes(const AiStrategicAreaRegistry& manager, Area& source, int side, int group) {
    const size_t team = size_t(side-1);
    auto& dirty = source.runtime.groupDirty[team].at(group);
    if (!dirty) return;
    dirty = 0;
    auto& sorted = source.groupWeightedObjects[team].at(group);
    auto& paths = source.groupConnections[team].at(group);
    auto& distances = source.groupDistances[team].at(group);
    sorted.clear(); paths.clear(); distances.clear();
    const auto mask = groupBit(group);
    if (!(source.allowedGroups & mask)) return;
    struct Visit { const Runtime* area; const Runtime* previous; float distance; };
    // getDistances uses a FIFO list of candidates, accepting later strict
    // improvements. Equal-cost visits keep the first path in neighbour order.
    std::deque<Visit> visits{{&source.runtime,&source.runtime,0.f}};
    paths[&source.runtime] = {};
    while (!visits.empty()) {
        const auto visit = visits.front();
        visits.pop_front();
        const auto old = distances.find(visit.area);
        if (old != distances.end() && old->second <= visit.distance) continue;
        if (!(manager.areaFor(*visit.area).allowedGroups & mask)) continue;
        const auto start = visit.area->spatial.sidePosition[team];
        for (const auto* next : visit.area->neighbours) {
            demand(next,"Area route reached absent neighbour");
            const auto end = next->spatial.sidePosition[team];
            const float x=end[0]-start[0], z=end[1]-start[1];
            float length=float(std::sqrt(double(std::fma(x,x,z*z))));
            const int status=next->tacticalStatus(side);
            if (status==2) length *= 1.1f;
            else if (status==1) length *= 5.f;
            const float distance=visit.distance+length;
            demand(std::isfinite(distance),"Non-finite strategic route cannot complete finite relaxation");
            visits.push_back({next,visit.area,distance});
        }
        distances[visit.area]=visit.distance;
        auto& path = paths[visit.area];
        if (visit.area!=visit.previous) path=paths.at(visit.previous);
        path.push_front(visit.area);
    }
    for (const auto& [area, distance] : distances) sorted.emplace_back(distance,area);
    sorted.sort([](const auto& a,const auto& b) {
        if (a.first!=b.first) return a.first<b.first;
        return std::less<const Runtime*>{}(a.second,b.second);
    });
}
void mergeGroup(Area& area,size_t team,int group) {
    auto& merged=area.unitDistances[team];
    auto current=merged.begin();
    const auto bit=groupBit(group);
    for (const auto& [distance,destination] : area.groupWeightedObjects[team].at(group)) {
        while (current!=merged.end() && current->distance<distance) ++current;
        // insertUnitDistances matches distance alone. Two equal-distance
        // objects can consequently share the first object's group mask.
        if (current!=merged.end() && current->distance==distance) current->groups|=bit;
        else merged.insert(current,{bit,destination,distance});
    }
}
}
void originalAiValidateAreaDistances(const AiStrategicAreaRegistry& manager,Runtime& runtime,int side) {
    demand(side==1 || side==2,"Strategic route side out of range");
    const auto team=size_t(side-1);
    if (!runtime.dirty[team]) return;
    auto& area=manager.areaFor(runtime);
    area.unitDistances[team].clear();
    auto update=[&](int group){groupRoutes(manager,area,side,group);mergeGroup(area,team,group);};
    if (manager.vehicleGroups().empty()) update(0);
    else for (size_t i=0;i<manager.vehicleGroups().size();++i) update(int(i));
    // The per-group dirty bytes clear. The outer +164/+165 is not cleared here.
}
namespace {
AiStrategicSide& published(AiStrategicSide& caller,const AiStrategicTurnWorld& world) {
    demand(bool(world.areaUpdate),"Resource collection requires published SAI");
    auto read=world.areaUpdate(caller).publishedSide;
    auto* side=read?read(caller.side()):nullptr;
    demand(side,"Resource collection lost published SAI");
    return *side;
}
int collect(AiStrategicSide& side, Runtime& goal, int limit, bool byStrength, const AiStrategicTurnWorld& world) {
    const int number=side.side();
    const auto team=size_t(number-1);
    demand(bool(world.areaManager),"Collection requires the strategic area manager");
    auto* manager=world.areaManager();demand(manager,"Missing strategic area manager");
    originalAiValidateAreaDistances(*manager,goal,number);
    auto& destination=manager->areaFor(goal);
    auto& state=goal.sides[team];
    int collected=0;
    for (const auto& route : destination.unitDistances[team]) {
        auto& from=manager->areaFor(*route.object).runtime;
        auto& candidates=goal.firstAssignedStrength[team]?from.availableAttackers[team]:from.availableDefenders[team];
        for (auto it=candidates.begin();it!=candidates.end();) {
            const auto current=it++;
            const int slot=*current;
            const auto& orders=world.orders;
            demand(orders.bot && orders.liveInformation,"Collection requires live bot and equipment owners");
            auto* bot=orders.bot(slot);demand(bot,"Missing collection BotMain");
            const auto* info=orders.liveInformation(bot->currentEquipment);
            if (!info || !(info->flags & 8u)) continue;
            demand(orders.vehicleGroup && orders.ground.unitEquipmentType,"Missing Unit equipment type/group");
            const int group=orders.vehicleGroup(orders.ground.unitEquipmentType(*info));
            if (!(route.groups & groupBit(group))) continue;
            const auto& path=destination.groupConnections[team].at(group).at(&from);
            // bookBot performs a second BotManager and generation lookup.
            bot=orders.bot(slot);demand(bot,"Missing booked BotMain");
            const auto* booked=orders.liveInformation(bot->currentEquipment);
            // The original leaves the iterator in place on a failed second
            // lookup. Advancing here would silently book a different unit.
            if (!booked || !(booked->flags & 8u)) {
                it=current;
                continue;
            }
            auto* roster=side.roster().info(slot);demand(roster && goal.objectId,"Missing assigned strategy record");
            if (!byStrength || roster->lastOrderedSquare!=*goal.objectId)
                originalAiOrderStrategicBot(side,goal,slot,{path.begin(),path.end()},world);
            demand(bool(orders.unitStrengths),"Collection lacks live Unit strengths");
            const auto* strength=orders.unitStrengths(*info);demand(strength,"Missing Unit strength array");
            const float total=float(state.assignedStrength)+(*strength)[goal.firstAssignedStrength[team]?0:1];
            demand(std::isfinite(total) && total>=-2147483648.f && double(total)<2147483648.,"Collection strength overflow");
            state.assignedStrength=int(total);
            roster=side.roster().info(slot);demand(roster,"Assignment lost its bot record");
            roster->assignedObject=roster->lastOrderedSquare=*goal.objectId;
            demand(bool(world.state.publishedTimer),"Missing assignment clock");
            const auto* timer=world.state.publishedTimer();demand(timer,"Absent assignment clock");
            roster->field14=float(timer->gameTime());
            demand(manager->areaById(roster->presentObject)==&from,"Booked unit moved from its original area");
            candidates.erase(current);
            demand(roster->bot && roster->bot->id,"Missing assigned bot identity");
            goal.assignedUnits[team].insert(roster->bot->id());
            ++collected;
            if (byStrength ? state.assignedStrength>=state.enemyStrategicStrength : collected>=limit) return collected;
        }
    }
    return collected;
}
}
bool originalAiCollectStrategicResources(AiStrategicSide& side,Runtime& area,int& collected,const AiStrategicTurnWorld& world) {
    auto& state=area.sides.at(size_t(side.side()-1));
    auto& sai=published(side,world);
    collected=0;
    if (state.assignedStrength<state.enemyStrategicStrength) collected=collect(sai,area,0,true,world);
    return state.assignedStrength>=state.enemyStrategicStrength;
}
int originalAiCollectAdditionalStrategicResources(AiStrategicSide& side,Runtime& area,int count,const AiStrategicTurnWorld& world) {
    return collect(published(side,world),area,count,false,world);
}
}
