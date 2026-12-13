// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_startup.hpp"
#include <deque>
#include <functional>
namespace bf {
class MenuLexicon;
class RemoteVote164 {
    struct Prompt {
        uint64_t id;
        net::ServerVoteEvent event;
        float expires;
    };
    uint64_t nextId_=0;
    std::array<std::optional<uint64_t>,3> activeId_;
    std::deque<Prompt> prompts_;
    std::vector<net::ServerMapEvent> maps_;
    std::array<uint8_t,256> mapCounts_{};
    void end(uint64_t);
public:
    void addMap(const net::ServerMapEvent&);
    void receive(const net::ServerVoteEvent&,uint8_t localPlayer,std::optional<int> targetedPlayerTeam,int localTeam,double now);
    bool active()const{return !prompts_.empty();}
    const auto& mapCounts()const{return mapCounts_;}
    std::optional<net::EncodedStartupReply> respond(bool yes);
    std::string text(double now,const MenuLexicon&,const std::string& yesKey,const std::string& noKey,
        const std::function<std::string(uint8_t)>& playerName);
};
}
