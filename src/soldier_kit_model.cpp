// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_kit_model.hpp"
#include "soldier_kit_world.hpp"
#include "soldier_kit_geometry.hpp"
#include "animated_bundle_model.hpp"
#include "vehicle_model.hpp"
#include "collision_transform.hpp"
namespace bf {
M4 soldierRigidPartRoot(const M4& bone) {
    // BFSoldier0xd32b8..d3930 multiplies bone.absolute by the fixed
    // diag(-1,1,-1,1) mesh basis0x98cad0, then overwrites child.relative.
    return originalMatrixMultiply(animatedBundleBoneBasis(),bone);
}
namespace {
void require(bool ok,const std::string& reason){if(!ok)throw std::runtime_error(reason);}
}

SoldierKitVisualModel::SoldierKitVisualModel(Vfs& assets,const SoldierKitDefinition& kit) {
    const auto geometry=kit.worldGeometry&&kit.worldGeometry->declarations?kit.worldGeometry->declarations:SoldierKitGeometryCatalog::load(assets);
    for(size_t slot=0;slot<kit.kitParts.size();++slot){
        const auto& worn=kit.kitParts[slot];
        for(unsigned i=0;i<std::max(1u,worn.variants);++i){
            const auto name=worn.variants?worn.base+std::to_string(i+1):worn.base;
            const auto provider=kit.kitPartDefinitions.find(canonical(name));
            require(provider!=kit.kitPartDefinitions.end(),kit.source+": Missing KitPart provider: "+name);
            const auto& object=provider->second;
            const auto location=object.source+":"+std::to_string(object.sourceLine)+": "+name+": ";
            require((object.type=="kitpart"||object.type=="activekitpart")&&object.copyLinksCount==0,
                location+"Unsupported KitPart skeleton binding (class="+object.type+
                ", copyLinksCount="+std::to_string(object.copyLinksCount)+")");
            require(!object.bone.empty(),location+"KitPart lacks an authored bone");
            auto addMesh=[&](const std::string& geometryName,M4 attachment){
                if(geometryName.empty())return;
                auto geometryFound=geometry->definitions.find(geometryName);
                require(geometryFound!=geometry->definitions.end(),location+"KitPart geometry declaration not in mounted object declarations: "+geometryName);
                const auto& g=geometryFound->second;require(g.type=="standardmesh"&&!g.file.empty(),location+"Unrecovered KitPart geometry class: "+g.type);
                SoldierKitVisualPart part;part.name=name;part.attachment=attachment;part.wornSlot=slot;part.visible=!worn.variants;part.source=object.source;part.bone=object.bone;part.mesh=g.file;part.scale=g.scale;
                if(part.mesh.rfind("standardmesh/",0)!=0)part.mesh="standardmesh/"+part.mesh;
                if(std::filesystem::path(part.mesh).extension()!=".sm")part.mesh+=".sm";
                part.geometry=loadVehicleMesh(assets,part.mesh);parts.push_back(std::move(part));
            };
            addMesh(object.geometry,matrix_identity_float4x4);
            for(const auto& child:object.children){
                if(child.type=="simpleobject")addMesh(child.geometry,child.relative);
                else require(object.type=="activekitpart"&&child.type=="effectbundle",
                    location+"Unsupported worn KitPart child "+child.name+" ("+child.type+")");
            }
        }
    }
}
void SoldierKitVisualModel::update(const SkeletalPose& parent,const SoldierInventory* owner) {
    demand(parent.world.size()==parent.bones.size(),"Kit binding requires transformed soldier skeleton");
    for(auto& part:parts) {
        if(owner)part.visible=owner->wornPartNames().at(part.wornSlot)==part.name;
        if(!part.visible)continue;
        const int bone=parent.find(part.bone);demand(bone>=0,"Missing original KitPart bone");
        part.relative=originalMatrixMultiply(part.attachment,soldierRigidPartRoot(parent.world[size_t(bone)]));
    }
}
}
