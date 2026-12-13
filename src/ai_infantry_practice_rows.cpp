// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_practice_rows.hpp"
#include "ai_infantry_encounter_internal.hpp"
#include "ai_infantry_target_context.hpp"
#include "ai_infantry_special.hpp"
namespace bf {
struct AiInfantryPracticeRows::Impl {
    AiEncounterWorld& w;
    SoldierPlayerOwner& owner;
    AiInfantryTargetContext& targets;
    AiFireTargetServices& fire;
    AiBotPlanState& bot;
    bool& updateEquipment;
    ObjectNode& root;
    const uint32_t handle;
    AiAvoidInformation self;
    std::map<uint32_t,AiAvoidInformation> other;
    Impl(AiEncounterWorld& world,SoldierPlayerOwner& player,AiInfantryTargetContext& context,
        AiFireTargetServices& services,AiBotPlanState& state,bool& update)
        :w(world),owner(player),targets(context),fire(services),bot(state),updateEquipment(update),
        root(owner.soldier()->state().object),handle(w.live.information(root)->handle){
        auto& ph=w.primary.physical(root);auto& m=w.primary.mobile(root);
        self.information=w.live.lookup(handle);self.isPrimary=[this]{return w.live.isPrimary(root);};
        self.observeObjectType=[this]{demand(root.templateClass==0x9493,"Avoid requires on-foot soldier");};
        self.physical=AiAvoidPhysical{[this,&ph]{return ph.sphereLocalOffset(handle);},[this,&ph]{return ph.smallestRadius(handle);},
            [this,&ph]{return ph.mass(handle);},[this,&ph]{return originalAiAvoidBoundingRadius(ph.localBounds(handle));},[this,&ph]{return ph.radius(handle);}};
        self.mobile=AiAvoidMobile{[this,&m]{return m.speed(handle);},[this,&m]{return m.property(handle).avoidCollisionLookAhead;},
            [this,&m]{return m.maximumSpeed(handle);},[this,&m]{return m.speedMagnitude(handle);}};
    }
    uint32_t generation(void* token)const{
        if(const auto* r=w.live.identify(token))return r->handle;
        auto* k=w.knowledge.world().identify(token);demand(k,"Unknown practice Information in grid");
        return w.knowledge.world().getInformation(k->object(),k->observerSide());
    }
    const AiAvoidInformation* avoid(uint32_t h,bool resolvedCandidate=false){
        if(h==handle)return &self;
        const auto* r=w.live.lookup(h);
        auto* k=w.knowledge.world().lookup(h);
        if(!r&&!k)return nullptr;
        auto& v=other[h];v.information=r;v.known=k;v.knownHandle=h;
        auto& object=r?*r->object:k->object();
        v.isPrimary=[this,&object]{return w.live.isPrimary(object);};
        if(resolvedCandidate)demand(!originalAiAvoidGridPredicate(v),"Infantry Avoid found hardware requiring its Physical/Mobile obstacle providers");
        return &v;
    }
    AiOnFootHardwareChoice checkHardware(){
        auto* registration=w.map.find(w.primary.identity(root),w.manager);
        demand(registration&&registration->currentEquipment()==w.live.lookup(handle)&&w.actors.crewPlayer(root)==&owner&&
            !owner.soldier()->seated(),"Change current equipment is no longer the soldier");
        return originalAiCheckOnFootHardware(w.live,w.knowledge,*w.grids,handle,owner.player.team,[this](uint32_t h){return targets.change(h);});
    }
    std::shared_ptr<AiDecisionBehavior> row(const AiBehaviorDeclaration& d){
        if(d.urgencyGenerator=="BBMedicAssist"){
            AiMedicAssistServices s;s.armament=&w.primary.armament(root);s.mobile=&w.primary.mobile(root);
            return originalAiInfantryMedicBehavior(d,std::move(s),{});
        }
        if(d.urgencyGenerator=="BBAvoid"){
            AiAvoidUrgencyServices s;
            s.current=[this]{return &self;};s.resolve=[this](auto h){return avoid(h,true);};
            s.side=[this]{return owner.player.team;};s.changeTarget=[this]{return bot.changedTarget;};
            s.grid=[this](int side,bool unit)->AiInformationGrid&{return w.grids->grid(side,unit);};
            s.gridInformation=[this](void* token)->const AiAvoidInformation&{return *avoid(generation(token));};
            s.isOrderedBehavior=fire.isOrderedBehavior;s.isTakingOrders=fire.isTakingOrders;
            s.orderedMemoryFactor=fire.orderedMemoryFactor;
            return originalAiInfantryAvoidBehavior(d,std::move(s),{});
        }
        demand(d.urgencyGenerator=="BBChange"&&d.planGenerator=="BBPChange","Unexpected infantry decision row");
        AiInfantryChangePlanServices s;s.current=[this]{return targets.change(handle);};s.resolve=[this](uint32_t h){return targets.change(h);};
        s.currentHandle=[this]{return handle;};s.side=[this]{return owner.player.team;};
        AiOnFootChangeServices change;change.search=[this]{return checkHardware();};
        return originalAiOnFootCurrentEquipmentChange(d,std::move(change),std::move(s),&updateEquipment);
    }
};
AiInfantryPracticeRows::AiInfantryPracticeRows(AiEncounterWorld& w,SoldierPlayerOwner& p,AiInfantryTargetContext& t,
    AiFireTargetServices& f,AiBotPlanState& b,bool& u):impl_(std::make_unique<Impl>(w,p,t,f,b,u)){}
AiInfantryPracticeRows::~AiInfantryPracticeRows()=default;
std::shared_ptr<AiDecisionBehavior> AiInfantryPracticeRows::behavior(const AiBehaviorDeclaration& d){return impl_->row(d);}
}
