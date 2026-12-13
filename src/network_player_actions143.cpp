// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_player_actions143.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cstring>

namespace bf::net {
NetworkPlayerActions143::NetworkPlayerActions143(){
    for(auto& action:actions_){action.payload=originalAiPlayerAction({});action.index=0;}
}
void NetworkPlayerActions143::add(const PlayerAction& action){
    demand(action.index.has_value(),"Outgoing player action needs its original ActionBuffer sequence");
    // The original shifts BOTH slots even during the first two additions;
    // do not replace this with a conventional growing deque.
    count_=std::min(count_+1,3u);actions_[0]=actions_[1];actions_[1]=actions_[2];actions_[count_-1]=action;
}
bool NetworkPlayerActions143::transmit(NetworkBitWriter& destination)const{
    if(!playerBound_||!count_)return false;
    // Native rejection is atomic; retail rolls back the stream and sets its
    // error code2 on a capacity failure. Valid wire output is identical.
    const size_t bits=4+32+count_*104;
    demand(destination.remainingBits()>=bits,"Original player action block exceeds packet capacity");
    int32_t first;const uint32_t raw=*actions_[0].index;std::memcpy(&first,&raw,4);
    destination.writeUnsigned(count_,4);destination.writeSigned(first,32);
    for(unsigned i=0;i<count_;++i){
        for(auto value:actions_[i].payload.axes)destination.writeUnsigned(value,12);
        destination.writeUnsigned(uint32_t(actions_[i].payload.buttons),32);
    }
    return true;
}
}
