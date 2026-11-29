// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include "scene.hpp"
#include "ai_bot_projectile_slots.hpp"
namespace bf {
// FireCorrectionData at BotMain+170, not the separate BotMemory class. The
// projectile memory is the SAME storage used by originalAiExecuteBotPlan.
struct AiBotFireCorrection {
    explicit AiBotFireCorrection(AiBotProjectileMemory&);
    AiBotProjectileMemory& projectile;
    bool field04=true;
    std::optional<bool> firing; // byte6 is unwritten by constructor
    std::optional<uint32_t> projectileId; // +0, IObject ID passed to event_firing
    V3 firePosition{},lastMiss{},direction{},correction{},predicted{};
    std::optional<float> field48;
    std::optional<ObjectNode*> targetObject;
};
struct AiBotFiringState {
    uint32_t target=UINT32_MAX;
    std::optional<float> targetTime; // constructor leaves +200 unwritten
    float lastFireTime=0,hadPrecisionTime=-0x1.fffffep+127f;
};
// AICollisionHandler's tracked bot-projectile slot. Removal clears these two
// bytes only; projectile lifetime and traversal are separate existing systems.
struct AiBotTrackedProjectile {bool active=false,passed=false;};
void originalAiRemoveTrackedBotProjectile(AiBotTrackedProjectile&);
struct AiBotFiringServices {
    std::function<double()> time;
    // Resolve the exact Information generation, then AIObject::getObject.
    // Invalid generations return nullptr. Known is allowed, not unwrapped to
    // a guessed different handle. This getter intentionally returns the object.
    std::function<ObjectNode*(uint32_t)> resolveObject;
    std::function<void()> removeTrackedProjectile;
};
void originalAiSetFiringTarget(AiBotFiringState&,AiBotFireCorrection&,uint32_t,
    const AiBotFiringServices&);
// event_firing writes tracking admission and returns the retained predicted
// point even when tracking is declined. It does not itself create a projectile.
const V3& originalAiEventFiring(AiBotFiringState&,AiBotFireCorrection&,
    bool& track,uint32_t projectileId,V3 firePosition,const std::function<double()>& time);
void originalAiShotContact(AiBotFireCorrection&,AiBotProjectileSlots&,unsigned bot,uint32_t projectileId,
    ObjectNode* hit,V3 point,bool objectHit,const std::function<double()>& aiTime);
void originalAiShotTimeout(AiBotFireCorrection&,AiBotProjectileSlots&,unsigned bot,uint32_t projectileId);
V3 originalAiCorrectAim(AiBotFireCorrection&,float lastFireTime,
    const std::function<double()>& time);
void originalAiRecordAim(AiBotFireCorrection&,V3 direction,std::optional<V3> predicted);
struct AiSpottedObject;
// createPlan695c6c..88, AFTER actual target/Physical/Spotted admission and its
// intervening getters. Does not replace those gates or select a firing state.
void originalAiInitializeFireObservation(AiSpottedObject&);
}
