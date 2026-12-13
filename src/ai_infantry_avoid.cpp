// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_avoid.hpp"
#include "ai_medium_boat.hpp"
#include "ai_waypoint_orders.hpp"
#include <cmath>
#include <climits>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original infantry avoidance requires its actual provider");return f(std::forward<A>(a)...);
}
float magnitudeSquared(V3 v){return std::fma(float(v.z),float(v.z),std::fma(float(v.x),float(v.x),float(v.y*v.y)));}
float root(float v){return float(std::sqrt(double(v)));}
struct InformationView {
    uint32_t handle,types,flags;
    std::function<std::array<float,3>()> position;
    std::function<const M4&()> transformation;
};
InformationView info(const AiAvoidInformation& o){
    demand(bool(o.information)!=bool(o.known),"Avoid object needs exactly one actual Information carrier");
    if(o.information){const auto* p=o.information;return {p->handle,p->types,p->flags,[p]{return p->position();},[p]()->const M4&{return p->transformation();}};}
    demand(o.knownHandle!=UINT32_MAX,"Avoid Known Information has no generation handle");const auto* p=o.known;
    return {o.knownHandle,p->types(),p->flags(),[p]{return p->position();},[p]()->const M4&{return p->transformation();}};
}
AiMapPoint unitDirection(AiMapPoint v){
    const float length2=std::fma(v[0],v[0],float(v[1]*v[1]));
    if(std::fabs(length2-1.f)<0x1p-23f)return v;
    if(std::fabs(length2)<0x1p-46f)return {0,0};
    const float inverse=1.f/root(length2);
    return {v[0]*inverse,v[1]*inverse};
}
uint32_t primary(const AiAvoidInformation& o,const AiAvoidUrgencyServices& s){
    if(call(o.isPrimary))return info(o).handle;
    const int side=call(s.side);const auto* p=call(o.primaryObject);
    return p?call(call(o.primaryObject)->sideInformation,side):UINT32_MAX;
}
bool heldByCurrent(const AiAvoidInformation& candidate,const AiAvoidInformation& current,const AiAvoidUrgencyServices& s){
    if(!call(candidate.spawnerHolding))return false;
    const int side=call(s.side);if(candidate.spawnerInformation)return candidate.spawnerInformation(side)==info(current).handle;
    const auto* p=call(candidate.spawner);const uint32_t h=p?call(p->sideInformation,side):UINT32_MAX;
    return h==info(current).handle;
}
V3 center(const AiAvoidInformation& o){
    demand(o.physical.has_value(),"Avoid current object lacks Physical");
    const V3 local=call(o.physical->sphereLocalOffset);const auto& m=info(o).transformation();V3 p;
    for(unsigned i=0;i<3;++i)p[i]=std::fma(float(m.columns[2][i]),float(local.z),std::fma(float(m.columns[0][i]),float(local.x),float(m.columns[1][i]*local.y)));
    const auto location=info(o).position();for(unsigned i=0;i<3;++i)p[i]+=location[i];return p;
}
void query(const AiAvoidUrgencyServices& s,int side,bool unit,V3 p,float radius,std::vector<uint32_t>& out){
    auto& grid=call(s.grid,side,unit);
    grid.withinCircle({p.x,p.z},radius,out,[&](void* value){return originalAiAvoidGridPredicate(call(s.gridInformation,value));});
}
}
bool originalAiAvoidGridPredicate(const AiAvoidInformation& o){
    if(info(o).types&0x400000u)return false;
    if(!call(o.isPrimary))return false;
    return (info(o).flags&4u)||(info(o).types&0x40u);
}
float originalAiCollisionPredicted(V3 p,V3 v,int,float ahead,float radius,V3& contact,float& time){
    const float radius2=radius*radius;
    if(magnitudeSquared(p)<radius2){time=0;return 1;}
    // This speed square deliberately uses separate products/additions, unlike
    // the fused distance and closest-point squares elsewhere in this method.
    const float speed2=float(float(v.x*v.x)+float(v.y*v.y))+float(v.z*v.z);
    if(double(speed2)<1e-6)return 0;
    const float speed=root(speed2);if(double(speed)<.2)return 0;
    const float inverse=1.f/speed;const V3 normalized=v*inverse;
    const float nearest=std::fma(float(normalized.z),-float(p.z),
        std::fma(float(normalized.x),-float(p.x),float(normalized.y*-p.y)))/speed;
    if(nearest<0)return 0;
    const V3 near={float(p.x+float(v.x*nearest)),float(p.y+float(v.y*nearest)),float(p.z+float(v.z*nearest))};
    const float near2=magnitudeSquared(near);if(near2>=radius2)return 0;
    const float entry=nearest-float(root(radius2-near2)/speed);time=entry;
    if(entry>ahead||entry<0)return 0;
    contact={float(p.x+float(v.x*entry)),float(p.y+float(v.y*entry)),float(p.z+float(v.z*entry))};
    return 1;
}
void originalAiAddSlowMovingObstacle(uint32_t target,const AiAvoidUrgencyServices& s){
    const auto* current=call(s.current);if(!current||!current->mobile)return;
    auto* object=call(current->object);if(!object)return;auto* ownRoot=&object->root();
    const auto* obstacle=call(s.resolve,target);if(!obstacle||!obstacle->physical)return;
    auto& grid=call(s.grid,call(s.side),true);
    const float radius=call(obstacle->physical->boundingBoxRadius);
    const auto first=info(*obstacle).position();const auto second=info(*obstacle).position();
    const float reach=std::fma(5.f,call(current->mobile->maximumSpeed),radius);
    std::vector<uint32_t> neighbours;
    grid.withinCircle({second[0],first[2]},reach,neighbours,[&](void* value){return originalAiAvoidGridPredicate(call(s.gridInformation,value));});
    call(s.addPotentialObstacle,target);
    for(uint32_t h:neighbours){
        const auto* o=call(s.resolve,h);if(!o||(!o->mobile&&!(info(*o).types&0x40u)))continue;
        if(heldByCurrent(*o,*current,s))continue;
        auto* candidate=call(o->object);if(!candidate||&candidate->root()==ownRoot)continue;
        const float speed=o->mobile?root(magnitudeSquared(call(o->mobile->speed))):0;
        if(speed<call(s.maximumObstacleSpeed))call(s.addPotentialObstacle,h);
    }
}
float originalAiInfantryAvoidUrgency(AiInfantryAvoidState& state,uint8_t behavior,bool reevaluate,float weight,const AiAvoidUrgencyServices& s){
    if(!reevaluate){state.changed=false;if(!state.initiated){state.initiated=false;state.urgency=0;}return state.urgency;}
    const auto* current=call(s.current);demand(current,"Avoid current Information is missing");
    const uint32_t ownPrimary=primary(*current,s);call(current->observeObjectType);
    demand(current->physical&&current->mobile,"Avoid current Physical/Mobile is missing");
    const V3 ownCenter=center(*current);const float ownRadius=call(current->physical->smallestRadius);
    const V3 velocity=call(current->mobile->speed);const float speed=root(magnitudeSquared(velocity));
    const float ahead=call(current->mobile->lookAhead);const float reach=ownRadius+float(ahead*speed);
    std::vector<uint32_t> candidates;
    query(s,call(s.side),true,ownCenter,reach,candidates);query(s,0,false,ownCenter,reach,candidates);
    const uint32_t types=info(*current).types;
    uint32_t change=call(s.changeTarget);if(const auto* o=call(s.resolve,change))if(!call(o->isPrimary)){
        const int side=call(s.side);const auto* p=call(o->primaryObject);
        change=p?call(call(o->primaryObject)->sideInformation,side):UINT32_MAX;
    }
    float total=0,maximum=0;
    V3 contact={0,0,0}; // Original one retained temporary across candidates.
    for(uint32_t h:candidates){
        const auto* o=call(s.resolve,h);if(!o)continue;
        if(heldByCurrent(*o,*current,s))continue;
        const uint32_t candidatePrimary=primary(*o,s);
        if(!o->physical||candidatePrimary==ownPrimary||change==h||((types&0x400000u)&&(info(*o).types&0x400000u)))continue;
        const V3 relativePosition=center(*o)-ownCenter;
        V3 otherSpeed={0,0,0};float otherMagnitude=0;
        if(info(*o).flags&4u){demand(o->mobile.has_value(),"Avoid admitted Mobile flag without its plugin");otherSpeed=call(o->mobile->speed);otherMagnitude=root(magnitudeSquared(otherSpeed));}
        const V3 relativeVelocity=otherSpeed-velocity;
        (void)root(magnitudeSquared(relativePosition)); // Original discarded debug distance read.
        const float radius=ownRadius+call(o->physical->smallestRadius);float time=0;
        const float predicted=originalAiCollisionPredicted(relativePosition,relativeVelocity,int((types>>4)&1)+2,ahead,radius,contact,time);
        if(!(predicted>0))continue;
        if(time==0||otherMagnitude<call(s.maximumObstacleSpeed))originalAiAddSlowMovingObstacle(h,s);
        if(!(otherMagnitude>=call(s.maximumObstacleSpeed)))continue;
        const float relativeMagnitude=root(magnitudeSquared(relativeVelocity));const float distance=root(magnitudeSquared(relativePosition));
        const float value=predicted*float(float(call(o->physical->mass)*relativeMagnitude)/distance);total+=value;
        if(value>maximum){maximum=value;state.target=h;state.initiated=true;state.contact={contact.x,contact.z};state.relativeVelocity=relativeVelocity;state.collisionTime=time;}
    }
    if(total==0){state.changed=state.initiated;state.initiated=false;state.urgency=0;return 0;}
    if(call(s.isOrderedBehavior,behavior)&&call(s.isTakingOrders))total*=call(s.orderedMemoryFactor);
    state.urgency=weight*total;state.changed=state.target==0;return state.urgency;
}
}
namespace bf {
float originalAiAvoidBoundingRadius(const GeometryBounds& bounds){
    const V3 center=(bounds.minimum+bounds.maximum)*.5f;float greatest=0;
    for(unsigned n=0;n<8;++n){const V3 corner{(n&4)?bounds.maximum.x:bounds.minimum.x,
        (n&2)?bounds.maximum.y:bounds.minimum.y,(n&1)?bounds.maximum.z:bounds.minimum.z};
        const float square=magnitudeSquared(corner-center);if(square>greatest)greatest=square;}
    return root(greatest);
}
AiAvoidBox originalAiAvoidNavigationBox(const AiPathfindingSetup& setup,int type,AiMapPoint point){
    AiAvoidBox out{point,point,point,false};
    auto integer=[](float v){demand(std::isfinite(v)&&double(v)>=INT32_MIN&&double(v)<2147483648.,"Native Avoid box guard: invalid MapPos conversion");return uint32_t(int32_t(v));};
    const uint32_t x=integer(point[0]),z=integer(point[1]);const auto bits=setup.bits();
    const uint32_t width=1u<<bits.x,depth=1u<<bits.z;
    if(x>=width||z>=depth)return out;
    demand(type>=0,"Original Avoid box requires a concrete loaded search type");const auto vehicle=setup.localVehicle(size_t(type));
    const auto& minimum=vehicle.map->level(vehicle.minimumLevel);
    // +0x70 is the original MapPos validity query, not Vec2 conversion.
    if(minimum.pixel(x,z)!=0)return out;
    int level=int(vehicle.maximumLevel);while(level>=int(vehicle.minimumLevel)&&vehicle.map->level(uint32_t(level)).pixel(x,z)!=0)--level;
    demand(level>=int(vehicle.minimumLevel),"Native Avoid box guard: admitted point lacks a local level");
    demand(level<31,"Native Avoid box guard: invalid original shift");
    const uint32_t step=1u<<level,mask=~(step-1);const auto& map=vehicle.map->level(uint32_t(level));
    struct Box {uint32_t x0,z0,x1,z1;};std::array<Box,4> choices;
    for(unsigned first=0;first<4;++first){
        auto& b=choices[first];b={x&mask,z&mask,(x&mask)+step,(z&mask)+step};unsigned blocked=0,attempts=0,direction=first;
        while(blocked!=15&&attempts<32){
            if(!(blocked&(1u<<direction))){
                bool clear=true;
                auto valid=[&](uint32_t qx,uint32_t qz){return qx<width&&qz<depth&&map.pixel(qx,qz)==0;};
                if(direction==0||direction==2){const uint32_t qz=direction==0?b.z1:b.z0-step;
                    for(uint32_t qx=b.x0;int32_t(qx)<int32_t(b.x1);qx+=step)if(!valid(qx,qz)){clear=false;break;}
                    if(clear){if(direction==0)b.z1+=step;else b.z0-=step;}
                }else{const uint32_t qx=direction==1?b.x1:b.x0-step;
                    for(uint32_t qz=b.z0;int32_t(qz)<int32_t(b.z1);qz+=step)if(!valid(qx,qz)){clear=false;break;}
                    if(clear){if(direction==1)b.x1+=step;else b.x0-=step;}
                }
                if(!clear)blocked|=1u<<direction;++attempts;
            }
            direction=(direction+1)&3u;
        }
    }
    // PPC mullw and signed comparison; strict improvement keeps first ties.
    auto area=[](const Box& b){return int32_t(uint32_t((b.x1-b.x0)*(b.z1-b.z0)));};
    unsigned selected=0;for(unsigned n=1;n<4;++n)if(area(choices[n])>area(choices[selected]))selected=n;
    const auto b=choices[selected];const uint32_t x0=b.x0-step,z0=b.z0-step,x1=b.x1+step,z1=b.z1+step;
    out.low={float(int32_t(x0)),float(int32_t(z0))};out.high={float(int32_t(x1)),float(int32_t(z1))};
    out.center={float(float(float(out.high[0]-out.low[0])*.5f)+out.low[0]),float(float(float(out.high[1]-out.low[1])*.5f)+out.low[1])};
    out.valid=true;return out;
}
AiMoveToDirectPlan::AiMoveToDirectPlan(AiMoveToDirectArguments args,AiMoveToServices services,
    std::function<bool()> reached,const std::function<float()>& random):AiPlanStatement(args.behavior),
    arguments_(std::move(args)),services_(std::move(services)),pose_(random),reachedEndOfPath_(std::move(reached)){
    demand(bool(arguments_.breakCondition),"Original Direct MoveTo requires its break condition");
}
bool AiMoveToDirectPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow.proceed=false;flow.done=true;return false;}
bool AiMoveToDirectPlan::mediumBoatEntry(AiPlanContext& context,AiPlanFlow& flow,bool groundVehicle){
    // Direct::getNewPoints returns immediately. Its second point is the
    // constructor's XZ target, and +0x50 stays true for this statement.
    return originalAiMediumBoatMovePoint(context,flow,services_,status_,false,
        [&]{return arguments_.breakCondition(context);},
        [&](bool& valid){valid=true;return std::array<float,2>{arguments_.target.x,arguments_.target.z};},
        []{return .1f;},reachedEndOfPath_,groundVehicle);
}
bool AiMoveToDirectPlan::infantryEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(arguments_.breakCondition(context)){flow.done=true;flow.proceed=true;return true;}
    flow.done=false;const auto* information=call(services_.information);
    if(!information||!call(services_.hasMobile,*information)){flow.done=true;flow.proceed=false;return true;}
    if(!call(services_.physicsEnabled,*information))call(services_.enablePhysics,*information);
    const auto current=information->position();(void)information->transformation();
    // Direct::getNewPoints is literally blr; getSecondPoint copies valid=true.
    flow.proceed=true;const float x=arguments_.target.x-current[0],z=arguments_.target.z-current[2];
    const float distance=root(std::fma(x,x,float(z*z)));
    if(distance<.1f){originalAiInfantryResetControls(context.input,true,false,false);flow.done=call(reachedEndOfPath_);return true;}
    demand(distance!=0&&std::isfinite(distance),"Native Direct MoveTo guard: invalid normalized direction");
    const float inverse=1.f/distance;const AiDirection direction{x*inverse,0,z*inverse};
    const float speed=call(services_.mobileMaximumSpeed,*information);const auto& matrix=call(services_.cameraWorld);
    (void)information->transformation();AiCameraBasis camera;
    for(unsigned n=0;n<3;++n){camera.right[n]=matrix.columns[0][n];camera.up[n]=matrix.columns[1][n];camera.forward[n]=matrix.columns[2][n];}
    const auto control=call(services_.controlTemplate,*information);const float relative=call(services_.cameraRelativeYaw,*information);
    const auto steering=originalAiInfantryControlTowardsDirection(direction,camera,relative,control,speed,context.input);
    const auto p=information->position();const double time=call(services_.time);
    const float level=call(services_.controlLevel),attackers=call(services_.attackerStrength);
    const auto pose=pose_.compute(attackers,level,time,{p[0],p[1],p[2]},services_.waterLevel,services_.terrainHeight);
    call(services_.requestSoldierPose,pose);status_=unsigned(steering.turnBeforeMoving);return true;
}
bool originalAiInfantryDirectOrFindingEntry(AiPlanStatement& s,AiPlanContext& c,AiPlanFlow& f){
    if(auto* direct=dynamic_cast<AiMoveToDirectPlan*>(&s))return direct->infantryEntry(c,f);
    return originalAiInfantryMoveToEntry(s,c,f);
}
AiPlanCondition originalAiAvoidObjectSpeedCondition(uint32_t handle,float threshold,
    std::function<const AiAvoidInformation*(uint32_t)> resolve){
    return [=](AiPlanContext&){
        const auto* o=call(resolve,handle);if(!o)return false;
        if(!(info(*o).flags&4u))return true;
        demand(o->mobile.has_value(),"ObjectSpeed Mobile flag has no actual plugin");
        return call(o->mobile->speedMagnitude)<threshold;
    };
}
std::shared_ptr<AiPlanStatement> originalAiInfantryAvoidPlan(AiInfantryAvoidState& state,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryAvoidPlanServices& s){
    if(!state.initiated){if(s.clearDebugger)s.clearDebugger();call(s.clearContext);current.reset();return {};}
    current.reset();if(s.clearDebugger)s.clearDebugger();call(s.clearContext);
    const auto* other=call(s.resolve,state.target);if(!other)return {};
    const auto* own=call(s.current);demand(own&&own->mobile&&other->mobile,"Original Avoid plan requires live own/target Mobile");
    const auto ownPosition=info(*own).position(),otherPosition=info(*other).position();
    const auto ownVelocity=call(own->mobile->speed),otherVelocity=call(other->mobile->speed);
    const auto targetDirection=unitDirection({otherVelocity.x,otherVelocity.z});
    constexpr float diagonal=.70709997415542602539f;
    const float x=diagonal*float(ownVelocity.x),z=diagonal*float(ownVelocity.z);
    const AiMapPoint a{x-z,x+z},b{x+z,std::fma(diagonal,-float(ownVelocity.x),z)},normal{ownVelocity.z,-ownVelocity.x};
    const int type=call(s.searchType,*own);const auto box=call(s.navigationBox,type,AiMapPoint{ownPosition[0],ownPosition[2]});
    AiMapPoint candidate{ownPosition[0],ownPosition[2]};
    const float dot=std::fma(normal[0],targetDirection[0],float(normal[1]*targetDirection[1]));bool behind=false;
    // Only the non-crossing branch writes retail r29/f30 before the fallback.
    std::optional<std::pair<uint32_t,float>> correction;
    const auto add=[&](AiMapPoint delta){candidate[0]+=delta[0];candidate[1]+=delta[1];};
    if(float(std::fabs(dot)-0x1.921fb6p+0f)>.34906584024429321289f)add(a);
    else{
        const AiMapPoint relative{otherPosition[0]-ownPosition[0],otherPosition[2]-ownPosition[2]};
        behind=std::fma(relative[0],a[0],float(relative[1]*a[1]))<=0&&std::fma(relative[0],b[0],float(relative[1]*b[1]))<=0;
        const auto minimum=call(s.minimumLevel,call(s.searchType,*own));
        const float lateral=std::fma(relative[0],normal[0],float(relative[1]*normal[1]));
        correction=std::make_pair(minimum,lateral);
        if(!(0.f<lateral))add(b);else add(a);
    }
    const auto mask=uint64_t(int64_t(originalAiWaypointDriveControls(call(s.controlProperty,*own))));
    const float maximum=call(own->mobile->maximumSpeed);
    const auto inBox=[&](AiMapPoint p){return box.low[0]<=p[0]&&box.low[1]<=p[1]&&p[0]<=box.high[0]&&p[1]<=box.high[1];};
    const auto positionCondition=[&](V3 target,float radius){
        return originalAiPositionCondition(target,radius,[provider=s.pose.movement.information]()->std::optional<V3>{
            const auto* value=call(provider);if(!value)return {};const auto p=value->position();return V3{p[0],p[1],p[2]};});
    };
    const auto timeCondition=[&]{return originalAiTimeCondition(float(1.1f*state.collisionTime),false,false,s.pose.movement.time);};
    const auto direct=[&](V3 target,float property,AiPlanCondition condition){
        return std::make_shared<AiMoveToDirectPlan>(AiMoveToDirectArguments{target,property,property,mask,behavior,std::move(condition)},s.pose.movement,s.reachedEndOfPath,s.sharedUniform);
    };
    std::shared_ptr<AiPlanStatement> movement;
    if(inBox(candidate)){
        const V3 destination{candidate[0],0,candidate[1]};
        auto time=timeCondition();auto position=positionCondition(destination,5);
        movement=direct(destination,behind?maximum:float(.3f*maximum),originalAiOrCondition({std::move(time),std::move(position)}));
    }else{
        // The crossing edge skips the two PPC assignments needed for this
        // displacement. Keep the out-of-box point and use the waypoint path.
        if(correction){
            // slw uses the low six bits, with bit5 selecting a zero result. Signed
            // conversion is the exact xoris/lfd subtraction before the float muls.
            const unsigned shift=correction->first&63u;const uint32_t cell=shift<32?uint32_t(1)<<shift:0;
            const float lateral=correction->second,sign=lateral>0?1.f:lateral<0?-1.f:0.f;
            const float distance=float(3.f*float(int32_t(cell)))*sign;
            candidate[0]-=float(normal[0]*distance);candidate[1]-=float(normal[1]*distance);
        }
        const auto radius=[&]{demand(own->physical.has_value(),"Avoid fallback requires current Physical");return float(2.f*call(own->physical->radius));};
        if(!inBox(candidate)){
            auto condition=timeCondition();const float proximity=radius();V3 goal;
            // An empty path leaves the retail destination unwritten. Returning
            // no maneuver lets the normal bot decision loop select again.
            if(!call(s.waypointGoal,goal))return {};
            auto position=positionCondition(goal,proximity);
            condition=originalAiOrCondition({std::move(condition),std::move(position)});
            movement=direct(goal,behind?maximum:0.f,std::move(condition));
        }else{
            const auto p=info(*own).position();
            const auto& transform=info(*own).transformation();const auto facing=transform.columns[2];
            const V3 retreat{float(p[0]-float(facing.x*2.f)),float(p[1]-float(facing.y*2.f)),float(p[2]-float(facing.z*2.f))};
            const float proximity=radius();V3 goal;
            if(!call(s.waypointGoal,goal)){
                auto condition=positionCondition(retreat,proximity);
                movement=direct(retreat,float(.5f*maximum),std::move(condition));
            }else if(!inBox({retreat.x,retreat.z})){
                auto condition=positionCondition(goal,proximity);
                movement=direct(goal,behind?maximum:0.f,std::move(condition));
            }else{
                auto speed=originalAiAvoidObjectSpeedCondition(call(s.currentHandle),.1f,s.resolve);
                auto first=direct(goal,0,originalAiNotCondition(std::move(speed)));
                auto condition=positionCondition(retreat,proximity);
                auto second=direct(retreat,float(.5f*maximum),std::move(condition));
                auto pair=std::make_shared<AiSerialPlan>(behavior);pair->append(first);pair->append(second);movement=std::move(pair);
            }
        }
    }
    auto serial=std::make_shared<AiSerialPlan>(behavior);
    auto pose=std::make_shared<AiWaypointPosePlan>(behavior,s.pose,s.sharedUniform);
    serial->append(pose);serial->append(movement);return serial;
}
std::shared_ptr<AiPlanStatement> originalAiVehicleAvoidPlan(AiInfantryAvoidState& state,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryAvoidPlanServices& s){
    if(!state.initiated){if(s.clearDebugger)s.clearDebugger();call(s.clearContext);current.reset();return {};}
    current.reset();if(s.clearDebugger)s.clearDebugger();call(s.clearContext);
    const auto* obstacle=call(s.resolve,state.target);
    if(!obstacle||!obstacle->mobile)return {};
    const auto* own=call(s.current);
    demand(own&&own->mobile,"2D avoidance lost its controlled Mobile");
    const auto self=info(*own),other=info(*obstacle);
    const float ownZ=self.position()[2],ownX=self.position()[0];
    const AiMapPoint origin{ownX,ownZ};
    const float otherZ=other.position()[2],otherX=other.position()[0];
    const float speedZ=call(own->mobile->speed).z;
    AiMapPoint speed{call(own->mobile->speed).x,speedZ};
    if(std::fma(speed[0],speed[0],float(speed[1]*speed[1]))==0.f){
        const float forwardZ=self.transformation().columns[2].z;
        speed={self.transformation().columns[2].x,forwardZ};
    }
    const float obstacleZ=call(obstacle->mobile->speed).z;
    const auto obstacleDirection=unitDirection({call(obstacle->mobile->speed).x,obstacleZ});
    const auto direction=unitDirection(speed);
    const float alignment=std::fma(direction[0],obstacleDirection[0],float(direction[1]*obstacleDirection[1]));
    constexpr float turn=0x1.0c1524p-1f; // 30 degrees, retail 0x8f051c
    float angle=-turn;
    if(alignment>-.2588f){
        const auto sign=[](float value)->float{return value>0?1.f:(value<0?-1.f:0.f);};
        const float across=std::fma(direction[1],obstacleDirection[0],float(-direction[0]*obstacleDirection[1]));
        const float along=std::fma(otherX-ownX,speed[0],float((otherZ-ownZ)*speed[1]));
        angle=-sign(across)*(alignment>=1.f?turn*sign(along):turn);
    }
    // The bounded +/-30-degree result is within the original sin/cos input clamps.
    const float cosine=float(std::cos(double(angle))),sine=float(std::sin(double(angle)));
    const AiMapPoint ray{std::fma(cosine,speed[0],-float(sine*speed[1])),
                         std::fma(sine,speed[0],float(cosine*speed[1]))};
    const auto box=call(s.navigationBox,call(s.searchType,*own),origin);
    if(!box.valid)return {};
    const auto point=originalAiBoxIntersection(box.low,box.high,origin,ray);
    if(!point)return {};

    auto timeout=originalAiTimeCondition(1.5f*state.collisionTime,false,false,s.pose.movement.time);
    auto arrival=originalAiPositionCondition(*point,1.f,[information=s.pose.movement.information]()->std::optional<V3>{
        const auto* current=call(information);if(!current)return {};
        const auto p=current->position();return V3{p[0],p[1],p[2]};
    });
    const float firstSpeed=call(own->mobile->maximumSpeed),secondSpeed=call(own->mobile->maximumSpeed);
    const auto mask=uint64_t(int64_t(originalAiWaypointDriveControls(call(s.controlProperty,*own))));
    AiMoveToDirectArguments args{{(*point)[0],0,(*point)[1]},firstSpeed,secondSpeed,mask,behavior,
        originalAiOrCondition({std::move(timeout),std::move(arrival)}),true};
    return std::make_shared<AiMoveToDirectPlan>(std::move(args),s.pose.movement,s.reachedEndOfPath,s.sharedUniform);
}
namespace {
class Avoid final:public AiDecisionBehavior {
    AiInfantryAvoidState state_;AiAvoidUrgencyServices urgencyServices_;AiInfantryAvoidPlanServices planServices_;
    bool initiated()const override{return state_.initiated;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& p)override{
        if(definition.planGenerator=="BBPAvoidCollision2d")return originalAiVehicleAvoidPlan(state_,definition.id,p.plan,planServices_);
        return originalAiInfantryAvoidPlan(state_,definition.id,p.plan,planServices_);
    }
public:
    Avoid(AiBehaviorDeclaration d,AiAvoidUrgencyServices u,AiInfantryAvoidPlanServices p):AiDecisionBehavior(std::move(d)),urgencyServices_(std::move(u)),planServices_(std::move(p)){}
    void calculate(bool full,float weight)override{urgency=originalAiInfantryAvoidUrgency(state_,definition.id,full,weight,urgencyServices_);changed=state_.changed;}
    void reset()override{resetGenerator();state_.urgency=urgency=0;activeUrgency=1e-4f;state_.changed=changed=true;}
    void resetGenerator()override{state_.initiated=false;}
    void forceInitiated()override{state_.initiated=true;}
};
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryAvoidBehavior(const AiBehaviorDeclaration& d,AiAvoidUrgencyServices u,AiInfantryAvoidPlanServices p){
    demand(d.urgencyGenerator=="BBAvoid"&&d.planGenerator=="BBPAvoidCollisionInfantery","Unrecovered infantry Avoid factory");return std::make_shared<Avoid>(d,std::move(u),std::move(p));
}
std::shared_ptr<AiDecisionBehavior> originalAiVehicleAvoidBehavior(const AiBehaviorDeclaration& d,AiAvoidUrgencyServices u,AiInfantryAvoidPlanServices p){
    demand(d.urgencyGenerator=="BBAvoid"&&d.planGenerator=="BBPAvoidCollision2d","Unsupported 2D Avoid factory");
    return std::make_shared<Avoid>(d,std::move(u),std::move(p));
}
}
