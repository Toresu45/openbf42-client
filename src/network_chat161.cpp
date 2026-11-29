// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_chat161.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace bf::net {
std::optional<NetworkChatMessage> NetworkChatInbox::receive(const ServerChatFragment& part){
    // StringManager::processReceivedEvent accepts precisely one start and
    // ignores a second start while waiting for the current message.
    if(part.first==pending_.has_value()||part.bytes.size()>15)return {};
    if(part.first){
        if(part.totalBytes>64)return {};
        pending_=NetworkChatMessage{part.teamOnly,part.anonymous,part.serverNotice,part.sender,{}};
        expected_=part.totalBytes;received_=0;
    }
    // A length overshoot cannot complete this message under the original
    // equality check. Discard that incomplete text and accept the next start.
    if(part.bytes.size()>expected_-received_){pending_.reset();return {};}
    // The original appends at strlen(), while counting all received bytes.
    pending_->bytes.append(part.bytes,0,part.bytes.find('\0'));
    received_+=unsigned(part.bytes.size());
    if(received_!=expected_)return {};
    return std::exchange(pending_,std::nullopt);
}
bool NetworkChatOutbox::enqueue(bool teamOnly,const std::string& text){
    if(text.empty()||pending_.size()>=4)return false;
    pending_.push_back({teamOnly,text.substr(0,63)});return true;
}
std::optional<ServerChatFragment> NetworkChatOutbox::next(double now){
    if(pending_.empty()||!std::isfinite(now)||now-lastSent_<.5)return {};
    auto& item=pending_.front();ServerChatFragment part;
    part.first=item.consumed==0;part.teamOnly=item.teamOnly;part.sender=-1;
    part.totalBytes=uint8_t(item.text.size());part.bytes=item.text.substr(item.consumed,15);
    item.consumed+=part.bytes.size();if(item.consumed==item.text.size())pending_.pop_front();
    lastSent_=now;return part;
}
}
