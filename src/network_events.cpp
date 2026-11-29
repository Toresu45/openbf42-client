// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_events.hpp"
#include "network_bitstream.hpp"
#include <stdexcept>
#include <utility>

namespace bf::net {
std::vector<uint64_t> NetworkEventSender::PreparedBlock::eventTokens()const{
    std::vector<uint64_t> result;result.reserve(block_->events.size());
    for(const auto& event:block_->events)result.push_back(event->token);return result;
}
NetworkEventSender::NetworkEventSender(NetworkEventLimits limits):limits_(limits){
    if(!limits_.maximumPendingEvents||!limits_.maximumPendingBytes)
        throw std::invalid_argument("Battlefield event queue limits must be nonzero");
}
void NetworkEventSender::enqueue(SerializedNetworkEvent value){
    const size_t byteCount=value.bitCount/8+(value.bitCount%8!=0);
    if(!value.bitCount||byteCount>value.bytes.size())
        throw std::invalid_argument("Invalid serialized Battlefield event bit count");
    if(activeTokens_.count(value.token))throw std::invalid_argument("Duplicate pending Battlefield event token");
    if(activeTokens_.size()>=limits_.maximumPendingEvents||byteCount>limits_.maximumPendingBytes-pendingBytes_)
        throw std::runtime_error("Battlefield pending event queue limit reached");
    value.bytes.resize(byteCount);
    if(value.bitCount%8)value.bytes.back()&=uint8_t((1u<<(value.bitCount%8))-1u);
    auto event=std::make_shared<const Event>(Event{value.token,std::move(value.bytes),value.bitCount});
    activeTokens_.insert(event->token);
    try{unsent_.push_back(event);}catch(...){activeTokens_.erase(event->token);throw;}
    pendingBytes_+=byteCount;++revision_;
}
std::optional<NetworkEventSender::PreparedBlock> NetworkEventSender::prepareBlock(size_t maximumBits)const{
    if(maximumBits<14)return {};
    auto block=std::make_shared<Block>();size_t bits=14;
    const bool resend=!resends_.empty();
    if(resend){
        *block=*resends_.front();
        for(const auto& event:block->events){
            if(event->bits>maximumBits-bits)
                throw std::runtime_error("Battlefield event resend block does not fit its stream budget");
            bits+=event->bits;
        }
    }else{
        // ctor+0x7c=15, getNumUnconfirmed=(next-lastConfirmed)&31. Because
        // next=0,last=31 initially, the original strict gate allows14 blocks.
        if(unsent_.empty()||blockWindowDistance()>=15)return {};
        block->index=nextBlockIndex();
        for(const auto& event:unsent_){
            if(block->events.size()==255||event->bits>maximumBits-bits)break;
            block->events.push_back(event);bits+=event->bits;
        }
        if(block->events.empty())return {};
    }
    NetworkBitWriter writer(bits/8+(bits%8!=0));
    writer.writeUnsigned(uint32_t(block->events.size()),8);
    writer.writeUnsigned(block->index,5);writer.writeBool(resend);
    for(const auto& event:block->events)writer.writeBits(event->bytes.data(),event->bits);
    PreparedBlock result;result.owner_=this;result.revision_=revision_;
    result.block_=std::move(block);result.bytes_=writer.bytes();result.bits_=bits;result.resend_=resend;return result;
}
void NetworkEventSender::commitBlock(const PreparedBlock& value,uint64_t packetToken){
    if(value.owner_!=this||value.revision_!=revision_||!value.block_)
        throw std::logic_error("Stale or foreign Battlefield prepared event block");
    if(lastPacketToken_&&packetToken<=*lastPacketToken_)
        throw std::logic_error("Battlefield event packet tokens must increase");
    const auto& block=value.block_;
    if(value.resend_){
        if(resends_.empty()||resends_.front()->index!=block->index)
            throw std::logic_error("Battlefield resend queue changed before commit");
    }else if(block->index!=nextBlockIndex()||block->events.size()>unsent_.size()){
        throw std::logic_error("Battlefield new event block changed before commit");
    }
    // Allocate the packet binding before consuming any event ownership.
    packets_.push_back({packetToken,block});
    if(value.resend_)resends_.pop_front();
    else{for(size_t i=0;i<block->events.size();++i)unsent_.pop_front();++nextBlock_;}
    confirmed_[block->index].reset();lastPacketToken_=packetToken;++revision_;
}
std::vector<uint64_t> NetworkEventSender::handlePacketStatus(uint64_t packetToken,bool delivered){
    if(packets_.empty()||packets_.front().token!=packetToken)
        throw std::logic_error("Battlefield event delivery status is out of packet order");
    const auto block=packets_.front().block;
    std::vector<uint64_t> completed;
    if(delivered){
        completed.reserve(activeTokens_.size());
        confirmed_[block->index]=block;
        // The original keeps later successes until the missing earlier block
        // is confirmed. Event completion/deletion then advances contiguously.
        for(;;){
            const uint8_t index=uint8_t((lastConfirmed_+1)&31);
            if(index==nextBlockIndex()||!confirmed_[index])break;
            for(const auto& event:confirmed_[index]->events){
                completed.push_back(event->token);activeTokens_.erase(event->token);
                pendingBytes_-=event->bytes.size();
            }
            confirmed_[index].reset();lastConfirmed_=index;
        }
    }else if(!block->events.empty())resends_.push_back(block);
    packets_.pop_front();++revision_;return completed;
}
}
