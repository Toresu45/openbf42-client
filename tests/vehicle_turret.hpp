// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/vehicle_turret.hpp"
#include "../src/ai_player_input.hpp"
static void vehicleTurretTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 auto node=[](){VehicleNode n;n.type="rotationalbundle";n.parent=0;n.properties={{"setmaxspeed","90/50/0"},
  {"setacceleration","50/75/0"},{"setminrotation","-90/-30/0"},{"setmaxrotation","90/10/0"},
  {"setinputtoyaw","c_PIMouseLookX"},{"setinputtopitch","c_PIMouseLookY"}};return n;};
 test("Turret bindings preserve original enum numbers and unbounded sampled mouse input",[]{VehicleTurretInput in{.2f,.3f,.4f,.5f,6,7};
  check(in.value("0")==.3f&&in.value("1")==.4f&&in.value("2")==.5f&&in.value("3")==.2f);
  check(in.value("4")==6&&in.value("5")==7&&in.value("c_PINone")==0&&in.value("55")==0);});
 test("Authored vehicle inputs share the masked player packet and console aliases",[]{
  AiPlayerInput packet;
  packet.values[16]=.25f;packet.values[35]=-.75f;packet.enabled=(uint64_t(1)<<16)|(uint64_t(1)<<35);
  auto input=VehicleTurretInput::sample(packet);
  check(!packet.test(16)&&input.value("C_PIMenuSelect3")==.25f&&input.value("16")==.25f);
  check(input.value("c_PIRadio2")==-.75f&&input.value("c_PINumInput")==0);
  packet.enabled=0;input=VehicleTurretInput::sample(packet);
  check(input.value("c_PIMenuSelect3")==0&&input.value("35")==0);
 });
 test("Turret critical damage scales sampled input by original double constant",[&]{auto t=VehicleTurret::load(node());VehicleTurretInput in;in.lookX=.12345679f;in.lookY=-7;
  t.input(in,true);check(t.sampled.x==float(.2*double(in.lookX))&&t.sampled.y==float(.2*double(in.lookY)));
  t.input(in,false);check(t.sampled.x==in.lookX&&t.sampled.y==-7);});
 test("Rotational firing channels preserve enabled floats independently of trigger thresholds",[&]{
  AiPlayerInput packet;packet.values[8]=.25f;packet.values[23]=-2;packet.enabled=(1ull<<8)|(1ull<<23);
  auto in=VehicleTurretInput::sample(packet);check(in.value("c_PIFire")==.25f&&in.value("8")==.25f);
  check(in.value("c_PIAltFire")==-2&&in.value("23")==-2&&!packet.test(8));
  auto n=node();n.properties["setinputtoyaw"]="8";n.properties["setinputtopitch"]="c_PIAltFire";
  n.properties["setinputtoroll"]="c_PIFire";auto t=VehicleTurret::load(n);t.input(in);
  check(simd::all(t.sampled==V3{.25f,-2,.25f}));t.input(in,true);
  check(t.sampled.x==float(.2*double(.25f))&&t.sampled.y==float(.2*double(-2))&&t.sampled.z==t.sampled.x);
  packet.enabled=0;in=VehicleTurretInput::sample(packet);t.input(in);check(simd::all(t.sampled==V3{}));
  packet.enabled=1ull<<23;in=VehicleTurretInput::sample(packet);check(in.fire==0&&in.alternateFire==-2);
 });
 test("Defgun rotation accelerates and retains movement after exit",[&]{auto t=VehicleTurret::load(node());VehicleTurretInput in;in.lookX=1;t.input(in);
  for(unsigned i=0;i<30;++i)t.update(1.f/30);const float angle=t.axes[0].angle,speed=t.axes[0].speed;
  check(angle>25&&angle<26&&speed>49.9f&&speed<50.1f);t.leave();t.update(1.f/30);
  check(t.axes[0].angle>angle&&t.axes[0].speed>0&&t.axes[0].speed<speed);
  for(unsigned i=0;i<60;++i)t.update(1.f/30);check(t.axes[0].speed==0&&t.axes[0].angle>angle);});
 test("Turret limit retains speed and reversal ramps before moving away",[&]{auto t=VehicleTurret::load(node());VehicleTurretInput in;in.lookY=1;t.input(in);
  for(unsigned i=0;i<120;++i)t.update(1.f/30);check(t.axes[1].angle==10&&t.axes[1].speed==50);
  in.lookY=-1;t.input(in);t.update(1.f/30);check(t.axes[1].angle==10&&t.axes[1].speed>0);
  for(unsigned i=0;i<40;++i)t.update(1.f/30);check(t.axes[1].angle<10&&t.axes[1].speed<0);});
 test("Turret disabled axis skips input memory and constant rotation",[&]{auto n=node();n.properties["setconstantrotation"]="0/0/30";
  n.properties["rememberexcessinput"]="1";n.properties["setinputtoroll"]="4";auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookX=9;t.input(in);
  t.update(1.f/30);check(t.excess.x==8&&t.excess.z==0&&t.axes[2].angle==0);});
 test("Turret remembered input drains after exit and direction reversal discards backlog",[&]{auto n=node();n.properties["rememberexcessinput"]="1";auto t=VehicleTurret::load(n);
  VehicleTurretInput in;in.lookX=6;t.input(in);t.update(1.f/30);check(t.excess.x==5);t.leave();t.update(1.f/30);check(t.excess.x==4);
  in.lookX=-.25f;t.input(in);t.update(1.f/30);check(t.excess.x==0&&t.sampled.x==-.25f);});
 test("Turret authored pivot composition and template defaults survive zero input",[&]{auto n=node();n.properties={{"setpivotposition","1/2/3"}};n.relative=placementTransform(V3{4,5,6},V3{20,0,0});
  auto t=VehicleTurret::load(n);check(t.axes[0].minimum==0&&t.axes[0].maximum==0&&t.axes[0].maxSpeed==1&&t.axes[0].acceleration==.1f);
  t.input(VehicleTurretInput{1,1,1,1,1,1});check(simd::all(t.sampled==V3{0,0,0}));auto actual=t.update(1.f/30);
  auto expected=originalMatrixMultiply(placementTransform(V3{1,2,3},V3{0,0,0}),n.relative);
  for(unsigned c=0;c<4;++c)check(simd::all(actual.columns[c]==expected.columns[c]));check(t.changed);t.update(1.f/30);check(!t.changed);});
 test("Turret negative authored acceleration reverses input without changing limits",[&]{auto n=node();n.properties["setacceleration"]="50/-5000/0";auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookY=1;t.input(in);t.update(1.f/30);
  check(t.axes[1].speed==-50&&t.axes[1].angle<0);});
 test("Retail continuous rotation animates unoccupied radar without sampled input",[&]{auto n=node();n.properties={{"setmaxspeed","1/0/0"},{"setacceleration","0/0/0"},{"setcontinousrotationspeed","90/0/0"}};
  auto t=VehicleTurret::load(n);for(unsigned i=0;i<30;++i)t.update(1.f/30);check(std::fabs(t.axes[0].angle-90)<1e-5f&&t.axes[0].speed==0);
  t.leave();t.update(1.f/30);check(t.axes[0].angle>90);});
}
