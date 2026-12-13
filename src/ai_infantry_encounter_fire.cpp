// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_encounter_internal.hpp"
#include "ai_bot_sense.hpp"
#include "ai_infantry_decision.hpp"
#include "ai_infantry_practice_rows.hpp"
#include "ai_infantry_take_cover_behavior.hpp"
#include "ai_bot_pathfinding.hpp"
#include "ai_bot_refresh.hpp"
#include "ai_infantry_target_context.hpp"
namespace bf {
struct AiEncounterFire::Impl {
    AiEncounterWorld& world;
    SoldierPlayerOwner& owner;
    SoldierPlayerOwner* enemy=nullptr;
    const bool discoverTargets;
    size_t actorIndex;
    unsigned botIndex=0;
    AiEncounterFire& controller;
    AiIncomingFireMemory incomingFire;
    std::unique_ptr<AiBotMorale> morale;
    std::unique_ptr<AiBotOrderState> orderState;
    std::unique_ptr<AiBotDecisions> decisions;
    std::unique_ptr<AiInfantryPracticeRows> practiceRows;
    AiBotWaypoints currentWaypoints;
    float inverseAttention=0;
    bool updateEquipment=false;
    std::unique_ptr<AiInfantryTargetContext> candidates;
    AiFireTargetServices fireServices;
    std::shared_ptr<AiDecisionBehavior> fireRow;
    const int moveBehavior,fireBehavior;
    ObjectNode& root;
    ObjectNode& otherRoot()const{return enemy->soldier()->state().object;}
    const uint32_t handle;
    uint32_t seenHandle=UINT32_MAX;
    AiSoldierControl& control;
    AiSoldierPhysical& physical;
    AiSoldierArmament& armament;
    AiSoldierMobile& mobile;
    const AiKnownInformation& known()const{return *target.known;}
    AiKnownSoldierPhysical& knownPhysical(){return world.knowledge.physical(seenHandle);}
    AiKnownSoldierMobile& knownMobile(){return world.knowledge.mobile(seenHandle);}
    std::unique_ptr<AiMoveToWaypoints> orders;
    AiWaypointServices areas;
    AiGotoWaypointState gotoState;
    AiGotoWaypointPlanServices gotoPlan;
    enum class Activity { None,Fire,Move };
    Activity activity=Activity::None;
    AiBotVisionMemory vision;
    AiPlayerInput input;
    AiBotPlanState botState;
    AiBotFireCorrection correction{botState.projectileMemory};
    AiBotFiringState firingState;
    AiBotTrackedProjectile tracked;
    AiInfantryFireGeneratorState generator;
    AiInfantryFireSelectionHistory history;
    AiInfantryFireSelectionServices selection;
    AiFireTargetInformation target,ownTarget;
    AiBotRequestedPose requestedPose;
    AiVisionInformation observed,ownSight;
    AiVisionEventServices event;
    AiVisionRevisitServices propagation;
    AiInfantryFireWrapperServices wrapper;
    AiInfantryFireInternalServices internal;
    AiMoveToObjectServices movement;
    AiPathPhysicalProviders pathPhysical;
    M4 movementCamera;
    AiPlanInterpreter& interpreter;
    AiPlanFlow flow;
    std::shared_ptr<AiPlanStatement>& plan=botState.plan;
    AiAimServices aim;
    bool wasDead=false;
    AiPathProgress progress;
    AiPathPlanner planner;
    AiPotentialObstacles obstacles;
    AiPathSmoothingState smoothing;
    std::unique_ptr<AiPathInitialization> pathInit;
    std::unique_ptr<AiPathSmoothing> smooth;
    VehicleWeaponState::FireCallback duelFire;
    const int slot;
    std::optional<int> opponentLod(){
        auto* entry=world.map.find(world.primary.identity(otherRoot()),world.manager);
        if(!enemy->bot){demand(!entry,"Human encounter opponent was registered as a bot");return {};}
        demand(entry&&entry->lod,"Encounter opponent lost its BotManager registration");
        return entry->lod();
    }
    int pose(){return int(originalAiObjectSoldierPose(true,int(owner.soldier()->pose())));}
    Impl(AiEncounterWorld& w,size_t index,AiEncounterFire& actorControl,bool discovery)
        :world(w),owner(w.actor(index)),discoverTargets(discovery),actorIndex(index),controller(actorControl),
        moveBehavior(w.behaviors.behavior("MoveTo")),fireBehavior(w.behaviors.behavior("Fire")),root(owner.soldier()->state().object),
        handle(w.live.information(root)->handle),
        control(w.primary.control(root)),physical(w.primary.physical(root)),armament(w.primary.armament(root)),mobile(w.primary.mobile(root)),
        interpreter(*w.settings.interpreter(w.settings.vehicle("Infantery"))),progress(w.pool),
        planner(progress,w.paths,w.pool,{[this]{return size_t(mobile.searchType(handle));},[this]{return discoverTargets?world.budgetTime():0.;},w.uniform,[this]{obstacles.update();},w.navTerrain}),
        obstacles(progress,planner,{}),slot(armament.activeWeapon(handle)){
        auto& shotCount=controller.shots;
        const auto& infantry=w.behaviors.vehicle(w.settings.vehicle("Infantery"));
        demand(infantry.at(moveBehavior).planGenerator=="BBPGotoWaypointInfantery"&&
            infantry.at(fireBehavior).planGenerator=="BBPFireInfantery","Encounter requires the original soldier movement and fire generators");
        demand(slot>=0&&armament.weapon(handle,slot),"Encounter rifle has no real IWeapon");
        input.enabled=(uint64_t(1)<<55)-1;obstacles.equipment=handle;
        if(!discoverTargets){
            auto& other=w.actor(1-index);auto& object=other.soldier()->state().object;
            bindEnemy(other,w.knowledge.world().getInformation(object,owner.player.team));
        }
        target.mobile=AiFireTargetMobile{[this]{return knownMobile().speed();},[this]{return knownMobile().positionEstimate();},
            [this]{return knownMobile().speedMagnitude();},[this]{return knownMobile().maximumSpeed();}};
        target.health=[this]{return knownPhysical().health();};target.strengthType=[this]{return knownPhysical().strengthType();};
        target.unit=[this]()->const AiInformationUnitState&{return world.knowledge.unit(seenHandle).state();};
        observed={seenHandle,[this](double t){world.knowledge.world().setTime(seenHandle,t);},[this]{return otherRoot().worldTransform();}};
        ownSight.handle=handle;
        event.aiTime=w.clock;event.botSide=[this]{return owner.player.team;};
        event.firstChild=event.nextChild=[](uint32_t&,int)->const AiVisionInformation*{return nullptr;};
        propagation.aiTime=w.clock;propagation.observerIdentity=this;propagation.botSide=event.botSide;
        propagation.isPrimary=[](const AiVisionInformation&){return true;};
        propagation.botForInformation=[this](const AiVisionInformation& i)->std::optional<AiVisionRevisitBot>{
            demand(i.handle==handle,"Encounter sight recipient mismatch");
            return AiVisionRevisitBot{this,[this](const auto& info,V3 p,uint32_t bone){vision.spotted(info,p,bone,event);}};
        };
        propagation.firstChild=propagation.nextChild=[](const AiVisionInformation&,uint32_t&,int)->const AiVisionInformation*{return nullptr;};
        aim.information=&w.live;aim.armament=&armament;aim.control=&control;aim.mobile=&mobile;
        aim.currentHandle=[this]{return handle;};aim.resolve=[this](uint32_t h){return h==seenHandle?&target:nullptr;};
        aim.primaryObject=[this](uint32_t h){return h==handle||h==seenHandle;};aim.spotted=[this](uint32_t h){return vision.find(h);};
        aim.time=w.clock;aim.gravity=[]{return -14.73f;};
        aim.correctAim=[this]{return originalAiCorrectAim(correction,firingState.lastFireTime,world.clock);};
        aim.recordAim=[this](V3 d,std::optional<V3> p){originalAiRecordAim(correction,d,p);};
        aim.setHadPrecisionTime=[this](float t){firingState.hadPrecisionTime=t;};
        auto& f=internal.final;f.control=&control;f.ownTemplate=w.templates.definition("Soldier");f.sharedUniform=w.uniform;
        f.fire.information=&w.live;f.fire.armament=&armament;f.fire.currentHandle=aim.currentHandle;
        f.fire.targetTypes=[this]()->std::optional<uint32_t>{return known().types();};f.fire.botSkill=[this]{return discoverTargets?world.practiceSettings.botSkill:.5f;};
        f.fire.firingTargetTime=[this]{return firingState.targetTime.value();};
        f.fire.weaponInput=[this]{return HandWeaponDeviationInput{input.get(3),input.get(0),input.get(4),input.get(5),owner.soldier()->pose(),false};};
        f.objects=[this](uint32_t h)->std::optional<AiConditionObject>{
            if(h==handle)return AiConditionObject{[this]{return root.worldPosition();},[this]{return mobile.positionEstimate(handle);},[this]{return physical.health(handle);}};
            if(h!=seenHandle)return {};
            return AiConditionObject{[this]{auto p=known().position();return V3{p[0],p[1],p[2]};},[this]{return knownMobile().positionEstimate();},target.health};
        };
        f.targetTypes=[this](uint32_t){return known().types();};f.targetBounds=[this](uint32_t){auto b=knownPhysical().localBounds();return std::make_pair(b.minimum,b.maximum);};
        f.createAim=[this](uint32_t h,uint64_t mask,int behavior,std::optional<V3> point){return originalAiFirePlanAim(aim,h,mask,behavior,point);};
        f.createLook=[this](uint32_t h,uint64_t mask,int behavior){return std::make_shared<AiLookAtObjectPlan>(aim,h,0,[](AiPlanContext&){return false;},mask,behavior);};
        f.notifyTarget=[this](uint32_t h,int n){vision.notifyTarget(h,n);};
        wrapper.information=&w.live;wrapper.known=&w.knowledge.world();wrapper.botMap=&w.map;wrapper.manager=&w.manager;
        wrapper.objectAi=[this](ObjectNode& o)->std::optional<const void*>{return world.primary.identity(o);};
        wrapper.currentEquipment=aim.currentHandle;wrapper.armament=[this](const auto&)->AiSoldierArmament&{return armament;};
        selection.navigation=&w.paths;selection.mobile=&mobile;
        selection.own=w.live.lookup(handle);selection.target=&target;selection.armament=&armament;selection.control=&control;
        selection.physical=&physical;selection.ownPoseCameras=&w.cameras;
        selection.targetLod=[this]{return opponentLod();};selection.cameraPosition=[this]{return control.cameraTransformation(handle).columns[3].xyz;};
        selection.shotsFired=[this,&shotCount](const AiHandWeapon& weapon){
            if(!discoverTargets)return shotCount;
            return owner.shotsFired(weapon.item().firearms().definition());
        };selection.time=w.clock;selection.sharedUniform=w.uniform;
        selection.botRadius=[]{return .125f;};selection.currentPlanBehavior=[this]()->std::optional<int>{if(plan)return plan->behaviorId;return {};};
        selection.environment.sharedUniform=w.uniform;selection.environment.collideLine=[this](V3 a,V3 b,const auto& ex,bool coarse,float scale,bool cover){return world.sight.blocked(a,b,ex,coarse,scale,cover);};
        selection.weaponPosition=[this](const AiFireWeapon& weapon){
            for(size_t slot=0;slot<armament.weapons(handle).size();++slot)
                if(armament.weapon(handle,int(slot)).get()==&weapon)return armament.firePosition(handle,int(slot));
            throw std::runtime_error("Encounter indirect fire lost its actual weapon slot");
        };
        selection.indirectLine=[this](const AiFireWeapon& weapon,V3 from,V3 to,const std::array<ObjectNode*,3>& ignored){
            AiIndirectLineServices services;services.time=world.clock;services.gravity=aim.gravity;
            services.weaponPosition=[this,&weapon]{return selection.weaponPosition(weapon);};
            services.collideLine=selection.environment.collideLine;
            return originalAiHasIndirectLineOfFire(world.indirectAimer,weapon.definition(),from,to,ignored,services);
        };
        auto covers=std::make_shared<AiInfantryTargetInformation>(w.live,w.primary,w.knowledge,w.actors,owner);
        AiInfantryTakeCoverBehaviorServices coverServices;covers->bindInformation(coverServices);
        demand(bool(w.grids),"Encounter Fire requires its actual information grids");
        covers->bindCoverSelection(coverServices,w.sight,w.paths,*w.grids);
        selection.coverInformation=[covers,resolve=covers->coverSelection().resolve](uint32_t h){return resolve(h);};
        selection.sector=[this](uint32_t h){
            auto* real=world.live.lookup(h);auto* known=world.knowledge.world().lookup(h);
            demand(bool(real)!=bool(known),"Encounter Fire sector has no actual Information");
            if(!((real?real->flags:known->flags())&4u))return UINT32_MAX;
            if(known)return world.knowledge.mobile(h).sector();
            return world.primary.mobile(*real->object).sector(h,[this](ObjectNode& o,int side)->std::optional<uint32_t>{
                if(!world.live.attached(o))return {};return world.live.getSharedInformation(o,side).handle;});
        };
        if(!discoverTargets)duelFire=owner.hand.inventory->selectedItem()->firearms().addFireCallback([this,&shotCount]{
            ++shotCount;bool tracking=false;
            originalAiEventFiring(firingState,correction,tracking,slot,armament.firePosition(handle,slot),world.clock);
        });
        pathPhysical={[this]{return physical.sphereLocalOffset(handle);},[this]{return root.worldPosition();},
            [this]()->const M4&{return world.live.lookup(handle)->transformation();},[this]{return physical.smallestRadius(handle);}};
        AiPathInitializationProviders initializeProviders;
        initializeProviders.information=[this]{return world.live.lookup(handle);};initializeProviders.searchType=[this]()->std::optional<int>{return mobile.searchType(handle);};
        initializeProviders.mobileValidPosition=[this](V3& p){return mobile.validPosition(handle,p);};initializeProviders.objectSpawnerHolding=[]{return false;};
        initializeProviders.retainedObstacleCount=[this]{return obstacles.count();};
        pathInit=std::make_unique<AiPathInitialization>(progress,world.paths,world.pool,planner,smoothing.failureCounters[0],initializeProviders);
        smooth=std::make_unique<AiPathSmoothing>(progress,planner,world.paths,world.pool,smoothing,AiPathSmoothingProviders{[this]{return size_t(mobile.searchType(handle));},pathPhysical,
            [this]{return mobile.rotationalSpeed(handle);},[this]{return mobile.speedMagnitude(handle);},[this]{return obstacles.count();},{}});
        movement.searchType=[this]{return mobile.searchType(handle);};movement.ownValidPosition=[this](V3& p){return mobile.validPosition(handle,p);};
        movement.target=[this](uint32_t h)->std::optional<AiMoveToObjectTarget>{if(h!=seenHandle||!world.knowledge.world().lookup(h))return {};
            return AiMoveToObjectTarget{[this]{const auto p=known().position();return V3{p[0],p[1],p[2]};},[this]{return knownPhysical().radius();},
                [this](V3& p){return knownMobile().validPosition(p);},[this]{return otherRoot().parent==nullptr;},{}};};
        movement.movement.information=[this]{return world.live.lookup(handle);};movement.movement.hasMobile=[this](const auto& i){return mobile.hasInformation(i.handle);};
        movement.movement.physicsEnabled=[](const auto&){return true;}; // Explicit enabled-adapter fixture.
        movement.movement.enablePhysics=[](const auto&){throw std::runtime_error("Unexpected fixture physics wake");};
        movement.movement.observeMobileTemplate=[this](const auto& i){demand(mobile.hasInformation(i.handle),"Missing actual movement Mobile");};
        movement.movement.mobileMaximumSpeed=[this](const auto& i){return mobile.maximumSpeed(i.handle);};
        movement.movement.cameraWorld=[this]()->const M4&{movementCamera=control.cameraTransformation(handle);return movementCamera;};
        movement.movement.controlTemplate=[this](const auto& i){return control.property(i.handle).infantry();};
        movement.movement.cameraRelativeYaw=[this](const auto& i){return control.cameraRelativeRotation(i.handle).x;};
        movement.movement.time=w.clock;movement.movement.controlLevel=[]{return 0.f;};movement.movement.attackerStrength=[]{return 0.f;};
        movement.movement.waterLevel=[this](float,float){return world.terrain.waterLevel;};movement.movement.terrainHeight=world.navTerrain.height;
        movement.movement.requestSoldierPose=[this](unsigned pose){requestedPose.requested=int(pose);};
        ownTarget.real=world.live.lookup(handle);
        ownTarget.mobile=AiFireTargetMobile{[this]{return mobile.speed(handle);},[this]{return mobile.positionEstimate(handle);},[this]{return mobile.speedMagnitude(handle);},[this]{return mobile.maximumSpeed(handle);}};
        auto& conditions=internal.conditions;conditions.aim=aim;conditions.lod=w.bots.at(index).lod;conditions.side=[this]{return owner.player.team;};
        conditions.player=[this]()->std::optional<AiConditionPlayer>{return AiConditionPlayer{[this]{return control.cameraTransformation(handle);},[this]{return world.fog.viewDistance;}};};
        conditions.objectRadius=[this](uint32_t h){demand(h==seenHandle,"Wrong condition radius target");return knownPhysical().radius();};
        conditions.primaryInformation=[this](uint32_t h,int side)->const AiFireTargetInformation*{demand(side==owner.player.team,"Wrong observer side");if(h==handle)return &ownTarget;if(h==seenHandle)return &target;throw std::runtime_error("Unknown primary Information");};
        internal.mobile=&mobile;internal.navigation=&world.paths;
        internal.clearContext=[]{}; // Explicit isolated context has no variables to release.
        internal.time=w.clock;internal.setHadPrecisionTime=aim.setHadPrecisionTime;internal.side=[this]{return owner.player.team;};
        internal.final.pose.movement=movement.movement;internal.final.pose.currentPose=[this](const auto&){return int(originalAiObjectSoldierPose(true,int(owner.soldier()->pose())));};
        internal.final.sharedUniform=world.uniform;

        gotoPlan.information=movement.movement.information;
        gotoPlan.controlProperty=[this](const auto& info)->const AiControlProperty&{return control.property(info.handle);};
        gotoPlan.physicalRadius=[this](const auto& info){return physical.radius(info.handle);};
        gotoPlan.mobileMaximumSpeed=movement.movement.mobileMaximumSpeed;
        gotoPlan.clearContext=internal.clearContext;gotoPlan.pose=internal.final.pose;gotoPlan.sharedUniform=w.uniform;
        gotoPlan.createMovement=[this](AiMoveToFindingArguments args){
            return std::make_shared<AiMoveToFindingPlan>(std::move(args),*pathInit,progress,*smooth,pathPhysical,movement.movement,world.uniform);
        };
        internal.createMoveToObject=[this](AiMoveToObjectFindingArguments args){
            return std::make_shared<AiMoveToObjectFindingPlan>(std::move(args),*pathInit,progress,*smooth,world.paths,pathPhysical,movement,world.uniform);};
        if(discoverTargets)initializeDecision();
    }
    void initializeDecision(){
        while(botIndex<world.manager.registeredCount()&&world.manager.registeredEntry(botIndex)!=&world.bots.at(actorIndex))++botIndex;
        demand(botIndex<world.manager.registeredCount(),"Unregistered infantry decision owner");
        world.hearing->bind(actorIndex,firingState);
        morale=std::make_unique<AiBotMorale>(world.behaviors.basicWeights(),world.behaviors.personality(owner.player.team),
            world.morals.standard(owner.player.team),world.uniform);
        morale->evaluate();
        orderState=std::make_unique<AiBotOrderState>(*morale);
        orderState->receive(originalAiIdleOrder(world.behaviors));morale->calculate();
        decisions=std::make_unique<AiBotDecisions>(morale->weights());
        // BotMain constructor 6f93ac stores zero before equipment refresh resets BotMemory.
        decisions->memory.changedAt=0.;
        candidates=std::make_unique<AiInfantryTargetContext>(world,owner,vision);
        candidates->bind(fireServices);
        auto& s=fireServices;
        s.shared=&world.declarationOwners->requireFire(world.primary.unit(root).property(handle).equipmentType,fireBehavior);
        s.assignedArea=[this]()->const AiStrategicAreaSpatial*{
            auto* a=controller.orderedStrategicObject(botIndex);return a?&a->area->spatial:nullptr;
        };
        s.attackingSince=[this](uint32_t h)->std::optional<float>{
            float t;return incomingFire.isAttacking(h,t)?std::optional<float>(t):std::nullopt;
        };
        s.isOrderedBehavior=[this](uint8_t id){return orderState->isOrderedBehavior(id);};
        s.isTakingOrders=[this]{return morale->takingOrders();};
        s.orderList=[this](uint8_t id)->const auto&{return orderState->targets(id);};
        s.orderedMemoryFactor=[this]{return decisions->memory.orderedFactor;};
        s.radioValue=[this](unsigned channel){return world.capacity.radio()->strength(channel,botIndex);};
        s.setHadPrecisionTime=aim.setHadPrecisionTime;
        s.addFireInclination=[this](float f){decisions->inclinations.pendingFire+=f;};
        s.setFiringTarget=[this](uint32_t h){
            AiBotFiringServices svc{world.clock,[this](uint32_t id)->ObjectNode*{
                auto* other=candidates->owner(id);return other?&other->soldier()->state().object:nullptr;
            },[this]{world.trackedProjectiles->remove(botIndex);}};
            originalAiSetFiringTarget(firingState,correction,h,svc);
        };
        const auto& row=world.behaviors.vehicle(world.settings.vehicle("Infantery")).at(fireBehavior);
        fireRow=originalAiInfantryFireBehavior(row,{s,[this](uint32_t h){
            auto* other=candidates->owner(h);auto* record=vision.find(h);
            if(!other||!record||!other->player.alive)return false;
            bindEnemy(*other,h);selection.spotted=record;return true;
        },&selection,&internal});
        movement.movement.attackerStrength=[this]{return incomingFire.attackerStrength();};
        internal.final.pose.movement.attackerStrength=movement.movement.attackerStrength;
        gotoPlan.pose.movement.attackerStrength=movement.movement.attackerStrength;
    }
    void observeProjectile(AiFireObservation kind,SoldierPlayerOwner& shooter,V3 projectile){
        originalAiObserveInfantryProjectile(world,incomingFire,owner,shooter,kind,projectile);
    }
    AiLookDirectionServices lookServices(){
        return {&world.live,&control,aim.currentHandle,[this]() -> std::optional<M4>{return control.cameraTransformation(handle);}};
    }
    std::shared_ptr<AiDecisionBehavior> coverBehavior(const AiBehaviorDeclaration& d){
        AiInfantryTakeCoverBehaviorServices s;
        candidates->bind(s);
        s.incoming=&incomingFire;s.hearing=&world.hearing->memory(actorIndex);
        s.isOrderedBehavior=fireServices.isOrderedBehavior;s.isTakingOrders=fireServices.isTakingOrders;
        s.orderList=fireServices.orderList;
        s.isOrderedObject=[this](uint32_t id,uint8_t behavior){return orderState->isOrderedObject(id,behavior);};
        s.orderedMemoryFactor=fireServices.orderedMemoryFactor;s.radioValue=fireServices.radioValue;
        s.lod=world.bots.at(actorIndex).lod;
        s.strategicEnabled=[this]{return world.practicePolicy.strategicEnabled!=0;};
        s.assignedStrategicObject=[this]{return controller.orderedStrategicObject(botIndex);};
        auto& selection=candidates->coverSelection();
        selection.assignedArea=[this]() -> const AiStrategicAreaSpatial*{
            const auto* a=controller.orderedStrategicObject(botIndex);
            return a?&a->area->spatial:nullptr;
        };
        selection.isOrderedObject=s.isOrderedObject;selection.orderedMemoryFactor=s.orderedMemoryFactor;
        AiInfantryTakeCoverPlanServices p;
        p.worldMapSettings=&world.worldMapSettings;
        p.conditions=internal.conditions;p.look=lookServices();p.pathProgress=&progress;
        p.clearContext=internal.clearContext;p.createMovement=gotoPlan.createMovement;
        p.pose=gotoPlan.pose;p.sharedUniform=world.uniform;
        candidates->bind(p);
        return originalAiInfantryTakeCoverBehavior(d,std::move(s),std::move(p));
    }
    void installBehaviors(){
        const int equipment=world.primary.unit(root).property(handle).equipmentType;
        AiBotBehaviorSet set(world.behaviors);
        practiceRows=std::make_unique<AiInfantryPracticeRows>(world,owner,*candidates,fireServices,botState,updateEquipment);
        for(const auto& [id,d]:world.behaviors.vehicle(equipment)){
            std::shared_ptr<AiDecisionBehavior> row;
            if(d.urgencyGenerator=="BBFireInfantery")row=fireRow;
            else if(d.urgencyGenerator=="BBIdle")row=originalAiInfantryIdleBehavior(d,{internal.clearContext,{}});
            else if(d.urgencyGenerator=="BBMoveTo"){
                AiGotoWaypointUrgencyServices urgency{fireServices.radioValue,movement.movement.information,
                    fireServices.isOrderedBehavior,fireServices.isTakingOrders,fireServices.orderedMemoryFactor,
                    [this](float value){decisions->inclinations.pendingMovement+=value;},areas};
                row=originalAiInfantryGotoBehavior(d,currentWaypoints,std::move(urgency),gotoPlan);
            }else if(d.urgencyGenerator=="BBScout"){
                AiInfantryScoutPlanServices p{lookServices(),internal.clearContext,{},gotoPlan.pose,world.uniform};
                row=originalAiInfantryScoutDecision(d,world.scoutOwner(equipment,id),botIndex,
                    {botState,inverseAttention,world.sight.directions(owner),world.hearing->memory(actorIndex),incomingFire},
                    fireServices,mobile,std::move(p));
            }else if(d.urgencyGenerator=="BBTakeCoverInfantry")row=coverBehavior(d);
            else row=practiceRows->behavior(d);
            set.admit(equipment,std::move(row));
        }
        decisions->bindStableEquipment(*world.live.lookup(handle));
        AiPlanInterpreter* current=nullptr;
        AiBotRefresh refresh(world.live,*decisions,world.settings,set,current,currentWaypoints,
            [this](const AiLiveInformation& i)->AiSoldierUnit&{return world.primary.unit(*i.object);});
        demand(refresh.update()&&current==&interpreter,"Infantry equipment failed to bind its declared interpreter");
        bindSchedule();
    }
    void bindSchedule(){
        auto& entry=world.bots.at(actorIndex);
        entry.currentEquipment=[this]{return world.live.lookup(decisions->currentEquipmentHandle());};
        entry.setCurrentEquipment=[this](uint32_t id){decisions->setCurrentEquipmentHandle(id);};
        entry.setPlayerAlive=[this](bool value){owner.player.alive=value;};
        entry.reset=[this]{
            resetPlan();botState.invalid=true;botState.defaultPlan=false;
            decisions->resetSelector();decisions->memory.reset();
            world.trackedProjectiles->remove(botIndex);
        };
        entry.hasPlan=[this]{return !botState.invalid;};
        entry.hasDefaultPlan=[this]{return botState.defaultPlan;};
        entry.updatePlayerAction=[this](bool over){
            originalAiPreparePlayerAction(input,over);
            owner.aiInput=originalServerActionInput(originalAiAction(input).payload);
        };
        entry.rearm=[this](const AiLiveInformation& i,float amount,int side){
            armament.rearm(i.handle,amount,side,[this](const HandWeaponState& item){
                return AiWeaponRefillCallbacks{[this,&item]{controller.forwardReload(item);},
                    [this]{owner.soldier()->triggerRefillAmmoSound();}};
            });
        };
        originalAiBindPathPlanner(entry,planner);
        AiBotPlanProviders p;
        p.currentEquipment=p.currentObject=entry.currentEquipment;p.isDead=entry.isDead;
        p.equipmentType=[this](const auto& i){return world.primary.unit(*i.object).property(i.handle).equipmentType;};
        p.refreshUnit=[this](const auto& i){world.primary.unit(*i.object).setTime(i.handle,world.clock());};
        p.defaultBehavior=[this](int eq)->std::optional<AiBotDefaultBehavior>{
            const auto id=world.behaviors.defaultBehavior(eq);
            if(id<0)return {};
            return decisions->defaultBehavior(unsigned(id),botState);
        };
        p.passedProjectile=[this]{return world.trackedProjectiles->readForPlan(botIndex,botState.projectileMemory);};
        p.removePassedProjectile=[this]{world.trackedProjectiles->remove(botIndex);};
        p.terrainAltitude=[this](const auto& pos){return pos[1]-world.navTerrain.height(pos[0],pos[2]);};
        p.pollRequestedPose=[this]{originalAiPollSoldierPose(requestedPose,input,world.clock(),[this]{return std::optional<int>(pose());});};
        entry.executePlan=[this,&entry,p=std::move(p)](double){
            AiPlanContext ctx{input,wasDead,[this]{return owner.player.alive;},unsigned(entry.lod()),interpreter,&internal.final.fire,&wrapper};
            originalAiExecuteBotPlan(botState,ctx,p);
        };
        AiBotDecisionServices s{world.budgetTime,world.clock,entry.currentEquipment,[this]{
            originalAiBotResetControls(input,world.live.lookup(handle)->types,[this]{return !owner.player.alive;},true,true,true);
        }};
        entry.decisionMaking=[this,s=std::move(s)](double budget){
            return decisions->decideStableEquipment(budget,botState,s);
        };
        entry.sense=[this](double budget){
            world.sight.discover(owner,control.cameraTransformation(handle),world.fog.viewDistance,vision,budget,world.budgetTime);
        };
        auto revisit=world.sight.memoryPass(owner,vision,world.budgetTime);
        entry.updateMemory=[this,revisit=std::move(revisit)](double budget){
            world.hearing->update(actorIndex,budget);
            vision.revisitBudgeted(budget,revisit);
            candidates->classify();
            incomingFire.update([this]()->std::optional<int>{return physical.strengthType(handle);},world.clock);
        };
    }
    void bindEnemy(SoldierPlayerOwner& other,uint32_t generation){
        auto* observedInfo=world.knowledge.world().lookup(generation);
        auto* body=other.soldier();demand(body&&observedInfo&&&observedInfo->object()==&body->state().object&&
            observedInfo->observerSide()==owner.player.team,"Encounter sight returned a different observer or object generation");
        enemy=&other;seenHandle=generation;target.known=observedInfo;target.knownHandle=generation;observed.handle=generation;
    }
    void resetPlan(){
        plan.reset();
        originalAiBotResetControls(input,world.live.lookup(handle)->types,[this]{return owner.soldier()->dead();},true,true,true);
    }
    void switchTo(Activity next){
        if(activity==next)return;
        if(activity!=Activity::None)resetPlan();
        activity=next;
    }
    void setOrder(std::unique_ptr<AiMoveToWaypoints> points,AiWaypointServices spatial){
        if(activity==Activity::Move){resetPlan();activity=Activity::None;}
        gotoState={};orders=std::move(points);areas=std::move(spatial);
        areas.maximumPathPositionRemovalDistance=[this]{return progress.removalDistance(pathPhysical);};
        areas.side=[this]{return owner.player.team;};areas.sharedUniform=world.uniform;
    }
    void issueGround(const AiOrderStrategicObject& origin,const std::vector<const AiOrderStrategicObject*>& route,AiWaypointServices spatial){
        AiGroundOrderServices s;
        s.currentEquipment=[this]{return world.live.lookup(handle);};
        s.physicalRadius=[this](const auto& info){return physical.radius(info.handle);};
        s.mobileSearchType=[this](const auto& info){return mobile.searchType(info.handle);};
        s.unitEquipmentType=[this](const auto& info){return world.primary.unit(root).property(info.handle).equipmentType;};
        s.validPosition=[this](int type,AiSpawnPosition p){return world.paths.isValidPosition(type,p);};
        s.terrainHeight=world.navTerrain.height;
        auto issued=originalAiGroundStrategicOrder(origin,owner.player.team,route,s);
        demand(issued.kind==AiStrategicOrderKind::MoveTo&&issued.waypoints,"Encounter objective requires a ground order");
        setOrder(std::move(issued.waypoints),std::move(spatial));
        if(discoverTargets){
            if(!practiceRows)installBehaviors();
            currentWaypoints.replace(std::move(orders));
        }
    }
    AiPlayerInput execute(){
        if(!plan)return {};
        demand(planner.update(10000000.).accepted,"Encounter navigation update rejected");
        AiPlanContext context{input,wasDead,[this]{return owner.player.alive;},0,interpreter,&internal.final.fire,&wrapper};
        interpreter.execute(*plan,context,flow);
        if(flow.done||!flow.proceed)resetPlan();
        originalAiPollSoldierPose(requestedPose,input,world.now,[this]()->std::optional<int>{return pose();});
        return originalServerActionInput(originalAiAction(input).payload);
    }
    AiPlayerInput advanceOrder(){
        if(!orders)return {};
        switchTo(Activity::Move);
        // The scenario issues the order; ordinary WPMoveTo owns arrival, point
        // advancement and its radius. It is not selected by the SAI's urgency competition.
        gotoState.initiated=orders->urgency(root.worldPosition(),areas)>0;
        plan=originalAiGotoWaypointSoldierPlan(gotoState,*orders,moveBehavior,bool(plan),plan,gotoPlan);
        return execute();
    }
    AiPlayerInput decide(){
        if(owner.soldier()->dead())return {};
        demand(!discoverTargets,"Objective controls are published by BotManager");
        if(enemy&&enemy->soldier()->dead())return advanceOrder();
        const M4 camera=control.cameraTransformation(handle);
        const auto ownType=world.live.lookup(handle)->types;
        if(auto* remembered=vision.find(seenHandle)){
            const auto r=world.sight.revisit(*owner.soldier(),*enemy->soldier(),camera,world.fog.viewDistance,ownType,known().types(),opponentLod(),*remembered);
            if(r.visible)vision.successfulRevisit(ownSight,observed,r.point.local,r.point.world,r.point.index,propagation);
            else{
                vision.lostVisibility(seenHandle,bool(otherRoot().flags&(1u<<25)),world.clock);
                if(orders&&remembered->lost)return advanceOrder();
            }
        }else{
            const auto r=world.sight.sample(*owner.soldier(),*enemy->soldier(),camera,world.fog.viewDistance,ownType,known().types(),owner.player.team,opponentLod());
            if(!r.visible)return advanceOrder();
            originalAiPropagateFirstSighting(ownSight,observed,r.point.local,r.point.index,propagation);
            AiBotFiringServices svc{world.clock,[this](uint32_t h){return h==seenHandle?&otherRoot():nullptr;},[this]{originalAiRemoveTrackedBotProjectile(tracked);}};
            originalAiSetFiringTarget(firingState,correction,seenHandle,svc);
            // The encounter gives a confirmed contact the Fire assignment.
            // The full server selects behavior via its independent decision merger.
            originalAiInfantryFireInitialize(generator,seenHandle,slot);
        }
        switchTo(Activity::Fire);
        selection.spotted=vision.find(seenHandle);
        const auto action=originalAiSelectInfantryPrimaryFireState(generator,history,fireBehavior,selection);
        if(action==AiFireSelectionAction::ClearCurrent){plan.reset();return {};}
        if(action==AiFireSelectionAction::BuildInternal){
            auto previous=std::move(plan);
            plan=originalAiInfantryCreatePlanInternal(generator.firing,true,fireBehavior,previous,internal,true);
        }
        return execute();
    }
};
AiEncounterFire::AiEncounterFire(AiEncounterWorld& w,size_t i,bool discover):impl(std::make_unique<Impl>(w,i,*this,discover)){}
void AiEncounterFire::issueGroundOrder(const AiOrderStrategicObject& origin,const std::vector<const AiOrderStrategicObject*>& route,AiWaypointServices areas){
    impl->issueGround(origin,route,std::move(areas));
}
void AiEncounterFire::firedProjectile(const VehicleProjectileWorld::ProjectileObject& shot){
    auto& p=*impl;if(!p.owner.player.alive)return;
    demand(shot.object&&shot.objectId,"AI firing event requires a registered projectile");
    if(shot.firingWeapon)p.owner.recordWeaponShot(*shot.firingWeapon);
    bool track=false;
    const auto predicted=originalAiEventFiring(p.firingState,p.correction,track,*shot.objectId,shot.object->worldPosition(),p.world.clock);
    if(track)p.world.trackedProjectiles->add(p.botIndex,*shot.object,predicted);
    const auto active=p.armament.activeWeapon(p.handle);
    if(active<0)return;
    const auto weapon=p.armament.weapon(p.handle,active);if(!weapon)return;
    const auto target=p.candidates->resolve(p.firingState.target);
    if(auto* seen=p.vision.find(p.firingState.target);target&&target->strengthType&&seen)
        originalAiForecastProjectile(*seen,unsigned(active),weapon->definition().battleStrength,target->strengthType());
}
void AiEncounterFire::projectileDamage(const VehicleWeaponDefinition& source,ObjectNode& target){
    auto& p=*impl;if(!p.owner.player.alive)return;
    const auto& hand=p.world.kits.items.at(canonical(source.name));
    const auto named=hand.properties.find("aitemplate");if(named==hand.properties.end())return;
    const auto weapon=p.world.guns.named(named->second);if(!weapon)return;
    const int slot=originalAiWeaponSlot(weapon->activationInput.value(),weapon->fireInput.value());
    if(slot<0)return;
    const auto h=p.world.knowledge.world().getInformation(target,p.owner.player.team);
    if(auto* seen=p.vision.find(h)){
        const auto real=p.world.live.information(target);
        originalAiConfirmProjectileDamage(*seen,unsigned(slot),weapon->battleStrength,p.world.primary.physical(target).strengthType(real->handle));
    }
}
void AiEncounterFire::projectileContact(uint32_t id,ObjectNode* hit,V3 point,bool objectHit){
    auto& p=*impl;if(!p.owner.player.alive)return;
    if(hit){
        const auto h=p.world.knowledge.world().getInformation(hit->root(),p.owner.player.team);
        if(auto* observed=p.vision.find(h);observed&&observed->field30)observed->field30=int32_t(uint32_t(*observed->field30)+1u);
    }
    originalAiShotContact(p.correction,*p.world.trackedProjectiles,p.botIndex,id,hit,point,objectHit,p.world.clock);
}
void AiEncounterFire::projectileTimeout(uint32_t id){
    auto& p=*impl;
    if(!p.owner.aiLifecycle.forcedDead)
        originalAiShotTimeout(p.correction,*p.world.trackedProjectiles,p.botIndex,id);
}
void AiEncounterFire::observeProjectile(AiFireObservation kind,SoldierPlayerOwner& shooter,V3 position){
    impl->observeProjectile(kind,shooter,position);
}
std::string AiEncounterFire::selectedBehavior()const{
    const auto& d=impl->decisions;
    return d&&d->chosen()?d->chosen()->definition.name:std::string{};
}
AiEncounterFire::~AiEncounterFire()=default;
AiPlayerInput AiEncounterFire::decide(){return impl->decide();}
}
