// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_lifecycle.hpp"
#include "soldier_preview.hpp"
#include "soldier_inventory.hpp"
#include "soldier_kit_world.hpp"
#include "vehicle_weapon_audio.hpp"
#include "weapon_selection.hpp"
#include "ai_runtime_lifecycle.hpp"
#include "ai_player_input.hpp"
#include "player_free_camera.hpp"
namespace bf {
// Native ownership carrier, not a claim about the retail BFPlayer layout.
// Every attached soldier has distinct inventory, pools, recoil and presentation
// clocks. The one world projectile manager remains outside this record.
struct PlayerHandOwnership {
    explicit PlayerHandOwnership(int playerId):presentationOwner((uint64_t(1)<<61)|(uint64_t(uint32_t(playerId))<<16)){}
    const uint64_t presentationOwner;
    std::unique_ptr<SoldierInventory> inventory;
    std::map<int,uint64_t> weaponOwners;
    uint64_t kitOwner=0;
    ObjectNode* kitRoot=nullptr;
    SoldierKitPickupClock pickupClock;
    GridSegmentSortState dropSort;
    WeaponSelection selection; // Used only by a local menu owner.
    std::vector<std::string> weaponIcons;
    WeaponZoomView zoom;
    HandWeaponRecoil recoil;
    std::map<int,std::unique_ptr<VehicleWeaponSoundState>> sounds;
    std::optional<M4> world;
    // Current owner packet ordinal also supplies delayed normal-phase Fire.
    std::optional<uint32_t> actionIndex;
    std::string presentedItem;
    int presentedSlot=-1;
    bool wasActive=false;
    // Called only after world-side Kit roots, pools and sounds are released.
    // Preserve player identity and projection ownership across reconfiguration.
    void resetHeldState(){
        const bool local=zoom.localSoldier;
        inventory.reset();weaponOwners.clear();kitOwner=0;kitRoot=nullptr;
        pickupClock={};dropSort={};selection={};weaponIcons.clear();
        zoom={};zoom.localSoldier=local;recoil={};sounds.clear();world.reset();
        presentedItem.clear();presentedSlot=-1;wasActive=false;actionIndex.reset();
    }
};
class SoldierPlayerOwner {
    std::unique_ptr<SoldierPreview> ownedSoldier_;
    SoldierPreview* externalSoldier_=nullptr;
    const ObjectNode* primarySoldierObject_=nullptr;
    std::unique_ptr<PlayerFreeCamera> freeCamera_;
    ObjectNode* controlledObject_=nullptr;
    // BFPlayer's per-weapon-template statistic survives Kit and soldier changes.
    std::map<std::string,uint16_t> weaponShots_;
    // Borrowed constructor-owned BFPlayer+54 slot; its owner outlives this
    // carrier's use. This mode does not manufacture a legacy death camera.
    ObjectNode* const* canonicalControl_=nullptr;
public:
    const bool bot;
    RespawnPlayer player;
    // An unset requested kit is an unavailable producer, not an invented kit0.
    std::optional<int> requestedKit;
    // BFSoldier+0x250: pickup class persists after its Kit drops on death.
    int primarySoldierKitClass=-1;
    void rememberPickedUpKit(const std::string& name,const std::map<std::pair<int,int>,std::string>& kits){
        for(const auto& [key,value]:kits)if(canonical(value)==canonical(name)){primarySoldierKitClass=(key.first*256+key.second)&255;break;}
    }
    AiBotLifecycle aiLifecycle;
    AiPlayerInput aiInput;
    PlayerHandOwnership hand;
    SoldierPlayerOwner(RespawnPlayer initial,bool ai):bot(ai),player(initial),hand(initial.id){hand.zoom.localSoldier=!ai;}
    SoldierPlayerOwner(const SoldierPlayerOwner&)=delete;
    void recordWeaponShot(const VehicleWeaponDefinition& gun){++weaponShots_[canonical(gun.name)];}
    uint16_t shotsFired(const VehicleWeaponDefinition& gun)const{
        auto it=weaponShots_.find(canonical(gun.name));return it==weaponShots_.end()?0:it->second;
    }
    SoldierPreview* soldier()const{return ownedSoldier_?ownedSoldier_.get():externalSoldier_;}
    PlayerFreeCamera* freeCamera()const{return freeCamera_.get();}
    ObjectNode* controlledObject()const{return canonicalControl_?*canonicalControl_:controlledObject_;}
    void bindCanonicalControl(ObjectNode* const& controlled){
        demand(!canonicalControl_&&!freeCamera_&&!ownedSoldier_&&!externalSoldier_&&!controlledObject_&&!player.alive,
            "Canonical BFPlayer control binding must precede actor and legacy camera ownership");
        canonicalControl_=&controlled;
    }
    void admitFreeCamera(std::unique_ptr<PlayerFreeCamera> camera){
        demand(!canonicalControl_&&bot&&camera&&!player.alive&&!ownedSoldier_&&!externalSoldier_&&!freeCamera_,"Independent FreeCamera admission must precede first soldier ownership");
        freeCamera_=std::move(camera);controlledObject_=&freeCamera_->object();
    }
    void enterDeathCamera(){
        demand(!canonicalControl_&&bot&&freeCamera_&&!player.alive&&ownedSoldier_,"Death camera entry lacks its actual independent player and soldier");
        demand(controlledObject_==&ownedSoldier_->state().object,"Independent death requires its admitted on-foot controlled object");
        freeCamera_->beginDeath(controlledObject_->worldTransform(),ownedSoldier_->state().physics.velocity);
        controlledObject_=&freeCamera_->object();
    }
    void bindLocalSoldier(SoldierPreview& soldier){
        demand(!bot&&!ownedSoldier_,"Only the local owner may bind the external presentation soldier");
        if(primarySoldierObject_!=&soldier.state().object){primarySoldierKitClass=-1;primarySoldierObject_=&soldier.state().object;}
        externalSoldier_=&soldier;
    }
    // Caller has already constructed the real server soldier and must perform
    // its kit/health/AI plugin setup before publishing alive or notifying SAI.
    // No visual actor is manufactured when an unspawned AI record is admitted.
    std::unique_ptr<SoldierPreview> replaceOwnedSoldier(std::unique_ptr<SoldierPreview> soldier){
        demand(bot&&bool(soldier)&&!externalSoldier_,"Invalid independent soldier ownership transfer");
        auto previous=std::move(ownedSoldier_);ownedSoldier_=std::move(soldier);
        primarySoldierObject_=&ownedSoldier_->state().object;primarySoldierKitClass=-1;
        if(freeCamera_)controlledObject_=&ownedSoldier_->state().object;
        return previous;
    }
    std::unique_ptr<SoldierPreview> releaseOwnedSoldier(){demand(bot&&!externalSoldier_,"Only an independent owner can release its soldier");
        demand(!canonicalControl_||!ownedSoldier_||*canonicalControl_!=&ownedSoldier_->state().object,
            "Canonical controlled soldier must complete its real control transition before release");
        if(ownedSoldier_&&controlledObject_==&ownedSoldier_->state().object)controlledObject_=nullptr;
        return std::move(ownedSoldier_);}
    void requestSpawn(int group,int kit){player.requestedGroup=group;requestedKit=kit;}
};
class SoldierPlayerOwners {
    std::vector<std::unique_ptr<SoldierPlayerOwner>> records_;
public:
    SoldierPlayerOwner* find(int id){for(const auto& item:records_)if(item->player.id==id)return item.get();return nullptr;}
    const SoldierPlayerOwner* find(int id)const{for(const auto& item:records_)if(item->player.id==id)return item.get();return nullptr;}
    SoldierPlayerOwner& add(RespawnPlayer initial,bool bot){
        demand(initial.id>=0&&!find(initial.id),"Duplicate or negative native player identity");
        auto owner=std::make_unique<SoldierPlayerOwner>(initial,bot);auto& result=*owner;records_.push_back(std::move(owner));return result;
    }
    const auto& records()const{return records_;}
    // PlayerManager's recovered insertion order (PLAYER_ACTION_PHASES_GHIDRA).
    std::vector<RespawnPlayer*> respawnRecords()const {std::vector<RespawnPlayer*> out;for(const auto& owner:records_)out.push_back(&owner->player);return out;}
};
}
