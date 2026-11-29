// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "player_action.hpp"
#include "network_bitstream.hpp"

namespace bf::net {
// PlayerActionManager3e21f0/3e28e0/3e298c's three retained actions. The
// caller supplies actions already numbered by the actual player ActionBuffer.
// This class never samples controls or invents a simulation frame/sequence.
class NetworkPlayerActions143 {
    std::array<PlayerAction,3> actions_;
    unsigned count_=0;
    bool playerBound_=false;
public:
    NetworkPlayerActions143();
    void bindConstructedPlayer(bool present){playerBound_=present;}
    void add(const PlayerAction&);
    // Writes the manager body at the current bit position. No packet-level
    // stream mask, event ID or alignment is added. Repeated sends retain all
    // three slots; packet status is an original no-op for this stream.
    bool transmit(NetworkBitWriter&)const;
    unsigned count()const{return count_;}
    const std::array<PlayerAction,3>& actions()const{return actions_;}
};
}
