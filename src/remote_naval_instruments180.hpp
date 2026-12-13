// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "submarine_systems.hpp"
#include "vehicle_sonar.hpp"
namespace bf {
namespace net {class NetworkClientLevel143;}
struct Terrain;
class RemoteGameWorld;
VehicleRadarInput remoteVehicleRadarInput(RemoteGameWorld&,net::NetworkClientLevel143&);
bool updateRemoteSubmarineHud(RemoteGameWorld&,net::NetworkClientLevel143&,SubmarineHud&,V3 cameraForward,const Terrain&);
void finishRemoteSubmarineFrame(RemoteGameWorld&,net::NetworkClientLevel143&,float seconds);
}
