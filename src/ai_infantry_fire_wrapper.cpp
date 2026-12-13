// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_vehicle_positions.hpp"
#include "ai_infantry_fire_wrapper.hpp"
namespace bf {
bool originalAiInfantryFireWrapperEntry(AiPlanStatement& statement,AiPlanContext& context,
    AiPlanFlow& flow,const AiInfantryFireWrapperServices& s){
    auto* plan=dynamic_cast<AiInfantryFireInfoPlan*>(&statement);
    demand(plan&&s.information,"Original Fire InfoWrapper requires its actual plan and shared Information world");
    auto* token=s.information->handles().lookup(plan->target);
    if(!token){flow={false,true};return true;} // 63a9bc..a9d0
    ObjectNode* target=nullptr;
    if(const auto* real=s.information->identify(token))target=real->object;
    else {
        const auto* known=s.known?s.known->identify(token):nullptr;
        demand(known,"Original Fire InfoWrapper target is outside admitted Real/Known Soldier ownership");
        target=&known->object();
    }
    demand(target&&s.botMap&&s.manager&&s.objectAi&&s.currentEquipment&&(s.station||s.armament),
        "Original Fire InfoWrapper lacks actual manager/equipment consumers");
    const auto identity=s.objectAi(*target);
    demand(identity&&*identity,"Original Fire target lacks its established AIObject association");
    auto* targetBot=s.botMap->find(*identity,*s.manager); // 63a9d4..a9e8
    const uint32_t ownHandle=s.currentEquipment();
    const auto* own=s.information->lookup(ownHandle);
    demand(own,"Original Fire InfoWrapper current equipment is not an admitted Real generation");
    const bool result=context.interpreter.execute(*plan->child,context,flow);
    demand(s.information->lookup(ownHandle)==own,"Fire child destroyed its retained equipment generation");
    int active=-1;std::shared_ptr<AiFireWeapon> weapon;
    if(s.station){
        const auto mounted=s.station->activeFirearm(ownHandle);
        if(mounted){active=int(mounted->slot);weapon=s.station->fireWeapon(ownHandle,active);}
    }else{
        auto& armament=s.armament(*own);
        demand(armament.hasInformation(*own),"Fire InfoWrapper borrowed another generation's Armament");
        active=armament.activeWeapon(ownHandle);if(active!=-1)weapon=armament.weapon(ownHandle,active);
    }
    if(!weapon)return result;
    // These short-circuit gates follow the child's side effects. Information
    // +4 is TYPES, not plugin flags; bit4 is ITAir. Target Bot virtual+c is
    // getLodLevel, not isDead/isHuman. Full is the original numeric zero.
    bool realFire=!targetBot||(own->types&0x10u);
    if(!realFire){demand(bool(targetBot->lod),"Fire target Bot lacks actual LOD");realFire=targetBot->lod()==0;}
    if(!realFire)realFire=weapon->definition().indirect;
    weapon->setFakeFire(!realFire);
    if(realFire)return result;
    const auto& definition=weapon->definition();
    demand(definition.fireInput.has_value(),"Virtual fire requires the authored weapon input");
    const float input=context.input.get(*definition.fireInput);
    const bool ready=weapon->ready(); // 63abb8 reads this even with zero input
    if(input==0||!ready)return result;
    if(s.virtualShot&&s.virtualShot(*own,plan->target,*targetBot,unsigned(active),*weapon))return result;
    // A retained plan can outlive the LOD at admission. The hosted caller
    // invalidates the plan through its usual completion path before submission.
    if(s.deferVirtualShot&&s.deferVirtualShot()){flow={false,true};return result;}
    throw std::runtime_error("Unrecovered original Fire InfoWrapper virtual hit from "+definition.name);
}
}
