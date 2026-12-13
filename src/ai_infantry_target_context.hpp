// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_change.hpp"
#include "ai_infantry_take_cover_behavior.hpp"
namespace bf {
struct AiEncounterWorld;
class SoldierPlayerOwner;
class ServerSoldierActors;
class AiSoldierPrimaryWorld;
class AiSoldierKnowledge;
class AiInfantryEncounterSight;
class AiEnvironmentGrids;
using AiHardwareCoverLookup=std::function<const AiCoverSelectionInformation*(uint32_t,ObjectNode&)>;
// The same Real/Known soldier plugins serve server-roster and encounter decisions.
class AiInfantryTargetInformation {
    AiLiveInformationWorld& live_;
    AiSoldierPrimaryWorld& primary_;
    AiSoldierKnowledge& knowledge_;
    const ServerSoldierActors& actors_;
    std::map<uint32_t,AiChangeInformation> known_;
    std::map<uint32_t,AiTakeCoverInformation> dangers_;
    void bindUnitObject(AiChangeInformation&,ObjectNode&,uint32_t);
protected:
    std::map<uint32_t,AiCoverSelectionInformation> coverViews_;
    AiCoverSelectionServices coverSelection_;
    const AiCoverSelectionInformation* coverInformation(uint32_t,AiInfantryEncounterSight&,const AiHardwareCoverLookup&);
    SoldierPlayerOwner& observer_;
    uint32_t ownHandle_=UINT32_MAX;
    AiChangeInformation self_;
public:
    AiInfantryTargetInformation(AiLiveInformationWorld&,AiSoldierPrimaryWorld&,AiSoldierKnowledge&,
        const ServerSoldierActors&,SoldierPlayerOwner&);
    AiInfantryTargetInformation(const AiInfantryTargetInformation&)=delete;
    const AiChangeInformation* information(uint32_t);
    SoldierPlayerOwner* owner(uint32_t)const;
    void bindInformation(AiFireTargetServices&);
    void bindInformation(AiInfantryTakeCoverBehaviorServices&);
    const AiTakeCoverInformation* danger(uint32_t);
    void bindCoverSelection(AiInfantryTakeCoverBehaviorServices&,AiInfantryEncounterSight&,const AiPathfindingSetup&,
        AiEnvironmentGrids&,AiHardwareCoverLookup={});
    AiCoverSelectionServices& coverSelection(){return coverSelection_;}
};
// Each bot retains its own classified vision list. Candidate poses, health and
// weapon strengths are queried through observer-side Known components. The
// caller owns the decision phase, BBFire feedback, BotMain and radio services.
class AiInfantryTargetContext:public AiInfantryTargetInformation {
    AiEncounterWorld& world_;
    AiBotVisionMemory& vision_;
    AiBotVisionMemory::Classified classified_;

    const AiCoverSelectionInformation* cover(uint32_t);
public:
    AiInfantryTargetContext(AiEncounterWorld&,SoldierPlayerOwner&,AiBotVisionMemory&);
    AiInfantryTargetContext(const AiInfantryTargetContext&)=delete;
    void classify();
    void classified(AiBotVisionMemory::Classified result){classified_=std::move(result);}
    void bind(AiFireTargetServices&);
    void bind(AiInfantryTakeCoverBehaviorServices&);
    void bind(AiInfantryTakeCoverPlanServices&);
    const AiFireTargetInformation* resolve(uint32_t);
    const AiChangeInformation* change(uint32_t h){return information(h);}
    const std::vector<const AiSpottedObject*>& neutral()const{return classified_.neutral;}
};
}
