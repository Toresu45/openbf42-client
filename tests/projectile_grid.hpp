// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/object_grid.hpp"
#include <algorithm>
#include <numeric>
#include <random>
static void projectileGridTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;using V=simd::float3;
    auto pose=[](ObjectNode& n,V p){n.flags=ObjectNode::rootFlag;n.world.columns[3]={p.x,p.y,p.z,1};};
    test("Segment cullers retain distinct minimum length and projection scales",[=]{
        ObjectNode n;pose(n,V{0,1,0});GridObject g{&n,[]{return 1.f;}};
        BinSphereNode b{V{0,1,0},1,&g};QuadSphereGrid q(V{0,0,0},32,32);check(q.create(g,V{0,1,0},1));
        GridSegmentResults result;q.querySegment(V{0,1,0},V{.0015f,0,0},result);check(result.size()==1);
        result.clear();queryBinSegment(&b,V{0,1,0},V{.0015f,0,0},result);check(result.empty());
        pose(n,V{5,1,0});b.center=V{5,1,0};result.clear();
        queryBinSegment(&b,V{0,1,0},V{10,0,0},result);q.querySegment(V{0,1,0},V{10,0,0},result);
        check(result.size()==2&&result[0].distance==50&&result[1].distance==5);
    });
    test("Bin segment uses stored bounds and inclusive tangency",[=]{
        ObjectNode n;pose(n,V{100,100,100});unsigned reads=0;GridObject g{&n,[&]{++reads;return 200.f;}};
        BinSphereNode b{V{5,2,0},1,&g};GridSegmentResults r;queryBinSegment(&b,V{0,1,0},V{10,0,0},r);
        check(r.size()==1&&r[0].distance==50&&reads==0);
        b.center.y=2.0001f;r.clear();queryBinSegment(&b,V{0,1,0},V{10,0,0},r);check(r.empty());
    });
    test("Quad segment uses live bounds and strict object tangency",[=]{
        ObjectNode n;pose(n,V{5,2,0});unsigned reads=0;GridObject g{&n,[&]{++reads;return 1.f;}};
        QuadSphereGrid q(V{0,0,0},32,32);check(q.create(g,V{5,1,0},1));GridSegmentResults r;
        q.querySegment(V{0,1,0},V{10,0,0},r);check(r.empty()&&reads==1);
        pose(n,V{5,1.999f,0});q.querySegment(V{0,1,0},V{10,0,0},r);check(r.size()==1&&reads==2);
    });
    test("Quad segment preserves dedup stamp and short-query early return",[=]{
        ObjectNode n;pose(n,V{0,1,0});unsigned reads=0;GridObject g{&n,[&]{++reads;return 3.f;}};
        QuadSphereGrid q(V{0,0,0},2,32);auto h=q.create(g,V{0,1,0},3);check(h&&q.membershipCount(h)>1);
        GridSegmentResults r;q.querySegment(V{-4,1,0},V{8,0,0},r);check(r.size()==1&&reads==1);
        q.querySegment(V{-4,1,0},V{0,0,0},r);q.appendSegment(V{-4,1,0},V{8,0,0},r);check(r.size()==1&&reads==1);
        q.clearQuery();q.appendSegment(V{-4,1,0},V{8,0,0},r);check(r.size()==2&&reads==2);
    });
    test("Vertical quad segment follows original unordered cell branches",[=]{
        ObjectNode n;pose(n,V{0,4,0});GridObject g{&n,[]{return 1.f;}};
        QuadSphereGrid q(V{0,0,0},2,32);check(q.create(g,V{0,4,0},1));GridSegmentResults r;
        q.querySegment(V{0,0,0},V{0,10,0},r);check(r.size()==1&&r[0].distance==4);
        r.clear();q.querySegment(V{10,0,0},V{0,10,0},r);check(r.empty());
    });
    test("Equipment vertical cast checks live object bounds across occupied cells",[=]{
        ObjectNode deck,far;pose(deck,V{0,4,0});pose(far,V{-25,4,0});
        unsigned farReads=0;
        GridObject hull{&deck,[]{return 3.f;}},other{&far,[&]{++farReads;return 1.f;}};
        QuadSphereGrid q(V{0,0,0},2,64);
        check(q.create(hull,V{0,4,0},3)&&q.create(other,V{-25,4,0},1));
        GridSegmentResults r;
        q.querySegment(V{0,7,0},V{0,-6,0},r,VerticalSegmentCells::All);
        check(r.size()==1&&r.front().object==&hull&&farReads==1);
        // The resting carrier soldier retained these nonzero horizontal bits.
        // Their squared contributions round to zero before normalization.
        const auto tiny=std::numeric_limits<float>::denorm_min();
        r.clear();q.querySegment(V{0,7,0},V{-tiny,-6,tiny},r,VerticalSegmentCells::All);
        check(r.size()==1&&r.front().object==&hull&&farReads==2);
        pose(deck,V{12,4,0});
        r.clear();q.querySegment(V{0,7,0},V{0,-6,0},r,VerticalSegmentCells::All);
        check(r.empty());
        q.querySegment(V{12,7,0},V{0,-6,0},r,VerticalSegmentCells::All);
        check(r.size()==1&&r.front().object==&hull);
    });
    test("Binary segment visits child zero before child one",[=]{
        ObjectNode a,b;pose(a,V{7,1,0});pose(b,V{2,1,0});GridObject ga{&a,[]{return 1.f;}},gb{&b,[]{return 1.f;}};
        BinSphereNode left{V{7,1,0},1,&ga},right{V{2,1,0},1,&gb},root{V{5,1,0},5,nullptr,{&left,&right}};
        GridSegmentResults r;queryBinSegment(&root,V{0,1,0},V{10,0,0},r);check(r.size()==2&&r[0].object==&ga&&r[1].object==&gb);
        GridSegmentSortState state;sortGridSegmentResults(r,state);check(r[0].object==&gb&&r[1].object==&ga&&state.shuffle==-4);
    });
    test("Original selection sort deliberately permutes equal candidate keys",[]{
        GridObject a,b,c;GridSegmentResults r={{2,&a},{2,&b},{1,&c}};GridSegmentSortState state;
        sortGridSegmentResults(r,state);check(r[0].object==&c&&r[1].object==&b&&r[2].object==&a&&state.shuffle==-4);
    });
    test("Original large candidate sort advances shared shuffle and sorts repeated keys",[]{
        GridObject a;GridSegmentSortState state;std::mt19937 random(71);
        for(unsigned count=21;count<401;++count){GridSegmentResults r;for(unsigned i=0;i<count;++i)r.push_back({float(random()%29),&a});
            sortGridSegmentResults(r,state);check(std::is_sorted(r.begin(),r.end(),[](auto& a,auto& b){return a.distance<b.distance;}));}
        GridSegmentResults equal(21,{1,&a});state.shuffle=-4;sortGridSegmentResults(equal,state);check(state.shuffle==-2);
        sortGridSegmentResults(equal,state);check(state.shuffle==0);
        GridObject identities[21];equal.clear();for(auto& id:identities)equal.push_back({1,&id});
        state.shuffle=-4;sortGridSegmentResults(equal,state);
        check(equal.front().object==&identities[20]&&equal.back().object==&identities[0]);
        for(unsigned i=1;i<20;++i)check(equal[i].object==&identities[i]);
    });
    test("Point manager sorts mixed cullers before flags then geometry",[=]{
        ObjectNode a,b,c;pose(a,V{2,1,0});pose(b,V{4,1,0});pose(c,V{3,1,0});
        a.flags=collisionCandidateFlags;b.flags=collisionCandidateFlags;c.flags=ObjectNode::rootFlag;
        GridObject ga{&a,[]{return 1.f;}},gb{&b,[]{return 1.f;}},gc{&c,[]{return 1.f;}};
        BinSphereNode leaf{V{2,1,0},1,&ga};QuadSphereGrid q(V{0,0,0},32,32);
        check(q.create(gb,V{4,1,0},1)&&q.create(gc,V{3,1,0},1));
        CollisionCandidateRequest request{CollisionCandidateRequest::Kind::Segment,V{0,1,0},V{10,0,0},0};
        GridResults out={&gc},visited;GridSegmentSortState state;
        queryCollisionSegmentGrid(&leaf,q,request,out,state,[&](GridObject& object){visited.push_back(&object);return &object==&ga;});
        check(visited==GridResults({&gb,&ga})&&out==GridResults({&ga}));
    });
    test("Point dispatcher ignores ordinary sphere gates but rejects groups and self root",[]{
        CollisionObjectState source,target;source.identity=1;source.root.identity=1;source.groups=8;
        target.identity=2;target.root.identity=2;target.radius=0;target.checkedStamp=100;target.root.sleeping=true;
        check(acceptsPointObjectPair(source,target));target.groups=8;check(!acceptsPointObjectPair(source,target));
        target.groups=0;target.flags=1;check(!acceptsPointObjectPair(source,target));target.flags=0;target.root.identity=1;
        check(!acceptsPointObjectPair(source,target));target.root.identity=2;target.identity=1;check(!acceptsPointObjectPair(source,target));
    });
}
