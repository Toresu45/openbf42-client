// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_host_level.hpp"
#include "ai_server_spawned_bot.hpp"
#include "ai_soldier_sound.hpp"
namespace bf {
// Views borrow the actual Real or observer-side Known generation. Secondary
// positions use their own army-specific Information lookup.
class AiInfantryEncounterSight;
class AiServerInfantryInformation {
    AiInfantryEncounterSight* sight_=nullptr;
    AiServerSoldierWorld& world_;
    std::function<bool(ObjectNode&)> occupied_;
    AiServerVehicleResolver vehicles_;
    std::function<bool(ObjectNode&)> occupiedPco_;
    std::map<uint32_t,AiStrategicInformation> units_;
    std::map<uint32_t,AiSoldierSoundEmitter> sound_;
    struct Heard {const void* generation=nullptr;AiHearingInformation view;AiHearingMobile mobile;};
    std::map<uint32_t,Heard> heard_;
    uint32_t handle(void*)const;
    ObjectNode& object(uint32_t)const;
    AiKnownInformation& known(uint32_t)const;
    AiServerVehiclePositions* vehicle(ObjectNode&)const;
    uint32_t secondary(uint32_t,int&,int)const;
    const AiInformationUnitState& strengths(uint32_t)const;
    AiAreaInformation areaFor(uint32_t);
public:
    AiServerInfantryInformation(AiServerSoldierWorld& world,std::function<bool(ObjectNode&)> occupied)
        :world_(world),occupied_(std::move(occupied)){}
    void bindScenery(AiInfantryEncounterSight& sight){sight_=&sight;}
    void bindVehicles(AiServerVehicleResolver vehicles,std::function<bool(ObjectNode&)> occupiedPco){
        vehicles_=std::move(vehicles);occupiedPco_=std::move(occupiedPco);
    }
    AiAreaInformation area(void*);
    const AiStrategicInformation* unit(void*);
    const AiSoundEmitter* sound(ObjectNode&);
    const AiHearingInformation* hearing(uint32_t);
    void bind(AiHostInformationServices&);
};
}
