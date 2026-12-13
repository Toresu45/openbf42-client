// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/aircraft_controls.hpp"
static void aircraftControlTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 auto engineNode=[](){VehicleNode n;n.type="engine";n.properties={{"setenginetype","c_ETPlane"},{"setinputtoroll","c_PIThrottle"},{"setminrotation","-0.3/0/-3000"},
  {"setmaxrotation","0.3/0/5000"},{"setmaxspeed","1000/0/500"},{"setacceleration","500/0/1000"},{"setautomaticreset","1"},
  {"settorque","15"},{"setdifferential","5"},{"setnopropellereffectatspeed","70"}};return n;};
 test("Aircraft stopped propeller retains recovered passive force",[&]{AircraftEngine e(engineNode());auto p=PassivePropeller::load(engineNode());
  auto world=matrix_identity_float4x4;world.columns[3].y=100;auto active=e.physics(world,V3{0,0,35},0),passive=p.physics(world,V3{0,0,35},0);
  check(simd::all(active.acceleration==passive.acceleration));check(e.state.feedback<0&&e.state.feedbackCount==1);});
 test("Fixed negative aircraft rotor can turn without transmitting force",[&]{
  auto node=engineNode();
  node.properties["setminrotation"]=node.properties["setmaxrotation"]="0/0/-150";
  node.properties["setdifferential"]="0";
  AircraftEngine engine(node);
  engine.input({1},true,false,1.f/30);
  check(engine.state.settings.throttle.angle==-150&&engine.state.rpm==.05f);
  auto force=engine.physics(matrix_identity_float4x4,V3{0,0,20},0);
  check(force.apply&&simd::all(force.acceleration==V3{0,0,0}));
  check(engine.state.feedback==0&&engine.state.feedbackCount==1);
 });
 test("Aircraft propeller adds absolute RPM bias and unclamped averaged feedback",[&]{AircraftEngine e(engineNode());e.state.rpm=1;
  auto f=e.physics(matrix_identity_float4x4,V3{0,0,0},0);float force=float(1.1)*e.state.currentRatio();
  check(f.apply&&f.wake&&std::fabs(f.acceleration.z-force)<1e-5f);check(e.state.feedback>1&&e.state.feedbackCount==1);
  e.state.rpm=-1;f=e.physics(matrix_identity_float4x4,V3{0,0,0},0);check(f.acceleration.z<0&&std::fabs(f.acceleration.z+float(.9)*e.state.currentRatio())<1e-5f);});
 test("Aircraft water gate clears RPM after deciding wake",[&]{AircraftEngine e(engineNode());e.state.rpm=.5f;auto world=matrix_identity_float4x4;world.columns[3].y=-1;
  auto f=e.physics(world,V3{0,0,0},0);check(!f.apply&&f.wake&&e.state.rpm==0&&e.state.feedbackCount==0);});
 test("Aircraft engine control uses shared throttle ramp and previous physics feedback",[&]{AircraftEngine e(engineNode());e.input({1},true,false,1.f/30);
  check(e.state.settings.throttle.angle>33&&e.state.settings.throttle.angle<34&&e.state.rpm>0);
  e.state.feedback=.75f;e.input({1},true,false,1.f/30);check(e.state.previousFeedback==.75f&&e.state.feedback==0&&e.state.feedbackCount==0);
  e.input({1},true,true,1.f/30);check(e.state.rpm==0&&!e.state.running);});
 test("Aircraft wing input retains regulation priority and remembered tail excess",[]{PassiveVehicleWing w;w.pitch={-10,20,60,-60,0,0,0};w.automaticReset=true;w.rememberExcessInput=true;
  w.inputUpdate(matrix_identity_float4x4,matrix_identity_float4x4,1.f/30,3);check(std::fabs(w.pitch.angle+2)<1e-6f&&w.excessInput==2);
  w.inputUpdate(matrix_identity_float4x4,matrix_identity_float4x4,1.f/30,0);check(std::fabs(w.pitch.angle+4)<1e-6f&&w.excessInput==1);
  w.regulated=true;w.regulatorInput=-1;w.inputUpdate(matrix_identity_float4x4,matrix_identity_float4x4,1.f/30,1);check(std::fabs(w.pitch.angle+2)<1e-6f&&w.excessInput==0);});
 test("Aircraft landing gear retains strict height thresholds and hysteresis",[]{VehicleNode n;n.type="landinggear";
  n.properties={{"setmaxrotation","90/0/90"},{"setmaxspeed","30/0/30"},{"setacceleration","75/0/75"},
   {"setgeardownheight","25"},{"setgearupheight","23"},{"setgeardownengineinput","0.4"},{"setgearupengineinput","0.7"}};
  auto gear=AircraftLandingGear::load(n);gear.update(23,.7f,1.f/30);check(!gear.retract);
  gear.update(24,.7f,1.f/30);check(gear.retract);gear.update(24,.7f,1.f/30);check(gear.rotation.axes[0].angle>0);
  gear.update(25,.4f,1.f/30);check(gear.retract);gear.update(24,.4f,1.f/30);check(!gear.retract);});
 test("Aircraft negative gear max speed reverses retraction without changing acceleration sign",[]{VehicleNode n;n.type="landinggear";
  n.properties={{"setminrotation","-90/0/-90"},{"setmaxspeed","-30/0/-30"},{"setacceleration","75/0/75"}};
  auto gear=AircraftLandingGear::load(n);gear.update(100,1,1.f/30);check(gear.retract&&gear.rotation.axes[0].angle<0&&gear.rotation.axes[2].angle<0);});
 test("Aircraft bindings resolve authored axes without generic steering substitution",[]{AircraftInput in{.4f,-.2f,2,-3};
  check(in.value("c_PIThrottle")==.4f&&in.value("c_PIYaw")==-.2f&&in.value("c_PIPitch")==2&&in.value("c_PIRoll")==-3);});
 test("Aircraft input uses stronger primary or alternate axis instead of summing",[]{AircraftControlKeys keys;keys.arrowUp=true;keys.arrowRight=true;
  auto low=sampleAircraftControls(keys,1,1,1.f/30,.75f,true);check(low.flight.pitch==1&&low.flight.roll==1);
  auto high=sampleAircraftControls(keys,20,20,1.f/30,.75f,true);check(high.flight.pitch< -2&&high.flight.roll>2&&high.flight.pitch==-high.flight.roll);
  keys.forward=keys.back=true;keys.right=keys.left=true;auto both=sampleAircraftControls(keys,0,0,1.f/30,.75f,true);check(both.flight.throttle==1&&both.flight.yaw==1);});
 test("Aircraft free look gates keyboard and mouse rotation while retaining throttle",[]{AircraftControlKeys keys;keys.freeLook=true;keys.forward=keys.right=keys.arrowDown=keys.arrowRight=true;
  auto value=sampleAircraftControls(keys,20,20,1.f/30,.75f,true);check(value.freeLook&&value.flight.throttle==1&&value.flight.yaw==0&&value.flight.pitch==0&&value.flight.roll==0);
  check(value.lookX>2&&value.lookY< -2);});
}
