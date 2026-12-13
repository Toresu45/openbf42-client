// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace bf {
// AIStrategicArea::updateAreaStatus, control-point branch. A neutral point
// preserves the special unknown status (2) until a side has owned it.
inline int originalAiControlPointAreaStatus(int previous,int owner,int observerSide){
    if(owner==observerSide)return 0;
    return owner==0&&previous==2?2:1;
}
}
