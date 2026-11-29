// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <list>
#include <vector>
namespace bf {
// Native storage for SpHandlePool<Information,65535>. Pointees are owned by
// the caller, just as original Information destruction is outside the pool.
// Do not substitute Object IDs or player IDs for these generation handles.
class AiInformationHandles {
public:
    AiInformationHandles();
    AiInformationHandles(const AiInformationHandles&)=delete;
    AiInformationHandles& operator=(const AiInformationHandles&)=delete;
    uint32_t add(void* information); // zero when full
    void* lookup(uint32_t handle) const;
    bool replace(uint32_t handle,void* information);
    // AIObjectReal::setSide0x65ef68 clears the pointer without changing the
    // generation or returning the slot to the pool free list.
    bool clearValue(uint32_t handle);
    void* remove(uint32_t handle); // release before caller destroys pointee
private:
    struct Slot {void* value=nullptr;uint16_t generation=0,next=0;};
    std::vector<Slot> slots;
    uint16_t firstFree=1,lastFree=65535;
};
// AIObjectReal::init: six fixed plugin slots (Cover,Physical,Mobile,Unit,
// Armament,Control), then own-side Information creation iff side != 0.
void originalAiObjectInitialize(const std::array<std::function<void()>,6>& plugins,
    int side,const std::function<void(int)>& createInformation);

struct AiBotLifecycle {
    bool inTransition=false; // BotMain+0x5b; distinct from forcedDead (+0x5d)
    bool forcedDead=false;
    std::array<float,3> spawnPosition{};
};
bool originalAiBotIsDead(const AiBotLifecycle&,const std::function<bool()>& playerIsAlive);
struct AiBotSpawnProviders {
    std::function<void()> updateBotVehicle; // original call passes nullptr
    std::function<void()> updateBot;
    std::function<uint32_t()> currentEquipment;
    // Query the live Information position after both preceding updates.
    std::function<std::array<float,3>(void*)> informationPosition;
    std::function<bool()> strategicAiEnabled;
    std::function<void()> notifyStrategicAlive;
};
// BotManager::setBotIsAlive. Returns false if no transition is outstanding.
// Does not set BFPlayer alive or create a soldier; GameServer already did so.
bool originalAiBotSpawned(AiBotLifecycle&,const AiInformationHandles&,const AiBotSpawnProviders&);
void originalAiBotKilled(AiBotLifecycle&,const std::function<bool()>& strategicAiEnabled,
    const std::function<void()>& notifyStrategicDead);

// Exact subset of BotManager's per-bot schedule record reset by actionDeadBots.
// Other counters/budgets belong to their original consumers and are untouched.
struct AiBotScheduleEntry {
    uint32_t field04=0,field08=0;
    bool field14=false;
    double field18=0;
    std::function<bool()> isDead;
};
// Lists contain the original manager's stable bot indices, in insertion order.
void originalAiPromoteLivingBots(std::list<unsigned>& dead,std::list<unsigned>& active,
    const std::vector<AiBotScheduleEntry*>& entries);
}
