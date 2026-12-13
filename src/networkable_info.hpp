// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_startup.hpp"
#include <cstdint>
#include <memory>
namespace bf {
class NetworkableInfoManager;
// Actual descriptor state. Object components borrow this same declaration;
// priority/orientation/ownership are not copied into an independent template.
class NetworkableInfo {
    friend class NetworkableInfoManager;
    mutable std::optional<bool> used_; // +4, unwritten by descriptor ctor.
    std::optional<int32_t> id_; // +20, assigned by createNewInfo.
    std::string name_;
    int32_t controlledBy_=-1,predictionMode_=0;
    float priority_=1;
    uint8_t orientation_=0,yaw_=0,pitch_=0,roll_=0,unique_=0,forceId_=0;
public:
    AiStartupSource source;
    std::map<std::string,AiStartupSource> propertySources;
    const std::string& name()const{return name_;}
    int32_t id()const;
    std::optional<int32_t> knownId()const{return id_;}
    std::optional<bool> wasUsed()const{return used_;}
    int32_t controlledBy()const{return controlledBy_;}
    int32_t predictionMode()const{return predictionMode_;}
    float priority()const{return priority_;}
    uint8_t hasOrientation()const{return orientation_;}
    uint8_t hasYaw()const{return yaw_;}
    uint8_t hasPitch()const{return pitch_;}
    uint8_t hasRoll()const{return roll_;}
    uint8_t isUnique()const{return unique_;}
    uint8_t forceNetworkableId()const{return forceId_;}
    void setControlledBy(int32_t v){controlledBy_=v;}
    void setPredictionMode(int32_t v){predictionMode_=v;}
    void setPriority(float);
    void setHasOrientation(uint8_t v){orientation_=v;}
    void setHasYaw(uint8_t v){yaw_=v;}
    void setHasPitch(uint8_t v){pitch_=v;}
    void setHasRoll(uint8_t v){roll_=v;}
    void setIsUnique(uint8_t v){unique_=v;}
    void setForceNetworkableId(uint8_t v){forceId_=v;}
};
class NetworkableInfoManager {
    std::map<std::string,std::unique_ptr<NetworkableInfo>> names_;
    std::map<int32_t,NetworkableInfo*> ids_;
    std::map<int32_t,std::string> files_;
    uint32_t nextId_=0; // manager+14; first declaration ID0.
    NetworkableInfo* active_=nullptr;
public:
    // Original create reads the live mainConsole working file after publication.
    // Missing provider guards at that phase; it does not imply an empty file.
    std::function<std::string()> workingFile;
    const NetworkableInfo* getInfo(const std::string&)const;
    const NetworkableInfo* getInfo(int32_t)const;
    NetworkableInfo* createNewInfo(const std::string&,AiStartupSource={});
    const NetworkableInfo* active()const{return active_;}
    void setActive(const NetworkableInfo*);
    std::vector<const NetworkableInfo*> usedTemplates()const;
    std::string workingFolderAndFile(const std::string&)const;
    size_t size()const{return names_.size();}
    uint32_t nextId()const{return nextId_;}
    AiStartupCommandResult dispatch(const AiStartupCommand&);
};
class Vfs;
std::vector<AiStartupDiagnostic> loadLevelNetworkableInfo(Vfs&,NetworkableInfoManager&,bool aiLevel);
// Concrete class factory subgroup; no transport or global class registration.
std::unique_ptr<NetworkableInfoManager> originalCreateNetworkableInfoManager(uint32_t iid,const void* outer);
int32_t originalNetworkableInfoPredictionMode(const std::string&);
}
