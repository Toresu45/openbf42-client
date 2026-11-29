// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/tracked_vehicle_engine.hpp"
#include "../src/ai_tracked_drive.hpp"
#include "../src/aircraft_controls.hpp"
static void trackedVehicleEngineTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 test("Original tracked bot steering uses authored channels and distinct emergency and normal pivot angles",[&]{
     AiControlProperty controls;controls.controls[0]=4;controls.controls[1]=5;
     AiPlayerInput input;input.enabled=(1ull<<4)|(1ull<<5);input.values[0]=.375f;
     unsigned normals=0,stopped=0;
     auto ground=[&](float,float){++normals;return V3{0,1,0};};
     auto stoppedFacet=[&]{++stopped;return V3{0,1,0};};
     auto drive=[&](V3 velocity,float angle,bool emergency){
         originalAiTrackedSteering(matrix_identity_float4x4,velocity,V3{},-1,1,controls,15.f,{1,angle,1},
             emergency,ground,stoppedFacet,input);
     };
     drive(V3{},0,false);
     check(input.get(4)==1&&input.get(5)==0&&input.values[0]==.375f&&normals==2&&stopped==40,
         "Stationary tank did not scan both track lines and write its remapped throttle");
     normals=stopped=0;drive(V3{0,0,4},.75f,false);
     check(input.get(4)==0&&input.get(5)==1&&normals==0,"Normal turn did not pivot with throttle released at speed");
     drive(V3{0,0,4},.75f,true);
     check(input.get(4)==1&&input.get(5)==.75f&&normals==42&&!stopped,"Emergency turn did not retain forward driving and terrain probes");
     drive(V3{0,0,17},0,false);check(input.get(4)==-1,"Tank failed to brake above its Mobile speed limit");
 });
 auto node=[](){VehicleNode n;n.type="engine";n.parent=0;n.properties={{"setenginetype","c_ETTank"},
  {"setminrotation","-1/0/-1"},{"setmaxrotation","1/0/1"},{"setmaxspeed","4/0/10"},{"setacceleration","4/0/10"},
  {"setautomaticreset","1"},{"setinputtoyaw","c_PIYaw"},{"setinputtoroll","c_PIThrottle"},
  {"settorque","4"},{"setdifferential","4"},{"setnumberofgears","5"},{"setgearup",".95"},{"setgeardown",".45"},{"setgearchangetime",".05"}};return n;};
 test("Tank differential reverses the inner track and clips each noncentral wheel",[&]{TrackedVehicleEngine e(node());e.drive.rpm=.5f;e.drive.normalizedYaw=1;
  check(e.differentialRPM(-.01f)==1&&e.differentialRPM(.01f)==-.25f&&e.differentialRPM(0)==.5f);
  e.drive.rpm=-.5f;check(e.differentialRPM(-100)==-1&&e.differentialRPM(100)==.25f);
  e.drive.rpm=1.2f;e.drive.normalizedYaw=0;check(e.differentialRPM(-1)==1&&e.differentialRPM(1)==1&&e.differentialRPM(0)==1.2f);
  e.drive.rpm=0;e.drive.normalizedYaw=-1;check(e.differentialRPM(-1)==0&&e.differentialRPM(1)==0);});
 test("Tracked authored yaw and throttle ramp without rotating the engine node",[&]{TrackedVehicleEngine e(node());e.drive.running=true;
  VehicleTurretInput in;in.yaw=1;in.throttle=1;e.input(in);e.update(.125f);
  check(e.drive.yaw.angle==.5f&&e.drive.normalizedYaw==.5f&&e.drive.settings.throttle.angle==1);
  check(e.drive.rpm==.05f);e.update(.125f);check(e.drive.yaw.angle==1&&e.drive.rpm>.05f);
  e.clearInput();e.update(.125f);check(e.drive.yaw.angle==.5f&&e.drive.settings.throttle.angle==0);});
 test("Tracked critical input is cleared instead of turret slowdown scaling",[&]{TrackedVehicleEngine e(node());VehicleTurretInput in;in.yaw=in.throttle=1;
  e.input(in);check(e.drive.sampled.x==0&&e.drive.sampled.z==0);e.drive.running=true;e.input(in);check(e.drive.sampled.x==1&&e.drive.sampled.z==1);
  e.drive.disabled=true;e.input(in);check(e.drive.sampled.x==0&&e.drive.sampled.z==0);});
 test("Tracked authored bindings and zero maximum speed gate yaw",[&]{auto n=node();n.properties["setinputtoyaw"]="2";n.properties["setinputtoroll"]="1";
  n.properties["setmaxspeed"]="0/0/10";TrackedVehicleEngine e(n);e.drive.running=true;VehicleTurretInput in;in.roll=1;in.pitch=-1;e.input(in);e.update(.25f);
  check(e.drive.sampled.x==1&&e.drive.sampled.z==-1&&e.drive.yaw.angle==0&&e.drive.normalizedYaw==0&&e.drive.rpm<0);});
 test("Tracked braking uses the sampled reverse command before throttle has reset",[&]{TrackedVehicleEngine e(node());e.drive.running=true;e.drive.rpm=.5f;e.drive.settings.throttle.angle=1;
  VehicleTurretInput in;in.throttle=-1;e.input(in);e.update(1.f/30);
  check(e.drive.braking&&e.drive.settings.throttle.angle>0&&e.drive.rpm>0);
  in.throttle=0;e.input(in);e.update(1.f/30);check(!e.drive.braking);});
 test("Tracked gear change interval consumes authored time rather than constructor default",[&]{TrackedVehicleEngine e(node());e.update(1.f/30);
  check(e.drive.clutch>0&&e.drive.clutch<.334f);e.update(1.f/30);check(e.drive.clutch==0);
  auto n=node();n.properties.erase("setgearchangetime");TrackedVehicleEngine fallback(n);fallback.update(1.f/30);check(fallback.drive.clutch>.96f);});
 test("Tank type6 feedback clamps before its signed extreme and never averages",[&]{TrackedVehicleEngine e(node());e.drive.running=true;e.drive.rpm=.5f;
  float a=e.drive.wheelFeedback(V3{0,0,200},V3{0,0,1});check(a==1&&e.drive.feedback==a&&e.drive.feedbackCount==0);
  e.drive.wheelFeedback(V3{0,0,-300},V3{0,0,1});check(e.drive.feedback==a);e.update(1.f/30);
  check(e.drive.previousFeedback==a&&e.drive.feedback==0&&e.drive.feedbackCount==0&&e.drive.rpm==.4375f);
  e.drive.rpm=-.5f;float b=e.drive.wheelFeedback(V3{0,0,-200},V3{0,0,1});check(b==-1&&e.drive.feedback==b);
  e.drive.wheelFeedback(V3{0,0,300},V3{0,0,1});check(e.drive.feedback==b);
  e.drive.feedback=0;float c=e.drive.wheelFeedback(V3{0,0,-.1f},V3{0,0,1});check(c> -1&&c<0&&e.drive.feedback==c);
  e.drive.wheelFeedback(V3{0,0,-.05f},V3{0,0,1});check(e.drive.feedback==c&&e.drive.feedbackCount==0);});
 test("Engine feedback type bits independently select clamping and accumulation",[&]{
  for(uint8_t type:{uint8_t(2),uint8_t(6),uint8_t(9)}){
   CarEngine e(TrackedVehicleEngine(node()).drive.settings);e.feedbackType=type;e.rpm=.5f;
   const float value=e.wheelFeedback(V3{0,0,200},V3{0,0,1});
   if(type&2)check(value==1);else check(value>1);
   if(type&4)check(e.feedback==value&&e.feedbackCount==0);
   else check(e.feedback==.99f*value&&e.feedbackCount==1);
  }
 });
 test("Car and plane engine loaders share original explicit gear-change interval",[&]{auto n=node();n.properties["setenginetype"]="c_ETCar";
  CarEngine car(CarEngineSettings::load(n));check(car.settings.clutchTime==.05f);car.inputUpdate(0,1.f/30);car.inputUpdate(0,1.f/30);check(car.clutch==0);
  n.properties["setenginetype"]="c_ETPlane";AircraftEngine plane(n);check(plane.state.settings.clutchTime==.05f);
  plane.input({0},false,false,1.f/30);plane.input({0},false,false,1.f/30);check(plane.state.clutch==0);
  n.properties.erase("setgearchangetime");AircraftEngine defaultPlane(n);check(defaultPlane.state.settings.clutchTime==1);
  n.properties["setenginetype"]="c_ETCar";check(CarEngineSettings::load(n).clutchTime==1);});
 test("Differential request reaches active and dummy wheels without replacing engine feedback",[&]{TrackedVehicleEngine e(node());e.drive.rpm=.5f;e.drive.clutch=0;e.drive.normalizedYaw=1;
  float rpm=e.differentialRPM(1),ratio=e.drive.currentRatio();auto wheel=vehicleWheelRequest(4,V3{0,0,0},V3{0,1,0},V3{0,0,1},V3{1,0,0},&e.drive,rpm);
  check(wheel.rollingVelocity.z==rpm*ratio&&wheel.rollingVelocity.z<0);
  auto regular=vehicleWheelRequest(4,V3{0,0,0},V3{0,1,0},V3{0,0,1},V3{1,0,0},&e.drive);check(regular.rollingVelocity.z>0);
  VehicleResponse dummy(0x24);GeometryBounds bounds{V3{-1,-.5f,-1},V3{1,.5f,1}};VehicleResponse::Calls calls;bool didSpin=false;
  calls.spin=[&](float angle){didSpin=true;check(angle<0);};dummy.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},&bounds,&e.drive,calls,rpm);
  check(didSpin&&dummy.spin==spinVehicleWheel(0,rpm*ratio,bounds)&&e.drive.feedback==0);
  e.drive.braking=true;didSpin=false;dummy.friction(-14.73f,30,100,V3{0,0,1},V3{1,0,0},&bounds,&e.drive,calls,rpm);check(!didSpin);
  auto braking=vehicleWheelRequest(4,V3{0,0,3},V3{0,1,0},V3{0,0,1},V3{1,0,0},&e.drive,rpm);check(simd::all(braking.rollingVelocity==V3{0,0,0}));});
}
