// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_cover_runtime.hpp"
#include "ai_known_information_world.hpp"
namespace bf {
using AiCoverPolygon=std::array<simd::float2,4>;
// PlanePolygon::fromTransform preserves list order/duplicates. Cover polygons
// have four entries; lift XZ with Y=0, transform forward, then project to XZ.
AiCoverPolygon originalAiTransformCoverPolygon(const AiCoverPolygon&,const simd::float4x4&);
// AIObjectCover slot0 creates the SAME IPICover (Information type1) for Real
// and Known parents. Each record owns a separately allocated world polygon;
// updates use the actual AIObject pose, not a Known position snapshot.
// Cover runtime, object, Information worlds and AI timer must outlive records.
// This supplies the Cover-present constructor path. Direct IPICover creation
// without a Cover object and common-knowledge AIObjectShared ownership remain
// separate original paths, not synthesized by this adapter.
class AiCoverInformation {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    explicit AiCoverInformation(AiCoverObject&);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&,std::function<double()> aiTime);
    std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t)>
        knownFactory(AiKnownInformationWorld&,std::function<double()> aiTime);
    std::function<std::optional<AiKnownOwnedPlugin>(AiKnownInformation&,uint32_t,uint32_t)>
        knownLinkedFactory(AiKnownInformationWorld&,std::function<double()> aiTime);
    bool initialized()const;
    size_t informationCount()const;
    bool hasInformation(const AiLiveInformation&)const;
    bool hasInformation(const AiKnownInformation&,uint32_t handle)const;
    const AiCoverPolygon& polygon(uint32_t handle)const;
    // Explicit no-argument IPICover::setTime: read actual AI timer first.
    // Ordinary parent updates invoke the float overload and do not read it.
    void refresh(uint32_t handle);
};
}
