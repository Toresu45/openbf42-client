// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include "collision_transform.hpp"
#include <array>
#include <memory>
#include <functional>
#include <optional>
namespace bf {
struct GameplaySoundPerformance;
struct SoundControls {float engine=0,speed=0,distance=0,time=0,release=-1,external1=0,acceleration=0;};
struct SoundEnvelope {
    enum class Source {Engine,Speed,Distance,Time,Release,External1,Acceleration} source=Source::Engine;
    bool linear=false,pitch=false;
    std::vector<float> parameters;
    float value(const SoundControls&) const;
};
struct SoundSample {
    uint32_t rate=0;std::vector<float> mono;
    // mono stores the left channel for a stereo recording. An empty right
    // channel retains the existing mono path; stereo assets are never downmixed.
    std::vector<float> right;
    static SoundSample decode(const std::vector<uint8_t>&);
};
struct SoundLayer {
    std::string path;bool loop=false,release=false,doppler=true;
    // SoundPatch::load counts this filename as a recording without allocating a tone.
    bool silentRecording()const{return path.find("/silence.wav")!=std::string::npos;}
    // SSC Stereo selects an original 2D buffer; it is independent of the
    // recording's channel count. Each new Load restores the 3D default.
    bool spatial=true;
    float volume=1,minDistance=0;int priority=0;
    std::string volumeGroup; // Empty/unregistered names resolve to Default.
    std::vector<SoundEnvelope> effects;
    std::shared_ptr<const SoundSample> sample;
    float randomPitchLow=0,randomPitchHigh=0;
    simd::float3 relativePosition={0,0,0};
    bool volumeTrigger=false,finishSample=false;
    float gain(const SoundControls&,float groupVolume=1) const;
    float pitch(const SoundControls&) const;
};
// Explicit HIGH profile in active gameplay. The original HUD supplies the
// Default group's saved master percentage separately from ITone's global gain.
// Menu is registered at one; frontend/pause state transitions remain separate.
struct SoundVolumeProfile {
    float global=.75f,defaultGroup=.75f,menuGroup=1;
    float group(const std::string& name) const {return name=="Menu"?menuGroup:defaultGroup;}
    float layer(const SoundLayer&,const SoundControls&) const;
};
struct VehicleSoundScript {
    std::vector<SoundLayer> layers;
    static VehicleSoundScript parse(const std::string&);
    static VehicleSoundScript load(Vfs&,const std::string& script);
    static VehicleSoundScript fromPerformance(const GameplaySoundPerformance&);
};
// Original Mac 3D buffer's horizontal pan table and distance rolloff. Audio
// output itself is native Core Audio; the old Sound Manager resampler is not
// reproduced or claimed sample-identical.
std::array<float,3> retailMacSoundSpatial(simd::float3 worldDelta,simd::float3 listenerLocal,float minDistance);
float retailMacSoundGain(float volume,float spatial,float pan);
uint32_t retailMacSoundFrequency(uint32_t sourceRate,float linearPitch);
struct EngineSoundInput {
    bool running=false;float rpm=0;simd::float3 position={0,0,0},velocity={0,0,0};
    std::optional<simd::float4x4> pose;
    bool attachToListener=false;
    // RotationalBundle shares SoundObject's continuous play/stop path, but
    // sends raw angular speed to modifier0 and never writes engine dive angle.
    enum class Producer {Engine,Rotation} producer=Producer::Engine;
    bool sample=true; // A skipped object update leaves prior sound controls intact.
    bool removed=false; // Destruction deletes buffers; ordinary stop releases them.
};
float engineSoundDiveAngle(const simd::float4x4&);
// Read-only diagnostics: active buffers with positive output gain. This does
// not classify recording contents or claim that every sample is nonzero.
struct SoundVoiceSnapshot {
    uint64_t owner=0;size_t instance=0,patch=0,layer=0;
    std::string performance,recording;
    float left=0,right=0,pitch=1;double cursor=0;bool loop=false;
};
class VehicleSoundScene {
    struct Voice {double cursor=0;bool active=false,played=false;float left=0,right=0,pitch=1,pitchTime=0,randomPitch=0;};
    struct Patch {bool active=false,running=false,attachToListener=false;SoundControls controls;std::vector<Voice> voices;simd::float3 previousVelocity={0,0,0};};
    std::vector<std::shared_ptr<const VehicleSoundScript>> scripts;
    std::vector<Patch> patches;
    std::function<uint32_t()> random;
    SoundVolumeProfile volumes;
    float clock=0;
public:
    // Explicit HIGH/44kHz retail quality profile, master volume 75 from the
    // installed default. No changes are made to the user's retail preferences.
    explicit VehicleSoundScene(VehicleSoundScript,size_t vehicles);
    VehicleSoundScene(std::vector<std::shared_ptr<const VehicleSoundScript>>,std::function<uint32_t()>,SoundVolumeProfile={});
    void update(float seconds,const std::vector<EngineSoundInput>&,const simd::float4x4& listener);
    void sampleEngines(const std::vector<EngineSoundInput>&);
    void updateAudio(float seconds,const std::vector<EngineSoundInput>&,const simd::float4x4& listener);
    void render(float* interleavedStereo,size_t frames,uint32_t sampleRate);
    void reset();
    void append(std::shared_ptr<const VehicleSoundScript>);
    void truncate(size_t);
    size_t activeVoices() const;
    std::vector<SoundVoiceSnapshot> audibleSources() const;
    const VehicleSoundScript& definition(size_t index=0) const{return *scripts.at(index);}
};
}
