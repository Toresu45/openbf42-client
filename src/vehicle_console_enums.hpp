// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sstream>
#include <string>
#include <string_view>

namespace bf {
// Original PCO enum extractors compare the first stream token, including
// case. Both the prefixed and bare spelling map to the index in the table.
// Each extractor stores its own sentinel for an unrecognized token.
template<size_t N>
int originalVehicleEnumValue(const std::string& argument,std::string_view prefix,
                             const std::string_view (&names)[N]){
    std::istringstream input(argument);
    std::string token;input>>token;
    std::string_view value=token;
    if(value.substr(0,prefix.size())==prefix)value.remove_prefix(prefix.size());
    for(size_t i=0;i<N;++i)if(value==names[i])return static_cast<int>(i);
    return static_cast<int>(N);
}
inline int originalHudAmmoTypeValue(const std::string& value){
    static constexpr std::string_view names[]={
        "None","AmmoBar","Icon","IconAndStrengthBar","IconAndReloadBar","IconNoText","IconAndHeatBar"
    };
    return originalVehicleEnumValue(value,"AT",names);
}
inline int originalAmmoBarValue(const std::string& value){
    static constexpr std::string_view names[]={
        "None", "AmmoBarOnly", "AmmoBarHeatBar", "AmmoBarReloadBar", "HeatBarOnly",
        "ReloadBarOnly", "IconOnly"
    };
    return originalVehicleEnumValue(value,"AB",names);
}
inline int originalCrosshairTypeValue(const std::string& value){
    static constexpr std::string_view names[]={
        "None", "Icon", "CrossHair"
    };
    return originalVehicleEnumValue(value,"CHT",names);
}
inline int originalVehicleCategoryValue(const std::string& value){
    static constexpr std::string_view names[]={
        "Land", "Sea", "Air"
    };
    return originalVehicleEnumValue(value,"VC",names);
}
inline int originalVehicleTypeValue(const std::string& value){
    static constexpr std::string_view names[]={
        "HeavyTank", "LightTank", "Artillery", "Apc", "ScoutCar", "Fighter", "DiveBomber",
        "Bomber", "AAGun", "StationaryMG", "Destroyer", "Battleship", "Carrier", "Submarine",
        "Lcvp", "DefGun", "LevelBomber", "ArmoredCar", "TankHunter", "ATGun"
    };
    return originalVehicleEnumValue(value,"VT",names);
}
inline int originalToolTipTypeValue(const std::string& value){
    static constexpr std::string_view names[]={
        "HeavyTank", "LightTank", "Artillery", "Apc", "ScoutCar", "Fighter", "DiveBomber",
        "Bomber", "AAGun", "StationaryMG", "Destroyer", "Battleship", "Carrier", "Submarine",
        "Lcvp", "DefGun", "BF110", "Mosquito", "ATGun", "ArmoredCar", "SturmGeschutz", "M3GMC",
        "AW52", "HO229", "T95", "SturmTiger", "FlakPanzer", "T34Calliope", "Goblin",
        "CommandoRaft", "C47", "LVT4", "HD42", "R75", "Schwimmwagen", "Natter", "Wasserfall",
        "RocketPack", "RadarTower", "PTBoat", "PTRaft", "Helicopter", "RocketPlatform",
        "Kettenkrad", "MunitionsPanzer", "M4A1", "SasWilly"
    };
    return originalVehicleEnumValue(value,"TT",names);
}
}
