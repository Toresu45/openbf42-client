// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_interpreter_setup.hpp"
#include "ai_plane_control.hpp"
#include "ai_plane_fire.hpp"
#include "ai_fire_conditions.hpp"
#include "ai_medium_boat.hpp"
#include "binary.hpp"
#include "ai_infantry_avoid.hpp"
#include "ai_move_to_object.hpp"
#include "ai_infantry_scout.hpp"
#include "ai_infantry_fire_wrapper.hpp"
#include "ai_infantry_take_cover.hpp"
#include "ai_infantry_change.hpp"
#include <cctype>
namespace bf { namespace {
std::string lower(std::string s){for(auto& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
int integer(const std::string& s){size_t n=0;const long v=std::stol(s,&n);demand(n==s.size()&&v>=INT32_MIN&&v<=INT32_MAX,"Native AI guard: invalid integer");return int(v);}
unsigned lod(const std::string& s){
    if(s=="BLLFull"||s=="Full"||s=="0")return 0;
    if(s=="BLLMedium"||s=="Medium"||s=="1")return 1;
    if(s=="BLLLight"||s=="Light"||s=="2")return 2;
    // Original extractor assigns BLLNone=3 for None and every unknown name.
    // Runtime interpreter guards reject this unchecked retail array access.
    return 3;
}
AiStartupCommandResult applied(){return {AiStartupCommandStatus::Applied,{}};}
struct NamedEntry {unsigned id;AiPlanInterpreter::Entry execute;};
std::optional<NamedEntry> nativeEntry(const std::string& name){
    // AIConsole0x70a510 registers exact, case-sensitive names. Constructors
    // store only their vtable; the original execute receives the current Bot.
    if(name=="MoveToMediumSoldier")return NamedEntry{7,originalAiMediumSoldierPointEntry};
    if(name=="MoveToObjectMediumSoldier")return NamedEntry{9,originalAiMediumSoldierObjectEntry};
    if(name=="InfanteryResetControls")return NamedEntry{13,originalAiInfantryResetEntry};
    if(name=="MoveToObjectMedium")return NamedEntry{9,originalAiMediumGroundObjectEntry};
    if(name=="MoveToMedium")return NamedEntry{7,originalAiMediumGroundVehiclePointEntry};
    if(name=="MoveToMediumBoat")return NamedEntry{7,originalAiMediumBoatPointEntry};
    if(name=="TankTurnTo")return NamedEntry{20,originalAiTankTurnToEntry};
    if(name=="CarMoveTo")return NamedEntry{7,originalAiFullCarPointEntry};
    if(name=="CarMoveToObject")return NamedEntry{9,originalAiCarMoveToObjectEntry};
    if(name=="TankMoveToObject")return NamedEntry{9,originalAiTrackedMoveToObjectEntry};
    if(name=="TankMoveTo")return NamedEntry{7,originalAiFullTrackedPointEntry};
    if(name=="TankResetControls"||name=="CarResetControls")return NamedEntry{13,originalAiGroundVehicleResetEntry};
    if(name=="CarMoveToDirection")return NamedEntry{8,[](AiPlanStatement&,AiPlanContext&,AiPlanFlow&){return true;}};
    if(name=="BoatMoveToObject")return NamedEntry{9,originalAiBoatMoveToObjectEntry};
    if(name=="MoveToObjectMediumBoat")return NamedEntry{9,originalAiMediumBoatObjectEntry};
    if(name=="BoatMoveTo")return NamedEntry{7,originalAiFullBoatPointEntry};
    if(name=="PlaneMoveTo")return NamedEntry{7,originalAiPlanePointEntry};
    if(name=="PlaneAimAt")return NamedEntry{6,originalAiPlaneAimEntry};
    if(name=="PlaneMoveToDirection")return NamedEntry{8,originalAiPlaneDirectionEntry};
    if(name=="PlaneMoveToObject")return NamedEntry{9,originalAiPlaneObjectEntry};
    if(name=="PlaneResetControls")return NamedEntry{13,originalAiPlaneResetEntry};
    if(name=="BoatResetControls")return NamedEntry{13,originalAiBoatResetEntry};
    if(name=="InfanteryMoveTo")return NamedEntry{7,originalAiInfantryDirectOrFindingEntry};
    if(name=="InfanteryMoveToObject")return NamedEntry{9,originalAiInfantryMoveToObjectEntry};
    if(name=="MouseTurretAimAt")return NamedEntry{6,originalAiInfantryAimEntry};
    if(name=="MouseTurretLookAt")return NamedEntry{19,originalAiInfantryLookEntry};
    if(name=="Sense")return NamedEntry{18,originalAiSensePlanEntry};
    if(name=="SoldierPose")return NamedEntry{22,originalAiWaypointPoseEntry};
    if(name=="Trigger"||name=="TriggerContinously")return NamedEntry{name=="Trigger"?10u:11u,
        [](AiPlanStatement& p,AiPlanContext& c,AiPlanFlow& f){
            return originalAiTriggerEntry(p,c,f,c.infantryFire);
        }};
    if(name=="InfoWrapper")return NamedEntry{14,[](AiPlanStatement& p,AiPlanContext& c,AiPlanFlow& f){
        if(p.infoType()==0){
            demand(c.infantryFireWrapper,"Original Fire InfoWrapper lacks invoking bot's actual execution context");
            return originalAiInfantryFireWrapperEntry(p,c,f,*c.infantryFireWrapper);
        }
        // 63a970/63b6cc: all non-Fire info types delegate directly.
        demand(dynamic_cast<AiPlaneIdlePlan*>(&p)||dynamic_cast<AiWaypointInfoPlan*>(&p)||dynamic_cast<AiScoutInfoPlan*>(&p)||dynamic_cast<AiTakeCoverInfoPlan*>(&p)||dynamic_cast<AiChangeInfoPlan*>(&p),
            "Unrecovered original non-Fire InfoWrapper representation");
        return p.executeDefault(c,f);
    }};
    return {};
}
std::optional<unsigned> nativeDefault(const std::string& name){
    // Only concrete reconstructed statement classes. Unsupported enum/class
    // names do not become a generic successful default entry.
    static const std::map<std::string,unsigned> admitted{
        {"Parallel",0},{"Serial",1},{"PlanEnd",2},{"If",3},{"Wait",4},{"While",5},
        {"AimAt",6},{"MoveTo",7},{"MoveToObject",9},{"Trigger",10},
        {"TriggerContinously",11},{"ResetControls",13},{"InfoWrapper",14},{"AimingWrapper",15},
        {"FinishedWrapper",16},{"WeaponWrapper",17},{"Sense",18},{"LookAt",19},
        {"SoldierPose",22},{"UpdateVehicle",23},{"ChangeWeapon",24},{"ICChangeVehicle",25},{"ICScout",26},{"ICTurnLock",27},{"Evaluate",28},{"NotifyBot",29}};
    if(name.compare(0,5,"BAPST")==0){auto i=admitted.find(name.substr(5));if(i!=admitted.end())return i->second;}
    else {const auto key=name=="AImAt"?"AimAt":name=="TurnLock"?"ICTurnLock":name=="Scout"?"ICScout":name=="ChangeVehicle"?"ICChangeVehicle":name;
        // Retail's short alias is AImAt (capital I), not AimAt; ICScout's is Scout.
        if(name=="AimAt"||name=="ICScout"||name=="ICChangeVehicle"||name=="ICTurnLock")return {};
        auto i=admitted.find(key);if(i!=admitted.end())return i->second;}
    return {};
}
}
int AiInterpreterSetup::vehicle(const std::string& name)const{auto i=vehicles_.find(name);return i==vehicles_.end()?-1:i->second;}
int AiInterpreterSetup::vehicleGroup(const std::string& name)const{
    const auto it=groupByName_.find(name);
    demand(it!=groupByName_.end(),"Original vehicle group lookup has no registered entry");
    return it->second;
}
int AiInterpreterSetup::vehicleGroup(int vehicle)const{
    demand(vehicle>=0&&size_t(vehicle)<groupByVehicle_.size(),"Original vehicle group lookup outside settings array");
    return groupByVehicle_[size_t(vehicle)];
}
AiPlanInterpreter* AiInterpreterSetup::interpreter(int index){return index>=0&&size_t(index)<pool_.size()?pool_[index].get():nullptr;}
void AiInterpreterSetup::prepare(){
    if(prepared_)return;
    demand(vehicleCount_>=0&&vehicleCount_<=65536,"Native AI guard: invalid interpreter pool allocation");
    for(int n=0;n<vehicleCount_;++n)pool_.push_back(std::make_unique<AiPlanInterpreter>());prepared_=true;
}
AiStartupCommandResult AiInterpreterSetup::dispatch(const AiStartupCommand& c){
    const auto name=lower(c.name);const auto& a=c.args;
    try{
        if(name=="aisettings.setnvehiclestypes"){
            demand(a.size()==1,"Incorrect setNVehiclesTypes argument count");const int n=integer(a[0]);
            demand(n>=0&&n<=65536,"Native AI guard: invalid vehicle-count allocation");
            vehicleCount_=n;groupByVehicle_.resize(size_t(n),0);return applied();
        }
        if(name=="aisettings.createvehiclegroup"){
            demand(a.size()==1,"Incorrect createVehicleGroup argument count");
            const int index=int(vehicleGroups_.size());
            vehicleGroups_.push_back(a[0]);groupByName_.emplace(a[0],index);return applied();
        }
        if(name=="aisettings.addvehicletovehiclegroup"){
            demand(a.size()==2,"Incorrect addVehicleToVehicleGroup argument count");const int id=integer(a[0]);
            demand(id>=0&&size_t(id)<groupByVehicle_.size(),"Original vehicle group assignment outside settings array");
            groupByVehicle_[size_t(id)]=vehicleGroup(a[1]);return applied();
        }
        if(name=="aisettings.setvehicle"){
            demand(a.size()==2,"Incorrect setVehicle argument count");const int n=integer(a[0]);
            if(vehicleCount_!=-1&&n>=0&&n<vehicleCount_){vehicles_[a[1]]=n;
                // Original resizes to index+1 even when assigning a lower
                // index; older reverse names shrink but name-map keys remain.
                names_.resize(size_t(n)+1);names_[n]=a[1];}
            return applied();
        }
        if(name=="aisettings.addinterpreterentry"){
            demand(a.size()==2||a.size()==3,"Incorrect addInterpreterEntry argument count");
            auto entry=nativeEntry(a[1]);if(!entry)return {AiStartupCommandStatus::Unsupported,"Original interpreter entry not implemented: "+a[1]};
            const unsigned level=a.size()==3?lod(a[2]):0;demand(level<3,"Native AI guard: original None/unknown interpreter LOD");
            const int id=vehicle(a[0]);if(id==-1)return applied();prepare();auto* target=interpreter(id);
            demand(target,"Native AI guard: vehicle outside original fixed interpreter pool");
            if(target->addEntry(entry->id,level,std::move(entry->execute))&&level==0)fullEntries_[id].insert(a[1]);
            return applied();
        }
        if(name=="aisettings.activatedefaultinterpreter"){
            demand(a.size()==3,"Incorrect activateDefaultInterpreter argument count");
            const auto statement=nativeDefault(a[1]);
            if(!statement)return {AiStartupCommandStatus::Unsupported,"Original default statement not implemented: "+a[1]};
            const unsigned level=lod(a[2]);demand(level<3,"Native AI guard: original None/unknown interpreter LOD");
            const int id=vehicle(a[0]);if(id==-1)return applied();prepare();auto* target=interpreter(id);
            demand(target,"Native AI guard: vehicle outside original fixed interpreter pool");target->activateDefault(*statement,level);return applied();
        }
        return {};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}
