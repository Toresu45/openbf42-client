// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_fire_selection.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "ai_bot_firing_state.hpp"
#include "ai_goto_waypoint.hpp"
#include "ai_fire_away_navigation.hpp"
#include "ai_mobile_runtime.hpp"
#include "ai_cover_selection.hpp"
#include <limits>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> decltype(auto) call(const F& f,A&&... a){demand(bool(f),"Missing original infantry fire-selection provider");return f(std::forward<A>(a)...);}
float square(V3 p){return std::fma(float(p.z),float(p.z),std::fma(float(p.x),float(p.x),float(p.y*p.y)));}
float length(V3 p){return float(std::sqrt(double(square(p))));}
int truncate(float f){demand(std::isfinite(f)&&double(f)>=-2147483648.&&double(f)<2147483648.,"Native guard: invalid original Fire integer conversion");return int(f);}
void strength(int type){demand(type>=0&&type<6,"Native guard: original Fire strength index outside array");}
V3 transformed(const M4& m,V3 p){V3 out;for(unsigned i=0;i<3;++i){
    const float xy=std::fma(float(m.columns[0][i]),float(p.x),float(m.columns[1][i]*p.y));
    out[i]=float(m.columns[3][i])+std::fma(float(m.columns[2][i]),float(p.z),xy);
}return out;}
struct Target {
    const AiFireTargetInformation& source;
    explicit Target(const AiFireTargetInformation& s):source(s){demand(bool(s.real)!=bool(s.known),"Fire selection requires one real/known target generation");}
    uint32_t handle()const{return source.real?source.real->handle:source.knownHandle;}
    uint32_t flags()const{return source.real?source.real->flags:source.known->flags();}
    V3 position()const{auto p=source.real?source.real->position():source.known->position();return {p[0],p[1],p[2]};}
    const M4& transformation()const{return source.real?source.real->transformation():source.known->transformation();}
    ObjectNode* object()const{return source.real?source.real->object:&source.known->object();}
};
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
V3 normalize(V3 p){const float n=square(p);if(!(std::fabs(n-1.f)<0x1p-23f))p=std::fabs(n)<0x1p-23f?V3{0,0,0}:p*(1.f/float(std::sqrt(double(n))));return p;}
V3 direction(const M4& m,V3 p){V3 out;for(unsigned i=0;i<3;++i)out[i]=std::fma(float(m.columns[2][i]),float(p.z),std::fma(float(m.columns[0][i]),float(p.x),float(m.columns[1][i]*p.y)));return out;}
int searchType(const AiInfantryFireSelectionServices& s){
    demand(s.navigation&&(s.station||(s.mobile&&s.mobile->hasInformation(s.own->handle))),"Fire movement requires actual Mobile and navigation");
    return s.station?s.station->mobile().searchType(s.own->handle):s.mobile->searchType(s.own->handle);
}
const AiCoverSelectionInformation* cover(const AiInfantryFireSelectionServices& s,uint32_t h){
    if(h==UINT32_MAX)return nullptr;
    auto* info=call(s.coverInformation,h);return info&&info->cover?info:nullptr;
}
V3 portalCenter(const AiCoverSelectionInformation& cover,int portal){
    demand(portal>=0&&unsigned(portal)<cover.cover->shared().cachedPortalCount(),"Original Fire doorway is outside the authored Cover cache");
    return transformed(Target(cover).transformation(),cover.cover->portalCenter(unsigned(portal)));
}
// 0x6945b0: ascending multimap score, retaining the first equally scored door.
int choosePortal(V3 own,const AiWeaponTemplate& weapon,const AiCoverSelectionInformation* ownCover,
        const Target& target,const AiCoverSelectionInformation* targetCover){
    if(ownCover)return targetCover?-1:0;
    if(!targetCover)return -1;
    float best=std::numeric_limits<float>::infinity();int selected=-1;
    const float range=.5f*(weapon.maximumRange+weapon.minimumRange);
    const auto& object=*targetCover->cover;const auto& transform=Target(*targetCover).transformation();
    for(unsigned i=0;i<object.portalCount();++i){
        const V3 center=portalCenter(*targetCover,int(i)),normal=direction(transform,object.portalNormal(i));
        const float ownDistance=length(center+normal*range-own);
        const float targetDistance=length(target.position()-(center-normal*5.f));
        const float width=object.portalXZExtentR(i)+object.portalXZExtentL(i);
        const float score=width+std::fma(.3f,ownDistance,targetDistance);
        if(selected<0||score<best){best=score;selected=int(i);}
    }
    return selected;
}
// 0x6949e8: first valid point from minimum to maximum weapon range, then
// normal line trace and original uniform interpolation along that segment.
bool portalThrowPosition(V3& position,V3& facing,const AiCoverSelectionInformation& cover,int portal,
        const AiWeaponTemplate& weapon,const AiInfantryFireSelectionServices& s){
    const V3 center=portalCenter(cover,portal),normal=direction(Target(cover).transformation(),cover.cover->portalNormal(unsigned(portal)));
    const V3 near=center+normal*weapon.minimumRange,far=center+normal*weapon.maximumRange;
    const int type=searchType(s);AiMapPoint first{},last{};
    if(!originalAiCoverTraceValidPoint(*s.navigation,type,{near.x,near.z},{far.x,far.z},first))return false;
    const auto vehicle=s.navigation->localVehicle(size_t(type));
    (void)originalAiMapTrace(vehicle.map->level(vehicle.minimumLevel),first,{far.x,far.z},&last);
    const float amount=std::fma(1.f,call(s.sharedUniform),0.f),other=1.f-amount;
    position={float(first[0]*other)+float(last[0]*amount),center.y,float(first[1]*other)+float(last[1]*amount)};
    facing=normalize(center-position);return true;
}
// 0x695200: pull remembered target ten units toward the observer. The
// projection returns y=0 and deliberately ignores first-valid-point failure.
bool pointThrowPosition(V3& position,V3& aim,V3 own,V3 target,V3 remembered,
        const AiWeaponTemplate& weapon,const AiInfantryFireSelectionServices& s){
    const V3 delta=remembered-own;const float distance=length(delta);const V3 normal=delta*(1.f/distance);
    aim=remembered-normal*10.f;const float range=distance-10.f;
    if(weapon.minimumRange<=range&&range<=weapon.maximumRange)return false;
    const bool near=!(weapon.minimumRange<=range);
    const V3 start=near?own-normal*((3.f+weapon.minimumRange)-range):own+normal*((3.f+range)-weapon.minimumRange);
    const V3 end=near?own:target;AiMapPoint projected{};
    (void)originalAiCoverTraceValidPoint(*s.navigation,searchType(s),{start.x,start.z},{end.x,end.z},projected);
    position={projected[0],0,projected[1]};return true;
}
bool exitCoverPosition(V3& position,const AiCoverSelectionInformation& cover,int portal,const AiInfantryFireSelectionServices& s){
    const V3 center=portalCenter(cover,portal),normal=direction(Target(cover).transformation(),cover.cover->portalNormal(unsigned(portal)));
    const V3 end=center-normal*100.f;AiMapPoint projected{};
    (void)originalAiCoverTraceValidPoint(*s.navigation,searchType(s),{center.x,center.z},{end.x,end.z},projected);
    position={projected[0],0,projected[1]};return true;
}
void choosePose(AiInfantryFiringState& state,const AiInfantryFireSelectionServices& s,const Target& target,V3 point,bool coarse){
    // 0x694378: pose3,2,1 order is the original table at0x9439e0.
    if(!(s.own->types&0x400000u)){state.poseEnabled=false;return;}
    demand(s.ownPoseCameras,"Fire pose needs actual Soldier template camera positions");
    const auto& transform=s.own->transformation();
    for(int pose:{3,2,1}){
        const V3 eye=transformed(transform,s.ownPoseCameras->positions[size_t(pose-1)]);
        if(coarse||!call(s.environment.collideLine,eye,point,std::array<ObjectNode*,3>{s.own->object,target.object(),nullptr},false,.75f,true)){
            state.poseEnabled=true;state.pose=pose;return;
        }
    }
    state.poseEnabled=false; // retain pose+10 when every ray is blocked
}
}
uint32_t originalAiSelectOccupiedFireTarget(const AiFireTargetInformation& initial,const AiUnitProperty* unit,int side,
        const std::function<bool(uint32_t)>& registered,const std::function<bool(uint32_t)>& spotted){
    if(unit&&unit->hasExposedSoldier&&call(registered,call(initial.occupiedObject,side))&&call(spotted,call(initial.occupiedObject,side)))
        return call(initial.occupiedObject,side);
    return Target(initial).handle();
}
int originalAiChooseFireWeapon(const std::vector<AiFireSelectionWeapon>& weapons,int preferred,float distance,int type,bool directOnly,bool healing){
    strength(type);int selected=-1,best=0;bool inRange=false;
    for(size_t i=0;i<weapons.size();++i){const auto& w=weapons[i];if(!w.definition)continue;const auto& d=*w.definition;
        if(d.healing!=healing||(directOnly&&d.indirect)||call(w.ammunition)==0)continue;
        const int value=d.battleStrength[size_t(type)];if(value<=0)continue;
        if(distance<d.maximumRange&&d.minimumRange<distance){if(inRange&&value<best)continue;inRange=true;}
        else if(inRange||value<=best)continue;
        selected=int(i);best=value;if(selected==preferred)best=truncate(float(value)*3.f);
    }
    return selected;
}
std::vector<AiFireSelectionWeapon> originalAiFireSelectionWeapons(AiServerVehiclePositions& station,uint32_t own){
    std::vector<AiFireSelectionWeapon> weapons;
    for(int slot=0;slot<8;++slot){
        auto w=station.fireWeapon(own,slot);
        weapons.push_back(w?AiFireSelectionWeapon{&w->definition(),[w]{return w->ammunition();}}:AiFireSelectionWeapon{});
    }
    return weapons;
}
std::vector<AiFireSelectionWeapon> originalAiFireSelectionWeapons(AiSoldierArmament& armament,uint32_t own){
    std::vector<AiFireSelectionWeapon> weapons;
    for(size_t i=0;i<armament.weapons(own).size();++i){
        auto w=armament.weapon(own,int(i));
        weapons.push_back(w?AiFireSelectionWeapon{&w->definition(),[w]{return w->ammunition();}}:AiFireSelectionWeapon{});
    }
    return weapons;
}
int originalAiChooseThrownWeapon(const std::vector<AiFireSelectionWeapon>& weapons,float distance,int type){
    strength(type);for(size_t i=0;i<weapons.size();++i){const auto& w=weapons[i];if(!w.definition)continue;const auto& d=*w.definition;
        // Original tests NO upper range, and minimum equality is accepted.
        if(d.isThrown&&call(w.ammunition)!=0&&d.battleStrength[size_t(type)]>0&&!(d.minimumRange>distance))return int(i);
    }return -1;
}
bool originalAiInfantryFireStateChanged(const AiInfantryFiringState& a,const AiInfantryFiringState& b,std::optional<int> current,int behavior,std::optional<float> minimum){
    if(!current||*current!=behavior||a.target!=b.target||a.weapon!=b.weapon||(a.count==0&&b.count!=0)||a.flags14[2]!=b.flags14[2])return true;
    if(!a.aimAtPoint&&b.aimAtPoint)return true;
    if(a.aimAtPoint&&b.aimAtPoint&&square(a.aimPoint-b.aimPoint)>.25f)return true;
    if(!a.flags14[3]&&b.flags14[3])return true;
    if(a.flags14[3]&&b.flags14[3]&&square(a.movementPoint-b.movementPoint)>.25f)return true;
    if(a.flags14[1]!=b.flags14[1])return true;
    return minimum&&square(a.movementPoint-b.movementPoint)<std::fma(1.55f,*minimum,1.f);
}
AiFireSelectionAction originalAiSelectInfantryPrimaryFireState(AiInfantryFireGeneratorState& generator,AiInfantryFireSelectionHistory& history,int behavior,const AiInfantryFireSelectionServices& s){
    demand(generator.initiated&&generator.history04&&generator.history14&&generator.history18&&generator.history1c,"Fire selection requires actual initialized generator");
    demand(s.own&&s.own->object&&s.target&&s.spotted&&(s.station||(s.armament&&s.control&&s.physical)),"Fire selection lacks admitted actual components");
    if(!s.station)demand(s.own->object->templateClass==0x9493&&(s.own->flags&4u)&&s.armament->hasInformation(*s.own)&&s.control->hasInformation(s.own->handle),"Fire selection requires actual ordinary Soldier generation");
    const Target target(*s.target);
    const uint32_t requested=s.replacedTarget?Target(*s.replacedTarget).handle():target.handle();
    demand(requested==generator.requestedTarget&&s.spotted->information==target.handle()&&(target.flags()&1u),"Fire selection target/Physical/Spotted admission mismatch");
    const V3 camera=call(s.cameraPosition);const auto position=s.own->position();const V3 own{position[0],position[1],position[2]};
    const auto& controls=s.station?s.station->control(*s.own->object).property(s.own->handle):s.control->property(s.own->handle);
    // 0x695838..0x69586c leaves the independent-control flag clear without Mobile.
    const bool mobile=(s.own->flags&4u)!=0;
    const bool independent=mobile&&(uint32_t(originalAiFireAimControls(controls))&uint32_t(originalAiWaypointDriveControls(controls)))==0;
    const uint32_t ownSector=mobile?call(s.sector,s.own->handle):UINT32_MAX;
    const auto* ownCover=cover(s,ownSector);
    const auto lod=call(s.targetLod);const bool coarse=lod&&*lod>0;const V3 targetPosition=target.position();
    const uint32_t targetSector=(target.flags()&4u)?call(s.sector,target.handle()):UINT32_MAX;
    const auto* targetCover=cover(s,targetSector);
    originalAiInitializeFireObservation(*s.spotted);
    const float distance=length(own-targetPosition);
    const auto weapons=s.station?originalAiFireSelectionWeapons(*s.station,s.own->handle):originalAiFireSelectionWeapons(*s.armament,s.own->handle);
    const int primary=originalAiChooseFireWeapon(weapons,generator.requestedWeapon,distance,call(s.target->strengthType),true,false);
    const int thrown=originalAiChooseThrownWeapon(weapons,distance,call(s.target->strengthType));
    auto get=[&](int slot)->std::shared_ptr<AiFireWeapon>{
        if(slot<0)return {};
        return s.station?s.station->fireWeapon(s.own->handle,slot):s.armament->weapon(s.own->handle,slot);
    };
    auto shotCount=[&](const AiFireWeapon& w){return s.station?call(s.mountedShotsFired,w.firearm().definition()):
        call(s.shotsFired,static_cast<const AiHandWeapon&>(w));};
    auto weapon=get(primary),throwWeapon=get(thrown),previous=get(generator.firing.weapon);
    if(primary==-1&&thrown==-1){s.spotted->field30=-100;return AiFireSelectionAction::KeepCurrent;}
    const V3 point=transformed(target.transformation(),s.spotted->localPoint);
    bool visible=!s.spotted->lost;
    if(visible&&!coarse)visible=!call(s.environment.collideLine,camera,point,
        std::array<ObjectNode*,3>{s.own->object,target.object(),s.replacedTarget?Target(*s.replacedTarget).object():nullptr},false,.75f,true);
    if(s.spotted->lost)(void)call(s.time); // retained original unused timer read
    const double now=call(s.time);
    if(generator.firing.target!=target.handle()||(demand(bool(history.lastTime),"Fire history timestamp has not been produced"),float(now-double(*history.lastTime))>5.f)){
        generator.history04=0;history.completedModes.clear();history.coverTarget=UINT32_MAX;history.coverPoint=-1;generator.history18=0;generator.history1c=0;
    }
    auto& mode=*generator.history04;auto& phase=*generator.history14;bool rebuild=false,retain=true;
    const auto& old=generator.firing;
    float movementDistance=0;
    if(old.flags14[3]){const V3 d=own-old.movementPoint;movementDistance=float(std::sqrt(double(std::fma(float(d.x),float(d.x),float(d.z*d.z)))));}
    auto completed=[&]{
        bool done;
        if(old.count==-1)done=call(s.target->health)<=0.f||previous->ammunition()==0;
        else {demand(bool(history.shotsAtStart),"Fire shot-count baseline was not produced");done=int(shotCount(*previous))-*history.shotsAtStart>=old.count||previous->ammunition()==0;}
        if(done)history.completedModes.push_front(int(mode));return done;
    };
    demand(mode<=7,"Fire selection reached unknown history mode");
    if(mode>=2&&mode<=4){
        if(!throwWeapon){rebuild=false;retain=false;}
        else if(phase==0){rebuild=false;retain=true;}
        else if(phase==1&&mobile){
            if(mode==4)rebuild=movementDistance<old.value34;
            else if(!previous)rebuild=true;
            else if(mode==2){
                const bool inRange=previous->definition().minimumRange<distance&&distance<previous->definition().maximumRange;
                if(old.flags14[0])rebuild=inRange;
                else if(old.flags14[3]){
                    if(length(history.targetPosition-targetPosition)<=10.f)rebuild=movementDistance<old.value34||inRange;
                    else {rebuild=true;retain=false;}
                }
            }else{
                const auto* stored=cover(s,history.coverTarget);demand(stored,"Original thrown-cover history lost its Cover generation");
                const V3 center=portalCenter(*stored,history.coverPoint),facing=normalize(own-center);
                rebuild=movementDistance<old.value34||(double(dot(facing,history.coverDirection))>.94&&previous->definition().minimumRange<distance&&distance<length(old.movementPoint-center));
            }
        }else if(phase==3){
            if(!previous)rebuild=true;
            else if(mode==2&&!mobile&&!(previous->definition().minimumRange<distance&&distance<previous->definition().maximumRange))rebuild=true;
            else rebuild=completed();
            retain=!rebuild;
        }
    }else if(mode>=5){
        if(phase==0&&!mobile){rebuild=false;retain=true;}
        else if(phase==1){rebuild=movementDistance<(mode==5&&!visible?2.f*old.value34:old.value34);
            if(rebuild)history.completedModes.push_front(int(mode));retain=!rebuild;}
    }else if(mode==0){rebuild=true;retain=false;}
    else if(phase==0){rebuild=false;retain=true;}
    else if(phase==1){
        if(!previous)rebuild=true;
        else if(generator.firing.flags14[0])rebuild=previous->definition().minimumRange<distance&&distance<previous->definition().maximumRange;
        else demand(!generator.firing.flags14[3],"Fire selection reached unadmitted movement completion");
    }else if(phase==2){
        if(!previous)rebuild=true;
        else if(generator.firing.flags14[0])rebuild=1.f+previous->definition().minimumRange<distance;
        else {rebuild=true;retain=false;}
    }else if(phase==3){
        if(!previous)rebuild=true;
        else if(!(distance<previous->definition().maximumRange))rebuild=true;
        else {
            // 0x6955c0 is literally return false. No fabricated failure
            // feedback provider or randomly timed failed-fire status.
            if(!visible){
                const float timeout=std::fma(15.f,call(s.sharedUniform),5.f);
                const double checkedAt=call(s.time);
                // A blocked fire ray can precede the first vision loss. Retail
                // reads an unwritten +18 then. Start its timeout at that ray.
                if(!s.spotted->lostTime){
                    demand(!s.spotted->lost,"Lost vision record lacks its original timestamp");
                    s.spotted->lostTime=float(checkedAt);
                }
                rebuild=float(checkedAt-double(*s.spotted->lostTime))>timeout;
            }
            if(!rebuild){
                if(generator.firing.count==-1)rebuild=call(s.target->health)<=0.f||previous->ammunition()==0;
                else {demand(bool(history.shotsAtStart),"Fire shot-count baseline was not produced");
                    const int shots=int(shotCount(*previous));
                    rebuild=shots-*history.shotsAtStart>=generator.firing.count||previous->ammunition()==0;
                }
                if(rebuild)history.completedModes.push_front(int(mode));
            }
        }
        retain=!rebuild;
    }else demand(false,"Fire selection reached unknown primary fire phase");
    if(!retain){mode=0;phase=0;}
    while(history.completedModes.size()>8)history.completedModes.pop_back();
    std::array<unsigned,8> counts{};for(int value:history.completedModes){demand(value>=0&&value<8,"Native guard: invalid Fire history decision");++counts[size_t(value)];}
    const bool alternateReady=*generator.history1c<=float(call(s.time)-double(*generator.history18));
    const bool currentThrow=mode>=2&&mode<=4,currentMovement=mode>=5&&mode<=7&&mobile,emptyMode=mode==0;
    const unsigned thrownCount=counts[2]+counts[3]+counts[4];
    const bool recentThrow=!history.completedModes.empty()&&history.completedModes.front()>=2&&history.completedModes.front()<=4;
    const bool allowThrownHistory=thrownCount<2&&(thrownCount<1||!recentThrow);
    const bool allowThrow=throwWeapon&&alternateReady&&(currentMovement||emptyMode)&&(allowThrownHistory||!weapon);
    int chosen=0;bool accepted=false;
    auto candidate=[&](int id,float probability){if(!chosen)chosen=id;const float draw=std::fma(1.f,call(s.sharedUniform),0.f);if(draw<probability){chosen=id;accepted=true;}};
    if(weapon&&mode!=1){
        float probability=counts[1]?1.f/(.1f*float(counts[1])):1.f;
        if(currentMovement)probability/=5.f;
        if(currentThrow&&phase==3)probability=0;
        candidate(1,probability);
    }
    const std::array<ObjectNode*,3> excluded{s.own->object,target.object(),s.replacedTarget?Target(*s.replacedTarget).object():nullptr};
    auto indirect=[&](V3 destination){return coarse||call(s.indirectLine,*throwWeapon,call(s.weaponPosition,*throwWeapon),destination,excluded);};
    if(!accepted&&allowThrow)candidate(2,indirect(point)?.5f:.5f/10.f);
    if(!accepted&&allowThrow&&targetCover){const float n=float(targetCover->cover->portalCount());candidate(3,1.f-1.f/std::fma(float(2.f*n),n,1.f));}
    if(!accepted&&allowThrow){
        const V3 delta=own-s.spotted->worldPoint;const V3 normal=delta*(1.f/length(delta));
        // 0x6977d4 supplies 5, while the later point helper uses 10.
        if(indirect(s.spotted->worldPoint-normal*5.f))candidate(4,.5f);
    }
    if(!accepted&&mobile&&ownCover&&emptyMode){
        const float value=ownCover->cover->shared().coverValue();float probability=1.f-1.f/std::fma(value,value,1.f);
        // Retail tests count6 but divides by count7, including IEEE infinity.
        if(counts[6])probability/=float(counts[7]);candidate(7,probability);
    }
    if(!accepted&&mobile&&targetCover&&emptyMode)candidate(6,counts[6]?.4f/float(counts[6]):.4f);
    if(!accepted&&mobile&&!visible&&emptyMode&&length(own-s.spotted->worldPoint)>1.f)candidate(5,counts[5]?.3f/float(counts[5]):.3f);
    if(accepted||mode==0){mode=chosen;phase=0;rebuild=true;}
    history.lastTime=float(call(s.time));
    auto next=generator.firing;next.target=target.handle();next.movementPoint=own;
    if(mode==1){
    if(phase==0&&mobile){next.count=0;next.weapon=primary;next.aimAtPoint=false;next.flags24[1]=true;next.flags14[1]=false;next.flags14[0]=true;next.flags14[3]=false;next.flags24[0]=true;next.flags14[2]=independent;phase=1;history.targetPosition=targetPosition;rebuild=true;}
    if(phase<2&&rebuild){
        next.weapon=primary;const auto& d=weapon->definition();
        if(d.burst){float count=float(d.ammunition);if(count<1||count>=10)count=10;next.count=truncate(std::fma(count-1.f,call(s.sharedUniform),1.f));}
        else next.count=truncate(std::fma(3.f,call(s.sharedUniform),2.f));
        next.flags14={mobile,false,independent,false};next.aimAtPoint=false;next.flags24[1]=true;
        choosePose(next,s,target,point,coarse);phase=3;history.targetPosition=targetPosition;history.shotsAtStart=int(shotCount(*weapon));history.burstTime=float(call(s.time));rebuild=false;
    }
    if(phase!=2){
        if(rebuild)phase=0;else next.flags14[1]=false;
    }
    const float minimum=weapon->definition().minimumRange,retreatRange=1.f+minimum;
    if((s.own->flags&4u)&&square(own-targetPosition)<retreatRange*retreatRange){
        const float range=std::fma(2.f,minimum,5.f);
        if(phase==2&&square(generator.firing.aimPoint-targetPosition)>.75f*range){
            next.movementPoint=generator.firing.movementPoint;
        }else{
            demand(s.navigation&&(s.station||(s.mobile&&s.mobile->hasInformation(s.own->handle))),"Minimum-range retreat requires the soldier's Mobile and navigation map");
            next.movementPoint=originalAiInfantryAwayPosition(*s.navigation,s.station?s.station->mobile().property(s.own->handle).vehicleNumber:s.mobile->searchType(s.own->handle),own,targetPosition,range);
            next.flags14[1]=true;
            phase=2;
        }
        // The PPC writes the away point to FiringState+18. Its fixed aim
        // variable at +28 is a separate retained vector, even on first entry.
        history.retreatPosition=next.movementPoint;
        next.aimAtPoint=true;
        rebuild=false;
    }else if(phase==2){
        phase=0;
        next.flags14[1]=false;
        rebuild=true;
    }
    }else if(mode>=2&&mode<=4){
        demand(bool(throwWeapon),"Original selected thrown mode has no weapon");
        if(phase!=2&&phase<=3){
            bool fireNow=rebuild;
            if(phase==0){
                fireNow=true;
                if(mode==3){history.coverTarget=targetSector;history.coverPoint=choosePortal(own,throwWeapon->definition(),nullptr,target,targetCover);}
                if(mobile){
                    next.count=0;next.weapon=thrown;next.aimAtPoint=false;next.flags24[1]=false;
                    if(mode==2){next.flags24[0]=true;next.flags14[2]=independent;}
                    else{
                        next.flags14[0]=false;next.flags14[2]=false;next.flags24[0]=false;
                        if(mode==3){
                            demand(targetCover,"Original doorway throw requires target Cover");next.flags14[3]=true;
                            if(!portalThrowPosition(next.movementPoint,history.coverDirection,*targetCover,history.coverPoint,throwWeapon->definition(),s)){
                                phase=0;return AiFireSelectionAction::ClearCurrent;
                            }
                        }else next.flags14[3]=pointThrowPosition(next.movementPoint,next.aimPoint,own,targetPosition,s.spotted->worldPoint,throwWeapon->definition(),s);
                        fireNow=!next.flags14[3];
                    }
                    phase=1;history.targetPosition=targetPosition;
                }
            }
            if(phase<2){
                rebuild=false;
                if(fireNow){
                    next.count=1;next.weapon=thrown;next.flags24[1]=false;
                    if(mode==2){next.flags14[3]=false;next.aimAtPoint=false;next.flags14[0]=mobile;next.flags14[2]=independent;}
                    else{next.aimAtPoint=true;next.flags14[0]=false;next.flags14[2]=false;
                        if(mode==3){const auto* stored=cover(s,history.coverTarget);demand(stored,"Original throw doorway lost Cover");next.flags14[3]=true;next.aimPoint=portalCenter(*stored,history.coverPoint);}}
                    phase=3;history.targetPosition=targetPosition;history.shotsAtStart=int(shotCount(*throwWeapon));
                    generator.history18=float(call(s.time));generator.history1c=std::fma(5.f,call(s.sharedUniform),5.f);history.burstTime=float(call(s.time));
                }
            }
            if(rebuild)phase=0;
        }
    }else if(mode>=5&&mode<=7){
        if(phase==0){
            rebuild=true;
            if(mode==6){history.coverTarget=targetSector;history.coverPoint=choosePortal(own,(weapon?weapon:throwWeapon)->definition(),nullptr,target,targetCover);}
            if(mode==7){history.coverTarget=targetSector;history.coverPoint=choosePortal(own,(weapon?weapon:throwWeapon)->definition(),ownCover,target,nullptr);}
            if(mobile){
                next.weapon=mode==5?(primary!=-1?primary:thrown):(thrown!=-1?thrown:primary);
                next.count=0;next.aimAtPoint=false;next.flags24[0]=false;
                if(mode==5){next.flags14[3]=false;next.flags14[0]=true;next.flags14[2]=independent;next.flags24[1]=true;rebuild=false;}
                else{
                    next.flags14[0]=false;next.flags14[2]=false;next.flags24[1]=false;
                    if(mode==6){demand(targetCover,"Original cover approach requires target Cover");next.flags14[3]=true;
                        if(!portalThrowPosition(next.movementPoint,history.coverDirection,*targetCover,history.coverPoint,(weapon?weapon:throwWeapon)->definition(),s)){phase=0;return AiFireSelectionAction::ClearCurrent;}}
                    else {demand(ownCover,"Original cover exit requires own Cover");next.flags14[3]=exitCoverPosition(next.movementPoint,*ownCover,history.coverPoint,s);}
                    rebuild=!next.flags14[3];
                }
                phase=1;history.targetPosition=targetPosition;
            }
        }
        if(rebuild)phase=0;
    }else{next.flags14[3]=false;next.flags24[1]=false;next.weapon=-1;}
    if(rebuild)return AiFireSelectionAction::ClearCurrent;
    if(!originalAiInfantryFireStateChanged(generator.firing,next,call(s.currentPlanBehavior),behavior,weapon?std::optional<float>{weapon->definition().minimumRange}:std::nullopt))return AiFireSelectionAction::KeepCurrent;
    if(next.flags14[3]){
        const int type=searchType(s);
        if(!s.navigation->isValidPosition(type,{next.movementPoint.x,next.movementPoint.z})){
            AiMapPoint projected{};(void)originalAiCoverTraceValidPoint(*s.navigation,type,{next.movementPoint.x,next.movementPoint.z},{own.x,own.z},projected);
            next.movementPoint.x=projected[0];next.movementPoint.z=projected[1];
        }
    }
    const float radius=s.station?s.station->physical(*s.own->object).radius(s.own->handle):s.physical->radius(s.own->handle);next.value34=radius+call(s.botRadius);
    generator.firing=next;return AiFireSelectionAction::BuildInternal;
}
}
