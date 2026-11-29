// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_equipment.hpp"
#include "ai_bot_construction.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiBotEquipmentRefresh::AiBotEquipmentRefresh(AiLiveInformationWorld& information,
    AiBotDecisions& decisions,AiBotPlanState& plan,AiPathProgress& paths,
    AiPathSmoothingState& smoothing,const int& side,AiBotEquipmentProviders providers):
    information_(information),decisions_(decisions),plan_(plan),resetPaths_([&paths]{
        for(auto& path:paths.paths)path.reset();paths.setActiveCache(0);
    }),maximumRemovalDistance_(paths.maximumRemovalDistance),
    smoothing_(smoothing),side_(side),providers_(std::move(providers)),field225(owned225_),refreshedAt(ownedRefreshTime_){
    demand(providers_.currentObject&&providers_.informationHandle&&
        providers_.playerAlive&&providers_.gameTime&&providers_.physical&&providers_.resetAllControls,
        "Bot equipment owner lacks actual original providers");
    demand(decisions_.currentEquipmentHandle()==0xffffffffu,"Bot equipment owner must begin with original unassigned equipment");
    // This field already belongs to the concrete path owner. Do not duplicate
    // it or replace the other retained Path fields with freshly made paths.
    maximumRemovalDistance_=-1.f;
}
AiBotEquipmentRefresh::AiBotEquipmentRefresh(AiLiveInformationWorld& information,AiBotMainOwner& bot,
        AiAStarPool& pool,AiBotEquipmentProviders providers)
    :information_(information),decisions_(bot.decisions()),plan_(bot.plan),resetPaths_([&bot,&pool]{
        for(auto& path:bot.paths)originalAiResetPath(path);
        if(bot.activeCache!=0&&bot.pathResource!=-1)pool.release(bot.pathResource);
        bot.activePath=0;bot.activeCache=0;
    }),maximumRemovalDistance_(bot.field1ac),smoothing_(bot.smoothing),side_(bot.side),
      providers_(std::move(providers)),field225(bot.field225),refreshedAt(bot.refreshedAt){
    demand(providers_.currentObject&&providers_.informationHandle&&providers_.playerAlive&&providers_.gameTime&&
        providers_.physical&&providers_.resetAllControls,"Assigned bot equipment lacks original providers");
}
const AiLiveInformation* AiBotEquipmentRefresh::resolve(uint32_t handle)const{
    const auto* value=information_.handles().lookup(handle);
    const auto* real=information_.identify(value);
    demand(!value||real,"Bot equipment requires admitted own-side Real Information, not Known records");
    return real;
}
void AiBotEquipmentRefresh::resetPathfinding(){
    resetPaths_();
    smoothing_.failureCounters={0,0};
}
bool AiBotEquipmentRefresh::update(bool* noAI){
    const auto controlled=providers_.currentObject();
    demand(controlled.object,"Bot equipment lacks its actual controlled IObject");
    // getPlan is a pure load at0x6ff078; it does not release the plan. The
    // pending/invalid/default writes precede even the same-handle early return.
    decisions_.invalidatePending=true;plan_.invalid=true;plan_.defaultPlan=false;
    if(!controlled.identity){
        resetPathfinding();decisions_.setCurrentEquipmentHandle(0xffffffffu);
        if(noAI)*noAI=true;return true;
    }
    if(noAI)*noAI=false;
    const auto first=providers_.informationHandle(controlled,side_);
    if(first!=0xffffffffu&&first==decisions_.currentEquipmentHandle())return false;
    field225=false;maximumRemovalDistance_=0;
    const auto oldHandle=decisions_.currentEquipmentHandle();const auto* old=resolve(oldHandle);
    const bool alive=providers_.playerAlive();
    // 70385c..703888 tests AIObject::isPrimary before either type bit.
    if(alive&&old&&information_.isPrimary(*old->object)&&(old->types&0x440u)==0x440u){
        auto physical=providers_.physical(*old);
        demand(physical&&physical->enabled,"Old equipment lacks required Physical query");
        if(physical->enabled()){
            demand(bool(physical->disable),"Old equipment lacks actual Physical disable consumer");
            const auto* ai=information_.attached(*old->object);demand(ai,"Old equipment lost its AI side owner");
            physical->disable(ai->side);
        }
    }
    refreshedAt=float(providers_.gameTime());
    const auto next=providers_.informationHandle(controlled,side_);
    const auto* fresh=resolve(next); // Original resolves before path reset.
    resetPathfinding();
    if(old)information_.multiplyTemperature(oldHandle,old,.75f);
    if(!fresh){decisions_.setCurrentEquipmentHandle(0xffffffffu);return true;}
    information_.multiplyTemperature(next,fresh,0x1.555556p+0f);
    if(auto physical=providers_.physical(*fresh)){
        demand(bool(physical->enabled),"New equipment lacks actual Physical query");
        // 7039e8 beq skips enable when FALSE. Preserve the original awake
        // refresh, even though enabling an already-enabled node looks odd.
        if(physical->enabled()){
            demand(bool(physical->enable),"New equipment lacks actual Physical enable consumer");
            physical->enable(side_);
        }
    }
    decisions_.setCurrentEquipmentHandle(next);plan_.locked=false;plan_.field23c=false;
    providers_.resetAllControls();return true;
}
}
