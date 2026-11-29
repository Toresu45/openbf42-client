// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <string>

namespace bf::net {
struct ServerChatFragment {
    bool first=false,teamOnly=false,anonymous=false,serverNotice=false;
    int sender=-1;
    uint8_t totalBytes=0;
    std::string bytes;
};
struct NetworkChatMessage {
    bool teamOnly=false,anonymous=false,serverNotice=false;
    int sender=-1;
    std::string bytes;
};
class NetworkChatInbox {
    std::optional<NetworkChatMessage> pending_;
    unsigned expected_=0,received_=0;
public:
    std::optional<NetworkChatMessage> receive(const ServerChatFragment&);
};
class NetworkChatOutbox {
    struct Pending {bool teamOnly;std::string text;size_t consumed=0;};
    std::deque<Pending> pending_;
    double lastSent_=0;
public:
    bool enqueue(bool teamOnly,const std::string& text);
    std::optional<ServerChatFragment> next(double now);
};
}
