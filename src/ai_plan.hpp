// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_input.hpp"
#include <array>
#include <functional>
#include <memory>
#include <optional>
namespace bf {
class AiPlanInterpreter;
struct AiInfantryFireServices;
struct AiInfantryFireWrapperServices;
struct AiPlanFlow {bool proceed=true,done=false;};
struct AiPlanContext {
    AiPlayerInput& input;
    // BotMain+0x226, initialized false. One shared latch per bot, not per node.
    bool& wasDead;
    std::function<bool()> playerIsAlive;
    unsigned lod=0;
    AiPlanInterpreter& interpreter;
    // Shared interpreter entries read the invoking bot, never a first-bot
    // closure captured when the authored equipment interpreter is created.
    const AiInfantryFireServices* infantryFire=nullptr;
    const AiInfantryFireWrapperServices* infantryFireWrapper=nullptr;
    std::function<float()> boatForwardSpeed={};
    std::function<bool()> planeAirborne={};
    std::function<float()> planeSpeed={};
};
bool originalAiJustSpawned(bool& wasDead,bool playerIsAlive);
class AiPlanStatement {
public:
    explicit AiPlanStatement(int behavior):behaviorId(behavior){}
    virtual ~AiPlanStatement()=default;
    AiPlanStatement(const AiPlanStatement&)=delete;
    AiPlanStatement& operator=(const AiPlanStatement&)=delete;
    virtual unsigned id()const=0;
    virtual uint64_t controls()const{return 0;}
    virtual unsigned infoType()const{return 0;}
    virtual bool executeDefault(AiPlanContext&,AiPlanFlow&)=0;
    const int behaviorId;
};
class AiResetControlsPlan final:public AiPlanStatement {
public:
    AiResetControlsPlan(bool movement,bool look,bool actions,int behavior);
    AiResetControlsPlan(unsigned input,int behavior);
    unsigned id()const override{return 13;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool movement,look,actions;
    std::optional<unsigned> singleInput;
private:
    uint64_t controls_=0;
};
class AiWhilePlan final:public AiPlanStatement {
public:
    using Condition=std::function<bool(AiPlanContext&)>;
    AiWhilePlan(Condition,std::shared_ptr<AiPlanStatement> child,int behavior);
    unsigned id()const override{return 5;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    Condition condition;
    std::shared_ptr<AiPlanStatement> child;
    bool breakPending=false,checkCondition=true,waitForChild=true;
};
class AiPlanInterpreter {
public:
    using Entry=std::function<bool(AiPlanStatement&,AiPlanContext&,AiPlanFlow&)>;
    // 31 statement types, 3 original LOD levels; all initially disabled.
    bool activateDefault(unsigned statement,unsigned lod);
    bool addEntry(unsigned statement,unsigned lod,Entry);
    bool execute(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
    uint32_t enabledMask(unsigned lod)const;
private:
    std::array<uint32_t,3> masks{};
    std::array<std::array<std::shared_ptr<Entry>,3>,31> entries{};
};
bool originalAiInfantryResetEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiGroundVehicleResetEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiBoatResetEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
// BBPIdleInfantery::createPlan admission and ownership. Script debugger/context
// clearing occurs before reuse/replacement, including the ineligible branch.
// The caller supplies the original eligibility byte and hasPlan() state.
std::shared_ptr<AiPlanStatement> originalAiInfantryIdlePlan(bool eligible,int behaviorId,
    bool hasPlan,std::shared_ptr<AiPlanStatement>& current,
    const std::function<void()>& clearContext,const std::function<void()>& clearDebugger={});
}
