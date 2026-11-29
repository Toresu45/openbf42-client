// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/crosshair.hpp"
static bf::Bytes crosshairMenuFixture() {
    using bf::Bytes;
    const std::vector<std::string> names={"MemeFile 2.0","dice::meme::TransformNode","dice::meme::BfCrosshairNode","dice::meme::FloatData","dice::meme::BfColorData","dice::meme::VariableColorEffect","dice::meme::DivData","CrossHair/Radius","CrossHair/Deviation","CrossHair/CrossHairRed","CrossHair/CrossHairGreen","CrossHair/CrossHairBlue","CrossHair/CrossHairAlpha","dice::meme::VariablePictureNode","dice::meme::EffectNode","dice::meme::StringData","CrossHair/CrossHairIcon"};
    auto u16=[](Bytes& b,uint16_t n){b.push_back(uint8_t(n));b.push_back(uint8_t(n>>8));};
    auto u32=[](Bytes& b,uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));};
    auto f32=[&](Bytes& b,float f){uint32_t n;std::memcpy(&n,&f,4);u32(b,n);};
    auto add=[](Bytes& b,const Bytes& a){b.insert(b.end(),a.begin(),a.end());};
    auto record=[&](uint16_t kind,const Bytes& payload,uint16_t name=0){Bytes b;u32(b,uint32_t(payload.size()+8));u16(b,name);u16(b,kind);add(b,payload);return b;};
    const Bytes nil=record(0,{});
    auto data=[&](float f,uint16_t name=0){Bytes b;f32(b,f);return record(3,b,name);};
    auto transform=[&](std::array<float,4> r,const Bytes& child){Bytes b=nil;for(float f:r)f32(b,f);add(b,child);return record(1,b);};
    Bytes reticle=transform({10,10,1,1},nil);
    add(reticle,data(2,7));add(reticle,data(1));add(reticle,data(0));add(reticle,data(0,8));
    for(auto values:{std::array<float,4>{1,1,1,.9f},std::array<float,4>{0,0,0,.1f}}){Bytes b;for(float f:values)f32(b,f);add(reticle,record(4,b));}
    reticle=record(2,reticle);
    Bytes colors;for(uint16_t i=9;i<12;++i){Bytes division=data(1,i);add(division,data(256));add(colors,record(6,division));}add(colors,data(1,12));add(reticle,record(5,colors));
    Bytes iconName;u32(iconName,6);for(char c:std::string("hk.tga"))iconName.push_back(uint8_t(c));
    Bytes icon=nil;add(icon,record(15,iconName,16));add(icon,nil);add(icon,nil);
    Bytes iconEffect=record(13,icon);add(iconEffect,record(5,colors));add(reticle,record(14,iconEffect));
    Bytes body=transform({0,0,800,600},transform({390,290,20,20},reticle)),file;
    for(const auto& s:names){file.push_back(uint8_t(s.size()));file.insert(file.end(),s.begin(),s.end());}file.push_back(0);add(file,body);return file;
}
static void crosshairTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    auto fixture=[](const std::string& color="game.setCrossHairColor 256 256 0"){
        return CrosshairProfile::fromAssets(crosshairMenuFixture(),"Game.setCrossHairRadius 5\nGame.setCrossHairSize 5\n","ObjectTemplate.setMinDev 0.25\n",color,"game.serverCrossHairCenterPoint 1\n");
    };
    test("Crosshair menu profile loads authored placement and replaces raw colors",[&]{
        const auto p=fixture();check(p.menuWidth==800&&p.menuHeight==600&&p.rectangle==std::array<float,4>{390,290,20,20});
        check(p.thickness==1&&p.outlineThickness==0&&p.idleRadius==1.25f&&p.idleDeviation==1.25f&&p.centerPoint);
        check(p.rgba==std::array<float,4>{255.f/256,255.f/256,0,1});
    });
    test("Crosshair idle rifle quads match original single precision assembly",[&]{
        const auto p=fixture();auto q=p.idleRiflePreview(800,600,true,false);check(q.size()==9);
        const std::array<std::array<float,4>,9> expected={{{388.75f,300,398.75f,301},{411.25f,300,401.25f,301},{400,301.25f,401,311.25f},{400,298.75f,401,288.75f},{388.75f,301,398.75f,301},{411.25f,301,401.25f,301},{401,301.25f,401,311.25f},{401,298.75f,401,288.75f},{400,300,401,301}}};
        for(unsigned i=0;i<q.size();++i)check(std::array<float,4>{q[i].x0,q[i].y0,q[i].x1,q[i].y1}==expected[i]&&q[i].rgba==p.rgba);
    });
    test("Crosshair radius and deviation feed different endpoints and outline strips",[&]{
        auto p=fixture();p.outlineThickness=2;CrosshairState s;s.type=CrosshairType::Crosshair;s.radius=3;s.deviation=8;s.centerPoint=false;
        auto q=p.paint(s,800,600);check(q.size()==8&&q[0].x0==382&&q[0].x1==397&&q[1].x0==418&&q[1].x1==403);
        check(q[2].y0==303&&q[2].y1==318&&q[3].y0==297&&q[3].y1==282);
        check(q[4].y0==301&&q[4].y1==303&&q[6].x0==401&&q[6].x1==403);
    });
    test("Crosshair visibility keeps None and icon seats free of generic reticles",[&]{
        const auto p=fixture();check(p.idleRiflePreview(800,600,false,false).empty());check(p.idleRiflePreview(800,600,true,true).empty());
        CrosshairState s;for(auto type:{CrosshairType::None,CrosshairType::Icon,CrosshairType::Unknown}){s.type=type;check(p.paint(s,800,600).empty());}
        s.type=CrosshairType::Crosshair;s.scopeIndex=1;check(p.paint(s,800,600).empty());s.scopeIndex=0;s.periscope=true;check(p.paint(s,800,600).empty());
    });
    test("Crosshair server center option removes only the original center point",[&]{
        auto p=fixture();p.centerPoint=false;auto q=p.idleRiflePreview(800,600,true,false);check(q.size()==8&&q[0].x0==388.75f);
    });
    test("Crosshair color channels clamp before the authored divide by 256",[&]{
        auto p=fixture("game.setCrossHairColor -50 127 999");check(p.rgba==std::array<float,4>{0,127.f/256,255.f/256,1});
    });
    test("Crosshair viewport adapter preserves center and equal axis scale",[&]{
        const auto p=fixture();auto a=p.idleRiflePreview(800,600,true,false),b=p.idleRiflePreview(1600,900,true,false);
        for(unsigned i=0;i<a.size();++i)check(b[i].x0==200+a[i].x0*1.5f&&b[i].x1==200+a[i].x1*1.5f&&b[i].y0==a[i].y0*1.5f&&b[i].y1==a[i].y1*1.5f);
        check(b.back().x0==800&&b.back().y0==450);
    });
    test("Crosshair loader rejects missing menu and unsupported script parameters",[&]{
        bool rejected=false;try{CrosshairProfile::fromAssets({},"","","","");}catch(const std::exception&){rejected=true;}check(rejected);
        rejected=false;try{fixture("game.setCrossHairColor 1 2");}catch(const std::exception&){rejected=true;}check(rejected);
    });
    test("Mounted crosshair inherits PCO defaults and reads entered seat properties",[&]{
        auto d=MountedCrosshairDefinition::fromProperties({});check(d.type==CrosshairType::None&&d.icon=="hk.tga");
        d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTIcon"}});check(d.type==CrosshairType::Icon&&d.icon=="hk.tga");
        d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","Icon"},{"setcrosshairicon","\"custom.tga\""}});check(d.type==CrosshairType::Icon&&d.icon=="custom.tga");
        d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTNone"}});check(d.type==CrosshairType::None);
        d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTCrossHair"}});check(d.type==CrosshairType::Crosshair);
        d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","unrecognized"}});check(d.type==CrosshairType::Unknown);
    });
    test("Mounted icon uses authored rectangle tint and entire original texture",[&]{
        auto p=fixture();auto d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTIcon"}});CrosshairState s;
        auto icon=p.paintMounted(d,s,3);check(icon.has_value()&&p.defaultIcon=="hk.tga");
        check(icon->rectangle==std::array<float,4>{390,290,20,20}&&icon->rgba==p.rgba&&icon->uv==std::array<float,4>{0,0,1,1}&&icon->texture=="hk.tga");
        d.icon="other.tga";check(p.paintMounted(d,s,3)->texture=="other.tga");
    });
    test("Mounted icon admits inside and F9 clean mode but suppresses external cameras",[&]{
        auto p=fixture();auto d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTIcon"}});CrosshairState s;
        for(int mode:{0,3})check(p.paintMounted(d,s,mode).has_value());
        for(int mode:{1,2,4,12,13,14})check(!p.paintMounted(d,s,mode));
        s.shown=false;check(!p.paintMounted(d,s,3));s.shown=true;s.periscope=true;check(!p.paintMounted(d,s,3));
        s.periscope=false;s.scopeIndex=1;check(!p.paintMounted(d,s,3));s.scopeIndex=0;
        for(auto type:{CrosshairType::None,CrosshairType::Crosshair,CrosshairType::Unknown}){d.type=type;check(!p.paintMounted(d,s,3));}
    });
    test("Mounted gun reticle uses live deviation and separate authored multipliers",[&]{
        auto p=fixture();p.radiusMultiplier=3;p.sizeMultiplier=7;
        auto d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTCrossHair"}});CrosshairState state;state.centerPoint=false;
        auto q=p.paintMountedQuads(d,state,.4f,800,600,3);
        check(q.size()==8&&q[0].x0==390-.4f*7&&q[0].x1==400-.4f*3);
        check(q[1].x0==410+.4f*7&&q[1].x1==400+.4f*3);
        auto spread=p.paintMountedQuads(d,state,.8f,800,600,3);check(spread[0].x0<q[0].x0&&spread[0].x1<q[0].x1);
        state.centerPoint=true;check(p.paintMountedQuads(d,state,.4f,800,600,0).size()==9);
    });
    test("Mounted gun reticle retains original camera scope visibility and type gates",[&]{
        auto p=fixture();auto d=MountedCrosshairDefinition::fromProperties({{"setcrosshairtype","CHTCrossHair"}});CrosshairState state;
        for(int mode:{0,3})check(p.paintMountedQuads(d,state,.25f,800,600,mode).size()==9);
        for(int mode:{1,2,12,13,14})check(p.paintMountedQuads(d,state,.25f,800,600,mode).empty());
        state.shown=false;check(p.paintMountedQuads(d,state,.25f,800,600,3).empty());state.shown=true;state.scopeIndex=1;
        check(p.paintMountedQuads(d,state,.25f,800,600,3).empty());state.scopeIndex=0;state.periscope=true;
        check(p.paintMountedQuads(d,state,.25f,800,600,3).empty());state.periscope=false;
        for(auto type:{CrosshairType::None,CrosshairType::Icon,CrosshairType::Unknown}){d.type=type;check(p.paintMountedQuads(d,state,.25f,800,600,3).empty());}
    });
    test("Vehicle HUD deviation uses last of first two successive distinct weapon templates",[]{
        auto sample=[](std::string name,float deviation,bool available=true){
            VehicleWeaponHudSample value;value.templateName=name;value.deviation=deviation;value.available=available;return value;
        };
        check(!originalMountedCrosshairDeviation({}));
        check(originalMountedCrosshairDeviation({sample("same",.2f),sample("same",.9f)})==.2f);
        check(originalMountedCrosshairDeviation({sample("gun",.2f),sample("gun",.9f),sample("bomb",.4f),sample("third",.8f)})==.4f);
        check(originalMountedCrosshairDeviation({sample("gun",.2f),sample("bomb",.4f),sample("gun",.8f)})==.4f);
        check(!originalMountedCrosshairDeviation({sample("gun",.2f),sample("bomb",0,false)}));
    });
}
