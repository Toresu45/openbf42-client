// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "gameplay_audio.hpp"
#include "scene_animation.hpp"
#include <set>
namespace bf {
class JeepLiveWorld;
struct AreaSoundDefinition {
    std::vector<V2> points;
    float radius=0;
    V3 low={0,0,0},high={0,0,0};
    bool radiusSet=false;
    void setTriggerRadius(float);
    void addLinePoint(V2);
    static AreaSoundDefinition load(const SceneObject&);
};
struct AreaSoundSample {
    enum class Action {Unchanged,Stop,Play} action=Action::Unchanged;
    M4 pose=matrix_identity_float4x4;
};
// AreaObject uses ObjectManager's retained render camera and world translation,
// not the listener's newly evaluated camera, object rotation, or mesh bounds.
AreaSoundSample originalAreaSoundSample(const AreaSoundDefinition&,V3 object,V3 camera);
struct AmbientSoundBinding {
    uint64_t owner=0,objectId=0;
    std::string performance;
    std::optional<AreaSoundDefinition> area;
    bool rotation=false;
};
struct AmbientSoundCatalog {
    std::vector<AmbientSoundBinding> objects;
    std::set<std::string> vehiclePerformances;
    std::string environment;
    std::vector<std::string> issues;
    static AmbientSoundCatalog load(Vfs&,const Scene&,GameplaySoundBank&,const VehicleModels* vehicles=nullptr);
};
class AmbientSoundState {
    AmbientSoundCatalog catalog;
    const Scene& scene;
    bool initialized=false;
    float soundClock=0;
    struct VehicleSource {size_t model,node;uint64_t owner;};
    std::vector<VehicleSource> vehicleSources;
    size_t vehiclesSeen=0;
    static constexpr uint64_t vehicleOwnerBase=0xa200000000000000ULL;
    uint64_t nextVehicleOwner=vehicleOwnerBase;
    void initialize(GameplaySoundScene&);
public:
    AmbientSoundState(AmbientSoundCatalog,const Scene&);
    void reset(){initialized=false;soundClock=0;vehicleSources.clear();vehiclesSeen=0;nextVehicleOwner=vehicleOwnerBase;}
    void frameVehicles(const JeepLiveWorld&,GameplaySoundScene&);
    // Once in original object frame phase, using prior renderWorld camera.
    void frame(V3 objectManagerCamera,GameplaySoundScene&);
    // Normal-frequency RotationalBundle writes modifier0 before sound update.
    void sampleRotations(const SceneAnimation&,GameplaySoundScene&);
    // SoundSetup cadence, immediately before listener/patch manager update.
    void audio(float seconds,std::optional<bool> environmentEnabled,GameplaySoundScene&);
    void updateEnvironment(float seconds,std::optional<bool> environmentEnabled,GameplaySoundScene&);
    const AmbientSoundCatalog& definition() const{return catalog;}
};
}
