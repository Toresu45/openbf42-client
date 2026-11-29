// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace bf::net {
struct DeliveryHeader {
    uint8_t connectionId{},type{},sequence{},ackSequence{};
    uint32_t ackMask{};
};
DeliveryHeader decodeDeliveryHeader(const uint8_t*,size_t);
void encodeDeliveryHeader(uint8_t* sevenBytes,const DeliveryHeader&);

struct ReceivedPacket {
    uint32_t resultCode{}; // 0 is data; other values are original NetClient PR events.
    uint8_t sequence{};
    std::vector<uint8_t> payload;
};
struct DeliveryReceiveResult {
    enum class Disposition {Retained,Ignored,Overflow};
    Disposition disposition{Disposition::Ignored};
    bool acknowledgementsValid{true}; // false requires disconnect, not gameplay dispatch.
};
struct DeliveryStats {
    uint32_t sent{},confirmed{},received{},retained{},bytesSent{},bytesReceived{},receiveLost{},sendLost{},windowStalls{};
};

// Recovered NetClient/SWConnection queues, six-bit sequence window and delivery
// reports. This layer does not retransmit game events: their caller consumes
// ordered delivery results and decides which original events must be resent.
class NetworkDelivery {
public:
    static constexpr size_t receiveCapacity=256,sendCapacity=32,maximumDatagram=1472,maximumMessage=1463;
    explicit NetworkDelivery(uint8_t connectionId):connectionId_(connectionId){}
    DeliveryReceiveResult receiveData(const uint8_t*,size_t);
    // Applies the sequence-present ping flag before confirmation, matching
    // NetClient::update. Flag values other than exactly1 do not advance receive.
    bool receivePing(const uint8_t*,size_t);
    bool enqueueResult(uint32_t resultCode);
    std::optional<ReceivedPacket> popReceived();
    // 0 queued,15 send buffer full,16 too large (original PR codes).
    // Empty messages are rejected natively: retail receive returns PR9 for them.
    uint32_t queueMessage(const uint8_t*,size_t);
    uint32_t queueMessage(const std::vector<uint8_t>& bytes){return queueMessage(bytes.data(),bytes.size());}
    // Returns no packet when empty or the original30-packet send window stalls.
    // Call markSent only after the entire returned datagram was sent. Failure
    // leaves the front packet queued; its ACK header is refreshed next time.
    std::optional<std::vector<uint8_t>> nextDatagram();
    void markSent();
    std::optional<bool> popDeliveryStatus();
    std::array<uint8_t,13> pingRequest(uint32_t localMilliseconds) const;
    std::array<uint8_t,17> pingResponse(uint32_t echoedMilliseconds,uint32_t correctedMilliseconds) const;
    uint8_t receivedSequence()const{return receivedSequence_;}
    uint32_t receivedMask()const{return receivedMask_;}
    uint8_t confirmedSequence()const{return confirmedSequence_;}
    int lastSentSequence()const{return lastSentSequence_;}
    size_t receivedCount()const{return received_.size();}
    size_t queuedCount()const{return outgoing_.size();}
    const DeliveryStats& stats()const{return stats_;}
private:
    bool confirm(uint8_t,uint32_t);
    bool advanceReceive(uint8_t,bool retained);
    DeliveryHeader header(uint8_t type,uint8_t sequence)const;
    struct Outgoing {uint8_t sequence;std::vector<uint8_t> payload;};
    uint8_t connectionId_,receivedSequence_{},confirmedSequence_{};
    uint32_t nextSequence_{1},receivedMask_{};
    int lastSentSequence_{-1};
    bool prepared_{};
    std::deque<Outgoing> outgoing_;
    std::deque<ReceivedPacket> received_;
    std::deque<bool> delivery_;
    DeliveryStats stats_;
};
}
