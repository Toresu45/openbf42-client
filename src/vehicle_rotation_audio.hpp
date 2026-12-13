// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_engine_audio.hpp"
namespace bf {
// Authored RotationalBundle sounds use the shared continuous sound mixer.
// Discovery follows component types and scripts, independently of vehicle names.
struct VehicleRotationSounds {
    std::vector<VehicleEngineSoundBinding> bindings;
    std::vector<std::string> issues;
    std::vector<std::string> notes; // Original missing references/ignored SSC commands.
    static VehicleRotationSounds load(Vfs&,const VehicleModels&,GameplaySoundBank&);
    std::vector<std::shared_ptr<const VehicleSoundScript>> definitions() const;
    std::vector<EngineSoundInput> inputs(const JeepLiveWorld&) const;
};
}
