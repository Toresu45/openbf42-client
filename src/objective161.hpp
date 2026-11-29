// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace bf {
struct ObjectNode;
inline bool isObjectiveTemplate161(uint32_t cid){return cid==0x94b6||cid==0x94b8||cid==0x94bb;}
struct ObjectiveTemplate161 {
    float delay=0,timeLimit=0;
    int team=1;
    std::string name,target;
    std::vector<std::string> childSpawners;
};
struct ObjectiveManager161 {
    int defender=0;
    std::map<unsigned,std::string> roots;
    std::map<std::string,unsigned> namedSpawners;
    std::vector<ObjectNode*> clientObjectives;
};
struct ObjectiveState161 {
    float elapsed=0,delay=0,completion=0,timer=0;
    int team=1,targetId=-1;
    bool showTarget=false;
    std::string target;
};
}
