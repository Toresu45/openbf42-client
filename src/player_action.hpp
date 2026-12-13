// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_input.hpp"
#include <deque>
#include <optional>
namespace bf {
// The optional word models evidence provenance, not retail memory layout.
// AIPlayer::addInput never writes its stack action's final four bytes. Native
// code must not read uninitialized memory or turn them into a guessed seed.
struct PlayerAction {
    AiPlayerActionPayload payload;
    std::optional<uint32_t> index;
};
PlayerAction originalAiAction(const AiPlayerInput&);
// Retail BE action storage: axes, low button word, high button word, index.
// This is not a reconstruction of the network transport's bitstream encoding.
// Refuses serialization if the copied final word has no established producer.
std::array<uint8_t,24> encodePlayerAction(const PlayerAction&);
PlayerAction decodePlayerAction(const std::array<uint8_t,24>&);
AiPlayerInput originalServerActionInput(const AiPlayerActionPayload&);
struct ServerPlayerAction {
    AiPlayerInput input;
    std::optional<uint32_t> index;
    bool fromQueue=false;
    uint32_t requireIndex()const;
};
class PlayerActionBuffer {
    std::deque<PlayerAction> queued_;
    std::optional<uint32_t> next_=0,last_=0;
    PlayerAction previous_;
public:
    PlayerActionBuffer();
    void clear(uint32_t index);
    // Original client add assigns then increments its own counter.
    const PlayerAction& add(const AiPlayerActionPayload&);
    // Original AI/network pushBack copies the supplied word and stores it as
    // counter without incrementing. Unknown provenance remains unknown.
    void pushBack(PlayerAction);
    // Length of the prefix removed by ActionBuffer::removeOlderThanIndex.
    size_t olderThan(int32_t confirmed)const;
    void discardPrefix(size_t count);
    ServerPlayerAction consume();
    const PlayerAction* nextQueued()const{return queued_.empty()?nullptr:&queued_.front();}
    const std::deque<PlayerAction>& queuedActions()const{return queued_;}
    size_t size()const{return queued_.size();}
    std::optional<uint32_t> nextIndex()const{return next_;}
    std::optional<uint32_t> lastIndex()const{return last_;}
    const PlayerAction& previousAction()const{return previous_;}
};
}
