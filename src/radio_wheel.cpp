// SPDX-License-Identifier: GPL-3.0-or-later
#include "radio_wheel.hpp"
#include <cmath>

namespace bf {
namespace {
constexpr float pi=3.14159265f,outer=168,inner=55;
constexpr int indexPage=8;
const char* const categories[]={"Replies","Support","Sightings","Objectives","Status","Warnings","Orders"};
const char* callLabel(unsigned id){
    static const char* const labels[]={"","Roger","Negative","","","","","","Pick me up","Send backup","Anti-tank","Naval support","Air support","Artillery ready","APC support","Armor","Infantry","Enemy unit","Ship","Submarine","Aircraft","Scout",
        "Flag 1","Flag 2","Flag 3","Flag 4","Flag 5","Flag 6","Flag 7","Defending","Attacking","Roger","Negative","","","","Wait","Fire","Hold fire","Fire in the hole","Medic","Take cover","Bail out",
        "Cover me","Hold position","Attack flag","Fall back","Stick together","Follow me","Go","Nearest flag","Get in","Check your six","Abandon ship","Repairs","Attack flag","Protect flag","Recover flag","Protect carrier"};
    return id<std::size(labels)?labels[id]:"";
}
const char* callIcon(unsigned id){
    static const char* const names[]={"","roger","negative","","","","","","pickup","reinforcement","at_support","naval_support","air_support","art_ready","apc_support",
        "armor_spotted","inf_spotted","unit_spotted","ship_spotted","sub_spotted","air_spotted","scout_spotted","controlpoint_1","controlpoint_2","controlpoint_3",
        "controlpoint_4","controlpoint_5","controlpoint_6","controlpoint_7","defending","attacking","roger","negative","","","","wait","fire","hold_fire",
        "fire_hole","medic","take_cover","bail_out","cover_me","hold","get_enemy_flag","fall_back","stick_together","follow","go","controlpoint_closest",
        "get_in","check_your_six","abandon_ship","need_repairs","get_enemy_flag","defend","get_flag","protect_carrier"};
    return id<std::size(names)?names[id]:"";
}
simd::float2 radial(float angle,float radius){return {400+std::sin(angle)*radius,300-std::cos(angle)*radius};}
}
unsigned vehicleSpottedCall(int type,int category){
    switch(type){
    case 0:case 1:case 3:case 17:case 18:return 15;
    case 5:case 6:case 7:case 16:return 20;
    case 10:case 11:case 12:case 14:return 18;
    case 13:return 19;
    default:return category==2?20:category==1?18:17;
    }
}
int RadioWheel::sector()const{
    if(simd_length(cursor)<inner)return -1;
    const float turns=std::atan2(cursor.x,-cursor.y)/(2*pi);
    return (int(std::floor(turns*8+.5f))+8)%8;
}
void RadioWheel::move(simd::float2 delta){
    cursor+=delta;
    const float length=simd_length(cursor);
    if(length>outer-5)cursor*=((outer-5)/length);
}
std::array<RadioWheelChoice,8> RadioWheel::choices(const RadioControls& controls,const RadioContext& context)const{
    std::array<RadioWheelChoice,8> choices{};
    auto command=[&](int i,unsigned group,unsigned key){
        if(auto selected=controls.resolve(group,key,context))choices[i]={callLabel(selected->message),group,key};
    };
    if(page==0){
        command(0,1,1);command(1,2,1);command(2,6,5);command(3,7,6);
        command(4,1,2);command(5,7,1);command(6,2,2);
        choices[7]={"All calls",0,0,indexPage};
    }else{
        for(unsigned i=0;i<7;++i){
            if(page==indexPage)choices[i]={categories[i],0,0,int(i+1)};
            else command(i,page,i+1);
        }
        choices[7]={"Back",0,0,page==indexPage?0:indexPage};
    }
    return choices;
}
SpawnMenuFrame RadioWheel::paint(const RadioControls& controls,const RadioContext& context,const std::string& font)const{
    SpawnMenuFrame frame;
    if(!open||font.empty())return frame;
    using Color=std::array<float,4>;
    const Color metal{.18f,.185f,.13f,.95f},field{.125f,.15f,.102f,.92f},brass{.78f,.67f,.40f,.97f};
    const Color selected{.35f,.34f,.18f,.96f},ink{.93f,.91f,.79f,1},gold{1,.86f,.47f,1};
    auto quad=[&](simd::float2 a,simd::float2 b,simd::float2 c,simd::float2 d,Color color){
        SpawnMenuDraw draw;draw.rgba=color;draw.corners=std::array<std::array<float,2>,4>{{{a.x,a.y},{b.x,b.y},{c.x,c.y},{d.x,d.y}}};
        frame.draws.push_back(std::move(draw));
    };
    auto arc=[&](float start,float end,float r0,float r1,int pieces,Color color){
        for(int n=0;n<pieces;n++){
            const float a=start+(end-start)*n/pieces,b=start+(end-start)*(n+1)/pieces;
            quad(radial(a,r0),radial(a,r1),radial(b,r1),radial(b,r0),color);
        }
    };
    auto label=[&](simd::float2 at,const std::string& title,Color color){
        SpawnMenuDraw text;text.kind=SpawnMenuDraw::Kind::Text;text.font=font;text.text=title;
        text.style="CenterAlignedStyle";text.rectangle={at.x-59,at.y-8,118,20};text.rgba=color;text.textOutline=true;
        frame.draws.push_back(std::move(text));
    };
    auto icon=[&](const std::string& name,simd::float2 at,float size){
        const auto found=icons.find(name);if(found==icons.end())return false;
        SpawnMenuDraw d;d.texture=found->second;d.rectangle={at.x-size/2,at.y-size/2,size,size};
        frame.draws.push_back(std::move(d));return true;
    };
    const auto entries=choices(controls,context);const int hot=sector();
    for(int i=0;i<8;++i){
        const float mid=i*pi/4,start=mid-pi/8+.007f,end=mid+pi/8-.007f;
        const bool available=!entries[i].label.empty(),on=i==hot&&available;
        arc(start,end,inner+3,outer,8,available?(on?selected:field):metal);
        arc(start,end,outer-2,outer,8,on?gold:brass);
        const float seam=mid-pi/8;
        quad(radial(seam-.008f,inner+3),radial(seam-.004f,outer-2),
             radial(seam+.004f,outer-2),radial(seam+.008f,inner+3),{.39f,.38f,.25f,.85f});
        if(!available)continue;
        auto position=radial(mid,115);
        std::string glyph;
        if(auto cmd=controls.resolve(entries[i].group,entries[i].key,context))glyph=callIcon(cmd->message);
        else if(entries[i].nextPage>0&&entries[i].nextPage<8)glyph="f"+std::to_string(entries[i].nextPage);
        else glyph=entries[i].label=="Back"?"cancel":"f1";
        if(icon(glyph,position-simd::float2{0,9},23))position.y+=13;
        label(position,entries[i].label,on?gold:ink);
    }
    arc(0,pi*2,0,inner-1,48,hot<0&&spot?selected:field);
    arc(0,pi*2,inner-2,inner,48,hot<0&&spot?gold:brass);
    const bool spottedIcon=icon(callIcon(spot?spot:17),simd::float2{400,spot?275.f:285.f},26);
    label(simd::float2{400,spottedIcon?(spot?301.f:312.f):(spot?290.f:300.f)},"Spotted",hot<0&&spot?gold:ink);
    if(spot)label(simd::float2{400,spottedIcon?320.f:310.f},callLabel(spot),ink);
    // A compact pointer uses the same warm stock HUD colors and leaves the center label legible.
    const auto p=simd::float2{400,300}+cursor;
    if(simd_length(cursor)>4){
        quad(p,p+simd::float2{4,5},p+simd::float2{0,10},p+simd::float2{-4,5},{.075f,.08f,.055f,1});
        quad(p+simd::float2{0,1},p+simd::float2{2.5f,5},p+simd::float2{0,8},p+simd::float2{-2.5f,5},gold);
    }
    return frame;
}
}
