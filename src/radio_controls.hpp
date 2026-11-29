// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <array>
#include <optional>
#include <vector>
#include <cstdint>
namespace bf {
struct RadioContext {
    bool showLoadingText=false,hasLocalPlayer=false,alive=false;
    bool controlledIsSoldier=true,controlledIsPlayerControl=false;
    // The occupied PCO template's vehicle category (Land0, Sea1, Air2).
    std::optional<int> controlledVehicleCategory;
    simd::float3 controlledPosition={0,0,0};
    // Original BfMenu control-point array order, retaining absent entries.
    std::vector<std::optional<simd::float3>> controlPoints;
};
struct RadioCommand {unsigned message=0;bool radio=false;};
// Radio::handleRadioInput and the shared radio/local send limiter. This
// returns an admitted command; player/team/network, mute, text, voice and
// soldier-animation delivery remain the caller's separate original gates.
class RadioControls {
    int messageCount_=0;
    float messageTime_=0,lastMessageTime_=0;
    bool savedShowIcons_=true; // Radio+9; constructor initializes both flags.
    bool admitMessage();
    unsigned translate(unsigned,bool radio,const RadioContext&) const;
public:
    int category=0,gameMode=1,numberOfControlPoints=-1;
    bool returnToMainMenu=true,showIcons=true; // Radio+0x165 and +8.
    float currentTimeOut=0; // Radio/CurrentTimeOut, NOT CurrentRadioTimeOut.
    unsigned currentMessage=0;
    std::optional<RadioCommand> press(unsigned key,const RadioContext&);
    std::optional<RadioCommand> resolve(unsigned group,unsigned key,const RadioContext&)const;
    std::optional<RadioCommand> select(const std::optional<RadioCommand>&);
    // Direct Radio::sendRadioMessage(enum), used by scout placement59.
    // It bypasses menu/key translation but shares the existing send limiter.
    std::optional<RadioCommand> sendRadioMessage(unsigned message);
    void updateMessageTime(float seconds);
    // Call on accepted spawn-menu visibility changes, not on every frame.
    // Opening saves visibility and returns to the remembered main-bar mode;
    // closing restores it. Hiding occurs separately after map expansion.
    void activateSpawnMenu(bool shown);
    // BfMenu::updateHud explicitly hides Radio while the local player is dead.
    void updatePlayerVisibility(bool alive){showIcons=alive;}
    void updateSpawnMenuVisibility(bool shown,float mapExpansion);
    void timeOutCommandInterface(){category=returnToMainMenu?0:8;}
    int messageCount() const{return messageCount_;}
    float messageTime() const{return messageTime_;}
    float lastMessageTime() const{return lastMessageTime_;}
};
struct RadioKeySample {
    std::array<float,8> values{}; // PlayerInput channels34..41.
    uint8_t active=0;
    float alternate8=0;bool alternate8Active=false; // PlayerInput channel48.
    bool showRadioIcons=true; // Original Radio+8 gates key dispatch too.
};
// Setup::processPlayerInput first-active-key priority and time-stamped once
// latches. Pass the caller's current input time (+0x128), not display delta.
class RadioKeyState {
    std::array<float,8> times{};
    std::array<bool,8> once{};
public:
    std::optional<unsigned> sample(float inputTime,const RadioKeySample&);
};
// BfVariableTimeoutActionNode2, after the menu graph has selected/visited the
// node. Its time variables are menu data, independent of Radio+0x18. Returns
// true when the caller must invoke the serialized timeout action.
bool advanceRadioMenuTimeout(float& current,float limit,float seconds);
}
