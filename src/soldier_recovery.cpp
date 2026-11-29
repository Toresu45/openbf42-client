// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_recovery.hpp"
#include "spawn_menu.hpp"
namespace bf {
void SoldierRecoveryState::update(float seconds,bool parented) {
    // 0xd63e0..0xd6444. Constructor initializes the three fractions to -1;
    // repairTime_ becomes defined by the first changed repair fraction.
    if(parented||repaired_==-1)return;
    if(repaired_==previousRepair_) {
        repairTime_-=seconds;
        if(repairTime_<0){repairTime_=0;previousRepair_=repaired_=-1;}
    }else{previousRepair_=repaired_;repairTime_=1;}
}
RecoveryHudView SoldierRecoveryState::view(bool specialItem) const {
    if(specialItem){
        if(healed_>=0)return {1,healed_};
        if(repaired_>=0)return {2,repaired_};
    }
    return {};
}
void bindRecoveryHud(SpawnMenuView& view,const RecoveryHudView& recovery) {
    view.numbers["Recover/ShowRecover"]=float(recovery.kind);
    // Retail hide changes only the selector. A hidden fraction is immaterial;
    // retain its binding rather than inventing a new reset operation.
    if(recovery.kind)view.numbers["Recover/Recover"]=recovery.fraction;
}
}
