// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_clock.hpp"
#include "object_graph.hpp"
#include <cstdint>
#include <functional>
#include <list>
#include <optional>
#include <string>

namespace bf {
class AiBotMainOwner;
class AiPlayerOwner;
class AiInformationHandles;
class SoldierPlayerOwner;

// Bind actual LineRenderer/CircleRenderer ownership. Creation includes the
// real renderer's beginBlockCluster/createVertexBlock/endBlockCluster; these are
// not empty CPU records. Null is an established allocation failure, while a
// missing function is an unrecovered/reached dependency.
struct AiDebugRendererResources {
    std::function<void*(uint32_t,uint8_t)> createLine,createCircle;
    std::function<void(void*)> deleteLine,deleteCircle;
};
struct AiDebugLine {simd::float3 from,to;uint32_t color;float duration,born;};
struct AiDebugArea {
    std::list<simd::float3> points;uint32_t color=0;float duration=0,height=0;
    // Area submission appends before reading the clock. An interrupted clock
    // read must not manufacture the as-yet unwritten timestamp.
    std::optional<float> born;
};
struct AiDebugSphere {simd::float3 center;float radius;uint32_t color;float duration,born;};
struct AiDebugText {simd::float3 position;std::string text;uint32_t color;float duration,born;};
// Concrete debug state and lifetime/expiry behavior. Resource slots borrow
// the actual renderer allocations; explicit reset owns their replacement.
// This subgroup does not publish IAIDebugRenderer or implement drawing.
class AiDebugRendererState {
    friend class AiDebugRendererOwner;
    uint8_t enabled_=1;
    void* line_=nullptr;
    void* circle_=nullptr;
    bool resetFailed_=false;
    bool destroyed_=false;
    AiDebugRendererState(const AiDebugRendererResources&,
        const std::function<void(AiDebugRendererState&)>& beforeResources);
public:
    explicit AiDebugRendererState(const AiDebugRendererResources&);
    AiDebugRendererState(const AiDebugRendererState&)=delete;
    std::list<AiDebugLine> lines;
    std::list<AiDebugArea> areas;
    std::list<AiDebugSphere> spheres;
    std::list<AiDebugText> texts;
    uint8_t enabled()const{return enabled_;}
    void* lineResource()const{return line_;}
    void* circleResource()const{return circle_;}
    bool resetFailed()const{return resetFailed_;}
    bool destructionComplete()const{return destroyed_;}
    // Concrete derived destructor body: release/zero line, release/zero
    // circle, clear text/sphere/area/line. The enclosing published owner must
    // perform the original base-global clear afterwards. Explicit because
    // legacy retained-state probes do not own complete published lifetimes.
    void destroy(const AiDebugRendererResources&);
    void reset(const AiDebugRendererResources&);
    void setEnable(uint8_t,const AiDebugRendererResources&);
    // The callback resolves the actual published IAITimer on EACH call.
    void update(const std::function<double()>& publishedGameTime);
    void renderLine(simd::float3,simd::float3,uint32_t,float,const std::function<double()>&);
    void renderArea(const std::list<simd::float3>&,uint32_t,float height,float duration,const std::function<double()>&);
    void renderSphere(simd::float3,float,uint32_t,float,const std::function<double()>&);
    void renderText(simd::float3,const std::string&,uint32_t,float,const std::function<double()>&);
};

struct AiMainTailState {
    float renderStatsTimestamp=-0x1.fffffep+127f;
    uint32_t attachedBotIndex=0;
    uint8_t attachCamera=0;
    bool isRenderStatsEnabled(const AiMainClock&)const;
    // Only renderStats' entry write, not a claim to render the statistics.
    void recordStatsRenderEntry(const AiMainClock&);
    void setAttachCamera(uint8_t,const std::function<uint32_t()>& publishedBotCount);
    void attachCameraCycle(const std::function<uint32_t()>& publishedBotCount);
};
struct AiAttachedCameraObject {
    const void* identity=nullptr;
    std::function<void(const simd::float4x4&)> setAbsoluteTransformation;
    std::function<void(simd::float3)> setAbsolutePosition;
};
struct AiAttachedSelectedCamera {
    const void* identity=nullptr;
    // Empty optional is an established absent IObject interface.
    std::function<std::optional<AiAttachedCameraObject>()> queryObject;
};
struct AiMainAttachedCameraServices {
    std::function<AiBotMainOwner*(uint32_t)> registeredBot;
    std::function<const AiInformationHandles*()> informationHandles;
    std::function<ObjectNode*(void*)> informationObject;
    std::function<SoldierPlayerOwner*()> localPlayer;
    std::function<std::optional<AiAttachedSelectedCamera>(SoldierPlayerOwner&)> selectedCamera;
    // Original AIPlayer getter returns a BORROWED matrix. It remains live
    // through the radius query and destination transform setter, including
    // aliasing. A value-returning presentation camera is not a valid source.
    std::function<const simd::float4x4&(AiPlayerOwner&)> borrowedCameraTransformation;
    std::function<float(ObjectNode&)> boundingRadius;
};
struct AiMainTailServices {
    // Re-read Main+c4 at its null gate, setEnable and update call sites.
    std::function<AiDebugRendererState*()> currentDebugRenderer;
    AiDebugRendererResources debugResources;
    std::function<double()> publishedGameTime;
    AiMainAttachedCameraServices attachedCamera;
};
void originalAiUpdateAttachedCamera(AiMainTailState&,const AiMainAttachedCameraServices&);
void originalAiMainActionTail(AiMainTailState&,const AiMainClock&,const AiMainTailServices&);
}
