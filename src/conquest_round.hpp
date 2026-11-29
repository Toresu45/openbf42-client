// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "conquest.hpp"
#include "spawn_menu.hpp"
#include "menu_font.hpp"
namespace bf {
std::optional<std::string> originalRoundClockText(uint32_t limitSeconds,double worldSeconds);
struct ConquestRoundText {
    // Major victory, minor victory, major defeat, minor defeat; these are
    // the original Level fields, not four inferred victory thresholds.
    std::array<std::array<std::string,4>,3> debriefing;
    std::array<std::array<float,4>,3> messageColors{{{0,0,0,1},{0,0,0,1},{0,0,0,1}}};
    static ConquestRoundText load(Vfs&,const std::string& levelPrefix);
};
class ConquestCaptureMessages {
public:
    struct Message {std::string text;int team=0;};
private:
    std::vector<Message> messages_,radioMessages_,killMessages_;
    float clock_=0,radioClock_=0,killClock_=0;
    std::string localKillText_;
    void addKill(std::string,int team,bool localVictim);
public:
    // GamePlay::controlPointChange excludes initial/neutral transitions.
    void capture(const ConquestControlPointDefinition&,const ConquestControlEvent&,
                 bool playing,const MenuLexicon&);
    // Shared original game-info(category1) and radio(category0) consumers.
    // These retain the current default chat layout; oldChatListStyle/history
    // resizing and buddy highlights require their own original settings input.
    void gameInfo(std::string text,int team);
    void radio(std::string text,int team);
    void kill(const std::string& attacker,const std::string& victim,int team,bool friendly,
        const std::string& weapon,const MenuLexicon&,bool localVictim);
    void death(const std::string& player,const MenuLexicon&,bool localVictim);
    void clearLocalKill(){localKillText_.clear();}
    const std::vector<Message>& killMessages()const{return killMessages_;}
    // BfMenu::updateMessages, once per menu update. Strictly greater than5,
    // removes one oldest entry and discards excess time. New category1
    // messages do not reset their clock (retail resets category0 instead).
    void advance(float seconds);
    void clear(){messages_.clear();radioMessages_.clear();killMessages_.clear();clearLocalKill();clock_=radioClock_=killClock_=0;}
    const std::vector<Message>& messages()const{return messages_;}
    float clock()const{return clock_;}
    const std::vector<Message>& radioMessages()const{return radioMessages_;}
    float radioClock()const{return radioClock_;}
    void bind(SpawnMenuView&,const ConquestRoundText&,
              const std::string& alliedFlag,const std::string& axisFlag)const;
};
// Original round heading/body/ticket producer. Follow with
// bindLocalPlayerDebriefing (player_score.hpp) for actual player totals;
// separate weapon-hit/destruction statistics are not fabricated here.
void bindConquestDebriefing(SpawnMenuView&,const ConquestState&,int localTeam,
    const MenuLexicon&,const ConquestRoundText&,
    const std::string& alliedFlag,const std::string& axisFlag);
enum class ConquestRoundAction {None,Replay,Done};
ConquestRoundAction conquestRoundAction(const std::string& originalFunction,bool roundEnded);
}
