// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace bf {
class AiStrategicSide;
class AiStrategicAreaRegistry;
struct AiStrategicAreaRuntime;
struct AiStrategicTurnWorld;
void originalAiValidateAreaDistances(const AiStrategicAreaRegistry&, AiStrategicAreaRuntime&, int side);
bool originalAiCollectStrategicResources(AiStrategicSide&,AiStrategicAreaRuntime&,int& collected,const AiStrategicTurnWorld&);
int originalAiCollectAdditionalStrategicResources(AiStrategicSide&,AiStrategicAreaRuntime&,int requested,const AiStrategicTurnWorld&);
}
