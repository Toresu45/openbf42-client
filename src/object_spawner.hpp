// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
namespace bf {
// Original ObjectSpawner converts its live basis to degrees; the server creates a rigid pose.
simd::float4x4 originalSpawnerVehiclePose(const simd::float4x4& spawner,simd::float3 worldOffset);
// ObjectSpawnerTemplate0x152660. Commands are applied in executed order;
// SpawnDelay writes both extrema, so a final scalar map loses semantics.
struct ObjectSpawnerDefinition {
    float minDelay=30,maxDelay=60,timeToLive=30,distance=100,radius=5,useButtonRadius=0,damageWhenLost=1;
    int team=0,numberToSpawn=-1;
    unsigned maxSpawned=1;
    bool delayAtStart=false,active=true,holdObject=false,teamOnVehicle=false;
    simd::float3 spawnOffset={0,0,0};
    std::map<uint32_t,std::string> templates;
    std::string effectOnSpawn;
    bool command(const std::string& lowerCaseProperty,const std::string& arguments);
};
// Game::getMaxNrOfPlayers and PlayerManager::getNumberOfPlayers are distinct
// inputs. This is population interpolation, not randomized spawn delay.
float objectSpawnerDelay(const ObjectSpawnerDefinition&,int players,int maxPlayers);
struct ObjectSpawnerObject {
    simd::float3 position={0,0,0};
    std::optional<bool> armorDestroyed; // null means no Armor component.
};
class ObjectSpawnerState {
public:
    using Identity=uint64_t;
    ObjectSpawnerDefinition definition;
    std::vector<std::optional<Identity>> slots;
    std::vector<float> slotLife; // Original retained +12c array; not ticked by this method.
    std::optional<Identity> lastSpawned;
    std::optional<float> delay; // Inactive constructor does not initialize it.
    int team=0,teamOnStart=0,remaining=-1,groupId=-1;
    bool active=true,useTriggered=false,holding=false;
    ObjectSpawnerState(ObjectSpawnerDefinition,int players,int maxPlayers);
    void setTeam(int newTeam,unsigned gameState);
    void setActive(bool,int players,int maxPlayers);
    void reset(int players,int maxPlayers);
    // Bind an already successfully created initial object using the original
    // post-create accounting. Does not infer creation from a model filename.
    void adoptInitial(size_t slot,Identity,int players,int maxPlayers);
    struct Calls {
        bool server=true,frameEnabled=true;
        int players=0,maxPlayers=0;
        simd::float3 position={0,0,0};
        std::function<std::optional<ObjectSpawnerObject>(Identity)> lookup;
        std::function<void(Identity)> retire;
        // The live factory owns original pose construction and returns its ID.
        std::function<std::optional<Identity>(const std::string&,int)> create;
        // After positive count decrement/delay calculation, before slot/lastID
        // publication: PCO spawner/team binding and use-button notification.
        std::function<void(Identity,int)> afterCreate;
        // Existing hold/release consumer follows the slot loop, before clearing
        // the use trigger. Called only when the original frame gates pass.
        std::function<void()> afterSlots;
    };
    void frame(float seconds,const Calls&);
private:
    void created(int players,int maxPlayers);
};
}
