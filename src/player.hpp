// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "terrain.hpp"
#include "scene.hpp"
#include "soldier_motion.hpp"
namespace bf {
enum class SoldierPose:unsigned {Standing=0,Crouching=1,Prone=2};
struct MoveInput {float forward=0,strafe=0;bool walk=false,jump=false;};
struct Player {
    V3 feet={0,0,0};
    float verticalSpeed=0;
    bool grounded=true;
    SoldierMotion motion;
    void loadPoseCameras(const std::string& script);
    SoldierPose pose() const {return stance;}
    bool setPose(SoldierPose requested,const Scene& scene);
    float eyeHeight() const {return cameraHeights[unsigned(stance)];}
    float bodyHeight() const {return bodyHeights[unsigned(stance)];}
    float bodyRadius() const {return stance==SoldierPose::Prone?0.3f:0.35f;}
    void resetPose() {stance=SoldierPose::Standing;}

    // Recovered input sampling rate; physical substeps are a prototype choice.
    static constexpr double inputHz=30.0,physicsHz=120.0;
    // BasicPhysicsSystem default, executable constant at 0x008eff28.
    static constexpr float gravity=-14.729999542236328f;
    void resetMotion();
    void update(const Terrain& terrain,const Scene& scene,const MoveInput& input,float yaw,float seconds);
private:
    SoldierPose stance=SoldierPose::Standing;
    // Camera defaults from CommonSoldierData; body volumes remain approximations.
    float cameraHeights[3]={1.65f,1.12f,0.3f};
    static constexpr float bodyHeights[3]={1.8f,1.2f,0.6f};
    double accumulated=0;
    unsigned phase=0;
    bool pendingJump=false,walkSample=false;
    void step(const Terrain&,const Scene&,const MoveInput&,float yaw);
};
}
