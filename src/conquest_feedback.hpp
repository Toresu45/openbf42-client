// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "conquest.hpp"
#include <optional>
namespace bf {
// BfMenu predicates are explicit inputs, not inferred from a ticket count.
struct ConquestFeedbackContext {
    int localTeam=0;
    bool localPlayer=true,playing=true,menuSuppressed=false,audioEnabled=true;
};
struct ConquestFeedbackOutput {
    std::vector<unsigned> gameplayPatches; // Original GamePlay.ssc patch indices.
    enum class Heartbeat {Unchanged,Stop,Play} heartbeat=Heartbeat::Unchanged;
    float heartbeatPitch=0,heartbeatVolume=0; // SoundObject modifiers0/1.
};
// MenuMapNode's paint producer, independent of simulation ticket-loss clocks.
// Its first living-player scan short-circuits after finding either team.
std::array<bool,3> conquestMapTicketBlink(const ConquestState&,
    const std::vector<ConquestPlayer>&,const std::vector<ConquestSpawnGroupInput>&,
    bool spawnInterface);
// MenuMapNode::onPaint: full 3D controlled-object position, any enemy/neutral
// capturable point within its inclusive authored radius. No camera/nearest test.
bool conquestNearControlPoint(const ConquestPlayer&,const ConquestControlPointDefinition&,int currentTeam,simd::float3 pointPosition);
bool conquestNearbyCapturableFlag(const ConquestState&,const ConquestPlayer*);
std::optional<unsigned> conquestCaptureSound(const ConquestControlEvent&,
    const ConquestFeedbackContext&);
class ConquestFeedback {
    bool lowTicketsAnnounced=false,casualtiesAnnounced=false;
    std::array<bool,3> blink_={false,false,false};
    void setBlink(int,bool,const ConquestFeedbackContext&,ConquestFeedbackOutput&);
public:
    const std::array<bool,3>& blink() const{return blink_;}
    // Score::outputScore/checkTicketLow during HUD update, before map paint.
    ConquestFeedbackOutput updateScore(const ConquestState&,const ConquestFeedbackContext&);
    // Actual MenuMapNode paint only: axis callback precedes allied callback.
    ConquestFeedbackOutput mapPaint(const std::array<bool,3>&,const ConquestFeedbackContext&);
};
}
