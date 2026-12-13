// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "menu_font.hpp"
#include "soldier_radio_animation.hpp"
#include <simd/simd.h>
namespace bf {
struct RadioGridInput {
    simd::float2 worldMapSize={0,0};
    bool battleAreaEnabled=false;
    simd::float2 battleAreaMinimum={0,0},battleAreaSize={0,0};
    int setupWorldSize=0;
};
// BfMenu::getCoordinate. Inclusive boundaries, no out-of-world clamp.
std::string originalRadioCoordinate(simd::float3,const RadioGridInput&);
struct RadioMessageInput {
    int senderId=0,localId=0,senderTeam=0,gameMode=-1;
    bool senderExists=false,localExists=false,senderAlive=false,localAlive=false;
    bool ignored=false,muteText=false,muteSound=false;
    std::string senderName;
    simd::float3 controlledPosition={0,0,0};
    struct Point {simd::float3 position;int team;std::string localizedName;};
    // Message22..28 references the caller's corresponding original CP slot.
    std::optional<Point> controlPoint;
};
struct LocalRadioMessageOutput {
    int team=0;
    std::optional<std::string> text;
    std::optional<unsigned> voicePatch;
    std::optional<SoldierRadioAnimation> onFootGesture;
    std::optional<int> blinkPlayer;
};
std::optional<LocalRadioMessageOutput> originalLocalRadioMessage(unsigned,const RadioMessageInput&,
    int localTeam,bool controlsSoldier,const std::string& teamSkin,const MenuLexicon&);
struct RadioMessageOutput {
    int team=0;
    std::optional<std::string> text;
    std::optional<unsigned> soundPatch;
    std::optional<int> blinkPlayer;
};
// Radio::outputRadioMessage's established message cases. Null means original
// admission failed, or no recovered message/control-point case was supplied.
// Audio delivery still uses MenuRadioSound performance0, not soldier speech.
std::optional<RadioMessageOutput> originalRadioMessage(unsigned,const RadioMessageInput&,
    const RadioGridInput&,const MenuLexicon&);
}
