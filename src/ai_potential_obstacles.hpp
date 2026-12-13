// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_path_planner.hpp"
#include "ai_live_information.hpp"
#include "geometry_bounds.hpp"
namespace bf {
class AiKnownInformation;
class AiBotMainOwner;
struct AiObstacleCircles {float radius=0;std::vector<std::array<float,2>> points;};
// AIObjectPhysical::getSubSpheres2d. Appends to output; equal/short bounds
// preserve the retail center.x/center.x fallback (not an inferred X/Z fix).
float originalAiSubSpheres2d(const std::function<GeometryBounds()>& bounds,
    const std::function<V3()>& center,const std::function<float()>& radius,
    std::vector<std::array<float,2>>& output);
struct AiObstaclePhysical {
    std::function<V3()> sphereLocalOffset;
    std::function<float()> smallestRadius;
    std::function<AiObstacleCircles()> subSpheres;
    std::function<float()> radius={}; // Physical+28, around the object origin.
};
struct AiObstacleMobile {
    std::function<V3()> speed;
    std::function<float()> maximumSpeed;
};
// Actual Information generation plus its AIObject/interface consumers.
// Optional plugin means absent, never an unimplemented successful factory.
// resolve must validate the current handle generation; all returned records
// and original services must outlive each operation.
struct AiObstacleInformation {
    const AiLiveInformation* information=nullptr;
    std::optional<AiObstaclePhysical> physical;
    std::optional<AiObstacleMobile> mobile;
    std::function<bool()> isPrimary,spawnerHolding;
    std::function<const AiObstacleInformation*()> primaryObject,spawner;
    std::function<uint32_t(int)> sideInformation;
    std::function<ObjectNode*()> object;
    const AiKnownInformation* known=nullptr;
    uint32_t knownHandle=UINT32_MAX;
    std::function<uint32_t(int)> spawnerInformation={};
    const M4& transformation()const;
    std::array<float,3> position()const;
    uint32_t types()const;
    uint32_t handle()const{return information?information->handle:knownHandle;}
    V3 facing()const;
};
// BotMain+7c optional goal interface. +14/+18 write/read the invalid flag;
// +c obtains its position, +1c its radius. Missing production implementations
// must remain explicit, rather than returning an invented target position.
struct AiObstacleGoal {
    std::function<void(bool)> setInvalid;
    std::function<bool()> invalid;
    std::function<bool(V3&)> position;
    std::function<float()> radius;
};
struct AiPotentialObstacle {
    float time=0,radius=0;V3 position{};float pointRadius=0;
    std::vector<std::array<float,2>> points;
};
struct AiPotentialObstacleProviders {
    std::function<const AiObstacleInformation*(uint32_t)> resolve;
    std::function<int()> side;
    std::function<double()> time;
    std::function<float()> maximumAge,maximumSpeed;
    std::optional<AiObstacleGoal> goal;
};
// BotMain add/update/getPotentialObstacles. The sensing/plan callers must add
// actual encountered handles; this is not an invented nearby-object scan.
class AiPotentialObstacles {
    std::map<uint32_t,AiPotentialObstacle> ownedRecords_;
    AiBotMainOwner* bot_=nullptr;
    std::map<uint32_t,AiPotentialObstacle>& mutableRecords();
    uint32_t currentHandle()const,trackedHandle()const;
    std::array<AiBotPath,4>& paths_;
    std::vector<AiLocalRestriction>& restrictions_;
    bool& obstaclesChanged_;
    AiPotentialObstacleProviders providers_;
    uint32_t spawnerHandle(const AiObstacleInformation&)const;
    uint32_t primaryTarget()const;
    void changed();
public:
    uint32_t equipment=UINT32_MAX,trackedObstacle=UINT32_MAX; // +a0/+1d8
    AiPotentialObstacles(AiPathProgress&,AiPathPlanner&,AiPotentialObstacleProviders);
    AiPotentialObstacles(AiBotMainOwner&,AiPotentialObstacleProviders);
    const AiObstacleInformation* resolve(uint32_t)const;
    bool add(uint32_t);
    void update();
    void appendHandles(std::vector<uint32_t>&)const;
    const std::map<uint32_t,AiPotentialObstacle>& records()const;
    size_t count()const{return records().size();}
};
}
