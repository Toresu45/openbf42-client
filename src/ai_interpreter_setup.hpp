// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include "ai_plan.hpp"
#include <map>
#include <set>
namespace bf {
// Admitted AISettings vehicle/interpreter startup. It installs actual recovered
// native entries, never generic replacements for unknown original behaviors.
class AiInterpreterSetup {
    int vehicleCount_=-1;
    std::map<std::string,int> vehicles_;
    std::vector<std::string> names_,vehicleGroups_;
    std::map<std::string,int> groupByName_;
    std::vector<int> groupByVehicle_;
    std::vector<std::unique_ptr<AiPlanInterpreter>> pool_;
    bool prepared_=false;
    std::map<int,std::set<std::string>> fullEntries_;
    void prepare();
public:
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    int vehicleCount()const{return vehicleCount_;}
    int vehicle(const std::string&)const; // original case-sensitive name map
    int vehicleGroup(const std::string& name)const;
    int vehicleGroup(int vehicle)const;
    const auto& vehicleGroups()const{return vehicleGroups_;}
    const std::vector<std::string>& names()const{return names_;}
    bool hasFullEntry(int type,const std::string& entry)const{
        const auto it=fullEntries_.find(type);
        return it!=fullEntries_.end()&&it->second.count(entry)!=0;
    }
    size_t interpreterCount()const{return pool_.size();}
    // Read does not manufacture an interpreter or select a plan/behavior.
    AiPlanInterpreter* interpreter(int);
};
}
