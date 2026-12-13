// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <map>
#include <tuple>
namespace bf {
// Read-only snapshots of the original Vehicle HUD inputs. The weapon manager
// owns timers/ammunition; drawing the HUD never advances or changes them.
struct VehicleWeaponHudSample {
    std::string templateName;
    int currentAmmo=0,totalAmmo=0,maximumAmmo=0,magazinesRemaining=0;
    bool unlimited=false;
    float reloadRemaining=0,fireRemaining=0,reloadTime=1,firePeriod=0;
    float heat=0,deviation=0;
    // Retain an authored collection slot when its projectile lifecycle is not
    // implemented, so a later supported weapon cannot shift into its slot.
    bool available=true;
    // Magazine updates can arrive independently of local firing and heat simulation.
    bool hasFiringTimers=true;
    void readMagazines(const std::deque<int>& rounds,int magazineSize,int magazineCount){
        currentAmmo=rounds.empty()?0:rounds.front();
        uint32_t total=0;
        for(int count:rounds)total+=uint32_t(count);
        totalAmmo=int32_t(total);
        maximumAmmo=rounds.empty()?0:int32_t(uint32_t(magazineSize)*uint32_t(magazineCount));
        magazinesRemaining=int(rounds.size())-1;
        unlimited=currentAmmo==-1||maximumAmmo==-1;
    }
};
struct VehicleHudSeat {
    int id=0;
    float x=0,y=0;
    bool occupied=false,hasPlayer=false,localPlayer=false,sameTeam=false;
    std::string playerName; // Presentation UTF-8; native identity bytes stay with BFPlayer.
    int playerId=-1;
};
// Vehicle::outputVehicleOccupiedStatus latches the list on when more than
// one real player is present; Vehicle::disable clears it on local exit.
class VehicleHudCrewState {
    const void* control_=nullptr;
    std::vector<std::tuple<int,bool,bool,std::string,int>> occupants_;
public:
    std::map<std::string,float> numbers;
    void observe(const void* localControl,const std::vector<VehicleHudSeat>& seats){
        std::vector<std::tuple<int,bool,bool,std::string,int>> current;
        for(const auto& seat:seats)current.emplace_back(seat.id,seat.occupied,seat.hasPlayer,seat.playerName,seat.playerId);
        const bool changed=current!=occupants_||localControl!=control_;
        if(localControl!=control_)numbers["Vehicle/ShowVehiclePlayers"]=0;
        control_=localControl;occupants_=std::move(current);
        if(!control_){numbers["Vehicle/ShowVehiclePlayers"]=0;return;}
        // Original output is driven by enter/exit/seat messages, not each paint.
        // Do not continually overwrite the authored three-second timeout.
        if(changed){unsigned players=0;for(const auto& seat:seats)if(seat.occupied&&seat.hasPlayer)++players;
            if(players>1)numbers["Vehicle/ShowVehiclePlayers"]=1;}
    }
    bool visible()const{auto it=numbers.find("Vehicle/ShowVehiclePlayers");return it!=numbers.end()&&it->second!=0;}

};
}
