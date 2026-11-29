// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "binary.hpp"
#include "ai_strategic_runtime.hpp"
#include "ai_startup.hpp"
#include <list>
#include <memory>

namespace bf {
class AiPathfindingSetup;
class AiInterpreterSetup;
struct ConquestCatalog;
// 0x722224, unknown names produce enum sentinel 27.
int originalAiStrategicObjectType(const std::string&);
int originalAiFindStrategicControlPoint(const ConquestCatalog&,AiSpawnPosition corner,AiSpawnPosition centre);

struct AiStrategicAreaRegistrySources {
    std::function<const AiPathfindingSetup*()> pathfinding;
    std::function<AiInterpreterSetup*()> settings;
    std::function<int(AiSpawnPosition,AiSpawnPosition)> controlPointAt;
};

struct AiLandingZone {
    std::string name;
    int id=0,direction=4;
    AiSpawnPosition minimum{},maximum{};
};
class AiStrategicAreaRegistry {
public:
    using LandingZone=AiLandingZone;
    struct Area {
        std::string name;
        AiStrategicAreaRuntime runtime;
        int category=0;
        std::array<int,2> initialStatuses{2,2}; // +7c/+80
        uint32_t allowedGroups=UINT32_MAX,expelledUnits=0,landingZoneUsers=0;
        std::vector<const LandingZone*> landingZones;
        std::vector<AiSpawnPosition> orderPositions;
        // +174/+178 weighted lists, +17c/+180 paths and +184/+188 costs.
        using WeightedObjects=std::list<std::pair<float,const AiStrategicAreaRuntime*>>;
        std::array<std::vector<WeightedObjects>,2> groupWeightedObjects;
        using Connections=std::map<const AiStrategicAreaRuntime*,std::list<const AiStrategicAreaRuntime*>>;
        std::array<std::vector<Connections>,2> groupConnections;
        using Distances=std::map<const AiStrategicAreaRuntime*,float>;
        std::array<std::vector<Distances>,2> groupDistances;
        struct UnitDistance {uint32_t groups; const AiStrategicAreaRuntime* object; float distance;};
        std::array<std::list<UnitDistance>,2> unitDistances;
        Area(std::string name,AiStrategicAreaSpatial spatial,int vehicleGroups)
            :name(std::move(name)),runtime(std::move(spatial),vehicleGroups){}
    };
    explicit AiStrategicAreaRegistry(AiStrategicAreaRegistrySources sources):sources_(std::move(sources)){}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    const auto& landingZones()const{return zones_;}
    const LandingZone* landingZoneAt(AiSpawnPosition xz)const;
    const LandingZone* activeLandingZone()const{return activeZone_;}
    const auto& areas()const{return inventory_;}
    AiStrategicAreaRuntime* areaById(int id)const{
        return id>=0&&size_t(id)<inventory_.size() ? inventory_[size_t(id)] : nullptr;
    }
    Area& areaFor(const AiStrategicAreaRuntime& runtime)const {
        demand(runtime.objectId && areaById(*runtime.objectId)==&runtime,"Strategic area belongs to another manager");
        return *owners_.at(size_t(*runtime.objectId));
    }
    const Area* active()const{return active_;}
    const Area* named(const std::string&)const;
    const auto& categories()const{return categories_;}
    const auto& categoryMembers(size_t index)const{return categorySlots_.at(index);}
    const std::vector<std::string>& vehicleGroups()const;
private:
    const AiPathfindingSetup& pathfinding()const;
    AiInterpreterSetup& settings()const;
    AiStartupCommandResult create(const std::vector<std::string>& args);
    AiStrategicAreaRegistrySources sources_;
    Area* active_=nullptr;
    std::vector<std::unique_ptr<LandingZone>> zones_;
    std::map<std::string,LandingZone*> zoneNames_;
    LandingZone* activeZone_=nullptr;
    std::vector<std::unique_ptr<Area>> owners_;
    std::vector<AiStrategicAreaRuntime*> inventory_;
    std::map<std::string,Area*> names_;
    std::vector<std::string> categories_;
    std::map<std::string,int> categoryIndex_;
    std::vector<std::vector<const AiStrategicAreaRuntime*>> categorySlots_;
};
}
