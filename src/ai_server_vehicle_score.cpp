// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_vehicle_score.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "ai_server_spawn_selection.hpp"
#include "ai_main_construction.hpp"
#include "ai_strategic_area_registry.hpp"

namespace bf {
namespace {
class ScoreWorld {
public:
    AiServerSoldierWorld& world;
    AiServerVehicleResolver vehicles;
    AiChangeObjects change;
    int side;

    const AiChangeInformation& station(uint32_t h)const{
        const auto* view=change(h);
        demand(view,"Vehicle score lost its AI position");return *view;
    }
    ObjectNode& object(uint32_t h)const{
        if(const auto* real=world.information().lookup(h))return *real->object;
        const auto* seen=world.knowledge().world().lookup(h);
        demand(seen,"Vehicle score lost its Information generation");return seen->object();
    }
    AiServerVehiclePositions* findVehicle(ObjectNode& node)const{return vehicles?vehicles(node):nullptr;}
    AiServerVehiclePositions& vehicle(uint32_t h)const{
        auto* owner=findVehicle(object(h));demand(owner,"Expected a vehicle equipment position");return *owner;
    }
    AiObjectMobile& mobile(ObjectNode& node)const{
        if(auto* v=findVehicle(node))return v->mobile();
        return world.primary().mobile(node);
    }
    std::optional<AiVehicleScoreInformation> resolve(uint32_t h)const{
        if(const auto* real=world.information().lookup(h))
            return info(h,real->types,real->flags,real->side,world.information().isPrimary(*real->object),real->temperature);
        if(const auto* seen=world.knowledge().world().lookup(h))
            return info(h,seen->types(),seen->flags(),seen->side(),world.information().isPrimary(seen->object()),seen->temperature());
        return {};
    }
    static AiVehicleScoreInformation info(uint32_t h,uint32_t types,uint32_t flags,int team,bool primary,float temperature){
        return {h,types,flags,team,primary,bool(flags&1u),bool(flags&4u),bool(flags&8u),bool(flags&16u),temperature};
    }
    AiDirection position(uint32_t h)const{
        if(const auto* real=world.information().lookup(h))return real->position();
        const auto* seen=world.knowledge().world().lookup(h);
        demand(seen,"Missing vehicle score target position");return seen->position();
    }
    int strengthType(uint32_t h)const{
        auto& node=object(h);const bool live=world.information().lookup(h)!=nullptr;
        if(auto* v=findVehicle(node))return live?v->physical(node).strengthType(h):v->knownStrengthType(h);
        return live?world.primary().physical(node).strengthType(h):world.knowledge().physical(h).strengthType();
    }
    std::array<float,6> battle(uint32_t h)const{
        auto& node=object(h);const bool live=world.information().lookup(h)!=nullptr;
        if(auto* v=findVehicle(node))return (live?v->unit(node).information(h):v->knownUnit(h)).battle;
        return (live?world.primary().unit(node).information(h):world.knowledge().unit(h).state()).battle;
    }
    std::vector<uint32_t> nearby(uint32_t current,float radius)const{
        const auto view=resolve(current);
        demand(view.has_value(),"Enemy query lost the bot's current Information");
        return originalAiServerEnemyObjects(world,side,position(current),view->types,radius,change);
    }
};
}
std::vector<uint32_t> originalAiServerEnemyObjects(AiServerSoldierWorld& world,int side,
        const std::array<float,3>& p,uint32_t types,float radius,const AiChangeObjects& change){
    if(radius<0)radius=(types&16u)?600.f:75.f;
    auto include=[&](void* token){
        const auto* real=world.information().identify(token);
        auto& knowledge=world.knowledge().world();
        const auto* known=real?nullptr:knowledge.identify(token);
        demand(real||known,"Enemy grid contains an unpublished Information record");
        const uint32_t flags=real?real->flags:known->flags();
        if(!(flags&8u)||(real?real->side:known->side())==side)return false;
        const auto h=real?real->handle:knowledge.getInformation(known->object(),known->observerSide());
        return originalAiChangeVehicleOccupied(h,side,change);
    };
    auto* grids=world.sources().grids();demand(grids,"Enemy query requires BFEnvironment's published grids");
    std::vector<uint32_t> result;
    for(int grid:{0,side})grids->grid(grid,true).withinCircle({p[0],p[2]},radius,result,include);
    return result;
}
AiVehicleUrgencyServices originalAiServerVehicleUrgency(AiRegisteredBot& registered,AiServerSoldierWorld& world,
        const AiServerVehicleResolver& vehicles,const AiServerPlacedSpawnWorld& placed,AiMainConstruction& main,
        const AiStrategicAreaRegistry& areas,AiChangeObjects change,const std::array<float,6>& strengths,
        const std::array<float,6>& types){
    auto& bot=registered.bot();
    auto source=std::make_shared<ScoreWorld>(ScoreWorld{world,vehicles,std::move(change),bot.side});
    AiVehicleUrgencyServices s;
    s.current=bot.currentEquipment;s.side=bot.side;s.botId=int(bot.id());
    s.enemyStrength=strengths;s.enemyTypes=types;
    s.resolve=[source](uint32_t h){return source->resolve(h);};
    s.primaryInformation=[source](uint32_t h){return source->station(h).primaryInformation(source->side);};
    s.visitChildren=[source](uint32_t h,const AiVehicleUrgencyServices::VisitChild& visit){
        const auto& root=source->station(h);auto cursor=root.childrenCursor();
        while(true){
            const auto child=root.nextChild(cursor,source->side);
            if(child==UINT32_MAX||!visit(child))break;
        }
    };
    s.occupied=[source](uint32_t h){return source->station(h).unitIsOccupied();};
    s.exposedSoldier=[source](uint32_t h){return source->station(h).unitProperty().hasExposedSoldier;};
    s.teamLockSide=[source,&placed](uint32_t h){
        auto& root=source->object(h);
        // BFSoldier is itself a PCO. Its getTeam reads the team retained on
        // successful entry (+564), including after the BFPlayer leaves it.
        if(source->world.primary().identity(root))return source->world.information().getOwnInformation(root).side;
        const auto& graph=source->vehicle(h).graph();
        auto owner=graph.modelIndex.controlOwner(graph.index(root));
        demand(owner.has_value(),"Vehicle Unit has no controlling PCO for its team lock");
        return placed.pcoTeam(graph.nodes[*owner]->object);
    };
    s.strengthType=[source](uint32_t h){return source->strengthType(h);};
    s.soldierStrengthType=[source,&registered]{
        auto* actor=registered.lifecycle().player().soldier();demand(actor,"Exposed vehicle station requires the bot's soldier");
        auto& node=actor->state().object;
        return source->strengthType(source->world.knowledge().world().getInformation(node,source->side));
    };
    s.battle=[source](uint32_t h){return source->battle(h);};
    s.maxSpeed=[source](uint32_t h){return source->mobile(source->object(h)).objectProperty().maxSpeed;};
    s.engineHeat=[source](uint32_t h){
        auto* engine=source->mobile(source->object(h)).engine();
        if(!engine)return 0.f; // AIObjectMobile::getEngineHeat, 65b3d0.
        const auto& graph=source->vehicle(h).graph();const auto& n=graph.model.nodes.at(graph.index(*engine));
        // Engine C1 clears +14c. handleUpdate skips the only heat accumulation
        // and cooling stores when its authored heat gain is zero or negative.
        const auto gain=n.properties.find("setheatgain");
        demand(gain==n.properties.end()||n.scalar("setheatgain")<=0,
            "Vehicle score requires the live thermal state of a heat-producing Engine");
        return 0.f;
    };
    s.health=[source](uint32_t h){
        auto& node=source->object(h);const bool real=source->world.information().lookup(h)!=nullptr;
        if(auto* v=source->findVehicle(node))return real?v->physical(node).health(h):v->knownHealth(h);
        return real?source->world.primary().physical(node).health(h):source->world.knowledge().physical(h).health();
    };
    s.unitLockTime=[source](uint32_t h){
        auto& node=source->object(h);
        if(auto* v=source->findVehicle(node))return v->unit(node).runtime().teamLock;
        return source->world.primary().unit(node).runtime().teamLock;
    };
    s.driverBotId=[source,&main](uint32_t h)->std::optional<int>{
        auto& manager=main.bots();auto& runtime=manager.runtime();
        auto* entry=manager.objectMap().find(&source->vehicle(h).position(source->object(h)),runtime);
        if(!entry)return {};
        for(unsigned id=0;id<runtime.registeredCount();++id)if(runtime.registeredEntry(id)==entry)return int(id);
        throw std::runtime_error("Driver AI object no longer has its registered bot slot");
    };
    s.targetArea=[&main,source](int id){
        auto* roster=main.strategicRoster(source->side);demand(roster,"Vehicle score requires the bot's SAI roster");
        return roster->orderedObject(id);
    };
    s.spotted=[&bot]{
        std::vector<uint32_t> result;
        for(const auto* seen:bot.classifiedVision.enemies){
            demand(seen,"Vehicle score encountered a missing spotted record");result.push_back(seen->information);
        }
        return result;
    };
    s.position=[source](uint32_t h){return source->position(h);};
    s.canAim=[source](uint32_t h,const AiDirection& direction){
        auto& node=source->object(h);const V3 aim{direction[0],direction[1],direction[2]};
        if(auto* v=source->findVehicle(node))return v->control(node).validateObjectDirection(aim);
        const auto& own=source->world.information().getOwnInformation(node);
        return source->world.primary().control(node).validateDirection(own.handle,aim);
    };
    s.longestWeaponRange=[source](uint32_t h){return source->vehicle(h).longestWeaponRange(h);};
    s.nearbyEnemies=[source,&bot](float radius){return source->nearby(bot.currentEquipment,radius);};
    s.strategicDirections=[&main,&areas,&bot]{
        std::vector<AiDirection> result;
        auto* roster=main.strategicRoster(bot.side);demand(roster,"Weapon direction query requires the bot's SAI roster");
        const int ordered=roster->orderedObject(bot.id());
        // 6dc7b8..6dc808 only looks up -1 when current is also -1.
        if(ordered==-1&&roster->currentObject(bot.id())!=ordered)return result;
        const auto* area=areas.areaById(ordered);if(!area)return result;
        const size_t side=size_t(bot.side-1);
        const auto origin=area->spatial.sidePosition.at(side);
        for(const auto* next:area->neighbours){
            demand(next,"Strategic weapon direction requires an actual neighbouring area");
            if(!next->tacticalStatus(bot.side))continue;
            const auto dst=next->spatial.sidePosition.at(side);
            result.push_back({dst[0]-origin[0],0,dst[1]-origin[1]});
        }
        return result;
    };
    s.time=[&world]{return world.time();};
    s.lastRequestTime=[&bot]{return bot.requestedPcoTime;};
    s.lastRequest=[&bot]{return bot.requestedPco;};
    s.clearRequest=[&bot]{bot.resetRequestedPco();};
    return s;
}
}
