// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_plan.hpp"
#include "scene.hpp"
#include <optional>
#include <vector>
namespace bf {
class AiHandWeapon;
class AiFireWeapon;
using AiPlanCondition=std::function<bool(AiPlanContext&)>;
// Mutable original condition identity is retained when the callable is copied.
// Construction reads IAITimer even when the first evaluation restarts the timer.
AiPlanCondition originalAiTimeCondition(float period,bool fromPreviousDeadline,
    bool initiallyStarted,std::function<double()> time);
AiPlanCondition originalAiPositionCondition(V3 target,float radius,
    std::function<std::optional<V3>()> currentPosition);
// Original Pos2 stores world X/Z; vertical separation is not consulted.
std::function<bool()> originalAiPositionXZ(std::array<float,2> target,float radius,
    std::function<std::optional<V3>()> currentPosition);
AiPlanCondition originalAiPositionCondition(std::array<float,2> target,float radius,
    std::function<std::optional<V3>()> currentPosition);
AiPlanCondition originalAiOrCondition(std::vector<AiPlanCondition>);
AiPlanCondition originalAiAndCondition(std::vector<AiPlanCondition>);
AiPlanCondition originalAiNotCondition(AiPlanCondition);
// BAPConSharedCondition owns one producer and a bool initially false. Readers
// share only the saved result: evaluating a reader never evaluates the child.
struct AiSharedPlanCondition { AiPlanCondition evaluate,reader; };
AiSharedPlanCondition originalAiSharedCondition(AiPlanCondition);
// Providers resolve the original Information generation and its exact plugin
// getters. Enemy observations must use Known data, never live hidden state.
// An absent estimate means no Mobile plugin (original position fallback).
struct AiConditionObject {
    std::function<V3()> position,mobileEstimate;
    std::function<float()> health;
};
using AiConditionObjects=std::function<std::optional<AiConditionObject>(uint32_t)>;
AiPlanCondition originalAiObjectExistsCondition(uint32_t,AiConditionObjects);
AiPlanCondition originalAiObjectHealthCondition(uint32_t,float maximum,AiConditionObjects);
std::function<bool()> originalAiObjectDistanceTest(uint32_t handle,float maximum,bool estimated,bool horizontal,
    AiConditionObjects objects,std::function<uint32_t()> current);
AiPlanCondition originalAiObjectDistanceCondition(uint32_t,float maximum,bool estimated,
    bool horizontal,AiConditionObjects,std::function<uint32_t()> currentHandle);
AiPlanCondition originalAiObjectDistanceCondition(uint32_t,float minimum,float maximum,
    bool estimated,bool horizontal,AiConditionObjects,std::function<uint32_t()> currentHandle);
// Original variables are read at evaluation, including after weapon switching.
// This tests the first magazine, not total reserve rounds or getAmmo().
AiPlanCondition originalAiWeaponMagazineCondition(std::function<std::shared_ptr<AiFireWeapon>()>,
    std::function<int()> threshold,bool notEqual);
}
