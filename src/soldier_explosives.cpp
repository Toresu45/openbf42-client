// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_explosives.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
size_t originalProjectilePoolSize(const VehicleWeaponDefinition& weapon,
    const VehicleProjectileDefinition& projectile,const std::string& name) {
    // 0xe5950..0xe5964 precedes name/TTL evaluation.
    if(weapon.magazineType==2)return 1;
    demand(weapon.magazineType==0&&weapon.magazineSize>0&&weapon.magazines>0,
        "Unsupported projectile pool magazine branch");
    int64_t count=0;
    if(name=="ExpPack"||name=="Landmine") {
        // 0xe5968..0xe59c0 compares exact std::string values, then branches
        // to 0xe5ac0. Capacity is independent of TTL and magazine count.
        count=int64_t(weapon.magazineSize)*2+1;
    } else {
        demand(!projectile.lifetime.signedValue&&
            (projectile.lifetime.kind==ParticleDistribution::None||
             projectile.lifetime.kind==ParticleDistribution::Uniform),
            "Unsupported projectile pool lifetime branch");
        const float lifetime=projectile.lifetime.kind==ParticleDistribution::None?
            projectile.lifetime.first:projectile.lifetime.second;
        // PPC fmadds and fctiwz: retain the single rounding and truncation.
        const float amount=std::fma(lifetime,weapon.roundsPerSecond/1.f,1.f);
        demand(std::isfinite(amount)&&amount>=0&&amount<2147483648.f,
            "Invalid projectile pool size");
        count=std::min<int64_t>(int(amount),int64_t(weapon.magazineSize)*weapon.magazines)+1;
    }
    // Resource limit is native admission, not a recovered game cap.
    demand(count>0&&count<=65536,"Projectile pool exceeds native resource bound");
    return size_t(count);
}
}
