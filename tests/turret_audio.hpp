// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/vehicle_turret.hpp"
static void turretAudioTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 auto node=[](){VehicleNode n;n.type="rotationalbundle";n.parent=0;n.properties={{"setmaxspeed","2/0/0"},
  {"setacceleration","2/0/0"},{"setinputtoyaw","c_PIMouseLookX"}};return n;};
 test("Turret sound distinguishes skipped updates from explicit stop",[&]{auto n=node();n.properties["setmaxspeed"]="0/0/0";
  auto t=VehicleTurret::load(n);check(!t.soundModifier());t.update(.5f);check(!t.soundModifier());
  t=VehicleTurret::load(node());t.update(.5f);check(t.soundModifier()&&*t.soundModifier()==0);});
 test("Turret sound adds magnitudes even when constant and input motion cancel",[&]{auto n=node();n.properties["setcontinousrotationspeed"]="-2/0/0";
  auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookX=1;t.input(in);t.update(1);
  check(t.axes[0].angle==0&&*t.soundModifier()==4);});
 test("Turret sound stops only after strict limit overshoot",[&]{auto n=node();n.properties["setminrotation"]="-1/0/0";n.properties["setmaxrotation"]="1/0/0";
  auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookX=1;t.input(in);t.update(1);
  check(t.axes[0].angle==1&&t.axes[0].speed==2&&*t.soundModifier()==0);
  t.axes[0].angle=0;t.update(.5f);check(t.axes[0].angle==1&&*t.soundModifier()==2);
  t.update(.5f);check(t.axes[0].angle==1&&t.axes[0].speed==2&&*t.soundModifier()==0);});
 test("A stationary enabled axis clears original shared clipping sound flag",[&]{auto n=node();n.properties["setmaxspeed"]="2/1/0";
  n.properties["setacceleration"]="2/1/0";n.properties["setminrotation"]="-1/-1/0";n.properties["setmaxrotation"]="1/1/0";
  auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookX=1;t.input(in);t.update(1);
  check(t.axes[0].angle==1&&t.axes[1].angle==0&&*t.soundModifier()==2);});
 test("Turret sound reads disabled-axis constant when another axis clears clipping",[&]{auto n=node();n.properties["setcontinousrotationspeed"]="0/50/0";
  auto t=VehicleTurret::load(n);t.update(.5f);check(t.axes[1].angle==0&&*t.soundModifier()==50);});
 test("Turret exit keeps sound until retained rotation momentum ends",[&]{auto t=VehicleTurret::load(node());VehicleTurretInput in;in.lookX=1;
  t.input(in);t.update(1);check(*t.soundModifier()==2);t.leave();t.update(.25f);check(*t.soundModifier()==1.5f);
  t.update(1);check(*t.soundModifier()==0);});
 test("Automatic reset sound uses stored speed rather than angle difference",[&]{auto n=node();n.properties["setautomaticreset"]="1";
  n.properties["setminrotation"]="-30/0/0";n.properties["setmaxrotation"]="30/0/0";
  auto t=VehicleTurret::load(n);VehicleTurretInput in;in.lookX=1;t.input(in);t.update(1);
  check(t.axes[0].angle==2&&t.axes[0].speed==0&&*t.soundModifier()==0);});
}
