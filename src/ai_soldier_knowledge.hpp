// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_primary.hpp"
#include "ai_known_information_world.hpp"
#include "ai_known_soldier_components.hpp"
namespace bf {
struct AiSoldierKnowledgeServices {
    std::function<double()> time;
    std::function<int()> numberOfSides;
    std::function<void(int,bool,uint32_t)> addToGrid,removeFromGrid,safeRemoveFromGrid,addAndUpdateGrid;
    AiKnownSoldierMobile::SectorInformation sectorInformation;
};
// Concrete lazy observer-side factories for the same Soldier generations as
// AiSoldierPrimaryWorld. No copied enemy health/position or fixture plugins.
// Attach after the original initial team assignment, before observation. Side
// migration and other AI object classes remain explicit unsupported paths.
// Destroy this owner before the shared live pool/primary components/services.
class AiSoldierKnowledge {
    struct Impl;std::unique_ptr<Impl> impl;
public:
    AiSoldierKnowledge(AiLiveInformationWorld&,AiSoldierPrimaryWorld&,AiSoldierKnowledgeServices);
    ~AiSoldierKnowledge();
    AiSoldierKnowledge(const AiSoldierKnowledge&)=delete;
    AiSoldierKnowledge& operator=(const AiSoldierKnowledge&)=delete;
    void attachEntered(ObjectNode&);
    AiKnownInformationWorld& world();
    const AiKnownInformationWorld& world()const;
    AiKnownSoldierPhysical& physical(uint32_t)const;
    AiKnownSoldierMobile& mobile(uint32_t)const;
    AiKnownSoldierUnit& unit(uint32_t)const;
    AiKnownSoldierArmament& armament(uint32_t)const;
};
}
