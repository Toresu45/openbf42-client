// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_spotting.hpp"
namespace bf {
// MenuMapNode state, distinct from the camera's actual view mode. Original
// selectCamera may show the menu even when Camera rejects CVMExternTrace.
class ArtillerySelection {
    uint64_t selected_=0;
    bool showing_=false,alternateHeld_=false;
    int timer_=0;
public:
    struct Context {
        int team=0;
        bool artilleryPosition=false,activeCamera=false;
        std::function<std::optional<int>(int player)> playerTeam;
    };
    using Toggle=std::function<void(const ScoutCamera*)>; // nullptr restores view.
    uint64_t selected() const{return selected_;}
    bool showing() const{return showing_;}
    int timer() const{return timer_;}
    void disableSelecting(){showing_=false;}
    bool available(const std::vector<ScoutCamera>&,const Context&) const;
    bool select(bool toggle,const std::vector<ScoutCamera>&,const Context&,const Toggle&);
    void cycle(bool previous,const std::vector<ScoutCamera>&,const Context&,const Toggle&);
    // Setup: Next46, Previous47, then rising AltFire23. Does not consume fire
    // or modify turret axes; caller suppresses the ordinary item chooser.
    bool input(bool next,bool previous,bool alternate,const std::vector<ScoutCamera>&,const Context&,const Toggle&);
    // MenuMapNode::onPaint updates the displayed integer clock. Projection
    // snapshots should read timer(), not call this mutating phase again.
    void updateTimer(const std::vector<ScoutCamera>&,const Toggle&);
};
// Projectile::getTime: float lifetime - (double world time - float activation).
float originalScoutCameraTime(float lifetime,float activated,double worldTime);
}
