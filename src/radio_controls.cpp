// SPDX-License-Identifier: GPL-3.0-or-later
#include "radio_controls.hpp"
#include "binary.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
std::optional<unsigned> RadioKeyState::sample(float time,const RadioKeySample& input) {
    demand(std::isfinite(time),"Invalid radio input time");std::optional<unsigned> result;
    if(input.showRadioIcons)for(unsigned i=0;i<8;++i) {
        const bool pressed=((input.active&(1u<<i))&&input.values[i]>.5f)||
            (i==7&&input.alternate8Active&&input.alternate8>.5f);
        if(!pressed)continue;
        times[i]=time;if(!once[i])result=i+1;break;
    }
    for(unsigned i=0;i<8;++i)once[i]=times[i]==time;
    return result;
}
bool advanceRadioMenuTimeout(float& current,float limit,float seconds) {
    demand(std::isfinite(current)&&std::isfinite(limit)&&std::isfinite(seconds)&&seconds>=0,"Invalid radio menu timer");
    current+=seconds;
    // 0x607fb0 cror eq,gt,eq: current >= limit. Pseudocode reverses
    // unnamed floating call returns here, so assembly determines the branch.
    if(current>=limit){current=0;return true;}return false;
}
void RadioControls::activateSpawnMenu(bool shown) {
    // 0x43d228..0x43d264: activation itself does not hide Radio+8.
    if(shown){savedShowIcons_=showIcons;timeOutCommandInterface();}
    else showIcons=savedShowIcons_;
}
void RadioControls::updateSpawnMenuVisibility(bool shown,float mapExpansion) {
    // SpawnInterface::update0x45c5c4..0x45c71c calls Radio::hide only
    // after the active map passes the original strict 0.8 threshold.
    if(shown&&mapExpansion>.8f)showIcons=false;
}
void RadioControls::updateMessageTime(float seconds) {
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid radio message interval");
    messageTime_+=seconds;
    if(messageTime_-lastMessageTime_>4.f)--messageCount_;
    if(messageCount_<=0){messageTime_=0;messageCount_=0;}
}
bool RadioControls::admitMessage() {
    // Shared by sendRadioMessage and sendLocalMessage. Even a blocked
    // attempt postpones the next eligible send; count is not a token bucket.
    const bool admitted=messageCount_<=6||messageTime_-lastMessageTime_>=4.f;
    lastMessageTime_=messageTime_;if(admitted)++messageCount_;return admitted;
}
unsigned RadioControls::translate(unsigned message,bool radio,const RadioContext& c) const {
    if(!c.hasLocalPlayer||!c.alive)return message;
    if(radio) {
        if(message!=50||numberOfControlPoints==-1)return message;
        float nearest=-1;std::optional<unsigned> selected;
        for(unsigned index=0;index<c.controlPoints.size();++index)if(c.controlPoints[index]) {
            const auto delta=*c.controlPoints[index]-c.controlledPosition;
            const float squared=std::fma(delta.z,delta.z,std::fma(delta.x,delta.x,delta.y*delta.y));
            const float distance=float(std::sqrt(double(squared)));
            if(nearest<0||distance<nearest){nearest=distance;selected=index;}
        }
        return selected?*selected+22:message;
    }
    if(c.controlledIsSoldier)return message;
    if(message==47)return 51; // Stick together -> get in.
    if(message==40)return 54; // Medic -> repairs.
    if(c.controlledIsPlayerControl&&c.controlledVehicleCategory) {
        if(message==41&&*c.controlledVehicleCategory==2)return 52;
        if(message==42&&*c.controlledVehicleCategory==1)return 53;
    }
    return message;
}
std::optional<RadioCommand> RadioControls::sendRadioMessage(unsigned message) {
    // 0x43b220 stores the enum then calls0x43b254; no alive/menu gate and
    // no reset of the current category or menu timeout occurs here.
    currentMessage=message;if(!admitMessage())return {};
    return RadioCommand{message,true};
}
std::optional<RadioCommand> RadioControls::press(unsigned key,const RadioContext& context) {
    demand(key>=1&&key<=8,"Unknown original radio input key");
    if(context.showLoadingText)return {};
    if(category==0||category==8) {
        if(category==8){returnToMainMenu=key==8;category=key==8?0:int(key);}
        else {returnToMainMenu=key!=8;category=int(key);}
        return {};
    }
    const auto choice=resolve(category,key,context);
    const auto result=select(choice);
    timeOutCommandInterface();currentTimeOut=0;return result;
}
std::optional<RadioCommand> RadioControls::resolve(unsigned group,unsigned key,const RadioContext& context)const {
    if(context.showLoadingText||group<1||group>7||key<1||key>7)return {};
    unsigned message=0;
    switch(group) {
    case 1:if(key<=2)message=key;break;
    case 2:message=key+7;break;
    case 3:message=key+14;break;
    case 4:
        if(gameMode==1||gameMode==3) {
            message=key==4?50:key<5?key+21:key+20;
            if(int(message)>=numberOfControlPoints+22&&message!=50)message=0;
        }else if(gameMode==2&&key>=4)message=key+51;
        break;
    case 5:if(key>=3&&key<=6)message=key+26;break;
    case 6:message=key+35;break;
    case 7:message=key+42;break;
    }
    if(message) {
        const bool radio=message<=28||message==50||(message>=55&&message<=58);
        return RadioCommand{translate(message,radio,context),radio};
    }
    return {};
}
std::optional<RadioCommand> RadioControls::select(const std::optional<RadioCommand>& choice){
    currentMessage=choice?choice->message:0;
    return choice && admitMessage()?choice:std::nullopt;
}
}
