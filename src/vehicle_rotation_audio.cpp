// SPDX-License-Identifier: GPL-3.0-or-later
#include "vehicle_rotation_audio.hpp"
#include "jeep_live.hpp"
#include <set>
namespace bf {
VehicleRotationSounds VehicleRotationSounds::load(Vfs& v,const VehicleModels& models,GameplaySoundBank& bank) {
    VehicleRotationSounds out;
    std::map<std::string,std::shared_ptr<const VehicleSoundScript>> scripts;
    std::set<std::string> failed;
    for(size_t model=0;model<models.vehicles.size();++model)for(size_t node=0;node<models.vehicles[model].nodes.size();++node) {
        if(models.vehicles[model].variantTrees)continue;
        const auto& component=models.vehicles[model].nodes[node];if(component.type!="rotationalbundle")continue;
        for(const auto& path:component.soundScripts) {
            if(!scripts.count(path)&&!failed.count(path))try {
                // Retain absent retail references as silence. Do not guess a
                // similarly named recording/script in another vehicle folder.
                if(!v.contains(path)){failed.insert(path);out.notes.push_back("Missing original rotation script: "+path);continue;}
                size_t issueCount=bank.issues.size();bank.load(v,path,"");
                for(size_t i=issueCount;i<bank.issues.size();++i){
                    if(originalSoundCommandDiagnostic(bank.issues[i]))out.notes.push_back(bank.issues[i]);
                    else throw std::runtime_error(bank.issues[i]);
                }
                scripts[path]=std::make_shared<VehicleSoundScript>(VehicleSoundScript::fromPerformance(bank.performances.at(path)));
            }catch(const std::exception& e){failed.insert(path);out.issues.push_back(path+": "+e.what());}
            if(failed.count(path))continue;
            bool attach=component.properties.count("setattachtolistener")&&component.scalar("setattachtolistener")!=0;
            out.bindings.push_back({model,node,path,attach,scripts.at(path)});
        }
    }
    return out;
}
std::vector<std::shared_ptr<const VehicleSoundScript>> VehicleRotationSounds::definitions() const {
    std::vector<std::shared_ptr<const VehicleSoundScript>> out;out.reserve(bindings.size());
    for(const auto& binding:bindings)out.push_back(binding.script);return out;
}
std::vector<EngineSoundInput> VehicleRotationSounds::inputs(const JeepLiveWorld& world) const {
    std::vector<EngineSoundInput> out;out.reserve(bindings.size());
    for(const auto& binding:bindings) {
        auto& body=world.dynamics(binding.model);const auto modifier=body.rotationSoundModifier(binding.node);
        auto pose=body.graph.nodes.at(binding.node)->object.worldTransform();
        const auto owner=body.graph.modelIndex.controlOwner(binding.node);
        const bool attach=binding.attachToListener&&owner&&world.occupiedControlNode()==owner&&
            world.drivenModel()==binding.model&&world.firstPersonVehicleCamera();
        EngineSoundInput input{modifier&&*modifier>0,modifier.value_or(0),pose.columns[3].xyz,body.body.linear.velocity,pose,attach};
        input.producer=EngineSoundInput::Producer::Rotation;input.sample=modifier.has_value();input.removed=body.removed();out.push_back(input);
    }
    return out;
}
}
