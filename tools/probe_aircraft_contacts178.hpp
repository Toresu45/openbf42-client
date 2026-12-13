// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_client_level143.hpp"
#include "probe_remote_driver176.hpp"
#include "remote_vehicle_body175.hpp"
#include "object_response_dynamic140.hpp"
namespace bf::flightfixture176 {
// Two independent network-created pilots visit the same area in the installed
// terrain. The second receives the first pilot's numbered, serialized state.
inline void contactRun(Trial& trial,RemoteGameWorld& world,RemoteActorWorld143& actors,ObjectNode& plane,
        uint16_t id,const Terrain& terrain,std::string_view medium,net::NetworkClientLevel143& level){
    const bool water=medium=="water",recording=trial.authority.empty();
    if(medium=="wind"){
        const auto zero=V3{};
        auto& runtime=level.runtime();
        demand(simd_equal(actors.physicsWind(),zero),"Installed fixture unexpectedly has authored physics wind");
        const auto gaps=runtime.commandGaps().size();
        runtime.console().executeLine({"wind-test/Init.con",1},"Physics.wind 1/2/3");
        demand(simd_equal(actors.physicsWind(),V3{1,2,3}),"Physics.wind did not update the game world");
        const V3 wind=recording?zero:V3{15,0,-7};
        runtime.console().executeLine({"wind-test/Init.con",2},recording?"Physics.setWind 0/0/0":"Physics.wind 15/0/-7");
        runtime.console().executeLine({"wind-test/Init.con",3},"Physics.wind");
        demand(runtime.commandGaps().size()==gaps&&simd_equal(actors.physicsWind(),wind),"Wind command order/getter changed the sampled vector");
        V3 start={terrain.worldSize*.5f,400,terrain.worldSize*.5f};
        flightfixture::correct(world,id,400,40999,start,{0,0,50});
        constexpr float dt=1.f/30;
        for(unsigned i=0;i<24;++i){
            world.beginClientFrame(dt,1,0,{});AiPlayerInput controls;controls.enabled=1u<<3;controls.values[3]=.7f;
            const auto& a=world.localPlayer()->identity().actions().add(originalAiPlayerAction(controls));
            world.applyLocalStationInput(originalServerActionInput(a.payload),dt);world.updateControlledObjects(dt);
            world.updateVehicleSprings(dt);world.predictSimulationObjects();world.updateAircraftParts(dt);world.solveVehicleWheels();world.advanceSimulationTick();
        }
        if(recording){Frame f{};f.hull=plane.worldTransform();trial.authority.push_back(f);}
        else{
            const float drift=simd_distance(plane.worldPosition(),trial.authority.front().hull.columns[3].xyz);
            std::cout<<"Aircraft displacement difference with authored wind="<<drift<<std::endl;
            demand(drift>.03f,"Installed aircraft ignored wind changed by the level script");
        }
        runtime.console().executeLine({"wind-test/Init.con",4},"Physics.wind 0/0/0");return;
    }
    const bool obstacle=medium=="vehicle"||medium=="scenery"||medium=="ledge";
    demand(obstacle||water||medium=="land","Unknown aircraft contact scenario");
    constexpr float dt=1.f/30;constexpr uint32_t firstSequence=41000;
    plane.setRootAbsoluteTransformation(matrix_identity_float4x4);
    CollisionTraversalContext traversal;
    const auto floor=remoteVehicleTerrainVertexFloor(plane,traversal);
    demand(bool(floor),"Aircraft has no authored collision vertices");
    const float cell=terrain.worldSize/terrain.side;
    V3 start{};float best=std::numeric_limits<float>::max();
    for(unsigned z=8;z+8<terrain.side;z+=4)for(unsigned x=8;x+8<terrain.side;x+=4){
        V3 p{cell*x,0,cell*z};
        const auto surface=terrain.facetedCollisionSurfaceAt(p.x,p.z).height;
        if(water?surface>terrain.waterLevel-8:surface<terrain.waterLevel+2)continue;
        float variation=0;
        for(float dx:{-10.f,0.f,10.f})for(float dz:{-10.f,0.f,10.f,30.f}){
            variation=std::max(variation,std::fabs(surface-terrain.facetedCollisionSurfaceAt(p.x+dx,p.z+dz).height));
        }
        if(variation>=best)continue;
        best=variation;start={p.x,(water?terrain.waterLevel:surface)-*floor-.06f,p.z};
    }
    demand(best!=std::numeric_limits<float>::max(),"No contact site in installed terrain");
    ObjectNode* target=nullptr;
    V3 motion{0,-1,6};
    if(obstacle){
        const bool vehicle=medium=="vehicle";
        auto topFace=[&](ObjectNode& node,CollisionGeometryCache& cache)->std::optional<V3>{
            const auto r=node.boundingRadius(traversal);
            if(!(r>2&&r<70))return {};
            auto* faces=cache.getFaces(objectFaceCollisionLod(plane.boundingRadius(traversal),false),traversal);
            if(!faces)return {};
            const auto center=node.worldPosition();
            const std::vector<float> xs{0.f,-1.f,1.f};
            std::vector<float> zs=xs;
            if(medium=="scenery"){zs.clear();for(float z=-r;z<r;z+=.25f)zs.push_back(z);}
            for(float x:xs)for(float z:zs){
                const auto hit=faces->query(node.worldTransform(),center+V3{x,r+1,z},V3{0,-2*r-2,0},1);
                if(hit&&hit->normal.y>(vehicle?.25f:.90f)&&hit->point.y>terrain.facetedCollisionSurfaceAt(hit->point.x,hit->point.z).height+5)
                    return hit->point;
            }
            return {};
        };
        std::optional<V3> face;
        if(vehicle){
            net::ServerCreateObjectEvent::Transform pose{{start.x,300,start.z},{}};
            const auto* peerType=std::getenv("OPENBF42_AUDIT_AIR_PEER178");
            const auto model=level.runtime().objects().find(peerType?peerType:"M3A1");
            demand(bool(model),"Selected contact peer is missing from this mod");
            world.applyEvent(net::ServerCreateObjectEvent{model->id(),51031,pose});
            target=world.network().objects().at(51031);
            net::NetworkGhostBatch joined;joined.simulationFrame=399;
            joined.records.push_back({net::NetworkGhostRecord::Action::Update,51031,true,driverfixture::drivingSnapshot(world,actors,51031,false)});
            world.applyGhosts(joined);
            level.worldObjects().drainGrid();
            face=topFace(*target,actors.owner(*target)->dynamicResponse()->cache);

        }else for(const auto& entry:level.identities().allRegisteredObjects()){
            auto* node=entry.second;if(node->parent||(node->flags&0x201)!=0x200)continue;
            auto* part=actors.groundCollisionOwner(*node);
            if(!part||!part->response()||part->dynamicPhysics())continue;
            face=topFace(*node,part->response()->cache);if(face){target=node;break;}
        }
        demand(bool(face),"No authored target roof for an aircraft contact");
        auto* lod=actors.owner(plane)->dynamicResponse()->cache.getVertices(0,traversal);
        const auto* points=lod&&lod->selectedVertices?lod->selectedVertices():nullptr;
        demand(points&&!points->empty(),"Aircraft hull lacks collision vertices");
        const auto lowest=std::min_element(points->begin(),points->end(),[](const auto& a,const auto& b){return a.position.y<b.position.y;});
        start=*face-lowest->position+V3{0,.01f,0};motion={0,-2,0};
        level.worldObjects().drainGrid();
    }
    const auto targetPose=target?target->worldTransform():matrix_identity_float4x4;
    flightfixture::correct(world,id,400,firstSequence-1,start,motion);
    const auto& queue=world.localPlayer()->identity().actions();
    std::vector<ObjectNode*> responders;
    const auto collect=[&](auto& self,ObjectNode& node)->void{
        if(node.flags&1)return;
        auto* part=actors.owner(node);
        if(part&&part->dynamicResponse())responders.push_back(&node);
        for(auto* child=actors.child(node);child;child=child->sibling)
            if(child->templateClass!=0xc4c2&&child->templateClass!=0x9493)self(self,*child);
    };
    collect(collect,plane);
    unsigned contacts=0,wet=0,moving=0,updates=0,hullHits=0;
    float maxError=0,maxCameraError=0;unsigned uncorrectedFrames=0,maxUncorrectedFrames=0;
    auto prior=plane.worldPosition();
    for(unsigned i=0;i<50;++i){
        world.beginClientFrame(dt,1,0,[&]{
            if(recording||i<4||i%2||i==18)return;
            const unsigned k=i-4;
            deliver(world,id,k,firstSequence+k,trial.authority[k].correction);
            if(i%14==0)deliver(world,id,k,firstSequence+k,trial.authority[k].correction);
            ++updates;
        });
        AiPlayerInput controls;controls.enabled=1u<<3;controls.values[3]=.35f;
        auto& actions=world.localPlayer()->identity().actions();const auto& action=actions.add(originalAiPlayerAction(controls));
        world.applyLocalStationInput(originalServerActionInput(action.payload),dt);world.updateControlledObjects(dt);
        world.updateVehicleSprings(dt);world.predictSimulationObjects();world.updateAircraftParts(dt);
        if(target&&i<4){
            level.worldObjects().drainGrid();
            const auto body=readRemoteVehicleBody175(plane,*actors.owner(plane)->dynamicPhysics());
            for(auto* node:responders){
                auto* part=actors.owner(*node);
                if(!(node->flags&0x200))continue;
                VehicleResponse hits(part->dynamicResponse()->permanentGrip());
                actors.gatherGroundScenery(*node,*part,hits,body,[](uint32_t){return ContactMaterial{};});
                hullHits+=hits.contacts.count;
            }
        }
        world.solveVehicleWheels();
        world.advanceSimulationTick();
        const auto position=plane.worldPosition();
        if(simd_distance(position,prior)>.00001f)++moving;
        prior=position;
        for(auto* node:responders){
            auto* part=actors.owner(*node);if(part->dynamicResponse()->intersectsTerrain)++contacts;
            if(auto* ph=part->dynamicPhysics();ph&&ph->underwater>0)++wet;
        }
        M4 cam;demand(world.cameraTransform(cam,0,false),"Pilot lost its seat camera on contact");
        if(recording){
            const auto* body=actors.owner(plane)->dynamicPhysics();
            trial.authority.push_back({plane.worldTransform(),cam,body->rotationalSpeed,body->linear.velocity,encode(world,plane,id,i,0x3ef),{},{}});
        }else{
            const float e=simd_distance(position,trial.authority[i].hull.columns[3].xyz);
            uncorrectedFrames=e>.03f?uncorrectedFrames+1:0;
            maxUncorrectedFrames=std::max(maxUncorrectedFrames,uncorrectedFrames);
            maxError=std::max(maxError,e);
            maxCameraError=std::max(maxCameraError,simd_distance(cam.columns[3].xyz,trial.authority[i].camera.columns[3].xyz));
        }
    }
    std::cout<<"Pilot "<<actors.owner(plane)->definition()->name<<" "<<medium<<" at "<<start.x<<","<<start.z
        <<" moved="<<moving<<" contactSamples="<<contacts<<" wetSamples="<<wet<<" distance="<<simd_distance(prior,start)
        <<" hullHits="<<hullHits<<" corrections="<<updates<<" maxPositionError="<<maxError<<" maxCameraError="<<maxCameraError<<std::endl;
    if(target)demand(simd_equal(target->worldTransform(),targetPose),"Aircraft prediction moved the contacted target");
    demand(moving>40&&(obstacle?hullHits:water?wet:contacts)>0,"Pilot motion or authored aircraft contacts missing");
    if(!recording){
        demand(updates>=20&&queue.size()<8,"Aircraft lost numbered contact confirmations");
        if(medium=="ledge"){
            // The authored face boundary can select a different collision on
            // a quantized pose. Measure the transient and verify recovery.
            demand(maxUncorrectedFrames<=1&&uncorrectedFrames==0,"Ledge contact did not converge with the next confirmation");
        }else demand(maxError<.03f&&maxCameraError<.03f,"Aircraft contact replay diverged");
    }
}
}
