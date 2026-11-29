// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
#include <functional>
namespace bf {
int originalAiKitType(const std::string&);
struct AiKitTemplate {
    std::string name;int type=6;AiDeclarationSource source;
    std::array<int,2> strategicStrength{};
    std::array<int,6> battleStrength{};
    bool allowedAllied=true,allowedAxis=true,initialized=false;
};
class AiKitRegistry {
    std::map<std::string,std::shared_ptr<AiKitTemplate>> names_;
    std::array<std::shared_ptr<AiKitTemplate>,6> types_{};
    std::shared_ptr<AiKitTemplate> active_;
public:
    AiCommandResult command(const std::string&,const std::vector<std::string>&,AiDeclarationSource={});
    const AiKitTemplate* named(const std::string&)const;
    const AiKitTemplate* active()const{return active_.get();}
    std::array<const AiKitTemplate*,6> byType()const;
    // pickupKit: after actual AIObject update, cache the actual Unit object's
    // six battle strengths once on the shared Kit selected by KitType.
    bool initializeFromUnit(int actualKitType,const std::array<int,6>& battle);
};
std::array<float,6> originalAiArmourClassValues();
// BotSpawner::findKitDiff actually reads only its second six-float array and
// the kit battle array, despite its four-array signature in the retail binary.
float originalAiKitSpawnWeight(const std::array<float,6>& categoryWeights,
    const std::array<int,6>& kitBattle,const std::array<float,6>& armour);
struct AiSpawnSelectionScratch {
    // Original global vector persists between calls. Null/disallowed entries
    // write but do not advance the destination index; preserve that behavior.
    struct KitWeight {float weight=0;int type=0;};
    std::array<KitWeight,6> kitWeights{};
};
using AiSpawnPosition=std::array<float,2>;
using AiSpawnWorldPosition=std::array<float,3>;
struct AiSpawnStrategicObject {
    std::function<AiSpawnPosition(int)> position;
    std::function<float(int)> spawnValue; // original float at +0x9c+side*4
    std::function<int()> objectType;
    std::function<int(int)> knownEmptyVehicleCount; // getKnownEmptyVehicles().size()
};
class AiSpawnReservations;
struct AiSpawnEnvironment {
    // The original shared Rand uniform stream, not a per-bot RNG.
    std::function<float()> uniform;
    std::function<const std::vector<int>&(int)> spawnGroups;
    std::function<bool(int,int)> groupActive; // side, group
    std::function<AiSpawnWorldPosition(int)> groupPosition;
    std::function<const AiSpawnStrategicObject*(int)> strategicObject;
    std::function<const AiSpawnStrategicObject*(AiSpawnWorldPosition,int)> objectAtPosition;
    std::function<int(int,int)> reservedSpawns;
    std::function<void(int,int)> reserveSpawn;
    // Production IAIMain::getSAI captures once per overload.
    std::function<AiSpawnReservations*(int)> captureReservations={};
};
// The one-argument original overload. Reservations happen before returning.
int originalAiWeightedSpawnGroup(int side,const AiSpawnEnvironment&);
struct AiBotSpawnSelection {
    int side=0,requestedGroup=0,previousStrategicObject=-1;
    std::function<int()> botSpawnPoint;
    std::function<void(int,int)> setSpawnTarget; // group, original KitType
};
// Complete original BotSpawner choice after the SAI supplied its category
// weights and old strategic object. Does not fabricate those SAI providers.
bool originalAiSelectBotSpawn(const AiBotSpawnSelection&,const AiSpawnEnvironment&,
    const std::array<const AiKitTemplate*,6>&,const std::array<float,6>& categoryWeights,
    const std::array<float,6>& armour,AiSpawnSelectionScratch&);
}
