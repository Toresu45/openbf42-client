// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_decisions.hpp"
#include "ai_path_smoothing.hpp"
namespace bf {
class AiBotMainOwner;
struct AiBotControlledAI {
    ObjectNode* object=nullptr;
    // Null means a proven absent IAIObject on the actual controlled object,
    // not a missing native component factory or an unimplemented vehicle.
    const void* identity=nullptr;
};
struct AiBotEquipmentPhysical {
    std::function<bool()> enabled;
    std::function<bool(int)> enable,disable;
};
struct AiBotEquipmentProviders {
    std::function<AiBotControlledAI()> currentObject;
    // Original side-specific AIObject::getInformation, queried twice on a
    // change. Must use the retained identity, not query another controlled
    // object or replace a missing generation with the previous soldier.
    std::function<uint32_t(const AiBotControlledAI&,int)> informationHandle;
    std::function<bool()> playerAlive;
    std::function<double()> gameTime;
    // Established absence is allowed only where the original checks null.
    std::function<std::optional<AiBotEquipmentPhysical>(const AiLiveInformation&)> physical;
    // Bind originalAiBotResetControls with the published equipment's type/death
    // getters and the owner's input. An Infantry-only reset is not equivalent.
    std::function<void()> resetAllControls;
};
// BotMain::updateBotVehicle and resetPathfinding, sharing the existing actual
// decision/plan/path/smoothing storage. This is not updateBot, full BotMain
// construction, or the separate equipment-change Trigger in decisionMaking.
// The supplied Information world admits own-side Real equipment records;
// valid Known equipment rejects rather than masquerading as a stale handle.
class AiBotEquipmentRefresh {
    AiLiveInformationWorld& information_;
    AiBotDecisions& decisions_;AiBotPlanState& plan_;
    std::function<void()> resetPaths_;
    float& maximumRemovalDistance_;AiPathSmoothingState& smoothing_;
    const int& side_; // BotMain+30; getSide0x6ff688 is a pure load of this word.
    AiBotEquipmentProviders providers_;
    bool owned225_=false;std::optional<float> ownedRefreshTime_;
    const AiLiveInformation* resolve(uint32_t)const;
public:
    bool& field225;
    // Original constructor does not initialize +270. It is written on the
    // changed-AI branch, unlike the no-AI and same-handle returns.
    std::optional<float>& refreshedAt;
    AiBotEquipmentRefresh(AiLiveInformationWorld&,AiBotDecisions&,AiBotPlanState&,
        AiPathProgress&,AiPathSmoothingState&,const int& botSide,AiBotEquipmentProviders);
    // Bind the original assigned BotMain fields and AStar resource, including on a later life.
    AiBotEquipmentRefresh(AiLiveInformationWorld&,AiBotMainOwner&,AiAStarPool&,AiBotEquipmentProviders);
    AiBotEquipmentRefresh(const AiBotEquipmentRefresh&)=delete;
    AiBotEquipmentRefresh& operator=(const AiBotEquipmentRefresh&)=delete;
    void resetPathfinding();
    bool update(bool* noAI=nullptr);
};
}
