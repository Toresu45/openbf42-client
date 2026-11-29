// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace bf::net {
struct SerializedNetworkEvent {
    uint64_t token{}; // Native owner token, never written onto the wire.
    std::vector<uint8_t> bytes;
    size_t bitCount{}; // Complete original event encoding, including its type.
};
struct NetworkEventLimits {
    size_t maximumPendingEvents{8192};
    size_t maximumPendingBytes{4*1024*1024};
};

// Original GameEventManager reliable block scheduler. Serialization of an
// event's fields/lifecycle callbacks belongs to the owning gameplay component.
// This class never recognizes event names or invents an event encoding.
class NetworkEventSender {
    struct Event {uint64_t token;std::vector<uint8_t> bytes;size_t bits;};
    struct Block {uint8_t index;std::vector<std::shared_ptr<const Event>> events;};
public:
    class PreparedBlock {
    public:
        const std::vector<uint8_t>& bytes()const{return bytes_;}
        size_t bitCount()const{return bits_;}
        uint8_t index()const{return block_->index;}
        uint8_t eventCount()const{return uint8_t(block_->events.size());}
        bool isResend()const{return resend_;}
        std::vector<uint64_t> eventTokens()const;
    private:
        friend class NetworkEventSender;
        PreparedBlock()=default;
        const NetworkEventSender* owner_{};
        uint64_t revision_{};
        std::shared_ptr<const Block> block_;
        std::vector<uint8_t> bytes_;
        size_t bits_{};
        bool resend_{};
    };

    explicit NetworkEventSender(NetworkEventLimits limits={});
    NetworkEventSender(const NetworkEventSender&)=delete;
    NetworkEventSender& operator=(const NetworkEventSender&)=delete;
    NetworkEventSender(NetworkEventSender&&)=delete;
    NetworkEventSender& operator=(NetworkEventSender&&)=delete;

    void enqueue(SerializedNetworkEvent event);
    // Budget includes the 14-bit block header. No block is emitted when empty,
    // window-stalled, or the first new event cannot fit. A resend must fit whole.
    std::optional<PreparedBlock> prepareBlock(size_t maximumBits)const;
    // Bind after the containing message is accepted into NetworkDelivery.
    // Tokens identify whole transport packets and must increase per connection;
    // gaps are allowed for packets containing other stream managers only.
    // Do not change sender state between prepare, queue acceptance and commit.
    void commitBlock(const PreparedBlock&,uint64_t packetToken);
    // Feed only statuses for packets whose manager-presence mask included this
    // sender; maintain their original packet order. Empty/non-event packets
    // must not consume this FIFO. Returns event tokens confirmed contiguously.
    std::vector<uint64_t> handlePacketStatus(uint64_t packetToken,bool delivered);

    size_t queuedEvents()const{return unsent_.size();}
    size_t pendingEvents()const{return activeTokens_.size();}
    size_t pendingBytes()const{return pendingBytes_;}
    size_t pendingPackets()const{return packets_.size();}
    size_t resendBlocks()const{return resends_.size();}
    uint8_t nextBlockIndex()const{return uint8_t(nextBlock_&31);}
    uint8_t lastConfirmedBlock()const{return lastConfirmed_;}
    // Original getNumUnconfirmed includes a one-step gap even when empty.
    uint8_t blockWindowDistance()const{return uint8_t((nextBlock_-lastConfirmed_)&31);}
private:
    struct PendingPacket {uint64_t token;std::shared_ptr<const Block> block;};
    NetworkEventLimits limits_;
    std::deque<std::shared_ptr<const Event>> unsent_;
    std::deque<PendingPacket> packets_;
    std::deque<std::shared_ptr<const Block>> resends_;
    std::array<std::shared_ptr<const Block>,32> confirmed_{};
    std::set<uint64_t> activeTokens_;
    size_t pendingBytes_{};
    uint32_t nextBlock_{};
    uint8_t lastConfirmed_{31};
    uint64_t revision_{};
    std::optional<uint64_t> lastPacketToken_;
};
}
