// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_delivery.hpp"
#include <algorithm>
#include <stdexcept>

namespace bf::net {
namespace {
uint32_t get32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
void put32(uint8_t* p,uint32_t value){for(unsigned i=0;i<4;++i)p[i]=uint8_t(value>>(8*i));}
uint8_t distance(uint8_t next,uint8_t previous){return uint8_t((unsigned(next)-unsigned(previous))&63);}
}
DeliveryHeader decodeDeliveryHeader(const uint8_t* bytes,size_t size){
    if(!bytes||size<7||size>NetworkDelivery::maximumDatagram)
        throw std::runtime_error("Invalid Battlefield delivery header length");
    const uint16_t word=uint16_t(bytes[1])|uint16_t(bytes[2])<<8;
    return {bytes[0],uint8_t(word>>12),uint8_t(word&63),uint8_t((word>>6)&63),get32(bytes+3)};
}
void encodeDeliveryHeader(uint8_t* bytes,const DeliveryHeader& value){
    if(!bytes||value.type>15||value.sequence>63||value.ackSequence>63)
        throw std::invalid_argument("Invalid Battlefield delivery header fields");
    const uint16_t word=uint16_t(value.type)<<12|uint16_t(value.ackSequence)<<6|value.sequence;
    bytes[0]=value.connectionId;bytes[1]=uint8_t(word);bytes[2]=uint8_t(word>>8);put32(bytes+3,value.ackMask);
}
DeliveryHeader NetworkDelivery::header(uint8_t type,uint8_t sequence)const{
    return {connectionId_,type,sequence,receivedSequence_,receivedMask_};
}
bool NetworkDelivery::advanceReceive(uint8_t sequence,bool retained){
    const unsigned delta=distance(sequence,receivedSequence_);
    if(delta==0||delta>31)return false;
    // handleDataPacket 0x277ea0/0x277f28 and handlePingRequestPacket 0x277d1c.
    // PowerPC shifts at most30 then1; unsigned arithmetic preserves its wrap.
    receivedMask_=(receivedMask_<<delta)|(retained?1u:0u);
    stats_.receiveLost+=delta-(retained?1u:0u);receivedSequence_=sequence;return true;
}
bool NetworkDelivery::confirm(uint8_t sequence,uint32_t mask){
    const unsigned delta=distance(sequence,confirmedSequence_);
    if(delta>31)return true;
    // Native consumption guard. Retail used an unbounded deque here; this is
    // not a protocol window change and never drops a delivery notification.
    if(delivery_.size()+delta>4096)throw std::runtime_error("Battlefield delivery notifications were not consumed");
    confirmedSequence_=sequence;
    for(unsigned remaining=delta;remaining>0;--remaining){
        const bool delivered=(mask&(uint32_t(1)<<(remaining-1)))!=0;
        delivery_.push_back(delivered);stats_.sendLost+=!delivered;++stats_.confirmed;
    }
    // confirmPacket 0x27dd68: this is checked only after a nonzero advance.
    return delta==0||stats_.confirmed<=stats_.sent;
}
DeliveryReceiveResult NetworkDelivery::receiveData(const uint8_t* bytes,size_t size){
    const auto parsed=decodeDeliveryHeader(bytes,size);
    if(parsed.type!=15)throw std::invalid_argument("Expected a Battlefield gameplay datagram");
    ++stats_.received;
    DeliveryReceiveResult result;
    const auto delta=distance(parsed.sequence,receivedSequence_);
    if(delta==0||delta>31)return result; // Stale data does not confirm outgoing packets.
    result.acknowledgementsValid=confirm(parsed.ackSequence,parsed.ackMask);
    if(received_.size()==receiveCapacity){
        advanceReceive(parsed.sequence,false);enqueueResult(14);
        result.disposition=DeliveryReceiveResult::Disposition::Overflow;return result;
    }
    // Retail stores the entire datagram, then reads one LE16 length at cursor7
    // on dequeue (0x27de34); it ignores trailing bytes. Reject out-of-bounds or
    // zero-length records before retaining/positively acknowledging them.
    if(size<9)throw std::runtime_error("Truncated Battlefield message length");
    const size_t length=size_t(bytes[7])|(size_t(bytes[8])<<8);
    if(length==0||length>size-9)throw std::runtime_error("Invalid Battlefield message length");
    ReceivedPacket packet;packet.sequence=parsed.sequence;packet.payload.assign(bytes+9,bytes+9+length);
    received_.push_back(std::move(packet));
    advanceReceive(parsed.sequence,true);++stats_.retained;stats_.bytesReceived+=uint32_t(size);
    result.disposition=DeliveryReceiveResult::Disposition::Retained;return result;
}
bool NetworkDelivery::receivePing(const uint8_t* bytes,size_t size){
    const auto parsed=decodeDeliveryHeader(bytes,size);
    if((parsed.type!=7&&parsed.type!=8)||(parsed.type==7?size!=13:size!=17))
        throw std::runtime_error("Invalid Battlefield delivery ping");
    if(bytes[parsed.type==7?12:16]==1)advanceReceive(parsed.sequence,false);
    // NetClient::update confirms both fresh and stale pings, unlike stale data.
    return confirm(parsed.ackSequence,parsed.ackMask);
}
bool NetworkDelivery::enqueueResult(uint32_t code){
    if(code==0)throw std::invalid_argument("A Battlefield result event requires a nonzero PR code");
    if(received_.size()==receiveCapacity)return false;
    ReceivedPacket packet;packet.resultCode=code;received_.push_back(std::move(packet));return true;
}
std::optional<ReceivedPacket> NetworkDelivery::popReceived(){
    if(received_.empty())return {};
    auto value=std::move(received_.front());received_.pop_front();return value;
}
uint32_t NetworkDelivery::queueMessage(const uint8_t* bytes,size_t size){
    if(size>maximumMessage)return 16;
    if(!bytes||!size)throw std::invalid_argument("A Battlefield message must not be empty");
    if(outgoing_.size()==sendCapacity)return 15;
    outgoing_.push_back({uint8_t(nextSequence_&63),std::vector<uint8_t>(bytes,bytes+size)});++nextSequence_;return 0;
}
std::optional<std::vector<uint8_t>> NetworkDelivery::nextDatagram(){
    prepared_=false;
    if(outgoing_.empty())return {};
    const auto& front=outgoing_.front();
    if(distance(front.sequence,confirmedSequence_)>=31){++stats_.windowStalls;return {};}
    std::vector<uint8_t> packet(9+front.payload.size());encodeDeliveryHeader(packet.data(),header(15,front.sequence));
    packet[7]=uint8_t(front.payload.size());packet[8]=uint8_t(front.payload.size()>>8);
    std::copy(front.payload.begin(),front.payload.end(),packet.begin()+9);prepared_=true;return packet;
}
void NetworkDelivery::markSent(){
    if(!prepared_||outgoing_.empty())throw std::logic_error("No prepared Battlefield datagram to mark sent");
    lastSentSequence_=outgoing_.front().sequence;++stats_.sent;stats_.bytesSent+=uint32_t(9+outgoing_.front().payload.size());
    outgoing_.pop_front();prepared_=false;
}
std::optional<bool> NetworkDelivery::popDeliveryStatus(){
    if(delivery_.empty())return {};
    const bool value=delivery_.front();delivery_.pop_front();return value;
}
std::array<uint8_t,13> NetworkDelivery::pingRequest(uint32_t localMilliseconds)const{
    std::array<uint8_t,13> packet{};encodeDeliveryHeader(packet.data(),header(7,uint8_t(lastSentSequence_&63)));
    put32(packet.data()+8,localMilliseconds);packet[12]=lastSentSequence_!=-1;return packet;
}
std::array<uint8_t,17> NetworkDelivery::pingResponse(uint32_t echoedMilliseconds,uint32_t correctedMilliseconds)const{
    std::array<uint8_t,17> packet{};encodeDeliveryHeader(packet.data(),header(8,uint8_t(lastSentSequence_&63)));
    put32(packet.data()+8,echoedMilliseconds);put32(packet.data()+12,correctedMilliseconds);packet[16]=lastSentSequence_!=-1;return packet;
}
}
