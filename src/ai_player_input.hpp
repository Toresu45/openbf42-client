// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace bf {
// Native carrier for the original 55-field PlayerInput and its enable mask.
// AI behavior owns these values; this adapter does not choose bot decisions.
struct AiPlayerInput {
    std::array<float,55> values{};
    uint64_t enabled=0;
    bool admits(unsigned id) const;
    float get(unsigned id) const;
    bool test(unsigned id) const;
};
void originalAiInfantryResetControls(AiPlayerInput&,bool movement,bool look,bool actions);
// BotMain::updatePlayerAction's optional clearing, before AIPlayer::addInput.
// The caller supplies the original scheduler's clear flag; no tick rate inferred.
void originalAiPreparePlayerAction(AiPlayerInput&,bool clearActions);
struct AiPlayerActionPayload {
    std::array<uint16_t,6> axes{};
    uint64_t buttons=0;
    bool originalUnsupportedButtonWarning=false;
};
// AIPlayer::addInput 0x6701a0 produces these first 20 PlayerAction bytes.
// Its copied trailing ActionBuffer word is not established by this producer;
// no timestamp/sequence number is invented here.
AiPlayerActionPayload originalAiPlayerAction(const AiPlayerInput&);
}
