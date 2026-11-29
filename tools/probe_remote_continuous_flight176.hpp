// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_vehicle_correction176.hpp"
#include "remote_aircraft_sample175.hpp"
#include "remote_actor_world143.hpp"
#include "object_firearm_life151.hpp"
#include "object_engine149.hpp"
#include "object_spring151.hpp"
#include "terrain.hpp"
#include <iostream>
namespace bf::flightfixture176 {
using namespace vehiclefixture176;
struct GunSample {
    uint32_t serial;
    int ammo;
    float fireTime;
    V3 translation;
};
struct Frame {
    M4 hull,camera;
    V3 spin,velocity;
    net::NetworkGhostPayload correction;
    std::vector<M4> equipment;
    std::vector<GunSample> guns;
};
struct Trial {
    std::vector<Frame> authority;
    net::NetworkGhostPayload takeoffPacket;
    std::optional<M4> airborneAfterContact;
};
inline net::NetworkGhostPayload encode(RemoteGameWorld& world,ObjectNode& root,uint16_t id,uint32_t tick,unsigned bodyMask=0xef){
    net::NetworkBitWriter fields(4096);
    for(const auto& group:world.network().descriptors().at(id)->properties()){
        const auto& ref=group.front();auto* item=ref.associatedObject();auto* owner=item?world.simpleOwner(*item):nullptr;
        if(ref.simpleObject()){
            if(item==&root)writeBody(fields,bodyMask,root.worldTransform(),*owner->dynamicPhysics());else fields.writeUnsigned(0,11);
        }else if(ref.position())continue;
        else if(dynamic_cast<EngineNetworkable150*>(ref.vehiclePart())){
            const auto& drive=owner->engine()->state();const auto& def=*owner->definition()->rotational;
            const auto range=[&](unsigned axis){return 1.25f*std::max(std::fabs(def.minimum[axis]),std::fabs(def.maximum[axis]));};
            unsigned mask=0x38f;if(range(2)>0)mask|=16|64;if(range(0)>0)mask|=32;
            fields.writeUnsigned(mask,10);fields.writeBool(drive.running);fields.writeBool(drive.disabled);fields.writeBool(drive.braking);
            unsigned width=0;while(((1u<<width)-1)<drive.settings.gears+1)++width;fields.writeUnsigned(drive.gear,width);
            if(mask&16)writeNormalized(fields,drive.settings.throttle.angle/range(2),16);
            if(mask&32)writeNormalized(fields,drive.yaw.angle/range(0),16);
            if(mask&64)writeNormalized(fields,drive.settings.throttle.speed/range(2),16);
            writeNormalized(fields,drive.rpm/1.25f,12);writeNormalized(fields,drive.normalizedYaw/1.25f,12);
            writeNormalized(fields,drive.feedback/1.25f,12);fields.writeUnsigned(tick,32);
        }else if(dynamic_cast<RotationalNetworkable150*>(ref.vehiclePart())){
            // GhostManager passes the full-control flag and no state-mask
            // table. NetworkManager::getNetUpdate sends -1 to the component.
            const auto& r=*owner->rotational();const unsigned mask=0x7f;fields.writeUnsigned(mask,7);
            for(unsigned i=0;i<3;++i)if(mask&(1u<<i))writeNormalized(fields,r.angles[i]/180,16);
            for(unsigned i=0;i<3;++i)if(mask&(8u<<i)){
                const float range=16*std::fabs(owner->definition()->rotational->maximumSpeed[i]);
                writeNormalized(fields,range?r.speeds[i]/range:0,16);
            }
            if(mask&64)writeNormalized(fields,r.excess.y/41,16);
        }else if(dynamic_cast<SpringNetworkable151*>(ref.vehiclePart())){
            fields.writeBool(true);writeVector(fields,item->relativeTransform().columns[3].xyz);
            writeVector(fields,owner->spring()->suspension.previousError);
        }else if(dynamic_cast<FirearmNetworkable151*>(ref.vehiclePart()))fields.writeUnsigned(0,2);
        else throw std::runtime_error("Flight authority fixture encountered an unsupported component");
    }
    return {fields.bytes(),fields.bitSize()};
}
inline void deliver(RemoteGameWorld& world,uint16_t id,unsigned tick,uint32_t seq,const net::NetworkGhostPayload& fields){
    net::NetworkBitWriter control(8192);control.writeSigned(seq,32);control.writeBool(false);
    writeVector(control,V3{});control.writeUnsigned(id,16);control.writeBool(false);control.writeUnsigned(tick%8,3);
    control.writeBits(fields.bytes.data(),fields.bitCount);
    net::NetworkBitWriter packet(8192);packet.writeUnsigned(tick+400,32);packet.writeUnsigned(0,8);packet.writeBool(true);
    packet.writeUnsigned(control.bitSize(),12);packet.writeBits(control.data(),control.bitSize());
    net::NetworkBitReader reader(packet.data(),packet.byteSize(),packet.bitSize());auto batch=net::readNetworkGhostStream(reader);
    demand(!reader.remainingBits(),"Fixture left a partial aircraft correction on the wire");world.applyGhosts(batch);
}
inline float angleBetween(V3 a,V3 b){return float(std::atan2(simd_length(simd_cross(a,b)),simd_dot(a,b))*180/3.141592653589793);}
inline float maxAngle(const M4& a,const M4& b){return std::max({angleBetween(a.columns[0].xyz,b.columns[0].xyz),
    angleBetween(a.columns[1].xyz,b.columns[1].xyz),angleBetween(a.columns[2].xyz,b.columns[2].xyz)});}
}
#include "probe_aircraft_contacts178.hpp"
namespace bf::flightfixture176 {
inline void run(Trial& trial,RemoteGameWorld& world,RemoteActorWorld143& actors,ObjectNode& plane,uint16_t id,const Terrain& terrain,net::NetworkClientLevel143& level){
    const bool recording=trial.authority.empty();constexpr float step=1.f/30;constexpr unsigned count=90,firstSequence=41000;
    auto& queue=world.localPlayer()->identity().actions();queue.clear(firstSequence);world.setClientsidePrediction(true);
    if(recording||!std::getenv("OPENBF42_AUDIT_ACTIVE_GHOST176")){
        net::NetworkGhostBatch off;off.records.push_back({net::NetworkGhostRecord::Action::Deactivate,id,false,{}});
        world.applyGhosts(off);
    }
    if(const char* medium=std::getenv("OPENBF42_AUDIT_AIR_CONTACT178")){
        contactRun(trial,world,actors,plane,id,terrain,medium,level);return;
    }
    V3 start={terrain.worldSize*.5f,400,terrain.worldSize*.5f};const auto forward=plane.worldTransform().columns[2].xyz;
    if(std::getenv("OPENBF42_AUDIT_FLIGHT_CONTACT176")){
        const bool delayed=bool(trial.airborneAfterContact);V3 contact=start;contact.y=terrain.waterLevel;
        flightfixture::correct(world,id,400,firstSequence-1,contact,forward*50);
        if(!delayed){
            flightfixture::correct(world,id,401,firstSequence-1,start,forward*50);
            trial.takeoffPacket=encode(world,plane,id,0);deliver(world,id,1,firstSequence-1,trial.takeoffPacket);
        }
        for(unsigned i=0;i<3;++i){
            world.beginClientFrame(step,1,0,{});AiPlayerInput controls;controls.enabled=0xf;
            controls.values[0]=.25f;controls.values[1]=.5f;controls.values[2]=-.45f;controls.values[3]=.85f;
            const auto& action=queue.add(originalAiPlayerAction(controls));
            world.applyLocalStationInput(originalServerActionInput(action.payload),step);world.updateControlledObjects(step);
            world.updateVehicleSprings(step);world.predictSimulationObjects();world.solveVehicleWheels();world.advanceSimulationTick();
        }
        if(!delayed){trial.airborneAfterContact=plane.worldTransform();return;}
        demand(simd_distance(plane.worldPosition(),contact)>.01f,"Aircraft stalled while waiting for the airborne correction");
        deliver(world,id,1,firstSequence-1,trial.takeoffPacket);
        const auto pose=plane.worldTransform();deliver(world,id,1,firstSequence-1,trial.takeoffPacket);
        const float moved=simd_distance(start,pose.columns[3].xyz);
        const float error=simd_distance(pose.columns[3].xyz,trial.airborneAfterContact->columns[3].xyz);
        std::cout<<"Contact release "<<actors.owner(plane)->definition()->name<<" pending="<<queue.size()
            <<" progressed="<<moved<<" referenceError="<<error<<" repeatedAckError="<<simd_distance(pose.columns[3].xyz,plane.worldPosition())<<'\n';
        demand(queue.size()==3&&moved>4&&error<.01f&&simd_distance(pose.columns[3].xyz,plane.worldPosition())<.001f,
            "Airborne correction after contact discarded pending pilot movement");
        return;
    }
    flightfixture::correct(world,id,400,firstSequence-1,start,forward*50);
    std::vector<ObjectNode*> equipment;
    const bool firing=std::getenv("OPENBF42_AUDIT_FLIGHT_FIRE176")!=nullptr;
    std::vector<ObjectNode*> guns;
    if(firing)for(auto* node:actors.owner(plane)->pco()->weapons){
        const auto* gun=actors.owner(*node)->firearm();
        if(gun&&gun->source.inputFire==8&&!gun->linked&&gun->dependencies[0]&&gun->dependencies[0]->projectile&&
            gun->dependencies[0]->networkableInfo.empty())guns.push_back(node);
    }
    const auto collect=[&](const auto& self,ObjectNode& node)->void{
        auto* part=actors.owner(node);
        if(part&&(part->landingGear()||node.templateClass==0x947d))equipment.push_back(&node);
        for(auto* sub=actors.child(node);sub;sub=sub->sibling)
            if(sub->templateClass!=0xc4c2&&sub->templateClass!=0x9493)self(self,*sub);
    };collect(collect,plane);
    float maxPosition=0,maxRotation=0,maxRate=0,maxVelocity=0,maxEye=0,maxCameraAngle=0,maxSnap=0,maxEquipmentAngle=0;unsigned corrections=0;
    std::string worstEquipment;
    uint32_t shotCount=0;
    float maximumGunTravel=0;
    for(unsigned i=0;i<count;++i){
        world.beginClientFrame(step,1,0,[&]{
            if(recording||i<4||i%2||(i%17==0))return;
            const unsigned k=i-4;const auto& sample=trial.authority.at(k);
            const auto before=plane.worldPosition();deliver(world,id,k,firstSequence+k,sample.correction);++corrections;
            if(i%14==0){deliver(world,id,k,firstSequence+k,sample.correction);++corrections;}
            maxSnap=std::max(maxSnap,simd_distance(before,plane.worldPosition()));
        });
        AiPlayerInput input;input.enabled=0x0f;
        input.values[0]=i<37?.21f:-.23f;input.values[1]=i<28?.55f:(i<60?-.66f:.38f);
        input.values[2]=i<45?.63f:-.68f;input.values[3]=.85f;
        if(!guns.empty()&&i>=16&&i<38){input.enabled|=uint64_t(1)<<8;input.values[8]=1;}
        const auto& action=queue.add(originalAiPlayerAction(input));world.applyLocalStationInput(originalServerActionInput(action.payload),step);
        world.updateControlledObjects(step);world.updateVehicleSprings(step);world.predictSimulationObjects();world.updateAircraftParts(step);
        world.solveVehicleWheels();world.advanceSimulationTick();
        const auto* body=actors.owner(plane)->dynamicPhysics();M4 camera{};demand(world.cameraTransform(camera,0,false),"Pilot lost station camera during turning pass");
        const auto& hull=plane.worldTransform();
        if(recording){
            Frame sample{hull,camera,body->rotationalSpeed,body->linear.velocity,encode(world,plane,id,i),{},{}};
            for(auto* node:equipment)sample.equipment.push_back(node->relativeTransform());
            for(auto* node:guns){
                const auto& prediction=actors.owner(*node)->firearm()->mountedPrediction;
                demand(bool(prediction),"Pilot firing fixture needs an ordinary mounted firearm");
                const auto& gun=*prediction;
                sample.guns.push_back({gun.fireSerial(),gun.ammo(),gun.fireRemaining(),node->relativeTransform().columns[3].xyz});
            }
            trial.authority.push_back(std::move(sample));
        }
        else{
            const auto& truth=trial.authority.at(i);maxPosition=std::max(maxPosition,simd_distance(plane.worldPosition(),truth.hull.columns[3].xyz));
            maxRotation=std::max(maxRotation,maxAngle(hull,truth.hull));maxRate=std::max(maxRate,simd_distance(body->rotationalSpeed,truth.spin));
            maxVelocity=std::max(maxVelocity,simd_distance(body->linear.velocity,truth.velocity));maxEye=std::max(maxEye,simd_distance(camera.columns[3].xyz,truth.camera.columns[3].xyz));
            maxCameraAngle=std::max(maxCameraAngle,maxAngle(camera,truth.camera));
            for(size_t j=0;j<equipment.size();++j){
                const auto error=maxAngle(equipment[j]->relativeTransform(),truth.equipment.at(j));
                if(error>maxEquipmentAngle){maxEquipmentAngle=error;worstEquipment=actors.owner(*equipment[j])->definition()->name;}
            }
            shotCount=0;
            for(size_t j=0;j<guns.size();++j){
                const auto& ref=truth.guns.at(j);
                const auto& prediction=actors.owner(*guns[j])->firearm()->mountedPrediction;
                demand(bool(prediction),"Corrected aircraft lost its mounted firearm");
                const auto& gun=*prediction;
                const V3 offset=guns[j]->relativeTransform().columns[3].xyz;
                demand(gun.fireSerial()==ref.serial&&gun.ammo()==ref.ammo&&gun.fireRemaining()==ref.fireTime&&
                    simd_distance(offset,ref.translation)<.00001f,"Delayed correction altered a mounted shot, timer, or barrel pose");
                shotCount+=gun.fireSerial();
                maximumGunTravel=std::max(maximumGunTravel,simd_distance(offset,trial.authority.front().guns.at(j).translation));
            }
        }
    }
    if(recording)return;
    if(!guns.empty()){
        demand(shotCount>0,"Continuous pilot trigger produced no independently matched shots");
        std::cout<<"Continuous pilot fire "<<actors.owner(plane)->definition()->name<<" shots="<<shotCount
            <<" guns="<<guns.size()<<" authoredBarrelTravel="<<maximumGunTravel<<'\n';
    }else if(firing)std::cout<<"Pilot station has no locally predicted primary gun\n";
    std::cout<<"Continuous flight "<<actors.owner(plane)->definition()->name<<" corrections="<<corrections<<" RTT=3ticks maxPosition="<<maxPosition
        <<" maxOrientationDegrees="<<maxRotation<<" maxAngularRate="<<maxRate<<" maxVelocity="<<maxVelocity<<" maxCockpitPosition="<<maxEye
        <<" maxCockpitDegrees="<<maxCameraAngle<<" maxCorrectionStep="<<maxSnap<<" maxEquipmentDegrees="<<maxEquipmentAngle
        <<" part="<<worstEquipment<<'\n';
    demand(corrections>40&&maxPosition<.01f&&maxRotation<.025f&&maxCameraAngle<.025f&&maxRate<.003f&&maxSnap<.01f&&maxEquipmentAngle<.025f,
        "Pilot diverged from the independent continuously corrected flight");
}
}
