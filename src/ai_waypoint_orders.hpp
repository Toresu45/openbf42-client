// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_waypoints.hpp"
namespace bf {
// Original getIntersection (6307b0). Horizontal edges precede vertical edges.
std::optional<AiSpawnPosition> originalAiBoxIntersection(AiSpawnPosition low,AiSpawnPosition high,
    AiSpawnPosition origin,AiSpawnPosition direction);
// Original area+11c constructor store and virtual getOrderPos. Initial entries
// all use the authored second corner; later position writers are caller-owned.
class AiStrategicOrderPositions {
    std::vector<AiSpawnPosition> values_;
public:
    AiStrategicOrderPositions(size_t vehicleCount,AiSpawnPosition authoredCenter);
    AiSpawnPosition get(const AiStrategicAreaSpatial&,int type,int side,size_t currentVehicleCount)const;
    const auto& values()const{return values_;}
};
bool originalAiLandingZoneUser(uint32_t mask,int equipmentType);
struct AiOrderStrategicObject {
    int id=-1,type=0;
    std::function<bool(int)> landingZoneUser;
    std::function<AiSpawnPosition(int)> position;
    std::function<AiSpawnPosition(int,int)> orderPosition;
    std::function<AiSpawnPosition(int,float)> randomPosition;
    std::function<float(int)> radius;
};
// Borrows each provider and shared state. Generic road/link strategic objects
// use their own real virtual providers instead of being coerced to areas.
AiOrderStrategicObject originalAiOrderArea(int id,const AiStrategicAreaSpatial&,
    uint32_t landingZoneUsers,const AiStrategicOrderPositions&,
    const std::function<size_t()>& vehicleCount,const std::function<float()>& sharedUniform);
struct AiGroundOrderServices {
    std::function<const AiLiveInformation*()> currentEquipment;
    std::function<float(const AiLiveInformation&)> physicalRadius;
    std::function<int(const AiLiveInformation&)> mobileSearchType,unitEquipmentType;
    std::function<bool(int,AiSpawnPosition)> validPosition;
    std::function<float(float,float)> terrainHeight;
};
// AIStrategicArea::orderAirBot builds WPAltitudeMoveTo from the selected route.
std::unique_ptr<AiWaypointList> originalAiAirStrategicOrder(const AiOrderStrategicObject&,int side,
    const std::vector<const AiOrderStrategicObject*>&,const std::function<float(float,float)>& terrainHeight);
// AIStrategicArea::orderFixedBot, for equipment without Mobile Information.
std::unique_ptr<AiMoveToWaypoints> originalAiFixedStrategicOrder(const AiOrderStrategicObject&,int side,
    const std::vector<const AiOrderStrategicObject*>&,const std::function<float(float,float)>& terrainHeight);
enum class AiStrategicOrderKind {MoveTo,RequiresLandingZone,RequiresAirOrder,RequiresNonMobileOrder};
struct AiGroundOrderResult {
    AiStrategicOrderKind kind=AiStrategicOrderKind::MoveTo;
    std::unique_ptr<AiMoveToWaypoints> waypoints;
    // Explicit boundary for original WPBeachLanding/WPMoveToBeachLanding.
    // No waypoint replacement may occur while kind!=MoveTo.
    int landingObject=-1,searchType=-1;
    float landingRadius=0;
    std::vector<AiMoveToWaypoint> precedingPoints;
};
struct AiLandingZone;
// Complete the landing branch using the same Equipment position read by orderNormalBot.
// The selected zone is published to the owning BotMain by the waypoint constructor.
std::unique_ptr<AiWaypointList> originalAiBeachLandingOrder(const AiGroundOrderResult&,bool routed,
    const std::vector<const AiLandingZone*>& attached,V3 equipmentPosition,const AiLandingZone*& botZone,
    std::function<float()> sharedUniform,std::function<bool(int,AiSpawnPosition)> validPosition);
// orderBot dispatch + orderNormalBot's full non-landing branches. suppliedPath
// is the original selected strategic list, not a nearest-area/chase heuristic.
// Calls getRadius -> Mobile template type -> Unit template equipment type in
// original order; resulting waypoint ownership is committed by the caller.
AiGroundOrderResult originalAiGroundStrategicOrder(const AiOrderStrategicObject& origin,
    int side,const std::vector<const AiOrderStrategicObject*>& suppliedPath,
    const AiGroundOrderServices&);
}
