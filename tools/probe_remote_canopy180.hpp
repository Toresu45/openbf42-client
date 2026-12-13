// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <iostream>
#include "collision_transform.hpp"
#include "remote_vehicle_correction176.hpp"
#include "object_soldier151.hpp"
#include "object_simple_owner136.hpp"
#include "remote_game_world.hpp"
namespace bf {
inline void checkRemoteCanopy180(RemoteGameWorld& world,ObjectNode& local,
        const std::function<void(const char*,ObjectNode&)>& capture={}){
    constexpr uint16_t id=56830;
    const V3 touchdown=local.worldPosition()+V3{3,0,0};
    const V3 site=touchdown+V3{0,14,14};
    const auto templateId=world.simpleOwner(local)->definition()->id();
    net::ServerCreateObjectEvent create;create.networkId=id;create.templateId=templateId;
    create.transform=net::ServerCreateObjectEvent::Transform{{site.x,site.y,site.z},{0,0,0}};
    world.applyEvent(create);
    auto& peer=*world.network().objects().at(id);
    auto* canopy=world.simpleOwner(peer)->soldier()->parachute;
    demand(canopy,"Airborne soldier fixture requires an installed parachute child");
    auto* bundle=world.simpleOwner(*canopy);
    const auto* mesh=bundle->geometryInstance();
    demand(mesh&&mesh->skinnedMesh&&mesh->boundSkeleton.lock().get()==bundle->skeleton(),
        "Parachute did not bind its independent skeleton");
    const auto visible=[&]{
        bool drawn=false;
        world.visitDisplayedMeshes([&](ObjectNode& part,const StandardMeshInstance&,const M4& pose){
            if(&part!=canopy)return;
            const auto expected=originalMatrixMultiply(canopy->relativeTransform(),world.displayTransform(peer));
            for(unsigned i=0;i<4;++i)demand(simd_distance(expected.columns[i],pose.columns[i])<.001f,
                "Airborne soldier and canopy drew with different transforms");
            drawn=true;
        });
        return drawn;
    };
    unsigned frame=500;
    const auto snapshot=[&](bool open,V3 position){
        net::NetworkBitWriter bits(128);bits.writeUnsigned(0x801,14);bits.writeBool(false);
        vehiclefixture176::writeVector(bits,position);bits.writeUnsigned(open?0x10:0,15);
        net::NetworkGhostBatch packet;packet.simulationFrame=++frame;
        packet.records.push_back({net::NetworkGhostRecord::Action::Update,id,true,{bits.bytes(),bits.bitSize()}});
        world.applyGhosts(packet);
    };
    demand(!visible(),"Undeployed parachute appears in the remote draw list");
    snapshot(true,site);
    world.updateLocalInfantryView(1.f/60);
    demand(visible()&&bundle->animationInstance()->name()=="OpenParachute","Opening parachute was not drawn");
    const auto positions=[&]{
        std::vector<V3> points;
        for(const auto& part:mesh->skinnedMesh->mesh.parts)for(const auto& vertex:part.vertices)points.push_back(vertex.position);
        return points;
    };
    const auto folded=positions();
    if(capture)capture("opening",*canopy);
    const auto start=mesh->skinnedMesh->revision();
    for(unsigned n=0;n<180;++n){
        if(n%12==0)snapshot(true,site+(float(n)/180)*(touchdown-site));
        world.updateLocalInfantryView(1.f/60);
    }
    const auto gliding=positions();size_t moved=0;
    for(size_t n=0;n<folded.size();++n)if(simd_distance(folded[n],gliding[n])>.001f)++moved;
    const auto result="Canopy after visual updates: state="+bundle->animationInstance()->name()+
        " flags="+std::to_string(canopy->flags)+" moved="+std::to_string(moved)+" pose="+std::to_string(mesh->hasSampledAnimationPose)+
        " revisions="+std::to_string(start)+"/"+std::to_string(mesh->skinnedMesh->revision());
    demand(visible()&&bundle->animationInstance()->name()=="IdleParachute"&&moved>0&&mesh->hasSampledAnimationPose&&
        mesh->skinnedMesh->revision()>start,result.c_str());
    const auto beforeDraw=mesh->skinnedMesh->revision();
    if(capture)capture("gliding",*canopy);
    demand(mesh->skinnedMesh->revision()==beforeDraw,"Painting the deployed canopy advanced animation");
    snapshot(false,touchdown);world.updateLocalInfantryView(1.f/60);
    demand(!visible(),"Remote parachute remained visible after landing");
    if(capture)capture("closed",*canopy);
    world.applyEvent(net::ServerDestroyObjectEvent{id});world.finishObjectUpdate();
    std::cout<<"Remote canopy: "<<moved<<" of "<<gliding.size()<<" skinned vertices moved from opening to glide; landing hid the mesh"<<std::endl;
}
}
