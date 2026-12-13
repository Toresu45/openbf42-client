// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/animation_script.hpp"
#include "../src/camera_shake.hpp"
#include <set>
static void animationScriptTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
 using namespace bf;
 auto load=[](const std::string& source,const std::set<std::string>& files=std::set<std::string>{}){
  return loadAnimationScript([&](const auto&)->std::optional<std::string>{return source;},
   [&](const auto& p){return files.empty()||files.count(p);},"fixture.con");
 };
 test("Camera shake reads a numeric prefix in both animation consumers",[&]{
  const std::string source="AnimationStateMachine.init\nAnimationStateMachine.createState Stand\nAnimationStateMachine.createState Shake\n"
   "AnimationStateMachine.setCameraShakeTimeToShake 0 1\n"
   "AnimationStateMachine.setCameraShakeFadeOut 0 0.25^\n";
  const auto full=load(source);
  check(full.definitions.states.at(1).cameraShake[0].at("fadeout").at(0)==0.25f);
  const auto camera=CameraShakeDefinitions::load([&](const std::string&){return source;},"fixture.con",{"Shake"});
  check(camera.issues.empty()&&camera.find("Shake")&&camera.find("Shake")->fadeOut==0.25f);
 });
 test("ASM excessive named-speed arguments report and continue without partial mutation",[&]{
  const std::string source="AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.addAnimation A.baf 3 1\nAnimationStateMachine.createState B\n"
   "AnimationStateMachine.addAnimation B.baf 4 1\n"
   "AnimationStateMachine.set3pAnimationSpeed A -1.60AnimationStateMachine.set3pAnimationSpeed B -1.60\n"
   "AnimationStateMachine.createState Shake\nAnimationStateMachine.setCameraShakePitch 0 2 3\n"
   "AnimationStateMachine.setCameraShakeTimeToShake 0 1\n";
  auto p=load(source);check(p.definitions.states.size()==3);
  check(p.definitions.states[0].clips[0].speed==3&&p.definitions.states[1].clips[0].speed==4);
  check(p.diagnostics==std::vector<std::string>{"fixture.con:6: Too many arguments, the max no of arguments is 2!"});
  auto read=[&](const std::string&){return source;};
  auto projection=loadAnimationProjection(read,"fixture.con",{"A","B"});
  check(projection.definitions.states[0].clips[0].speed==3&&projection.definitions.states[1].clips[0].speed==4);
  auto camera=CameraShakeDefinitions::load(read,"fixture.con",{"Shake"});
  check(camera.issues.empty()&&camera.find("Shake")&&camera.find("Shake")->pitch.amplitude==2);
 });
 test("ASM split named-speed lines are rejected independently before the following valid setter",[&]{
  const std::string source="AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.addAnimation A.baf 3 1\nAnimationStateMachine.addAnimation 1p/A.baf 4 1\n"
   "AnimationStateMachine.set1pAnimationSpeed A\n0.86\nAnimationStateMachine.set3pAnimationSpeed A 7\n";
  auto full=load(source);const auto& clips=full.definitions.states.at(0).clips;
  check(clips.at(0).speed==7&&clips.at(1).speed==4);
  check(full.diagnostics==std::vector<std::string>{"fixture.con:5: Too few arguments, the min no of arguments is 2!","fixture.con:6: Unknown object or method!"});
  const auto projection=loadAnimationProjection([&](const auto&){return source;},"fixture.con",{"A"});
  check(projection.definitions.states.at(0).clips.at(0).speed==7&&projection.definitions.states.at(0).clips.at(1).speed==4);
 });
 test("ASM retail dash separators report syntax error and continue without changing selection",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.setMorphFactor 2\n-\nAnimationStateMachine.setMorphFactor 7\n"
   "--\n-----------------------------Lower\n--DP--\nAnimationStateMachine.createState B\nAnimationStateMachine.setMorphFactor 3\n");
  check(p.definitions.states.size()==2&&p.definitions.states[0].morph==7&&p.definitions.states[1].morph==3);
  check(p.diagnostics.size()==3&&p.diagnostics[0]=="fixture.con:4: Wrong syntax! (dash separator)"&&
    p.diagnostics[2]=="fixture.con:8: Wrong syntax! (dash separator)");
  bool rejected=false;try{load("AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.unimplementedCommand 1\n");}catch(const std::runtime_error& e){
    rejected=std::string(e.what()).find("fixture.con:3: Unsupported animation command:")!=std::string::npos;
  }check(rejected);
  auto projected=loadAnimationProjection([](const std::string&){return std::string(
   "AnimationStateMachine.init\nAnimationStateMachine.createState A\n-\nAnimationStateMachine.setMorphFactor 7\n");},"fixture.con",{"A"});
  check(projected.definitions.states[0].morph==7);
 });
 test("ASM unqualified asterisk headings reject and continue without changing selection",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "****1st Person Tweaking\nAnimationStateMachine.setMorphFactor 7\n");
  check(p.definitions.states.size()==1&&p.definitions.states[0].morph==7);
  check(p.diagnostics==std::vector<std::string>{"fixture.con:3: Wrong syntax! (asterisk heading)"});
 });
 test("ASM copied states preserve source selection and separate 3p/1p replacements",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState Ub_StandBase\n"
   "AnimationStateMachine.addAnimation 3p/Base/Base.baf 2 1\nAnimationStateMachine.addAnimation 1p/Base/Base.baf 3 0\n"
   "AnimationStateMachine.returnToState Ub_StandBase\nAnimationStateMachine.setOtherState c_AsmWeaponState WeaponBase\n"
   "AnimationStateMachine.copyState Other Base Third 4 First 5\nAnimationStateMachine.setMorphFactor 9\n");
  auto& a=p.definitions.states[0];auto& b=p.definitions.states[1];
  check(a.morph==9&&b.morph==5&&b.name=="Ub_StandOther"&&b.returnState==1);
  check(b.clips[0].path=="3p/Third/Third.baf"&&b.clips[0].speed==4);
  check(b.clips[1].path=="1p/First/First.baf"&&b.clips[1].speed==5&&!b.clips[1].loop);
  check(b.weaponState=="WeaponOther");
 });
 test("ASM missing copied assets drop state and successful 1p-only assets reserve null slot",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState Ub_Base\n"
   "AnimationStateMachine.addAnimation 3p/Base.baf 2 1\nAnimationStateMachine.addAnimation 1p/Base.baf 3 1\n"
   "AnimationStateMachine.copyState2 Missing Base\nAnimationStateMachine.copyState2 Only Base\n",
   {"3p/Base.baf","1p/Base.baf","1p/Only.baf"});
  check(p.definitions.find("Ub_Missing")==-1&&p.definitions.states.size()==2);
  auto& s=p.definitions.states[1];check(s.clips.size()==2&&!s.clips[0].present&&s.clips[1].present);
  AnimationInstance a(p.definitions,1);unsigned draws=0;auto random=[&]{++draws;return 0u;};
  a.update(0,0,random);check(a.hasActiveClipReference()&&!a.activeClip());
  a.update(.5f,0,random);check(a.phase==1.5f&&draws==1);
  a.setCurrent(0);check(!a.hasActiveClipReference()&&!a.activeClip());
 });
 test("ASM lookup is no-case while selection and copy replacement are exact",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState Ub_Base\n"
   "AnimationStateMachine.addAnimation Base.baf 1 1\nAnimationStateMachine.copyState2 Other base\n"
   "AnimationStateMachine.createState Final\nAnimationStateMachine.setActiveState ub_base\n"
   "AnimationStateMachine.setMorphFactor 7\nAnimationStateMachine.set3pAnimationSpeed uB_bAsE 2\n");
  check(p.definitions.states.size()==2&&p.definitions.find("ub_BASE")==0&&p.definitions.states[1].morph==7);
  check(p.definitions.states[0].clips[0].speed==2&&p.diagnostics.size()==1);
 });
 test("ASM include arguments are local and absent arguments are empty",[&]{
  std::map<std::string,std::string> scripts={
   {"root.con","AnimationStateMachine.init\nAnimationStateMachine.createState Ub_Base\nAnimationStateMachine.addAnimation Base.baf 1 1\ninclude copy.inc Base\ninclude copy.inc\n"},
   {"copy.inc","AnimationStateMachine.copyState2 Other v_arg1\nAnimationStateMachine.copyState2 Third v_arg1\n"}};
  auto p=loadAnimationScript([&](const auto& path)->std::optional<std::string>{return scripts.at(path);},[](const auto&){return true;},"root.con");
  check(p.definitions.states.size()==3&&p.definitions.find("Ub_Third")==2&&p.omittedCopies.size()==2);
 });
 test("ASM no-clips random lists retain source names when copied",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState ChooseBase\n"
   "AnimationStateMachine.addRandomTransition SwingBase\nAnimationStateMachine.copyState2 Other Base\n"
   "AnimationStateMachine.createState SwingBase\nAnimationStateMachine.addAnimation Swing.baf 1 0\n");
  check(p.definitions.states[1].randomStates==std::vector<int>{2});
  AnimationInstance a(p.definitions,0);a.setCurrent(1);unsigned draws=0;
  a.update(0,0,[&]{++draws;return 0u;});check(a.name()=="SwingBase"&&a.activeClip()&&draws==3);
 });
 test("ASM missing idles are removed and clearAllIdles preserves random transitions",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.addIdle Missing\nAnimationStateMachine.addIdle A\nAnimationStateMachine.addRandomTransition Missing\n"
   "AnimationStateMachine.clearAllIdles\n");
  check(p.definitions.states[0].idleStates.empty()&&p.definitions.states[0].randomStates==std::vector<int>{-1});
  AnimationInstance a(p.definitions,0);a.update(0,0,[]{return 0u;});check(a.current==0);
 });
 test("ASM missing return target does not become a self-idle transition",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState A\n"
   "AnimationStateMachine.addAnimation A.baf 1 1\nAnimationStateMachine.returnToState Missing\n"
   "AnimationStateMachine.addIdle B\nAnimationStateMachine.createState B\nAnimationStateMachine.addAnimation B.baf 1 1\n");
  AnimationInstance a(p.definitions,0);a.update(0,0,[]{return 0u;});a.idleTime=-1;
  unsigned draws=0;a.checkTransitions({},[&]{++draws;return 0u;});check(a.current==0&&draws==0);
 });
 test("ASM named speed parser retains previous argument after retail-style malformed float",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState A\nAnimationStateMachine.addAnimation A.baf 1 1\n"
   "AnimationStateMachine.set3pAnimationSpeed Missing -2\nAnimationStateMachine.set3pAnimationSpeed A --1.0\n"
   "AnimationStateMachine.set1pAnimationSpeed A 7\n");
  check(p.definitions.states[0].clips[0].speed==-2&&p.diagnostics.size()==2);
 });
 test("ASM preserves camera and other-state metadata and single-clip copy speed selection",[&]{
  auto p=load("AnimationStateMachine.init\nAnimationStateMachine.createState WeaponBase\n"
   "AnimationStateMachine.addAnimation Base.baf 4 c_AsmPlayLooping\nAnimationStateMachine.setOtherState c_AsmFaceState FaceBase\n"
   "AnimationStateMachine.setCameraShakePitch 1 .3 10\nAnimationStateMachine.copyState2 Other Base\n");
  const auto& s=p.definitions.states[1];check(s.faceState=="FaceOther"&&s.cameraShake[1].at("pitch")==std::vector<float>({.3f,10}));
  check(s.clips.size()==1&&s.clips[0].speed==0&&s.clips[0].loop);
 });
}
