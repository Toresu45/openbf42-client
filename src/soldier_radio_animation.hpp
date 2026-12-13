// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <optional>
#include <string>
namespace bf {
struct SoldierRadioAnimation {
    unsigned voice=0; // Original RadioVoice, not a SoldierSound trigger.
    int handSign=-1; // Original HandSign_Freeze + index; -1 is no overlay.
    std::string localeKey,symbols;
};
// Radio::outputLocalMessage/getLipSync recovered constants. Language matching
// is exact; unknown language falls back to UsEnglish, as in0x43d268.
// Caller first applies the original player/alive/mute and delivery gates.
// Only when controlledObject == soldier does it call speakAnimation(sign,
// symbols). Vehicle control receives soldier voice only; mute-radio-audio alone does
// not suppress the facial/hand-sign call. This is not a radio input/menu.
std::optional<SoldierRadioAnimation> soldierRadioAnimation(const std::string& language,unsigned message);
}
