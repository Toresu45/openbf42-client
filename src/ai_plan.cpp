// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_plan.hpp"
#include <cmath>
#include "binary.hpp"
namespace bf {
bool originalAiJustSpawned(bool& wasDead,bool alive){
    if(!alive){wasDead=true;return true;}
    if(!wasDead)return false;
    wasDead=false;return true;
}
AiResetControlsPlan::AiResetControlsPlan(bool m,bool l,bool a,int behavior):AiPlanStatement(behavior),movement(m),look(l),actions(a){}
AiResetControlsPlan::AiResetControlsPlan(unsigned input,int behavior):AiPlanStatement(behavior),movement(false),look(false),actions(false),singleInput(input){
    // PPC slw examines six shift bits and returns zero for shifts32..63;
    // the original constructor then sign-extends the 32-bit result.
    const unsigned shift=input&63u;
    const uint32_t word=shift<32?(uint32_t(1)<<shift):0;
    controls_=uint64_t(int64_t(int32_t(word)));
}
bool AiResetControlsPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow.proceed=flow.done=true;return true;}
AiWhilePlan::AiWhilePlan(Condition c,std::shared_ptr<AiPlanStatement> s,int behavior):AiPlanStatement(behavior),condition(std::move(c)),child(std::move(s)){
    demand(bool(condition)&&bool(child),"Original While plan requires condition and child");
}
bool AiWhilePlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){
    if(breakPending){flow.proceed=flow.done=true;breakPending=false;return true;}
    if(checkCondition&&!condition(context)){flow.proceed=flow.done=true;return true;}
    context.interpreter.execute(*child,context,flow);
    checkCondition=waitForChild?flow.done:true;
    flow.done=false;return true;
}
bool AiPlanInterpreter::activateDefault(unsigned statement,unsigned lod){
    if(statement>=entries.size())return false;
    demand(lod<3,"Native guard: invalid original AI LOD");
    if(entries[statement][lod])return false;
    for(unsigned i=lod;i<3;++i){if(entries[statement][i])break;masks[i]|=uint32_t(1)<<statement;}
    return true;
}
bool AiPlanInterpreter::addEntry(unsigned statement,unsigned lod,Entry entry){
    if(statement>=entries.size())return false;
    demand(lod<3&&bool(entry),"Native guard: invalid original AI entry or LOD");
    if(entries[statement][lod])return false;
    const auto sharedEntry=std::make_shared<Entry>(std::move(entry));
    for(unsigned i=lod;i<3;++i){if(entries[statement][i])break;entries[statement][i]=sharedEntry;masks[i]|=uint32_t(1)<<statement;}
    return true;
}
uint32_t AiPlanInterpreter::enabledMask(unsigned lod)const{demand(lod<3,"Native guard: invalid original AI LOD");return masks[lod];}
bool AiPlanInterpreter::execute(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    demand(bool(context.playerIsAlive),"Missing original AIPlayer alive provider");
    if(originalAiJustSpawned(context.wasDead,context.playerIsAlive())){flow.done=false;flow.proceed=true;return true;}
    const unsigned id=statement.id();
    demand(context.lod<3&&id<entries.size(),"Native guard: invalid original AI statement or LOD");
    if(!(masks[context.lod]&(uint32_t(1)<<id))){flow.done=true;flow.proceed=false;return false;}
    auto& entry=entries[id][context.lod];
    return entry?(*entry)(statement,context,flow):statement.executeDefault(context,flow);
}
bool originalAiInfantryResetEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* reset=dynamic_cast<AiResetControlsPlan*>(&statement);
    demand(reset,"Native guard: wrong statement for original infantry ResetControls entry");
    // hasSingleInput0x6e5f28 tests the stored control mask, not the ctor
    // overload. PPC shifts32..63 produce zero and take the category path.
    if(reset->controls()){
        demand(reset->singleInput.has_value(),"Native guard: reset mask lacks original input");
        demand(*reset->singleInput<55,"Native guard: original ResetControls input outside PlayerInput");
        if(context.input.admits(*reset->singleInput))context.input.values[*reset->singleInput]=0;
    }else originalAiInfantryResetControls(context.input,reset->movement,reset->look,reset->actions);
    flow.done=flow.proceed=true;return true;
}
bool originalAiGroundVehicleResetEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* reset=dynamic_cast<AiResetControlsPlan*>(&statement);
    demand(reset,"Ground vehicle reset requires a ResetControls statement");
    if(reset->controls())return originalAiInfantryResetEntry(statement,context,flow);
    auto clear=[&](unsigned id){if(context.input.admits(id))context.input.values[id]=0;};
    if(reset->movement)for(unsigned id:{0u,2u,1u,3u})clear(id);
    if(reset->look){clear(4);clear(5);}
    if(reset->actions)for(unsigned id:{8u,23u,14u,15u,16u,29u,28u,10u,24u})clear(id);
    flow.proceed=flow.done=true;
    return true;
}
bool originalAiBoatResetEntry(AiPlanStatement& statement,AiPlanContext& context,AiPlanFlow& flow){
    auto* reset=dynamic_cast<AiResetControlsPlan*>(&statement);
    demand(reset,"BoatResetControls requires a ResetControls statement");
    if(reset->controls())return originalAiInfantryResetEntry(statement,context,flow);
    auto write=[&](unsigned id,float value){if(context.input.admits(id))context.input.values[id]=value;};
    flow.proceed=flow.done=true;
    if(reset->movement){
        demand(bool(context.boatForwardSpeed),"Boat reset requires the current hull's forward speed");
        const float speed=context.boatForwardSpeed();
        for(unsigned id:{0u,2u,1u})write(id,0);
        // 0x62cd24 tests 1 before comparing the same magnitude to 0.03.
        // Every finite speed that reaches the second comparison takes the logarithmic branch.
        if(std::fabs(speed)>1.f){
            const float brake=float(std::log10(double(std::fma(9.f,std::fabs(speed),1.f))));
            write(3,speed>0?-brake:brake);
            flow.done=false;
        }else write(3,0);
    }
    if(reset->look){write(4,0);write(5,0);}
    if(reset->actions)for(unsigned id:{8u,23u,14u,15u,16u,17u,18u,19u,29u,28u,10u,24u})write(id,0);
    return true;
}
std::shared_ptr<AiPlanStatement> originalAiInfantryIdlePlan(bool eligible,int behavior,
    bool hasPlan,std::shared_ptr<AiPlanStatement>& current,const std::function<void()>& clearContext,
    const std::function<void()>& clearDebugger){
    if(clearDebugger)clearDebugger();
    demand(bool(clearContext),"Missing original bot script context clear provider");clearContext();
    if(!eligible){current.reset();return {};}
    if(hasPlan){demand(bool(current),"Native guard: hasPlan with null original plan");if(current->behaviorId==behavior)return current;}
    current.reset();
    return std::make_shared<AiWhilePlan>([](AiPlanContext&){return true;},std::make_shared<AiResetControlsPlan>(true,true,true,behavior),behavior);
}
}
