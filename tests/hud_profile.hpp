// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/hud_profile.hpp"
#include <cstring>
#include <cmath>
#include <functional>

namespace hud_fixture {
using namespace bf;
struct File {
    std::vector<std::string> names{"MemeFile 2.0"};
    static void u32(Bytes& b,uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));}
    static void f32(Bytes& b,float f){uint32_t n;std::memcpy(&n,&f,4);u32(b,n);}
    static void append(Bytes& b,const Bytes& s){b.insert(b.end(),s.begin(),s.end());}
    uint16_t id(std::string s){if(s.empty())return 0;auto i=std::find(names.begin(),names.end(),s);if(i!=names.end())return uint16_t(i-names.begin());names.push_back(s);return uint16_t(names.size()-1);}
    Bytes record(std::string type,Bytes b={},std::string name={}){Bytes out;u32(out,uint32_t(b.size()+8));const auto a=id(name),t=id(type.empty()?"":"dice::meme::"+type);out.push_back(uint8_t(a));out.push_back(uint8_t(a>>8));out.push_back(uint8_t(t));out.push_back(uint8_t(t>>8));append(out,b);return out;}
    Bytes number(std::string name,float f){Bytes b;f32(b,f);return record("FloatData",b,name);}
    Bytes text(std::string name,std::string s){Bytes b;u32(b,uint32_t(s.size()));b.insert(b.end(),s.begin(),s.end());return record("StringData",b,name);}
    Bytes transform(Bytes child,std::array<float,4> r,Bytes next={}){Bytes b=next.empty()?record(""):next;for(float f:r)f32(b,f);append(b,child);return record("TransformNode",b);}
    Bytes cull(Bytes child,std::string name){Bytes b=child;append(b,number(name,1));f32(b,0);f32(b,0);return record("CullNode",b);}
    Bytes fill(std::string prefix,bool variable,bool horizontal,bool order,float size){
        Bytes b=record("");if(variable){append(b,text("","empty.tga"));append(b,text("","full.tga"));}else for(const auto* s:{"vehicle-empty.tga","vehicle-full.tga"}){b.push_back(uint8_t(std::strlen(s)));b.insert(b.end(),s,s+std::strlen(s));}
        append(b,number(prefix+"HitPoints",50));append(b,number(prefix+"MaxHitPoints",100));if(variable)append(b,number("Soldier/SoldierBarSize",size));else u32(b,uint32_t(size));b.push_back(horizontal);b.push_back(order);return record(variable?"BfVariablePictureFillNode2":"BfVariablePictureFillNode",b);
    }
    Bytes menu(bool horizontal=false,bool order=true,float size=64,bool vehicleIcon=false){
        auto vehicle=transform(cull(fill("Vehicle/Vehicle",false,false,true,64),"Vehicle/ShowVehicleIcon"),{174,525,32,64});
        if(vehicleIcon){
            Bytes picture=record("");append(picture,text("Vehicle/VehicleIcon","default-vehicle.tga"));append(picture,number("Vehicle/RedrawVehicleIcon",1));
            vehicle=transform(cull(record("BfVariablePictureNode",picture),"Vehicle/ShowVehicleIcon"),{200,462,128,128},vehicle);
        }
        auto soldier=transform(cull(fill("Soldier/Soldier",true,horizontal,order,size),"Soldier/ShowSoldierIcon"),{47,525,64,64},vehicle);
        auto graph=transform(soldier,{0,0,800,600});Bytes out;for(const auto& s:names){out.push_back(uint8_t(s.size()));out.insert(out.end(),s.begin(),s.end());}out.push_back(0);append(out,graph);return out;
    }
};

}
static void hudProfileTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    test("Kit pointer transitions preserve cleared hover after original selection action",[]{
        SpawnMenuFrame f;f.buttons={{"Kit/OnKitSelect",{5,144,195,61},0},{"Kit/OnKitSelect",{5,227,195,61},1}};
        KitMenuInteraction state;check(state.selectedKit==1);state.move(f,10,150);check(state.pointerKit==0&&state.hoverKit==0);check(state.select(f.buttons[0]));check(state.selectedKit==0&&state.hoverKit==-1);
        state.move(f,20,160);check(state.hoverKit==-1);state.move(f,300,200);state.move(f,10,150);check(state.hoverKit==0);SpawnMenuView view;state.bind(view);check(view.numbers.at("Kit/MouseOver/MouseOverScout")==1&&view.numbers.at("Kit/MouseOver/MouseOverAssault")==0);
    });
    test("Authored sparse kit indexes retain presence without invented menu slots",[]{
        KitMenuProfile kits;kits.teams[2][9].objectTemplate="custom";SpawnMenuView view;
        check(kits.hasKit(2,9)&&!kits.hasKit(2,0)&&!kits.hasKit(1,9));kits.bind(view,9);
        check(view.numbers.at("Kit/SelectedKit")==9&&view.strings.empty());
        bool rejected=false;try{kits.bind(view,8);}catch(const std::exception&){rejected=true;}check(rejected);
        // Original absent game-kit map entry skips the legacy row. A present
        // Kit with absent indexed metadata invokes the getter and writes empty.
        kits.teams[2][0].icon="old.tga";kits.teams[2][0].name="OLD";kits.bind(view,9);
        kits.teams[1][9].objectTemplate="other";view.team=1;kits.bind(view,9);
        check(view.strings.at("Kit/Icons/KitIcon1")=="old.tga"&&view.strings.at("Kit/Strings/KitName1")=="OLD");
        kits.teams[1][0].objectTemplate="empty-metadata";kits.bind(view,9);
        check(view.strings.at("Kit/Icons/KitIcon1").empty()&&view.strings.at("Kit/Strings/KitName1").empty());
    });
    test("Original select button paints three states and changes only a different index",[]{
        hud_fixture::File f;Bytes body=f.record("");
        for(const auto* picture:{"plain.tga","hover.tga","selected.tga"}){body.push_back(uint8_t(std::strlen(picture)));body.insert(body.end(),picture,picture+std::strlen(picture));}
        f.append(body,f.record("Function",{},"Kit/OnKitSelect"));f.u32(body,5);f.append(body,f.number("Kit/SelectedKit",1));f.f32(body,80);f.f32(body,20);
        auto graph=f.transform(f.cull(f.record("BfSelectButtonNode",body),"Recover/ShowRecover"),{10,20,100,30});Bytes bytes;
        for(const auto& name:f.names){bytes.push_back(uint8_t(name.size()));bytes.insert(bytes.end(),name.begin(),name.end());}bytes.push_back(0);f.append(bytes,graph);
        auto profile=SpawnMenuProfile::recoveryFromMenu(bytes);SpawnMenuView view;auto frame=profile.paint(view);
        check(frame.draws.size()==1&&frame.draws[0].texture=="plain.tga"&&frame.draws[0].rectangle==std::array<float,4>{10,20,100,30});
        check(frame.buttons.size()==1&&frame.buttons[0].rectangle==std::array<float,4>{10,20,80,20}&&frame.buttons[0].selectedKit==5);
        check(!frame.buttons[0].contains(10,25)&&frame.buttons[0].contains(11,25));
        check(frame.buttons[0].numericWrites.at("Kit/SelectedKit")==5);
        view.mouseX=11;view.mouseY=25;check(profile.paint(view).draws[0].texture=="hover.tga");
        view.numbers["Kit/SelectedKit"]=5.9f;frame=profile.paint(view);
        check(frame.draws[0].texture=="selected.tga"&&frame.buttons[0].action.empty()&&frame.buttons[0].numericWrites.empty());
        check(profile.textures()==std::vector<std::string>({"hover.tga","plain.tga","selected.tga"}));
    });
    test("Kit row inherited pointer mode includes edges while ordinary buttons remain strict",[]{
        SpawnMenuButton row{"Kit/OnKitSelect",{5,144,195,61},0};
        for(const auto xy:{std::array<float,2>{5,144},std::array<float,2>{200,144},std::array<float,2>{5,205},std::array<float,2>{200,205}})check(row.contains(xy[0],xy[1]));
        check(!row.contains(4.99f,150)&&!row.contains(200.01f,150)&&!row.contains(10,205.01f));row.selectedKit=-1;check(!row.contains(5,144)&&row.contains(6,145));
    });
    test("Kit input accepts authored higher indexes and ignores non-selector actions",[]{
        KitMenuInteraction state;check(!state.select({"Kit/DoneSpawnInterface",{0,0,1,1},-1}));check(!state.select({"Kit/OnKitSelect",{0,0,1,1},-1}));check(state.selectedKit==1);check(state.select({"Kit/OnKitSelect",{0,0,1,1},5})&&state.selectedKit==5);
    });
    test("Health fill clips original picture bottom-up rather than scaling its artwork",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu());SpawnMenuView v;v.numbers["Vehicle/ShowVehicleIcon"]=0;auto out=p.paint(v);check(out.draws.size()==2);check(out.draws[0].rectangle==std::array<float,4>{47,525,64,64});check(out.draws[1].rectangle==std::array<float,4>{47,557,64,32});check(out.draws[1].uv==std::array<float,4>{0,.5,1,1});
        v.numbers["Soldier/SoldierHitPoints"]=25;out=p.paint(v);check(out.draws.back().rectangle[1]==573&&out.draws.back().rectangle[3]==16&&out.draws.back().uv[1]==.75f);
    });
    test("Health fill keeps empty layer at zero and clips negative and excess health",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu());SpawnMenuView v;v.numbers["Vehicle/ShowVehicleIcon"]=0;for(float hp:{0.f,-10.f}){v.numbers["Soldier/SoldierHitPoints"]=hp;auto out=p.paint(v);check(out.draws.size()==1&&out.draws[0].texture=="empty.tga");}
        v.numbers["Soldier/SoldierHitPoints"]=150;auto out=p.paint(v);check(out.draws.size()==2&&out.draws.back().rectangle==std::array<float,4>{47,525,64,64}&&out.draws.back().uv==std::array<float,4>{0,0,1,1});
    });
    test("Health fill skips invalid maximum and zero original bar size",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu());SpawnMenuView v;v.numbers["Vehicle/ShowVehicleIcon"]=0;v.numbers["Soldier/SoldierMaxHitPoints"]=0;check(p.paint(v).draws.empty());v.numbers["Soldier/SoldierMaxHitPoints"]=100;v.numbers["Soldier/SoldierBarSize"]=0;check(p.paint(v).draws.empty());
    });
    test("Vehicle and soldier health subtrees obey independent visibility bindings",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu());SpawnMenuView v;auto out=p.paint(v);check(out.draws.size()==4);v.numbers["Soldier/ShowSoldierIcon"]=0;out=p.paint(v);check(out.draws.size()==2&&out.draws[0].texture=="vehicle-empty.tga");v.numbers["Vehicle/ShowVehicleIcon"]=0;check(p.paint(v).draws.empty());
    });
    test("Serialized health fill order and bar size select actual clipping origin",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu(false,false,48));SpawnMenuView v;v.numbers["Vehicle/ShowVehicleIcon"]=0;auto out=p.paint(v);check(out.draws.back().rectangle==std::array<float,4>{47,541,64,24});check(out.draws.back().uv==std::array<float,4>{0,.25,1,.625});
    });
    test("Serialized horizontal fill crops U without stretching vertical dimension",[]{
        hud_fixture::File f;auto p=SpawnMenuProfile::healthFromMenu(f.menu(true,true,64));SpawnMenuView v;v.numbers["Vehicle/ShowVehicleIcon"]=0;auto out=p.paint(v);check(out.draws.back().rectangle==std::array<float,4>{47,525,32,64});check(out.draws.back().uv==std::array<float,4>{0,0,.5,1});
    });
    test("Vehicle HUD reaches empty at critical threshold while retaining soldier health",[]{
        hud_fixture::File f;auto p=HudProfile::fromMenu(f.menu());KitMenuProfile kits;kits.teams[2][1]={};kits.soldiers[2]={};HudView h;h.alive=true;h.occupied=true;h.soldierHitPoints=30;h.soldierMaxHitPoints=30;h.vehicleHitPoints=30;h.vehicleMaxHitPoints=50;h.vehicleCriticalDamage=10;
        auto out=p.paint(h,kits);check(out.draws.size()==4&&out.draws.back().rectangle[3]==32);
        h.vehicleHitPoints=10;out=p.paint(h,kits);check(out.draws.size()==3&&out.draws.back().texture=="vehicle-empty.tga");
        h.vehicleHitPoints=9;check(p.paint(h,kits).draws.size()==3);h.vehicleHitPoints=50;check(p.paint(h,kits).draws.back().rectangle[3]==64);
    });
    test("Death and the open spawn panel hide both health bars without mutating health",[]{
        hud_fixture::File f;auto p=HudProfile::fromMenu(f.menu());KitMenuProfile kits;kits.teams[2][1]={};kits.soldiers[2]={};HudView h;h.alive=false;h.soldierHitPoints=17;h.soldierMaxHitPoints=30;check(p.paint(h,kits).draws.empty());h.alive=true;h.spawnMenu=true;check(p.paint(h,kits).draws.empty());h.spawnMenu=false;check(p.paint(h,kits).draws.size()==2&&h.soldierHitPoints==17);
    });
    test("Spawn opening hides vehicle immediately but soldier HUD waits for original map expansion gate",[]{
        hud_fixture::File f;auto p=HudProfile::fromMenu(f.menu());KitMenuProfile kits;kits.teams[2][1]={};kits.soldiers[2]={};HudView h;h.alive=true;h.occupied=true;h.soldierHitPoints=30;h.soldierMaxHitPoints=30;h.vehicleHitPoints=40;h.vehicleMaxHitPoints=40;
        check(p.paint(h,kits).draws.size()==4);h.spawnMenu=true;h.spawnPanelReady=false;check(p.paint(h,kits).draws.size()==2);h.spawnPanelReady=true;check(p.paint(h,kits).draws.empty());h.spawnMenu=false;check(p.paint(h,kits).draws.size()==4);
    });
    test("Vehicle icon comes from occupied PCO metadata and keeps authored menu rectangle",[]{
        hud_fixture::File f;auto p=HudProfile::fromMenu(f.menu(false,true,64,true));KitMenuProfile kits;kits.teams[2][1]={};kits.soldiers[2]={};
        auto definition=VehicleHudDefinition::fromProperties({{"setvehicleicon"," \"Vehicle/custom-seat.tga\" "},{"setminimapicon","map.tga"}});
        check(definition.icon=="Vehicle/custom-seat.tga"&&VehicleHudDefinition::fromProperties({}).icon.empty());
        HudView h;h.alive=h.occupied=true;h.soldierHitPoints=h.soldierMaxHitPoints=30;h.vehicleHitPoints=h.vehicleMaxHitPoints=40;h.vehicleIcon=definition.icon;
        auto out=p.paint(h,kits);check(out.draws.size()==5);check(out.draws[2].texture==definition.icon&&out.draws[2].rectangle==std::array<float,4>{200,462,128,128});
        check(out.draws[2].uv==std::array<float,4>{0,0,1,1}&&out.draws[2].rgba==std::array<float,4>{1,1,1,1});
        h.vehicleIcon="Vehicle/other-seat.tga";check(p.paint(h,kits).draws[2].texture==h.vehicleIcon);
    });
    test("Vehicle icon obeys health visibility and absent authored art does not become a white quad",[]{
        hud_fixture::File f;auto p=HudProfile::fromMenu(f.menu(false,true,64,true));KitMenuProfile kits;kits.teams[2][1]={};kits.soldiers[2]={};
        HudView h;h.alive=h.occupied=true;h.soldierHitPoints=h.soldierMaxHitPoints=30;h.vehicleHitPoints=h.vehicleMaxHitPoints=40;
        check(p.paint(h,kits).draws.size()==4);h.vehicleIcon="vehicle.tga";check(p.paint(h,kits).draws.size()==5);
        h.occupied=false;check(p.paint(h,kits).draws.size()==2);h.occupied=true;h.spawnMenu=true;h.spawnPanelReady=false;check(p.paint(h,kits).draws.size()==2);
        h.spawnPanelReady=true;check(p.paint(h,kits).draws.empty());h.spawnMenu=false;h.alive=false;check(p.paint(h,kits).draws.empty());
    });
    test("Vehicle ammo metadata retains retail aliases defaults and unknown enum fallback",[]{
        auto defaults=VehicleHudDefinition::fromProperties({});check(defaults.weaponIcons==0&&defaults.primaryAmmoBar==0&&defaults.secondaryAmmoBar==0&&defaults.positionX==0&&defaults.positionY==0);
        const char* names[]={"None","AmmoBarOnly","AmmoBarHeatBar","AmmoBarReloadBar","HeatBarOnly","ReloadBarOnly","IconOnly"};
        for(int i=0;i<7;++i){auto d=VehicleHudDefinition::fromProperties({{"setprimaryammobar",names[i]},{"setsecondaryammobar",std::string("AB")+names[i]}});check(d.primaryAmmoBar==i&&d.secondaryAmmoBar==i);}
        auto d=VehicleHudDefinition::fromProperties({{"setnumberofweaponicons","2"},{"setprimaryammoicon"," \"bullet.tga\" "},{"setsecondaryammoicon","bomb.tga"},{"setprimaryammobar","ABAmmoBar"},{"setsecondaryammobar","abnone"},{"setvehicleiconpos","54/103"}});
        check(d.weaponIcons==2&&d.primaryAmmoIcon=="bullet.tga"&&d.secondaryAmmoIcon=="bomb.tga"&&d.primaryAmmoBar==7&&d.secondaryAmmoBar==7&&d.positionX==54&&d.positionY==103);
    });
    test("Mounted ammo HUD preserves current clip raw pool unlimited and maximum as different inputs",[]{
        SpawnMenuView view;VehicleWeaponHudSample w;w.templateName="cannon";w.currentAmmo=2;w.totalAmmo=42;w.maximumAmmo=60;w.magazinesRemaining=2;
        VehicleWeaponHudSample s=w;s.templateName="machinegun";s.currentAmmo=-1;s.totalAmmo=-3;s.maximumAmmo=-3;s.unlimited=true;
        bindVehicleHud(view,{}, {w,s},{});
        check(view.numbers.at("Ammo/PrimaryAmmoText")==2&&view.numbers.at("Ammo/PrimaryAmmo")==42&&view.numbers.at("Ammo/MaxPrimaryAmmo")==60&&view.numbers.at("Ammo/PrimaryMag")==2);
        check(view.numbers.at("Ammo/SecondaryAmmoText")==-1&&view.numbers.at("Ammo/SecondaryAmmo")==-3&&view.numbers.at("Ammo/MaxSecondaryAmmo")==-3&&view.numbers.at("Ammo/UnlimitedSecondaryAmmo")==1);
        bindVehicleHud(view,{}, {},{});check(view.numbers.at("Ammo/PrimaryAmmoText")==0&&view.numbers.at("Ammo/SecondaryAmmo")==0&&view.numbers.at("Overheat/OverHeat")==0);
    });
    test("Mounted cooldown bar gives reload priority and retains the strict one tenth second boundary",[]{
        SpawnMenuView v;VehicleWeaponHudSample w;w.templateName="gun";w.reloadTime=4;w.firePeriod=2;w.reloadRemaining=2;w.fireRemaining=1.5f;
        bindVehicleHud(v,{}, {w},{});check(v.numbers.at("Ammo/ReloadTime")==.5f);
        w.reloadRemaining=.1f;bindVehicleHud(v,{}, {w},{});check(v.numbers.at("Ammo/ReloadTime")==.25f);
        w.fireRemaining=.1f;bindVehicleHud(v,{}, {w},{});check(v.numbers.at("Ammo/ReloadTime")==1);
        w.fireRemaining=std::nextafter(.1f,1.f);bindVehicleHud(v,{}, {w},{});check(v.numbers.at("Ammo/ReloadTime")==1.f-w.fireRemaining/2);
        w.reloadRemaining=6;bindVehicleHud(v,{}, {w},{});check(v.numbers.at("Ammo/ReloadTime")==-.5f);
    });
    test("Mounted HUD reads live magazine counts when firing timers are unavailable",[]{
        VehicleHudDefinition definition;definition.primaryAmmoBar=3;definition.secondaryAmmoBar=4;
        VehicleWeaponHudSample cannon;cannon.templateName="cannon";cannon.hasFiringTimers=false;
        cannon.readMagazines({7,10},10,2);
        VehicleWeaponHudSample gun;gun.templateName="gun";gun.hasFiringTimers=false;
        gun.readMagazines({-1},-1,1);
        SpawnMenuView view;bindVehicleHud(view,definition,{cannon,gun},{});
        check(view.numbers.at("Ammo/PrimaryAmmo")==17&&view.numbers.at("Ammo/PrimaryAmmoText")==7&&
            view.numbers.at("Ammo/MaxPrimaryAmmo")==20&&view.numbers.at("Ammo/PrimaryMag")==1);
        check(view.numbers.at("Ammo/PrimaryAmmoBar")==1&&view.numbers.at("Ammo/SecondaryAmmoBar")==0&&
            view.numbers.at("Ammo/UnlimitedSecondaryAmmo")==1&&view.numbers.at("Ammo/ReloadTime")==0);
        cannon.readMagazines({},10,2);
        check(cannon.currentAmmo==0&&cannon.totalAmmo==0&&cannon.maximumAmmo==0&&cannon.magazinesRemaining==-1);
    });
    test("Mounted HUD shares collection order duplicate suppression and last accepted heat",[]{
        SpawnMenuView v;VehicleWeaponHudSample a;a.templateName="a";a.currentAmmo=3;a.heat=.2f;auto duplicate=a;duplicate.currentAmmo=99;duplicate.heat=.9f;
        auto b=a;b.templateName="b";b.currentAmmo=7;b.heat=.4f;auto c=b;c.templateName="c";c.currentAmmo=20;c.heat=.7f;
        bindVehicleHud(v,{}, {a,duplicate,b,c},{});
        check(v.numbers.at("Ammo/PrimaryAmmoText")==3&&v.numbers.at("Ammo/SecondaryAmmoText")==7&&v.numbers.at("Overheat/OverHeat")==.4f);
    });
    test("Unsupported weapon state retains its authored HUD slot without inventing ammo or heat",[]{
        SpawnMenuView v;VehicleHudDefinition d;d.weaponIcons=2;d.primaryAmmoBar=d.secondaryAmmoBar=2;
        VehicleWeaponHudSample missing;missing.templateName="unsupported";missing.available=false;
        VehicleWeaponHudSample live;live.templateName="gun";live.currentAmmo=42;live.heat=.5f;
        bindVehicleHud(v,d,{missing,live},{});
        check(v.numbers.at("Ammo/PrimaryAmmoBar")==0&&v.numbers.at("Ammo/SecondaryAmmoBar")==2&&v.numbers.at("Ammo/SecondaryAmmoText")==42);
        bindVehicleHud(v,d,{live,missing},{});
        check(v.numbers.at("Ammo/PrimaryAmmoBar")==1&&v.numbers.at("Ammo/SecondaryAmmoBar")==0&&v.numbers.at("Ammo/PrimaryAmmoText")==42);
    });
    test("Vehicle seat dots follow sorted PCO keys rather than input order or sparse IDs",[]{
        SpawnMenuView v;bindVehicleHud(v,{}, {},{{7,32.9f,61.9f,false,false,false,false},{2,54.9f,103.9f,true,true,true,true}});
        check(v.numbers.at("Vehicle/VehiclePos/VehiclePosX1")==54&&v.numbers.at("Vehicle/VehiclePos/VehiclePosY1")==103&&v.numbers.at("Occupied/OccupiedData/0")==1);
        check(v.numbers.at("Vehicle/VehiclePos/VehiclePosX2")==32&&v.numbers.at("Occupied/OccupiedData/1")==2);
        check(v.numbers.at("Occupied/OccupiedData/6")==0&&v.numbers.at("Occupied/OccupiedData/9")==0);
    });
    test("Vehicle seat occupancy colors require players and truncated nonzero authored coordinates",[]{
        SpawnMenuView v;bindVehicleHud(v,{}, {},{{1,.9f,-.9f,true,true,true,true},{2,-2.9f,4,true,false,false,false},
            {3,1,2,true,true,false,true},{4,1,2,true,true,false,false},{5,0,1,false,false,false,false}});
        check(v.numbers.at("Occupied/OccupiedData/0")==0&&v.numbers.at("Occupied/OccupiedData/1")==0&&v.numbers.at("Vehicle/VehiclePos/VehiclePosX2")==-2);
        check(v.numbers.at("Occupied/OccupiedData/2")==3&&v.numbers.at("Occupied/OccupiedData/3")==4&&v.numbers.at("Occupied/OccupiedData/4")==2);
    });
    test("Soldier ammo uses original enum/defaults and does not repair stale AmomBar spellings",[]{
        auto d=SoldierAmmoHudDefinition::fromProperties({{"sethudammotype","ATAmmoBar"},{"setamombarposx","4"},{"setamombartextposx","8"},{"setammobarsize","46"}});
        check(d.type==1&&d.x==5&&d.y==-11&&d.textX==6&&d.textY==4&&d.barSize==46&&d.hasMag);
        d=SoldierAmmoHudDefinition::fromProperties({{"sethudammotype","IconAndHeatBar"},{"setammobarposx","9"},{"sethasmag","0"}});
        check(d.type==6&&d.x==9&&!d.hasMag);check(SoldierAmmoHudDefinition::fromProperties({{"sethudammotype","unknown"}}).type==7);
    });
    test("Soldier ammo binds current magazine and authored size without mounted total-ammo semantics",[]{
        SoldierAmmoHudDefinition d;d.type=1;d.bar="mod/empty.tga";d.fill="mod/full.tga";d.barSize=46;
        VehicleWeaponHudSample sample;sample.currentAmmo=15;sample.totalAmmo=135;sample.maximumAmmo=30;sample.magazinesRemaining=4;sample.heat=.25f;
        SpawnMenuView v;bindSoldierAmmoHud(v,d,sample);
        check(v.numbers.at("Ammo/PrimaryAmmo")==15&&v.numbers.at("Ammo/MaxPrimaryAmmo")==30&&v.numbers.at("Ammo/PrimaryMag")==4);
        check(v.strings.at("Ammo/SoldierAmmo/SoldierAmmoBar")==d.bar&&v.numbers.at("Ammo/SoldierAmmo/SoldierAmmoBarSize")==46&&v.numbers.at("Overheat/OverHeat")==.25f);
    });

    test("Weapon chooser binds authored icon order including unavailable inventory positions",[]{
        bf::SpawnMenuView view;bf::bindWeaponSelectionHud(view,true,4,2,{"knife","pistol","rifle","unported-grenade","medpack"});
        check(view.numbers.at("Weapon/SelectingWeapon")==1&&view.numbers.at("Weapon/WeaponSelect")==4);
        check(view.numbers.at("Weapon/ActiveWeapon")==2&&view.numbers.at("Weapon/NumberOfItems")==5);
        check(view.strings.at("Weapon/Icon/WeaponIcon4")=="unported-grenade"&&view.strings.at("Weapon/Icon/WeaponIcon6").empty());
        bf::bindWeaponSelectionHud(view,false,2,2,{"knife","pistol"});
        check(view.numbers.at("Weapon/SelectingWeapon")==0&&view.strings.at("Weapon/Icon/WeaponIcon4").empty());
    });
}
