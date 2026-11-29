// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_object_map.hpp"
#include "ai_path_planner.hpp"
namespace bf {
// Concrete BotMain::updatePathfinding adapter, preserving output initialization
// before the planner calls its actual potential-obstacle producer. Both the
// entry and planner must outlive the manager's retained pathfinding list.
void originalAiBindPathPlanner(AiBotRuntimeEntry&,AiPathPlanner&);
// BotManager+0x18 list, separate from the freshly rebuilt +0x14 priority heap.
// This owns scheduling only; it does not create goals, players or paths.
class AiBotPathfinding {
    std::list<AiBotRuntimeEntry*> pending_;
public:
    const std::list<AiBotRuntimeEntry*>& pending() const{return pending_;}
    void action(AiBotObjectMap&,const AiBotScheduleConfig&,double budget,
        const std::function<double()>& budgetTime);
};
}
