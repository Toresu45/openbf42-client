// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/soldier_ladder.hpp"
#include "../src/scene.hpp"
#include "../src/vehicle_graph.hpp"
#include "../src/object_selection.hpp"
static void boatLadderTests(const std::function<void(const char*,const std::function<void()>&)>& test){
 using namespace bf;
 test("Moving ladder queries current pose and preserves current local height",[]{
  SoldierLadderGeometry geometry{placementTransform(V3{0,5,0},V3{0,0,0}),{{-1,-5,-.1f},{1,5,.1f}}};
  auto live=geometry.world;unsigned queries=0;geometry.queryWorld=[&]{++queries;return live;};
  SoldierLadder ladder;ladder.target=&geometry;ladder.excludesLadders=true;ladder.lateral=.2f;
  auto body=placementTransform(V3{.2f,5,-.48f},V3{0,0,0});
  auto ground=[](float,float){return -100.f;};
  live=placementTransform(V3{10,8,20},V3{90,0,0});
  auto result=ladder.input(body,V3{0,0,1},0,false,0,"Lb_ClimbLadderIdle1",ground);
  float lateral=.2f;auto expected=ladderClosestPosition(body.columns[3].xyz,lateral,geometry);
  check(result.poseWritten&&!result.exited&&queries>=3);
  check(simd::length(result.world.columns[3].xyz-expected)<1e-5f);
  check(std::fabs(result.world.columns[3].y-5)<1e-5f); // No invented vertical carrier attachment.
  check(simd::length(result.world.columns[2].xyz-live.columns[2].xyz)<1e-5f);
 });
 test("Removed moving ladder invalidates safely without pose or exit impulse request",[]{
  SoldierLadderGeometry geometry{matrix_identity_float4x4,{{-1,-5,-.1f},{1,5,.1f}}};
  geometry.valid=false;geometry.queryWorld=[]{throw std::runtime_error("Freed ladder pose was queried");return matrix_identity_float4x4;};
  SoldierLadder ladder;ladder.target=&geometry;ladder.excludesLadders=true;ladder.lateral=.2f;
  auto body=placementTransform(V3{0,2,0},V3{0,0,0});
  auto result=ladder.input(body,V3{0,0,1},0,false,0,"Lb_ClimbLadderIdle1",[](float,float){return 0.f;});
  check(result.invalidated&&!result.exited&&!result.poseWritten&&!ladder.target&&!ladder.excludesLadders&&ladder.lateral==-4711);
  check(simd::all(result.world.columns[3]==body.columns[3]));
 });
 test("Collidable rotating child retains static response when response flag is omitted",[]{
  VehicleModel model;model.nodes.resize(2);
  model.nodes[0].type="playercontrolobject";model.nodes[0].mesh="hull";
  model.nodes[0].properties={{"hasmobilephysics","1"},{"hasresponsephysics","1"},{"hascollisionphysics","1"}};
  model.nodes[1].parent=0;model.nodes[1].type="rotationalbundle";model.nodes[1].mesh="ramp";
  model.nodes[1].properties={{"hascollisionphysics","1"}};
  std::map<std::string,Mesh> meshes;
  for(auto name:{"hull","ramp"}){auto& mesh=meshes[name];mesh.collisionLods.resize(1);mesh.collisionLods[0].vertices.resize(4);}
  VehicleCollisionGraph graph(model,meshes);
  check(graph.nodes[1]->hasResponse&&!graph.nodes[1]->mobile);
  check(graph.responseOrder()==std::vector<size_t>({0,1}));
  check(graph.worldPhysicsOrder()==std::vector<size_t>({0}));
  // StaticResponse selects the moving peer's vertex sweep in either direction.
  CollisionObjectState moving,stationary;
  moving.identity=moving.root.identity=1;moving.root.hasNode=moving.root.mobile=true;moving.root.radius=moving.radius=2;
  stationary.identity=3;stationary.root=moving.root;stationary.root.identity=2;stationary.radius=2;stationary.staticResponse=!graph.nodes[1]->mobile;
  moving.checkedStamp=stationary.checkedStamp=0;
  ObjectPairCalls calls;calls.selectVertices=[](PairSide,uint8_t){return []{return 4u;};};
  std::vector<PairSide> sides;calls.check=[&](PairSide side,float,float fraction){check(fraction==1);sides.push_back(side);};
  check(dispatchObjectPair(moving,stationary,1.f/30,1,calls)==1&&sides.back()==PairSide::Source);
  check(dispatchObjectPair(stationary,moving,1.f/30,1,calls)==1&&sides.back()==PairSide::Target);
 });
}
