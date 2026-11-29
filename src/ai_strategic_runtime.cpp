// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_runtime.hpp"
#include "ai_control_point_status.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
size_t index(int side){demand(side==1||side==2,"Native guard: strategic area side outside original arrays");return size_t(side-1);}
int truncate(float value){demand(std::isfinite(value)&&double(value)>=-2147483648.&&double(value)<2147483648.,"Native guard: strategic strength outside original fctiwz range");return int(value);}
const std::array<float,2>& strategy(const AiAreaInformation& info){demand(bool(info.strategicStrength),"Missing original IPIUnit strategic strengths");return info.strategicStrength();}
}
AiStrategicAreaRuntime::AiStrategicAreaRuntime(AiStrategicAreaSpatial value):spatial(std::move(value)){
    for(auto& side:sides)side.temperature=side.nonUnitTemperature=spatial.basicTemperature;
}
AiStrategicAreaRuntime::AiStrategicAreaRuntime(AiStrategicAreaSpatial value,int groups)
        :AiStrategicAreaRuntime(std::move(value)){
    demand(groups>=0,"Strategic area vehicle group count outside original storage");
    for(auto& flags:groupDirty)flags.assign(groups ? size_t(groups) : 1u,1);
}
float AiStrategicAreaRuntime::control(int side)const{return sides[index(side)].control;}
int AiStrategicAreaRuntime::tacticalStatus(int side)const{return sides[index(side)].status;}
float originalAiAreaControl(const AiStrategicAreaRuntime* area,int side){return area?area->control(side):0.f;}
bool originalAiObserveStrategicArea(AiStrategicAreaRuntime& area,int side,const AiStrategicAreaServices& p){
    const auto si=index(side);auto& out=area.sides[si];

    const auto info=[&](uint32_t handle)->std::optional<AiAreaInformation>{
        void* value=p.handles.lookup(handle);
        if(!value)return std::nullopt;
        demand(bool(p.information),"Missing original strategic Information view");
        return p.information(value);
    };
    out.assignedStrength=0;
    out.controlPointQueryWords.reset();
    if((area.objectTypeFlags&(1u<<16)) && area.controlPointId==-1){
        const auto corner=area.spatial.corner,center=area.spatial.sidePosition[0];
        out.controlPointQueryWords=std::array<float,4>{corner[0],corner[1],center[0],center[1]};
        demand(bool(p.controlPointAt),"Missing original area/control-point lookup");
        area.controlPointId=p.controlPointAt(corner,center);
    }
    for(int id:area.assignedUnits[si]){demand(bool(p.currentEquipment),"Missing original strategic bot equipment query");auto handle=p.currentEquipment(id);if(!handle)continue;auto value=info(*handle);if(value&&(value->flags&8))out.assignedStrength=truncate(float(out.assignedStrength)+strategy(*value)[area.firstAssignedStrength[si]?0:1]);}
    const auto center=area.spatial.sidePosition[si],corner=area.spatial.corner;
    const AiSpawnPosition high{center[0]+(center[0]-corner[0]),center[1]+(center[1]-corner[1])};
    out.enemyStrategicStrength=0;out.enemyBattleSample.fill(0);out.enemyCategorySample.fill(0);out.enemyStrategicSample.fill(0);out.enemyStatusSample.fill(0);
    std::vector<uint32_t> collected;
    demand(bool(p.grid),"Missing original strategic area grid provider");
    p.grid(0,true).withinRectangle(corner,high,collected);
    p.grid(0,false).withinRectangle(corner,high,collected);
    p.grid(side,true).withinRectangle(corner,high,collected);
    p.grid(side,false).withinRectangle(corner,high,collected);
    float totalTemperature=0,nonUnitTemperature=0,friendly=0,enemy=0;int friends=0,enemies=0;
    auto observe=[&](const AiAreaInformation& value,bool primary){
        demand(bool(value.security),"Missing original Information security provider");const float security=value.security();
        const float weightedTemperature=security*value.temperature;
        totalTemperature+=weightedTemperature;
        if(!(value.flags&8)){nonUnitTemperature+=weightedTemperature;return;}
        demand(bool(value.battleStrength)&&bool(value.occupied)&&bool(value.side),"Missing original area Unit strength/occupation/side provider");
        const auto battle=value.battleStrength();float total=0;for(float strength:battle)total+=strength;
        if(!value.occupied())return;
        demand(bool(p.friendly),"Missing original strategic friendly-side test");
        if(p.friendly(value.side())){if(!primary||!(value.types&0x10))++friends;friendly=std::fma(total,security,friendly);return;}
        demand(bool(p.enemy),"Missing original strategic enemy-side test");
        if(!p.enemy(value.side()))return;
        if(!primary||!(value.types&0x10))++enemies;
        enemy=std::fma(total,security,enemy);
        demand(bool(value.physicalStrengthType),"Missing original enemy Physical strength category");const int category=value.physicalStrengthType();demand(category>=0&&category<6,"Native guard: strategic Physical category outside original six entries");
        for(size_t n=0;n<6;++n)out.enemyBattleSample[n]+=battle[n];++out.enemyCategorySample[size_t(category)];
        const auto& strength=strategy(value);for(size_t n=0;n<2;++n)out.enemyStrategicSample[n]+=strength[n];++out.enemyStatusSample[out.status!=0];
        out.enemyStrategicStrength=truncate(float(out.enemyStrategicStrength)+strength[out.status==0?1:0]);
    };
    for(uint32_t handle:collected){auto primary=info(handle);if(!primary)continue;observe(*primary,true);
        demand(bool(primary->firstSecondary)&&bool(primary->nextSecondary),"Missing original primary secondary iterator");
        int cursor=0;auto secondary=info(primary->firstSecondary(cursor,side));
        while(secondary){observe(*secondary,false);secondary=info(primary->nextSecondary(cursor,side));}
    }
    const float sum=friendly+enemy;
    out.temperature=totalTemperature+area.spatial.basicTemperature;out.nonUnitTemperature=nonUnitTemperature+area.spatial.basicTemperature;
    area.spatial.temperature[si]=out.temperature;
    out.control=sum>0?friendly/sum:0;out.friendlyStrength=friendly;out.enemyStrength=enemy;out.friendlyCount=friends;out.enemyCount=enemies;
    const int oldStatus=out.status;
    if(area.controlPointId==-1){if(friends>0||enemies>0){if(area.takeable[si]&&friends>0&&enemies==0)out.status=0;else if(area.takeable[1-si]&&enemies>0&&friends==0)out.status=1;}}
    else {demand(bool(p.controlPointTeam),"Missing original control-point team provider");out.status=originalAiControlPointAreaStatus(out.status,p.controlPointTeam(area.controlPointId),side);}
    return oldStatus==0?out.status!=0:out.status==0;
}
}
