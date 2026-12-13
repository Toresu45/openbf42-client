// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_steering.hpp"
#include <functional>
#include <optional>
#include <vector>

namespace bf {
// A validated Information generation. Plugin presence is from the Information
// slots, which can differ from the attached object's template or plugin flags.
struct AiVehicleScoreInformation {
    uint32_t handle=UINT32_MAX,types=0,flags=0;
    int side=0;
    bool primary=false,physical=false,mobile=false,unit=false,armament=false;
    float temperature=0;
};
struct AiVehicleUrgencyServices {
    uint32_t current=UINT32_MAX;int side=0;
    std::array<float,6> enemyStrength{},enemyTypes{};
    using Handle=uint32_t;
    std::function<std::optional<AiVehicleScoreInformation>(Handle)> resolve;
    // AIObject::getPrimaryObject()->getInformation(side), including primary self.
    std::function<Handle(Handle)> primaryInformation;
    // first/next on the primary's registered secondary list. Stop on the first
    // invalid Information when scoring crew. Preserve authored insertion order.
    using VisitChild=std::function<bool(Handle)>;
    std::function<void(Handle,const VisitChild&)> visitChildren;
    std::function<bool(Handle)> occupied,exposedSoldier;
    std::function<int(Handle)> teamLockSide,strengthType;
    std::function<int()> soldierStrengthType;
    std::function<std::array<float,6>(Handle)> battle;
    std::function<float(Handle)> maxSpeed,engineHeat,health,unitLockTime;
    std::function<std::optional<int>(Handle)> driverBotId;
    int botId=-1;
    std::function<int(int)> targetArea;
    std::function<std::vector<Handle>()> spotted;
    std::function<AiDirection(Handle)> position;
    std::function<bool(Handle,const AiDirection&)> canAim;
    std::function<float(Handle)> longestWeaponRange;
    std::function<std::vector<Handle>(float)> nearbyEnemies;
    // Eligible neighboring area position minus assigned area position,
    // converted to world axes (original 0x60accc). Preserve neighbor order.
    std::function<std::vector<AiDirection>()> strategicDirections;
    std::function<double()> time;
    std::function<float()> lastRequestTime;
    std::function<Handle()> lastRequest;
    std::function<void()> clearRequest;
};
float originalAiVehicleUrgency(uint32_t candidate,bool different,float combatInclination,
    float moveInclination,const AiVehicleUrgencyServices&);
}
