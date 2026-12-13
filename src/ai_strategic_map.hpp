// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_clock.hpp"
#include "ai_strategy.hpp"
#include "ai_strategic_runtime.hpp"
#include <optional>

namespace bf {
class AiEnvironmentRuntime;
class AiInformationHandles;

// Static initialization of the shared StrategicMap.cpp modifier object.
struct AiTemperatureTreeModifiers {
    std::array<float,377> values;
    AiTemperatureTreeModifiers() { values.fill(1.f); }
};
const AiTemperatureTreeModifiers& originalAiDefaultTemperatureTreeModifiers();

struct AiStrategicMapUpdateSources {
    AiPerformanceCounter performance;
    // Each individual grid lookup reloads the published environment.
    std::function<AiEnvironmentRuntime*()> environment;
    const AiInformationHandles* handles=nullptr;
    std::function<uint32_t(void*)> informationTypes;
    std::function<double(void*)> security;
    // SAI virtual +3c, reached only after the per-square phases finish.
    std::function<void(AiStrategyValues&,AiStrategyValues&)> updateStates;
    std::function<AiAreaInformation(void*)> information;
    std::function<AiSpawnWorldPosition(void*)> position;
    std::function<float(void*)> basicTemperature, mobileMaxSpeed;
    std::function<void(void*,float)> setTemperature;
    std::function<int()> battleStrengthCount,strategicStrengthCount;
    std::function<bool(int)> friendly,enemy;
    // AIObject::getPlugIn(Physical), only for the ITControlpoint branch.
    std::function<void(void*)> queryControlPointPhysical;
};

class AiStrategicSideMap {
public:
    using Point=std::array<float,2>;
    using SquareTree=std::array<float,10>;
    AiStrategicSideMap(int team,int width,int height,Point minimum,Point maximum,
                       const AiTemperatureTreeModifiers* modifiers=nullptr);
    int width()const { return width_; }
    int height()const { return height_; }
    int team()const { return team_; }
    Point minimum()const { return minimum_; }
    Point maximum()const { return maximum_; }
    Point cellSize()const { return cellSize_; }
    float radius()const { return radius_; }
    // No store at +3c occurs in the constructor.
    const auto& fastThreshold()const { return fastThreshold_; }
    void setFastThreshold(float value){ fastThreshold_=value; }
    const auto* modifiers()const { return modifiers_; }
    void setModifiers(const AiTemperatureTreeModifiers* value){ modifiers_=value; }
    unsigned updatePhase()const { return phase_; }
    int32_t resumeIndex()const { return resume_; }
    unsigned activeBuffer()const { return active_; }
    const AiStrategyValues& friendlyStates()const { return buffers_[active_].friendly; }
    const AiStrategyValues& enemyStates()const { return buffers_[active_].enemy; }
    int statusAt(size_t cell)const;
    const SquareTree& squareAt(size_t cell)const;
    bool update(float budget,const AiStrategicMapUpdateSources&);

private:
    struct Buffer {
        // Five scalar planes at +44/+4c/+54/+5c/+64, then +80.
        std::array<std::unique_ptr<float[]>,6> scalar;
        std::unique_ptr<int[]> status;
        std::unique_ptr<SquareTree[]> squares;
        AiStrategyValues friendly,enemy;
    };
    int team_,width_,height_;
    Point minimum_,maximum_,cellSize_;
    size_t cells_;
    float radius_;
    const AiTemperatureTreeModifiers* modifiers_;
    std::optional<float> fastThreshold_;
    std::array<Buffer,2> buffers_;
    std::unique_ptr<float[]> smoothingScratch_;
    std::vector<uint32_t> information_;
    std::array<std::unique_ptr<uint8_t[]>,2> occupancy_;
    unsigned active_=0,phase_=0;
    int32_t resume_=0;
    bool interrupted_=false;
    void updateInformation(void*,Buffer&,const AiStrategicMapUpdateSources&);
    bool advance(float budget,const AiStrategicMapUpdateSources&);
};
}
