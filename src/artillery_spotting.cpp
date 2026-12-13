// SPDX-License-Identifier: GPL-3.0-or-later
#include "artillery_spotting.hpp"
#include <algorithm>
#include <cmath>
namespace bf {
float originalScoutCameraTime(float lifetime,float activated,double time){
    demand(std::isfinite(lifetime)&&std::isfinite(activated)&&std::isfinite(time),"Invalid scout clock");
    return float(double(lifetime)-(time-double(activated)));
}
bool ArtillerySelection::available(const std::vector<ScoutCamera>& cameras,const Context& c)const{
    if(!c.artilleryPosition||!c.playerTeam)return false;
    for(const auto& camera:cameras)if(c.playerTeam(camera.player)==c.team)return true;
    return false;
}
bool ArtillerySelection::select(bool toggle,const std::vector<ScoutCamera>& cameras,const Context& c,const Toggle& apply){
    if(cameras.empty())return false;
    auto found=std::find_if(cameras.begin(),cameras.end(),[&](const auto& camera){return selected_?camera.identity==selected_:camera.team==c.team;});
    if(!selected_&&found!=cameras.end())selected_=found->identity;
    if((showing_&&toggle)||found==cameras.end()||found->remainingSeconds<0){
        if(c.activeCamera&&apply)apply(nullptr);
        selected_=0;showing_=false;return false;
    }
    if(!c.playerTeam||c.playerTeam(found->player)!=c.team)return false;
    timer_=int(found->remainingSeconds);
    if(c.activeCamera&&apply)apply(&*found);
    showing_=true;return true;
}
void ArtillerySelection::cycle(bool previous,const std::vector<ScoutCamera>& cameras,const Context& c,const Toggle& apply){
    if(cameras.empty())return;
    const size_t end=previous?cameras.size()-1:0;
    if(!selected_&&cameras[end].team==c.team){selected_=cameras[end].identity;select(false,cameras,c,apply);return;}
    if(cameras.size()==1)return;
    for(size_t n=0;n<cameras.size();++n){size_t i=previous?cameras.size()-1-n:n;
        if(cameras[i].team!=c.team||cameras[i].identity!=selected_)continue;
        // Original uses the immediate list neighbour, not a filtered team list.
        selected_=cameras[previous?(i?i-1:cameras.size()-1):(i+1)%cameras.size()].identity;
        select(false,cameras,c,apply);return;
    }
}
bool ArtillerySelection::input(bool next,bool previous,bool alternate,const std::vector<ScoutCamera>& cameras,const Context& c,const Toggle& apply){
    const bool usable=available(cameras,c);
    if(usable){if(next)cycle(false,cameras,c,apply);if(previous)cycle(true,cameras,c,apply);if(alternate&&!alternateHeld_)select(true,cameras,c,apply);}
    alternateHeld_=alternate;return usable;
}
void ArtillerySelection::updateTimer(const std::vector<ScoutCamera>& cameras,const Toggle& apply){
    auto found=std::find_if(cameras.begin(),cameras.end(),[&](const auto& camera){return camera.identity==selected_;});
    if(found!=cameras.end()&&found->remainingSeconds<=0){timer_=0;selected_=0;}
    else timer_=showing_&&found!=cameras.end()?int(found->remainingSeconds):0;
    if(timer_==0&&apply)apply(nullptr);
}
}
