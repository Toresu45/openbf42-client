// SPDX-License-Identifier: GPL-3.0-or-later
#include "vehicle_engine_audio.hpp"
#include "jeep_live.hpp"
#include <set>
namespace bf {
VehicleEngineSounds VehicleEngineSounds::load(Vfs& v,const VehicleModels& models,GameplaySoundBank& bank) {
    VehicleEngineSounds out;
    std::map<std::string,std::shared_ptr<const VehicleSoundScript>> scripts;
    std::set<std::string> failed;
    for(size_t model=0;model<models.vehicles.size();++model)for(size_t node=0;node<models.vehicles[model].nodes.size();++node) {
        // The live factory supplies the chosen hierarchy before binding indices.
        if(models.vehicles[model].variantTrees)continue;
        const auto& component=models.vehicles[model].nodes[node];if(component.type!="engine")continue;
        for(const auto& path:component.soundScripts) {
            if(!scripts.count(path)&&!failed.count(path))try {
                size_t issueCount=bank.issues.size();
                bank.load(v,path,"");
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
std::vector<std::shared_ptr<const VehicleSoundScript>> VehicleEngineSounds::definitions() const {
    std::vector<std::shared_ptr<const VehicleSoundScript>> out;out.reserve(bindings.size());
    for(const auto& binding:bindings)out.push_back(binding.script);return out;
}
std::vector<EngineSoundInput> VehicleEngineSounds::inputs(const JeepLiveWorld& world) const {
    std::vector<EngineSoundInput> out;out.reserve(bindings.size());
    for(const auto& binding:bindings) {
        auto& body=world.dynamics(binding.model);auto state=body.engineState(binding.node);
        auto pose=body.graph.nodes.at(binding.node)->object.worldTransform();
        auto pco=body.graph.modelIndex.controlOwner(binding.node);
        // Attachment belongs to the nearest occupied PCO, not every seat
        // sharing the same physical vehicle root.
        bool attach=binding.attachToListener&&pco&&world.occupiedControlNode()==pco&&world.drivenModel()==binding.model;
        EngineSoundInput input{state.running,state.rpm,pose.columns[3].xyz,body.body.linear.velocity,pose,attach};
        input.removed=body.removed();out.push_back(input);
    }
    return out;
}
}
