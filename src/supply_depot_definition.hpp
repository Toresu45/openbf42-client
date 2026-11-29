// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <vector>
namespace bf {
struct SupplyAmmoDefinition {int type=0,stock=0;float rate=0,recharge=0;};
struct SupplyRepairDefinition {std::string vehicle;int stock=0;float amount=0,recharge=0;};
struct SupplyDepotDefinition {
    // SupplyDepotTemplate constructor0x16137c; health setter writes both stock
    // and capacity. Repeated add commands append in authored order.
    float radius=2,healthRate=.5f,healthRecharge=.25f,updateInterval=.5f;
    int team=0,healthStock=-1;
    bool workOnSoldiers=true,workOnVehicles=false;
    std::vector<SupplyAmmoDefinition> ammunition;
    std::vector<SupplyRepairDefinition> repairs;
    bool command(const std::string& property,const std::string& arguments);
};
}
