// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_area.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
AiStrategicAreaSpatial originalAiStrategicAreaSpatial(AiSpawnPosition first,AiSpawnPosition second,float temperature){
    AiStrategicAreaSpatial out;out.corner=first;out.sidePosition={second,second};out.temperature={temperature,temperature};out.basicTemperature=temperature;
    for(unsigned i=0;i<2;++i){const float x=first[0]-out.sidePosition[i][0],z=first[1]-out.sidePosition[i][1];out.extentRadius[i]=float(std::sqrt(double(std::fma(x,x,z*z))));}
    out.vehicleSearchRadius=out.extentRadius[0];return out;
}
float originalAiStrategicAreaGravity(const AiStrategicAreaSpatial& area,AiSpawnWorldPosition p,int side){
    demand(side==1||side==2,"Native guard: original strategic side outside two-entry arrays");const auto& center=area.sidePosition[side-1];const float x=p[0]-center[0],z=p[2]-center[1];
    const float distance=float(std::sqrt(double(std::fma(x,x,z*z))));const float radius=area.extentRadius[side-1];return distance<=1.f?radius:radius/(distance*distance);
}
std::optional<int> originalAiClosestStrategicObject(const std::vector<AiStrategicGravityProvider>& objects,AiSpawnWorldPosition p,int side){
    float best=-1;std::optional<int> id;
    for(const auto& object:objects){demand(bool(object.gravity),"Missing original strategic object's gravity provider");const float value=object.gravity(p,side);if(!(value<=best)){id=object.objectId;best=value;}}
    return id;
}
}
