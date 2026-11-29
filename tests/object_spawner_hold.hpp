// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/object_spawner_hold.hpp"
static void objectSpawnerHoldTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 test("ObjectSpawner hold releases at the original absolute engine RPM threshold",[]{
  for(float rpm:{.09999999f,-.09999999f,0.f}){ObjectSpawnerHold s{true};ObjectSpawnerHold::Inputs in;in.firstEngineRPM=rpm;
   check(s.frame(in)==ObjectSpawnerHoldAction::Hold&&s.holding);}
  for(float rpm:{.1f,-.1f,1.f}){ObjectSpawnerHold s{true};ObjectSpawnerHold::Inputs in;in.firstEngineRPM=rpm;
   check(s.frame(in)==ObjectSpawnerHoldAction::Release&&!s.holding);in.firstEngineRPM=0;
   check(s.frame(in)==ObjectSpawnerHoldAction::None&&!s.holding);}
 });
 test("ObjectSpawner death and absent engine release without occupied-input substitutes",[]{
  ObjectSpawnerHold s{true};ObjectSpawnerHold::Inputs in;
  check(s.frame(in)==ObjectSpawnerHoldAction::Release);
  s.holding=true;in.firstEngineRPM=0;in.childDestroyed=true;
  check(s.frame(in)==ObjectSpawnerHoldAction::Release);
 });
 test("ObjectSpawner frame gates preserve the hold latch and do not invent release",[]{
  for(unsigned gate=0;gate<5;++gate){ObjectSpawnerHold s{true};ObjectSpawnerHold::Inputs in;in.firstEngineRPM=1;
   if(gate==0)in.frameEnabled=false;if(gate==1)in.server=false;if(gate==2)in.active=false;
   if(gate==3)in.remaining=0;if(gate==4)in.childExists=false;
   check(s.frame(in)==ObjectSpawnerHoldAction::None&&s.holding);}
 });
 test("ObjectSpawner held reset clears original force fields and preserves pose sleepiness",[]{
  VehicleRootPhysics p;p.linear.position={1,2,3};p.sleepiness=-7;
  p.linear.velocity=p.linear.acceleration=p.linear.friction=p.linear.rotationalFriction={4,5,6};
  p.angular.velocity=p.angular.acceleration={7,8,9};p.linear.frictionCount=3;
  resetSpawnerHeldRoot(p);
  check(simd::all(p.linear.position==V3{1,2,3})&&p.sleepiness==-7);
  check(simd::all(p.linear.velocity==V3{0,0,0})&&simd::all(p.linear.acceleration==V3{0,0,0}));
  check(simd::all(p.linear.friction==V3{0,0,0})&&simd::all(p.linear.rotationalFriction==V3{0,0,0}));
  check(simd::all(p.angular.velocity==V3{0,0,0})&&simd::all(p.angular.acceleration==V3{0,0,0})&&p.linear.frictionCount==0);
 });
}
