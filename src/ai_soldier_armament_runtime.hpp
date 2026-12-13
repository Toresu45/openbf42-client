// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_weapon_template.hpp"
#include "ai_soldier_unit_runtime.hpp"
#include "vehicle_projectile_world.hpp"
namespace bf {
class SoldierInventory;
struct HandWeaponDeviationInput;
struct AiWeaponRefillCallbacks {
    std::function<void()> forwardReloadMessage,refillSound;
};
// Common IWeapon view used by Fire plans for HandFireArms and mounted FireArms.
class AiFireWeapon {
public:
    virtual ~AiFireWeapon()=default;
    virtual VehicleWeaponState& firearm() const=0;
    virtual const AiWeaponTemplate& definition() const=0;
    virtual bool ready() const=0;
    int ammunition() const{return firearm().totalAmmo();}
    int magazines() const{return ammunition()<0?-1:int(firearm().magazineCount());}
    const std::deque<int>& magazineRounds() const{return firearm().magazineAmmo();}
    float heat() const{return firearm().heat();}
    void setFakeFire(bool value){firearm().setFakeFire(value);}
};
// The component follows its item/Kit when dropped or picked up.
class AiHandWeapon : public AiFireWeapon {
    struct Impl;std::shared_ptr<Impl> impl;
    explicit AiHandWeapon(std::shared_ptr<Impl>);friend class AiHandWeaponWorld;
public:
    const HandWeaponState& item()const;
    VehicleWeaponState& firearm()const override;
    const AiWeaponTemplate& definition()const override;
    AiUnitWeapon& unit();
    bool ready()const override;
    float timeOfFiring()const;
    // WeaponFireArmReal+78/+7c forwards to this actual FireArms instance.
    // This flag does not implement the separate virtual hit/damage simulation.
    bool fakeFire()const;
    // WeaponFireArm::setBotSkill0x66ca3c, including immediate original
    // HandFireArms deviation update from the actual owning soldier input.
    void setBotSkill(float skill,float firingTargetTime,float targetPenalty,
        const HandWeaponDeviationInput& actualOwnerInput);
    bool update(); // WeaponFireArmReal::update is exactly return true.
    // WeaponFireArm::refillAmmo: per-IWeapon fractional accumulator followed
    // by actual FireArms::reloadAmmo, including zero-round calls.
    void refillAmmo(float amount,const AiWeaponRefillCallbacks&);
    float refillRemainder()const;
};
class AiHandWeaponWorld {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    using ProjectileInitializer=std::function<std::optional<VehicleProjectileWorld::AiInitialization>(const VehicleWeaponDefinition&)>;
    // The original global registries are already populated by ordered CON
    // execution. Initializer MUST call the real projectile manager; time is
    // IAITimer, not renderer delta or a synthesized fire serial.
    AiHandWeaponWorld(const AiTemplateRegistry&,AiWeaponTemplateRegistry&,ProjectileInitializer,std::function<double()> time);
    ~AiHandWeaponWorld();
    // SimpleObject constructor component lookup + SimpleObject::init hook.
    // An explicit null result records authored absence; unobserved items fail.
    std::shared_ptr<AiHandWeapon> initialize(HandWeaponState&);
    std::shared_ptr<AiHandWeapon> query(const HandWeaponState&)const;
    std::optional<std::array<int,6>> strengths(const HandWeaponState&)const;
    bool remove(const HandWeaponState&); // actual item destruction ONLY
    void clear();
    size_t size()const;
};
uint32_t originalAiWeaponRefillRounds(float amount,int ammunition,float& remainder);
float originalAiWeaponDeviation(const AiWeaponTemplate&,float skill,float targetTime,float targetPenalty,float time);
void originalAiInitializeFireArm(AiWeaponTemplate&,VehicleWeaponState&,AiUnitWeapon&,
    const AiHandWeaponWorld::ProjectileInitializer&);
struct AiArmamentTemplateState {
    std::shared_ptr<const AiTemplatePlugin> declaration;
    AiArmamentProperty values;
    explicit AiArmamentTemplateState(std::shared_ptr<const AiTemplatePlugin>);
};
// Actual on-foot soldier PCO weapon vector, AIObjectArmament4 and own-side
// IPIArmamentReal4. AI Known/enemy snapshots and child vehicle PCOs are separate.
class AiSoldierArmament {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    AiSoldierArmament(AiSoldierBinding,std::shared_ptr<AiArmamentTemplateState>,AiHandWeaponWorld&,
        AiSoldierUnit* actualUnit,bool hasUnitInformationType);
    AiSoldierArmament(SoldierPlayerOwner&,std::shared_ptr<AiArmamentTemplateState>,AiHandWeaponWorld&,
        AiSoldierUnit* actualUnit,bool hasUnitInformationType);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&);
    void updateObject();
    // AIObjectArmament::update0x657a68 calls init, then notifies Information.
    // Tokens only mark Known's dirty bit; releasing one ends its subscription.
    using WeaponsChanged=std::shared_ptr<std::function<void()>>;
    WeaponsChanged observeWeaponsChanged(std::function<void()>);
    // FireArms +148/+14c camera-DOF branch on the actual item's PCO/player
    // ancestry; other branches use its persistent actual object pose.
    // Missing pose construction or a foreign soldier generation rejects.
    simd::float4x4 fireTransformation(uint32_t handle,int slot)const;
    simd::float3 firePosition(uint32_t handle,int slot)const;
    bool initialized()const;
    const std::vector<AiUnitWeapon*>& weapons(uint32_t handle)const;
    std::shared_ptr<AiHandWeapon> weapon(uint32_t handle,int slot)const;
    std::shared_ptr<AiHandWeapon> lastFiredWeapon(uint32_t handle)const;
    int activeWeapon(uint32_t handle)const;
    // IPIArmamentReal's requested slot storage is separate from the Soldier's
    // actual selected item, which remains changed by PlayerInput/ChangeWeapon.
    void setActiveWeapon(uint32_t handle,int slot,int side);
    int requestedActiveWeapon(uint32_t handle)const;
    bool isAntiAircraft(uint32_t handle)const;
    void rearm(uint32_t handle,float amount,int side,
        const std::function<AiWeaponRefillCallbacks(const HandWeaponState&)>&);
    bool hasInformation(const AiLiveInformation&)const;
    size_t informationCount()const;
};
}
