// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include <map>
namespace bf {
// A binding to the actual BotMain player and BFPlayer::getVehicle result.
// This is neither current-equipment Information nor a model/root relation.
struct AiBotObjectMapPlayer {
    std::function<ObjectNode*()> vehicle;
};
struct AiBotObjectMapServices {
    std::function<const AiBotObjectMapPlayer&(AiBotRuntimeEntry&)> player;
    // Same explicit IObject -> IAIObject association contract as sight:
    // nullopt is unresolved; engaged nullptr is established absence.
    std::function<std::optional<const void*>(ObjectNode&)> objectAi;
    std::function<uint32_t(const void*)> pluginFlags;
};
// BotManager+0x108 and +0x14. Stable slots are resolved through the supplied
// runtime, so the map never caches a BotMain/entry pointer as its mapped value.
// The same manager must be supplied to rebuild and find. Entry/player/object
// bindings must remain valid across this synchronous original manager phase.
class AiBotObjectMap {
    std::map<const void*,unsigned> slots_;
    std::vector<AiBotRuntimeEntry*> pathfinding_;
public:
    void rebuild(const AiBotRuntime&,const AiBotObjectMapServices&);
    AiBotRuntimeEntry* find(const void* aiObject,const AiBotRuntime&) const;
    size_t size() const{return slots_.size();}
    const std::vector<AiBotRuntimeEntry*>& pathfindingHeap() const{return pathfinding_;}
    // Original queue extraction order, including equal-priority child choice.
    // This does not run the unfinished BotManager::actionPathfinding service.
    AiBotRuntimeEntry* popPathfinding();
};
}
