// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_move_to.hpp"
#include "ai_potential_obstacles.hpp"
#include "ai_strategic_area.hpp"
#include <deque>
namespace bf {
// AIStrategicArea::isInside is deliberately side-independent: the retail
// method uses side1's center even when the requesting bot belongs to side2.
bool originalAiStrategicAreaContains(const AiStrategicAreaSpatial&,V3);
AiSpawnPosition originalAiStrategicAreaRandomPosition(const AiStrategicAreaSpatial&,
    int side,float scale,const std::function<float()>& sharedUniform);
struct AiWaypointArea {
    const AiStrategicAreaSpatial* spatial=nullptr;
    std::function<int(int)> tacticalStatus; // original area+0x70+side*4
};
struct AiWaypointServices {
    std::function<float()> maximumPathPositionRemovalDistance;
    std::function<int()> side;
    // Only AIStrategicArea is admitted here, not every strategic object.
    std::function<std::optional<AiWaypointArea>(int)> area;
    std::function<float()> sharedUniform;
};
struct AiMoveToWaypoint {V3 position{};int strategicObject=-1;};
class AiWaypointList {
protected:
    bool changed_=true,completed_=false,error_=false;
public:
    virtual ~AiWaypointList()=default;
    virtual unsigned id()const=0;
    virtual bool goalPoint(V3&)const=0;
    virtual float urgency(V3,const AiWaypointServices&)=0;
    virtual float radius()const{return 0;}
    bool changed()const{return changed_;}
    void clearChanged(){changed_=false;}
    bool completed()const{return completed_;}
    bool error()const{return error_;}
    void setError(bool value){error_=value;}
};
class AiAltitudeRoute:public AiWaypointList {
public:
    const float desiredClearance; // WPAltitudeMoveTo +0x14, constructor's third float.
    explicit AiAltitudeRoute(float altitude):desiredClearance(altitude){}
};
class AiBeachWaypoints:public AiWaypointList {
public:
    virtual bool insideLandingZone()const=0;
    virtual V3 landingZoneCentre()const=0;
};
// WPEmpty is ID8, not an empty WPMoveTo(ID1). Its urgency call updates the
// retained point and changed byte even though its returned urgency is zero.
class AiEmptyWaypoints final:public AiWaypointList {
    V3 position_;
public:
    explicit AiEmptyWaypoints(V3 p):position_(p){}
    unsigned id()const override{return 8;}
    bool goalPoint(V3& out)const override{out=position_;return true;}
    float urgency(V3,const AiWaypointServices&)override;
};
// BotMain owns one replaceable WaypointList; generators borrow this owner,
// never retain the previous list across setWaypoints/death/respawn.
class AiBotWaypoints {
    std::unique_ptr<AiWaypointList> current_;
public:
    AiWaypointList* get()const{return current_.get();}
    AiWaypointList& require()const;
    void replace(std::unique_ptr<AiWaypointList>);
    // Persistent path/obstacle consumers re-query BotMain's current list.
    AiObstacleGoal obstacleGoal();
};
// Retail WPMoveTo (WaypointList ID1). Owns the ordered records and original
// changed/completed/error bytes; does not choose destinations or run a bot.
class AiMoveToWaypoints final:public AiWaypointList {
    std::deque<AiMoveToWaypoint> points_;
    float radius_=5;uint32_t constructorWord_=0;
    void removeFirst();
public:
    AiMoveToWaypoints(float radius,uint32_t word,const std::vector<V3>&,int finalStrategicObject);
    AiMoveToWaypoints(float radius,uint32_t word,const std::vector<AiMoveToWaypoint>&);
    bool goalPoint(V3&)const override;
    float urgency(V3 position,const AiWaypointServices&)override;
    float radius()const override{return radius_;}
    uint32_t constructorWord()const{return constructorWord_;}
    unsigned id()const override{return 1;}
    const auto& points()const{return points_;}
    // Borrows this object; callbacks must not outlive the owning WaypointList.
    AiObstacleGoal obstacleGoal();
};
// Exact no-break condition selected by BBPGotoWaypointSoldier for type1.
bool originalAiBapConditionFalse();
// Fresh type1 branch 0x6a6298/0x6a67a8..0x6a686c. The caller must perform
// original plan cancellation/context clear and type admission beforehand.
// This produces the inner statement's arguments; the preceding pose statement
// and BAPIWMoveTo wrapper are separate original scheduler dependencies.
std::optional<AiMoveToFindingArguments> originalAiFreshWaypointMoveArguments(
    const AiMoveToWaypoints&,float mobileMaximumSpeed,int32_t driveControls,int behavior);
}
