// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
namespace bf {
// Armor::playEffect 0x53424c. Preserve silent stages and negative material keys.
template<class Stages> auto originalArmorEffectStage(const Stages& stages,float hp,int material,bool water) {
    if(hp>.001f)return stages.lower_bound(int(std::ceil(hp)));
    auto chosen=stages.find(water?-1:material==-1?0:-material);
    return chosen==stages.end()?stages.find(0):chosen;
}
}
