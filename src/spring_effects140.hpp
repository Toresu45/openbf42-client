// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <optional>
#include <vector>
namespace bf {
// Spring::handleCollision / handleUpdate (Linux 0x824f9b0 / 0x824f6b0).
// Contact is latched until the next normal object update. The last collision
// wins, even if its material is -1; no-contact and unknown-material differ.
struct SpringEffectContacts {
    bool collided=false;
    int material=-1,previous=-1;
    void collision(int value){collided=true;material=value;}
    void update(const std::function<void(int,int,bool)>& transition){
        if(!transition)return;
        if(collided){
            if(material!=-1&&material!=previous){transition(previous,material,false);previous=material;}
            collided=false;
        }else if(previous!=-1){transition(previous,-1,true);previous=-1;}
    }
};
// Only direct EffectBundle children receive these messages. Null means retain
// the current emitter (do not restart it when two materials share one effect).
template<typename Material> inline std::optional<bool> originalSpringEffectMessage(int previous,int material,
        bool noContact,const std::vector<Material>& materials){
    if(noContact)return false;
    bool now=false,before=false;
    for(int value:materials){if(value==material)now=true;else if(value==previous)before=true;}
    if(now&&!before)return true;
    if(!now&&before)return false;
    return {};
}
}
