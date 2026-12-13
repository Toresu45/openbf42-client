// SPDX-License-Identifier: GPL-3.0-or-later
#include "radio_message.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
std::string originalRadioCoordinate(simd::float3 position,const RadioGridInput& input) {
    demand(std::isfinite(position.x)&&std::isfinite(position.z)&&std::isfinite(input.worldMapSize.x)&&std::isfinite(input.worldMapSize.y)&&input.worldMapSize.x>0&&input.worldMapSize.y>0,"Invalid original radio map coordinate input");
    float x=position.x,z=position.z;
    if(input.battleAreaEnabled){
        demand(input.battleAreaSize.x>0&&input.battleAreaSize.y>0&&input.setupWorldSize>0,"Invalid original radio battle area");
        x=float(float(float(input.setupWorldSize)/input.battleAreaSize.x)*float(x-input.battleAreaMinimum.x));
        z=float(float(float(input.setupWorldSize)/input.battleAreaSize.y)*float(z-input.battleAreaMinimum.y));
    }
    const float sx=input.worldMapSize.x*.125f,sz=input.worldMapSize.y*.125f;
    std::string column,row;
    for(int i=1;i<=8;++i){
        if(column.empty()&&x<=float(sx*float(i)))column=char('A'+i-1); // original static array423c48..3e30
        if(row.empty()&&z>=std::fma(-sz,float(i),input.worldMapSize.y))row=std::to_string(i);
    }
    return column+row;
}
static bool admitRadioOutput(const RadioMessageInput& input){
    return input.senderExists&&input.senderAlive&&input.gameMode!=-1&&input.localExists&&input.localAlive&&!input.ignored;
}
std::optional<LocalRadioMessageOutput> originalLocalRadioMessage(unsigned message,const RadioMessageInput& input,
        int localTeam,bool controlsSoldier,const std::string& teamSkin,const MenuLexicon& lexicon){
    if(!admitRadioOutput(input))return {};
    const auto speech=soldierRadioAnimation(teamSkin,message);
    if(!speech)return {};
    LocalRadioMessageOutput out;out.team=input.senderTeam;
    if(input.senderTeam==localTeam&&!input.muteText)out.text=input.senderName+": "+menuUTF8(lexicon.at(speech->localeKey));
    if(!input.muteSound)out.voicePatch=speech->voice;
    if(controlsSoldier)out.onFootGesture=speech;
    if(input.senderId!=input.localId)out.blinkPlayer=input.senderId;
    return out;
}
std::optional<RadioMessageOutput> originalRadioMessage(unsigned message,const RadioMessageInput& input,const RadioGridInput& grid,const MenuLexicon& lexicon){
    if(!admitRadioOutput(input))return {};
    struct Case {unsigned message,patch;const char* key;};
    static const Case cases[]={
        {1,0,"RADIO_ROGER"},{2,1,"RADIO_NEGATIVE"},{8,6,"RADIO_PICKUP"},{9,7,"RADIO_REINFORCEMENT"},
        {10,8,"RADIO_ANTITANK_SUPPORT"},{11,9,"RADIO_NAVAL_SUPPORT"},{12,10,"RADIO_AIR_SUPPORT"},
        {13,11,"RADIO_ARTILLERY_READY"},{14,13,"RADIO_APC_SUPPORT"},{15,14,"RADIO_ARMOR_SPOTTED"},
        {16,15,"RADIO_INFANTRY_SPOTTED"},{17,16,"RADIO_UNIT_SPOTTED"},{18,17,"RADIO_SHIP_SPOTTED"},
        {19,18,"RADIO_SUBMARINE_SPOTTED"},{20,19,"RADIO_AIRPLANE_SPOTTED"},{21,20,"RADIO_SCOUT_SPOTTED"},
        {55,2,"RADIO_LOCAL_GO_FOR_ENEMY_FLAG"},{56,3,"RADIO_LOCAL_PROTECT_FLAG"},{57,5,"RADIO_LOCAL_GET_FLAG_BACK"},
        {58,4,"RADIO_LOCAL_PROTECT_FLAGCARRIER"},{59,12,"RADIO_ARTILLERY_SUPPORT"}
    };
    auto position=input.controlledPosition;std::string phrase;unsigned patch=0;bool found=false;
    if(message>=22&&message<=28){
        if(!input.controlPoint)return {};
        const auto& point=*input.controlPoint;position=point.position;
        const bool defend=point.team==input.senderTeam;patch=defend?22:21;
        phrase=" ["+point.localizedName+"] "+menuUTF8(lexicon.at(defend?"RADIO_DEFEND":"RADIO_ATTACK"));found=true;
    }else for(const auto& item:cases)if(item.message==message){patch=item.patch;phrase=menuUTF8(lexicon.at(item.key));found=true;break;}
    if(!found)return {};
    RadioMessageOutput out;out.team=input.senderTeam;
    if(!input.muteText)out.text="["+originalRadioCoordinate(position,grid)+"] "+input.senderName+": "+phrase+"!";
    if(!input.muteSound)out.soundPatch=patch;
    if(input.senderId!=input.localId)out.blinkPlayer=input.senderId;
    return out;
}
}
