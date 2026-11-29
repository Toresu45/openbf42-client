// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "spawn_menu.hpp"

namespace bf {
// Offsets use the same authored canvas units as the draw list and its input boxes.
inline void moveHudDraw(SpawnMenuDraw& draw,float dx){
    draw.rectangle[0]+=dx;
    if(draw.clip)(*draw.clip)[0]+=dx;
    if(draw.corners)for(auto& point:*draw.corners)point[0]+=dx;
}
inline SpawnMenuFrame moveHudPanel(SpawnMenuFrame frame,float dx){
    if(dx){
        for(auto& draw:frame.draws)moveHudDraw(draw,dx);
        for(auto& button:frame.buttons)button.rectangle[0]+=dx;
    }
    return frame;
}
// Health and ammunition share a serialized subtree. Only equipment wholly on one
// side of the canvas moves. The scope, centered chooser and turret use separate subtrees.
inline SpawnMenuFrame alignHudEquipment(SpawnMenuFrame frame,float gutter){
    if(gutter)for(auto& draw:frame.draws){
        const auto& rect=draw.rectangle;
        if(rect[0]+rect[2]<=400)moveHudDraw(draw,-gutter);
        else if(rect[0]>=400)moveHudDraw(draw,gutter);
    }
    return frame;
}
}
