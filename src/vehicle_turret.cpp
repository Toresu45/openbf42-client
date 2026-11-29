// SPDX-License-Identifier: GPL-3.0-or-later
#include "vehicle_turret.hpp"
#include <string_view>
#include <charconv>
#include "collision_transform.hpp"
#include "console_reused_float.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
V3 originalContinuousRotationVector(const std::string& text) {
    const auto axes=originalConsoleReusedFloatComponents<3>(text,"continousRotationSpeed");
    return {axes[0],axes[1],axes[2]};
}
namespace {
float scalar(const VehicleNode& n,const char* key,float fallback){return n.properties.count(key)?n.scalar(key):fallback;}
V3 vector(const VehicleNode& n,const char* key,V3 fallback){return n.properties.count(key)?n.vector(key):fallback;}
}
VehicleTurretInput VehicleTurretInput::sample(const AiPlayerInput& packet) {
    // getInput 0x88d348 and its inline copies in 0x192dc4 preserve the
    // enabled channel's float without a digital threshold or clamping.
    return {packet.get(3),packet.get(0),packet.get(1),packet.get(2),
        packet.get(4),packet.get(5),packet.get(8),packet.get(23),packet};
}
unsigned VehicleTurretInput::channel(const std::string& binding) {
    const auto key=canonical(binding);
    if(key.empty())return 55;
    unsigned id;
    const auto end=key.data()+key.size();
    const auto parsed=std::from_chars(key.data(),end,id);
    if(parsed.ec==std::errc{} && parsed.ptr==end && id<=55)return id;
    if(auto value=namedChannel(key))return *value;
    throw std::runtime_error("Unrecovered rotational input binding: "+binding);
}
std::optional<unsigned> VehicleTurretInput::namedChannel(const std::string& binding) {
    const auto key=canonical(binding);
    // io::Module::init registers the console constants independently of the AI
    // stream enum reader. NumInput and None both denote the sentinel.
    static constexpr std::array<std::string_view,56> names{{
        "c_piyaw", "c_pipitch", "c_piroll", "c_pithrottle",
        "c_pimouselookx", "c_pimouselooky", "c_picamerax", "c_picameray",
        "c_pifire", "c_piaction", "c_piuse", "c_pimouselook",
        "c_piwalk", "c_pirun", "c_pimenuselect1", "c_pimenuselect2",
        "c_pimenuselect3", "c_pimenuselect4", "c_pimenuselect5", "c_pimenuselect6",
        "c_pimenuselect7", "c_pimenuselect8", "c_pimenuselect9", "c_pialtfire",
        "c_pireload", "c_pidrop", "c_pitogglecameramode", "c_pitogglecamera",
        "c_pilie", "c_picrouch", "c_picameramode1", "c_picameramode2",
        "c_picameramode3", "c_picameramode4", "c_piradio1", "c_piradio2",
        "c_piradio3", "c_piradio4", "c_piradio5", "c_piradio6",
        "c_piradio7", "c_piradio8", "c_piscreenshot", "c_pitooltip",
        "c_pisayall", "c_pisayteam", "c_pinextitem", "c_piprevitem",
        "c_picommunication", "c_pishowscoreboard", "c_pimap", "c_pizoommap",
        "c_pishowmapvote", "c_pivoteyes", "c_pivoteno", "c_pinone"
    }};
    if(key=="c_pinuminput")return 55;
    const auto found=std::find(names.begin(),names.end(),key);
    if(found!=names.end())return unsigned(found-names.begin());
    return {};
}
float VehicleTurretInput::value(unsigned id) const {
    // The selected camera may filter movement/look after packet decoding.
    switch(id){
        case 0:return yaw;
        case 1:return pitch;
        case 2:return roll;
        case 3:return throttle;
        case 4:return lookX;
        case 5:return lookY;
        case 8:return fire;
        case 23:return alternateFire;
        default:return packet.get(id);
    }
}
float VehicleTurretInput::value(const std::string& binding) const {return value(channel(binding));}
VehicleTurret VehicleTurret::load(const VehicleNode& n) {
    demand(n.type=="rotationalbundle","Expected original RotationalBundle");
    demand(n.parent>=0,"Root RotationalBundle updates require the original parent gate");
    VehicleTurret out;out.authored=n.relative;
    out.lesserYawAtSpeed=originalLesserYawAtSpeed(n);
    out.pivot=vector(n,"setpivotposition",V3{0,0,0});
    out.automaticReset=scalar(n,"setautomaticreset",0)!=0;
    out.rememberExcess=scalar(n,"rememberexcessinput",scalar(n,"setrememberexcessinput",0))!=0;
    const auto low=vector(n,"setminrotation",V3{0,0,0}),high=vector(n,"setmaxrotation",V3{0,0,0}),
        speed=vector(n,"setmaxspeed",V3{1,1,1}),acc=vector(n,"setacceleration",V3{.1f,.1f,.1f}),
        // makeScript 0x198fe0 serializes fields +0x1cc..1d4 under this
        // misspelled retail command (e.g. Hatsuzuki's continuously rotating radar).
        constant=n.properties.count("setcontinousrotationspeed")?originalContinuousRotationVector(n.properties.at("setcontinousrotationspeed")):vector(n,"setconstantrotation",V3{0,0,0});
    const char* keys[]={"setinputtoyaw","setinputtopitch","setinputtoroll"};
    for(unsigned i=0;i<3;++i) {
        demand(low[i]<=high[i],"Invalid original rotational limits");
        out.axes[i]={low[i],high[i],speed[i],acc[i],constant[i],0,0};
        auto found=n.properties.find(keys[i]);
        if(found==n.properties.end())continue;
        try{out.bindings[i]=VehicleTurretInput::channel(found->second);}
        catch(const std::exception& error){throw std::runtime_error(n.source+":"+std::to_string(n.sourceLine)+": "+n.name+"."+keys[i]+": "+error.what());}
    }
    return out;
}
void VehicleTurret::input(const VehicleTurretInput& in,bool critical) {
    // 0x192dc4: Armor critical flag +0xf6 scales the sampled channels by
    // DOUBLE_007e6c90 (0.2), fmul followed by frsp, before axis integration.
    for(unsigned i=0;i<3;++i) {
        float value=in.value(bindings[i]);demand(std::isfinite(value),"Invalid turret input");
        sampled[i]=critical?float(.2*double(value)):value;
    }
}
float originalRotationSoundSpeed(V3 speeds,V3 constantSpeeds,bool allClipped){
    if(allClipped)return 0;
    auto magnitude=simd_abs(speeds)+simd_abs(constantSpeeds);
    return std::max(std::max(magnitude.y,magnitude.x),magnitude.z);
}
M4 VehicleTurret::update(float seconds,std::optional<V3> rootVelocity) {
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid turret update interval");
    auto pose=[&]{return originalMatrixMultiply(originalMatrixMultiply(placementTransform(pivot,V3{0,0,0}),
        placementTransform(V3{0,0,0},angles())),authored);};
    if(firstUpdate)published=pose();
    soundEvaluated=std::any_of(axes.begin(),axes.end(),[](const auto& a){return a.maxSpeed!=0;});
    if(soundEvaluated)applyOriginalLesserYaw(axes[0].angle,lesserYawAtSpeed,rootVelocity);
    // 0x190f58..70 snapshots AFTER attenuation. Attenuation alone changes
    // stored yaw but does not publish a transform or set the pose flags.
    const auto old=angles();
    // Runtime byte+0x149 is set before enabled-axis processing. Each helper
    // clears it only for an unbounded axis or an angle within inclusive limits.
    bool allClipped=true;
    for(unsigned i=0;i<3;++i) {
        auto& axis=axes[i];
        // The dispatch gate precedes calculateAndClipAngle's early return,
        // remembered-input processing and angle clipping.
        if(axis.maxSpeed==0||(axis.acceleration==0&&axis.constantRotation==0))continue;
        float remainder=excess[i];
        float value=originalVehicleAxisInput(sampled[i],rememberExcess,remainder);excess[i]=remainder;
        // The helper returns its pre-clipping angle for the sound producer's
        // inclusive-limit test; reset mode does not integrate constant speed.
        const float unclipped=automaticReset?axis.updateResetting(value,seconds):axis.update(value,seconds);
        if((axis.minimum==0&&axis.maximum==0)||(unclipped>=axis.minimum&&unclipped<=axis.maximum))allClipped=false;
    }
    if(soundEvaluated) {
        // 0x1931b0..193228 evaluates pitch, then yaw, then roll: each is the
        // SUM of magnitudes, so opposing constant/input rotation does not cancel.
        soundSpeed=originalRotationSoundSpeed(V3{axes[0].speed,axes[1].speed,axes[2].speed},
            V3{axes[0].constantRotation,axes[1].constantRotation,axes[2].constantRotation},allClipped);
    }
    const bool rotated=simd::any(old!=angles());
    changed=firstUpdate||rotated;firstUpdate=false;
    if(rotated)published=pose();
    return published;
}
}
