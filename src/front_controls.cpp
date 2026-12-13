// SPDX-License-Identifier: GPL-3.0-or-later
#include "front_controls.hpp"
#include "binary.hpp"
#include "front_profiles.hpp"
#include "ai_startup.hpp"
#include "game_mods.hpp"
#include "spawn_menu.hpp"
#include "menu_font.hpp"
#include <fstream>
#include <sstream>
namespace bf {
namespace {
struct ControlRow { const char* action; int direction; const char* context; };
// ControlsInput static constructors at 0x471f88 and Controls::getNextAxisIndex.
constexpr ControlRow controlRows[]={
    {"c_PIUse",0,"Common"}, // 0
    {"c_PIMenuSelect9",0,"Common"}, // 1
    {"c_GISayAll",0,"Common"}, // 2
    {"c_GISayTeam",0,"Common"}, // 3
    {"c_PICameraMode1",0,"Common"}, // 4
    {"c_PICameraMode2",0,"Common"}, // 5
    {"c_PIThrottle",1,"Infantry"}, // 6
    {"c_PIThrottle",-1,"Infantry"}, // 7
    {"c_PIYaw",1,"Infantry"}, // 8
    {"c_PIYaw",-1,"Infantry"}, // 9
    {"c_PIAction",0,"Infantry"}, // 10
    {"c_PIWalk",0,"Infantry"}, // 11
    {nullptr,0,nullptr}, // 12
    {"c_PIFire",0,"Infantry"}, // 13
    {"c_PIReload",0,"Infantry"}, // 14
    {"c_PIAltFire",0,"Infantry"}, // 15
    {"c_PINextItem",0,"Infantry"}, // 16
    {"c_PIPrevItem",0,"Infantry"}, // 17
    {"c_PIMenuSelect1",0,"Infantry"}, // 18
    {"c_PIMenuSelect2",0,"Infantry"}, // 19
    {"c_PIMenuSelect3",0,"Infantry"}, // 20
    {"c_PIMenuSelect4",0,"Infantry"}, // 21
    {"c_PIMenuSelect5",0,"Infantry"}, // 22
    {"c_PIMenuSelect6",0,"Infantry"}, // 23
    {"c_PICrouch",0,"Infantry"}, // 24
    {"c_PILie",0,"Infantry"}, // 25
    {"c_PIThrottle",1,"LandSea"}, // 26
    {"c_PIThrottle",-1,"LandSea"}, // 27
    {"c_PIYaw",1,"LandSea"}, // 28
    {"c_PIYaw",-1,"LandSea"}, // 29
    {"c_PIPitch",1,"LandSea"}, // 30
    {"c_PIPitch",-1,"LandSea"}, // 31
    {nullptr,0,nullptr}, // 32
    {nullptr,0,nullptr}, // 33
    {"c_PIAltFire",0,"LandSea"}, // 34
    {"c_PIMenuSelect1",0,"LandSea"}, // 35
    {"c_PIMenuSelect2",0,"LandSea"}, // 36
    {"c_PIMenuSelect3",0,"LandSea"}, // 37
    {"c_PIMenuSelect4",0,"LandSea"}, // 38
    {"c_PIMenuSelect5",0,"LandSea"}, // 39
    {"c_PIMenuSelect6",0,"LandSea"}, // 40
    {nullptr,0,nullptr}, // 41
    {"c_PICameraMode3",0,"Common"}, // 42
    {"c_PIThrottle",1,"Air"}, // 43
    {"c_PIThrottle",-1,"Air"}, // 44
    {"c_PIYaw",1,"Air"}, // 45
    {"c_PIYaw",-1,"Air"}, // 46
    {"c_PIPitch",1,"Air"}, // 47
    {"c_PIPitch",-1,"Air"}, // 48
    {"c_PIRoll",1,"Air"}, // 49
    {"c_PIRoll",-1,"Air"}, // 50
    {"c_PIAltFire",0,"Air"}, // 51
    {nullptr,0,nullptr}, // 52
    {"c_PIMenuSelect1",0,"Air"}, // 53
    {"c_PIMenuSelect2",0,"Air"}, // 54
    {"c_PIMenuSelect3",0,"Air"}, // 55
    {"c_PIMap",0,"Common"}, // 56
    {"c_PIZoomMap",0,"Common"}, // 57
    {"c_GIShowScoreBoard",0,"Common"}, // 58
    {"c_PIDrop",0,"Infantry"}, // 59
    {"c_GIInGameMenu",0,"Common"}, // 60
    {"c_PICameraMode4",0,"Common"}, // 61
    {"c_PIFire",0,"LandSea"}, // 62
    {"c_PIFire",0,"Air"}, // 63
    {"c_GITogglePause",0,"Common"}, // 64
    {"c_GIToolTip",0,"Common"}, // 65
    {"c_PIToggleCameraMode",0,"Common"}, // 66
    {"c_PIMouseLook",0,"Air"}, // 67
    {"c_GIScreenShot",0,"Common"}, // 68
    {"c_PIRadio1",0,"Common"}, // 69
    {"c_PIRadio2",0,"Common"}, // 70
    {"c_PIRadio3",0,"Common"}, // 71
    {"c_PIRadio4",0,"Common"}, // 72
    {"c_PIRadio5",0,"Common"}, // 73
    {"c_PIRadio6",0,"Common"}, // 74
    {"c_PIRadio7",0,"Common"}, // 75
    {"c_PIRadio8",0,"Common"}, // 76
    {"c_PIMenuSelect4",0,"Air"}, // 77
    {"c_PIMenuSelect5",0,"Air"}, // 78
    {"c_PIMenuSelect6",0,"Air"}, // 79
    {"c_GIShowMapVote",0,"Common"}, // 80
    {"c_PIVoteYes",0,"Common"}, // 81
    {"c_PIVoteNo",0,"Common"}, // 82
};
}
std::string frontControlsContext(const std::string& layer){
    if(layer=="CommonControlsMenu")return "Common";
    if(layer=="ControlsInfantryMenu")return "Infantry";
    if(layer=="ControlsLandSeaMenu")return "LandSea";
    if(layer=="ControlsAirMenu")return "Air";
    return {};
}
bool frontControlsPageFor(const std::string& context,const std::string& page){
    const auto prefix=context+"ControlsPage";
    return !context.empty()&&page.size()==prefix.size()+1&&page.compare(0,prefix.size(),prefix)==0&&
        page.back()>='1'&&page.back()<=(context=="Common"?'3':'2');
}
std::optional<FrontKeySlot> frontControlSlot(const std::string& context,int row,unsigned alternate){
    if(row<0||size_t(row)>=std::size(controlRows)||alternate>1)return {};
    const auto& key=controlRows[row];
    if(!key.action)return {};
    if(context!=key.context&&!(context=="LandSea"&&(row==16||row==17)))return {};
    return FrontKeySlot{context,key.action,key.direction,alternate};
}
std::string frontControlKeyLabel(const std::string& token,const MenuLexicon* lexicon){
    auto localized=[&](const std::string& name,const std::string& fallback){
        if(lexicon)if(auto text=lexicon->find(name))return menuUTF8(*text);
        return fallback;
    };
    if(token.rfind("IDKey_",0)==0){
        auto name=token.substr(6);
        if(name=="LeftAlt"||name=="RightAlt")return "OPTION";
        if(name=="LeftCtrl"||name=="RightCtrl")return "CTRL";
        if(name=="LeftShift"||name=="RightShift")return "SHIFT";
        if(name.rfind("Arrow",0)==0)name=name.substr(5);
        return localized(token,name);
    }
    if(token.rfind("IDButton_",0)==0&&token.size()==10&&token.back()>='0'&&token.back()<='9')
        return localized("Mouse_"+token,"Mouse "+std::to_string(token.back()-'0'+1));
    if(token.rfind("IDAxis_",0)==0&&token.size()==9){
        const bool plus=token.back()=='+';
        switch(token[7]){
            case '0':return localized("Mouse_IDAxis_0",plus?"Mouse right":"Mouse left");
            case '1':return localized("Mouse_IDAxis_1",plus?"Mouse down":"Mouse up");
            case '2':return localized(plus?"MWheelUp":"MWheelDown",plus?"Wheel up":"Wheel down");
        }
    }
    return token;
}
void bindFrontControlKeys(const FrontKeyBindings& bindings,const std::string& context,SpawnMenuView& state,const MenuLexicon* lexicon){
    for(size_t row=0;row<std::size(controlRows);++row){
        const auto& key=controlRows[row];
        if(!key.context)continue;
        for(unsigned alternate=0;alternate<2;++alternate){
            auto slot=frontControlSlot(context,int(row),alternate);
            if(!slot)continue;
            const auto group="Options/Controls/"+std::string(key.context);
            state.strings[group+(alternate?"/Alternate/AltKey":"/Primary/Key")+std::to_string(row+1)]=frontControlKeyLabel(bindings.input(*slot),lexicon);
        }
    }
}
FrontAirSettings FrontAirSettings::load(const GameModActivation& mod,const std::string& profile){
    FrontAirSettings out;
    auto read=[&](const std::string& name)->std::optional<std::string>{
        const auto file=mod.resolveFile(name);if(file.empty())return {};
        std::ifstream input(file);if(!input)return {};
        return std::string(std::istreambuf_iterator<char>(input),{});
    };
    auto load=[&](std::string context,const std::string& file,float& mouseSensitivity,bool& invert){
        unsigned found=0;const auto prefix="game.set"+context+"mouse";
        AiStartupConsole console(read,[&](const AiStartupCommand& cmd)->AiStartupCommandResult{
            const auto key=canonical(cmd.name);const bool sensitivity=key==prefix+"sensitivity";
            if(!sensitivity&&key!=prefix+"invert")return {};
            float value=0;std::string extra;
            if(cmd.args.size()!=1)return {AiStartupCommandStatus::Rejected,"Expected one vehicle mouse setting"};
            std::istringstream input(cmd.args.front());
            if(!(input>>value)||(input>>extra)||!std::isfinite(value)||value<0||(!sensitivity&&value!=0&&value!=1))
                return {AiStartupCommandStatus::Rejected,"Invalid vehicle mouse setting"};
            if(sensitivity){mouseSensitivity=value;found|=1;}else{invert=value!=0;found|=2;}
            return {AiStartupCommandStatus::Applied,{}};
        });
        console.projectCommand=[&](const std::string& name){return name==prefix+"sensitivity"||name==prefix+"invert";};
        // AirControls::loadAirControls (0x471860) loads Default then the selected
        // profile. The installed defaults also serve profiles created by this port.
        const std::string baseline="Settings/Profiles/Default/Controls/"+file;
        demand(console.run({read(baseline)?baseline:"Settings/Default/Controls/"+file,{}}),"Missing default vehicle controls");
        if(profile!="Default"&&profile.find_first_of("/\\")==std::string::npos&&profile!="."&&profile!=".."){
            const auto path="Settings/Profiles/"+FrontProfiles::folderName(profile)+"/Controls/"+file;
            if(read(path))console.run({path,{}});
        }
        if(!console.diagnostics.empty()){
            const auto& d=console.diagnostics.front();throw std::runtime_error(d.source.file+":"+std::to_string(d.source.line)+": "+d.message);
        }
        demand(found==3,"Missing authored vehicle mouse settings");
    };
    load("air","Air.con",out.mouseSensitivity,out.invert);
    load("landsea","Land.con",out.landSeaSensitivity,out.landSeaInvert);
    return out;
}
bool FrontAirSettings::set(const std::string& key,float value){
    if(key=="Options/Controls/LandSea/LandSeaMouseInvert"){
        demand(value==0||value==1,"Invalid land/sea inversion");landSeaInvert=value!=0;return true;
    }
    if(key=="Options/Controls/LandSea/LandSeaMouseSensitivity"){
        demand(std::isfinite(value)&&value>=0,"Invalid land/sea sensitivity");landSeaSensitivity=value;return true;
    }
    if(key=="Options/Controls/Air/AirMouseInvert"){
        demand(value==0||value==1,"Invalid aircraft inversion");invert=value!=0;return true;
    }
    if(key=="Options/Controls/Air/AirMouseSensitivity"){
        demand(std::isfinite(value)&&value>=0,"Invalid aircraft sensitivity");mouseSensitivity=value;return true;
    }
    return false;
}
void FrontAirSettings::bind(SpawnMenuView& view)const{
    view.numbers["Options/Controls/Air/AirMouseSensitivity"]=mouseSensitivity;
    view.numbers["Options/Controls/Air/AirMouseInvert"]=invert;
    view.numbers["Options/Controls/Air/AirInputType"]=2;
    view.numbers["Options/Controls/LandSea/LandSeaInputType"]=2;
    view.numbers["Options/Controls/LandSea/LandSeaMouseSensitivity"]=landSeaSensitivity;
    view.numbers["Options/Controls/LandSea/LandSeaMouseInvert"]=landSeaInvert;
}
}
