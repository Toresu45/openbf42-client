// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "handheld_model.hpp"
#include "player_ownership.hpp"
#include "soldier_body_presentation.hpp"

namespace bf {
// A remote soldier's active AnimatedBundle. The actor owns the visual clock.
// Projectiles using camera DOF still receive the selected camera independently
// of this pose, just as they do for the local player's selected HandFireArms.
class SoldierArmedVisual {
    Vfs& assets_;
    const AnimationStates& states_;
    SoldierPlayerOwner& player_;
    SoldierPreview& soldier_;
    const SoldierBodyVisualModel& body_;
    std::unique_ptr<SoldierFirstPersonModel> first_;
    std::map<std::string,std::unique_ptr<HandheldModel>> models_;

    HandheldModel* selected(const std::string& requested){
        auto* inventory=player_.hand.inventory.get();
        auto* item=inventory?inventory->selectedItem():nullptr;
        if(!item||item->definition().name!=requested)return nullptr;
        auto found=models_.find(requested);
        if(found!=models_.end()){found->second->selectChildVariants(item->childVariantNames());return found->second.get();}
        auto def=HandheldVisualDefinition::load(assets_,requested,item->definition().source,inventory->geometryDeclarations());
        auto model=std::make_unique<HandheldModel>(assets_,std::move(def),states_);model->selectChildVariants(item->childVariantNames());
        return models_.emplace(requested,std::move(model)).first->second.get();
    }
    void bind(HandheldModel& model){
        const auto& skeleton=first_&&soldier_.firstPersonAnimation()&&first_->hasSampledPose()?
            first_->skeleton():body_.body.skeleton();
        const auto hand=skeleton.find("Bip01 R Hand");
        demand(hand>=0,"Armed soldier lacks the authored binding bone");
        // BFSoldier 0xd31d8 -> AnimatedBundle 0xc56e4 uses the right hand
        // and the weapon's second local bone, including its basis conversion.
        model.update(skeleton.world.at(hand));
        auto& pose=player_.hand.inventory->selectedItem()->objectPose();
        if(pose.parent()==&soldier_.state().object)pose.setSoldierRelative(model.root());
    }
    void raise(const std::string& item){
        const auto flags=soldier_.lowerAnimation()->flags();
        soldier_.setActiveItemAnimation(item,std::string("Ub_")+((flags&0x40)?"Lie":(flags&0x20)?"Crouch":"Stand")+"RaiseWeapon"+item);
    }
public:
    void selectionChanged(){
        const auto item=player_.hand.inventory->itemName();
        auto* model=selected(item);demand(model,"No held model for the selected soldier item");
        bind(*model);
        raise(item);
    }
    SoldierArmedVisual(Vfs& assets,const AnimationStates& states,SoldierPlayerOwner& player,const SoldierBodyVisualModel& body,bool firstPerson=false)
        :assets_(assets),states_(states),player_(player),soldier_(*player.soldier()),body_(body){
        if(firstPerson)first_=std::make_unique<SoldierFirstPersonModel>(assets_,body_.definition);
        auto& inventory=*player_.hand.inventory;
        const std::string item=inventory.itemName();
        auto* model=selected(item);
        demand(model,"Remote soldier has no selected armed visual");
        bind(*model);
        soldier_.observeWeaponAnimation([this](const std::string& name,const std::string& state,const AnimationRandom& next){
            const auto target=states_.find(state);
            if(target>=0)if(auto* model=selected(name))model->setAnimationState(target,next);
        });
        soldier_.observeWeaponVisual([this](const std::string& name,float dt,const AnimationRandom& next){
            if(auto* model=selected(name)){
                if(first_&&soldier_.firstPersonAnimation()){
                    const auto& view=player_.hand.zoom;
                    first_->advanceHandOffset(view.handOffsetTarget);
                    first_->advanceFovModifier(view.soldierFieldOfViewModifier);
                    first_->update(*soldier_.upperAnimation(),soldier_.look().cameraRelative(soldier_.cameraOffset()),
                        soldier_.cameraShakeTransform(),first_->currentHandOffset(),soldier_.overlayAnimation());
                }
                model->advance(dt,next);
                bind(*model);
            }
        });
        // The initial raise setter can forward StopDummyState immediately.
        try{
            raise(item);
        }catch(...){
            soldier_.observeWeaponVisual({});soldier_.observeWeaponAnimation({});throw;
        }
    }
    SoldierArmedVisual(const SoldierArmedVisual&)=delete;
    ~SoldierArmedVisual(){
        soldier_.observeWeaponVisual({});
        soldier_.observeWeaponAnimation({});
    }
    const SoldierFirstPersonModel* firstPerson()const{return first_.get();}
    const HandheldModel* held()const{
        const auto* inventory=player_.hand.inventory.get();
        if(!inventory)return nullptr;
        auto it=models_.find(inventory->itemName());
        return it==models_.end()?nullptr:it->second.get();
    }
};
}
