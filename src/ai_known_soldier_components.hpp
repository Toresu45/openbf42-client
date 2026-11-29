// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_known_information.hpp"
#include "ai_physical_runtime.hpp"
#include "ai_mobile_runtime.hpp"
#include "ai_soldier_armament_runtime.hpp"
namespace bf {
// Concrete IPIPhysicalKnown/IPIMobileKnown snapshots over the actual Soldier
// components. They do not publish a global Known handle. Parent, Real world, source
// components and timer must outlive their bindings. Remove bindings/cache before
// disposing the source object; retained corpses remain valid observations.
class AiKnownSoldierPhysical {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    AiKnownSoldierPhysical(AiKnownInformation&,AiLiveInformationWorld&,const AiLiveInformation&,
        AiSoldierPhysical&,AiSoldierMobile&,std::function<double()> timer);
    bool belongsTo(const AiKnownInformation&)const;
    void bind(AiKnownInformationServices&); // constructor, then publish Info0
    void refresh(); // no-argument setTime: clock read before actual observation
    float health()const;float modifier()const;int strengthType()const;
    bool touchingLand(simd::float3&)const;
    // Original template/geometry getters intentionally remain source queries.
    float maximumHealth()const;float mass()const;float volume()const;float radius()const;
    GeometryBounds localBounds()const;
};
simd::float3 originalAiKnownMobileEstimate(const AiKnownInformation&,simd::float3 velocity,
    float observedTime,double requestedTime);
class AiKnownSoldierMobile {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    using SectorInformation=std::function<std::optional<uint32_t>(ObjectNode&,int)>;
    AiKnownSoldierMobile(AiKnownInformation&,AiLiveInformationWorld&,const AiLiveInformation&,
        AiSoldierMobile&,std::function<double()> timer,SectorInformation={});
    void bind(AiKnownInformationServices&); // constructor, then publish Info2
    void refresh();
    simd::float3 speed()const;simd::float3 rotationalSpeed()const;float speedMagnitude()const;
    bool validPosition(simd::float3&)const;
    std::optional<uint32_t> lastPassedPortal()const;
    uint32_t sector()const;
    simd::float3 positionEstimate()const;
    simd::float3 positionEstimateAt(double)const;
    // Retail Known delegates this one getter to actual Mobile (65b464).
    float soundSphereRadius()const;
    float maximumSpeed()const;
};
}

namespace bf {
class AiKnownHandWeapon {
    struct Impl;std::shared_ptr<Impl> impl;
    explicit AiKnownHandWeapon(std::shared_ptr<Impl>);friend class AiKnownSoldierArmament;
public:
    const AiWeaponTemplate& definition()const;
    int ammunition()const;size_t magazines()const;
    // Original copies beyond logical vector size after ejection. Native keeps
    // those unrepresented backing-tail words unknown, never fabricated zero.
    const std::vector<std::optional<int>>& magazineRounds()const;
    bool ready()const;float heat()const;
    simd::float4x4 transformation()const;simd::float3 position()const;
};
class AiKnownSoldierArmament {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    AiKnownSoldierArmament(AiKnownInformation&,AiLiveInformationWorld&,const AiLiveInformation&,
        AiSoldierArmament&,std::function<double()> timer);
    bool belongsTo(const AiKnownInformation&)const;
    void bind(AiKnownInformationServices&); // publishes Info4 after construction
    void refresh();
    void updateWeapons(); // original mark-dirty only, no immediate snapshot
    const std::vector<AiUnitWeapon*>& weapons()const;
    std::shared_ptr<const AiKnownHandWeapon> weapon(int slot)const;
    // Inherited IPIArmament getter0x8dcbfc intentionally queries the actual
    // object's Armament, returning its real IWeapon for hearing. This does not
    // refresh the cached weapon list, active index, ammo, readiness or heat.
    std::shared_ptr<AiHandWeapon> lastFiredWeapon()const;
    int activeWeapon()const;bool isAntiAircraft()const;
};
// Original Unit factory ignores the Real/Known flag and constructs IPIUnit.
// This wrapper binds that shared implementation to Known Physical/Armament,
// never to the real enemy's health/ammunition getters.
class AiKnownSoldierUnit {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    AiKnownSoldierUnit(AiKnownInformation&,AiLiveInformationWorld&,const AiLiveInformation&,
        AiSoldierUnit&,AiKnownSoldierPhysical&,std::function<double()> timer);
    void bind(AiKnownInformationServices&); // publishes Info3 + preliminary hook
    void bindArmament(AiKnownSoldierArmament&); // after later Info4 construction
    void refresh();void preliminary();
    const AiInformationUnitState& state()const;
};
// AIObjectControlInfo::createInformationPlugIn0x658710 returns null for Known.
// There is deliberately no enemy ControlInfo snapshot class or published bit5.
}
