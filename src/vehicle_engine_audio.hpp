// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "gameplay_audio.hpp"
namespace bf {
class JeepLiveWorld;
// One binding per authored Engine sound performance. No vehicle or map names
// participate in discovery; repeated instances share scripts and PCM samples.
struct VehicleEngineSoundBinding {
    size_t model,node;
    std::string performance;
    bool attachToListener=false;
    std::shared_ptr<const VehicleSoundScript> script;
};
struct VehicleEngineSounds {
    std::vector<VehicleEngineSoundBinding> bindings;
    std::vector<std::string> issues;
    std::vector<std::string> notes; // Original rejected SSC commands, with source/line.
    static VehicleEngineSounds load(Vfs&,const VehicleModels&,GameplaySoundBank&);
    std::vector<std::shared_ptr<const VehicleSoundScript>> definitions() const;
    std::vector<EngineSoundInput> inputs(const JeepLiveWorld&) const;
};
}
