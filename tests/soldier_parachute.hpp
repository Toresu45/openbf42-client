// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/soldier_parachute.hpp"
#include "../src/soldier_preview.hpp"
static void soldierParachuteTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 test("Parachute fall uses strict original height and downward speed gates",[]{
  check(soldierStartsParachuteFall(false,false,false,-8.001f,10.001f));
  check(!soldierStartsParachuteFall(false,false,false,-8,100));check(!soldierStartsParachuteFall(false,false,false,-80,10));
  check(!soldierStartsParachuteFall(true,false,false,-80,100));check(!soldierStartsParachuteFall(false,true,false,-80,100));
  check(!soldierStartsParachuteFall(false,false,true,-80,100));check(!soldierStartsParachuteFall(false,false,false,80,100));
 });
 test("Parachute deploy requires alive previous fall state and landing uses absolute speed",[]{
  check(soldierDeploysParachute(true,false,true));check(!soldierDeploysParachute(false,false,true));
  check(!soldierDeploysParachute(true,true,true));check(!soldierDeploysParachute(true,false,false));
  check(soldierParachuteLanding(1.999f)&&soldierParachuteLanding(-1.999f));
  check(!soldierParachuteLanding(2)&&!soldierParachuteLanding(-2));
 });
 test("Parachute force uses body forward while open and camera forward in fall",[]{
  SoldierParachuteSettings s{1,24,30};auto v=soldierParachuteAcceleration(s,true,true,simd::float3{1,.5f,0},simd::float3{0,-1,0});
  check(v&&v->x==30&&v->y==15&&v->z==0);
  v=soldierParachuteAcceleration(s,false,true,simd::float3{1,0,0},simd::float3{0,.5f,1});check(v&&v->x==0&&v->y==0&&v->z==30);
  v=soldierParachuteAcceleration(s,false,true,simd::float3{1,0,0},simd::float3{0,-.5f,1});check(v&&v->y==-15&&v->z==30);
  check(!soldierParachuteAcceleration(s,false,false,simd::float3{1,0,0},simd::float3{0,0,1}));
  check(!soldierParachuteAcceleration(s,false,true,simd::float3{1,0,0},{}));
 });
 test("Parachute settings require resolved authored properties and original child",[]{
  std::string source="ObjectTemplate.drag 2\nObjectTemplate.setParachuteDrag 48\nObjectTemplate.setParachuteSpeed 12\nObjectTemplate.addTemplate Parachute\n";
  auto s=SoldierParachuteSettings::load(source);check(s.normalDrag==2&&s.openDrag==48&&s.forwardAcceleration==12);
  bool rejected=false;try{SoldierParachuteSettings::load("ObjectTemplate.drag 1\n");}catch(const std::exception&){rejected=true;}check(rejected);
 });
 test("Parachute key edge is consumed once with ordinary sampled controls",[]{
  SoldierPreviewControls c;c.parachute=true;auto a=c.sample({},.25f,false),b=c.sample({},.25f,false);
  check(a.parachute&&!b.parachute&&!c.parachute);
 });
}
