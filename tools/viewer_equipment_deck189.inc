// SPDX-License-Identifier: GPL-3.0-or-later
template<class Tick> static void auditEquipmentDeck(bf::JeepLiveWorld& world,bf::SoldierPreview& human,
    const std::string& wanted,const bf::HandWeaponState& item,const char* carrier,const Tick& tick){
    const auto placement=world.itemDeploy?world.itemDeploy(wanted,item.firearms().definition().projectile):std::nullopt;
    bf::demand(placement.has_value(),"Deck audit requires a deployed item");
    bf::JeepLiveInput input;
    size_t ship=0;
    while(ship<world.modelCount()&&(world.modelRemoved(ship)||bf::canonical(world.dynamics(ship).graph.model.name)!=bf::canonical(carrier)))++ship;
    bf::demand(ship<world.modelCount(),"Requested carrier absent from hosted map");
    auto& g=world.dynamics(ship).graph;
    auto& root=g.nodes.front()->object;
    bf::CollisionTraversalContext context;
    const auto radius=root.boundingRadius(context);
    bf::V3 lastDeck{};
    for(float section:{-.43f,.37f,0.f}){
        const auto target=root.worldPosition()+root.worldTransform().columns[2].xyz*(radius*section);
        const auto above=target+bf::V3{0,radius+2,0};
        std::optional<bf::CollisionMeshHit> deck;
        std::string surface;
        for(size_t n=0;n<g.nodes.size();++n){
            if(!g.nodes[n]->hasResponse)continue;
            auto& part=g.nodes[n]->object;
            auto* geom=bf::objectQueryGeometry(part,context);
            if(!geom||!geom->faces)continue;
            auto hit=geom->faces->query(part.worldTransform(),above,bf::V3{0,-2*(radius+2),0},1);
            if(hit&&(!deck||hit->point.y>deck->point.y)){deck=hit;surface=g.model.nodes[n].name;}
        }
        bf::demand(deck.has_value(),"No physical deck face at audit section");
        lastDeck=deck->point;
        auto pose=human.state().object.worldTransform();
        pose.columns[3].xyz=deck->point+bf::V3{0,1.4f,0}-pose.columns[2].xyz*placement->rootOffset.z;
        human.relocateLiving(pose);
        for(unsigned i=0;i<45;++i)tick();
        const auto at=human.state().object.worldPosition();const auto shots=world.weaponShots();
        const auto ammo=item.firearms().ammo();
        std::cout<<"DECK_BEFORE "<<g.model.name<<" section="<<section<<" surface="<<surface<<" y="<<deck->point.y<<" soldier="<<at.y<<" depth="<<(at.y-deck->point.y)<<" ammo="<<ammo<<std::endl;
        input={};input.fire=true;tick(input);
        for(unsigned i=0;i<60;++i)tick();
        std::cout<<"DECK_RESULT shots="<<world.weaponShots()-shots<<" ammo="<<item.firearms().ammo()<<std::endl;
        bf::demand(world.weaponShots()==shots&&item.firearms().ammo()==ammo,"Carried equipment was deployed through the carrier");
    }
    // Above the placement veto's two short segments, the airborne item is
    // legally deployed. Its ordinary mobile root should then meet the deck.
    auto drop=human.state().object.worldTransform();
    drop.columns[3].xyz=lastDeck+bf::V3{0,placement->vehicleCheckDepth+2.f,0}-drop.columns[2].xyz*placement->rootOffset.z;
    human.relocateLiving(drop);
    std::optional<size_t> deployed;bf::V3 atPublication{},offset;
    auto publish=world.vehicleSpawned;
    world.vehicleSpawned=[&](size_t id){
        if(publish)publish(id);
        if(bf::canonical(world.modelDefinition(id).name)!=bf::canonical(placement->vehicleTemplate))return;
        deployed=id;atPublication=world.modelWorld(id,0).columns[3].xyz;
        const auto expected=bf::originalMatrixMultiply(bf::placementTransform(placement->rootOffset,bf::V3{}),human.state().object.worldTransform());
        offset=atPublication-expected.columns[3].xyz;
    };
    input={};input.fire=true;tick(input);
    for(unsigned n=0;!deployed&&n<12;++n)tick();
    world.vehicleSpawned=std::move(publish);
    bf::demand(deployed.has_value(),"A legal placement above the deck failed");
    // Move the soldier off the planted PCO so contact with its deployer
    // does not disturb the observation of its hull/deck contact.
    drop.columns[3].xyz+=root.worldTransform().columns[2].xyz*4.f;human.relocateLiving(drop);
    for(unsigned n=0;n<120;++n)tick();
    const auto settled=world.modelWorld(*deployed,0).columns[3].xyz;
    std::cout<<"DROPPED_MORTAR initial="<<atPublication.y<<" recalled_lift="<<offset.y
        <<" final="<<settled.y<<" deck="<<lastDeck.y<<" delta="<<settled.y-lastDeck.y<<std::endl;
    bf::demand(std::abs(offset.y-placement->worldHeightOffset)<.001f,"Equipment deployment missed the configured world height");
    bf::demand(std::abs(settled.y-lastDeck.y)<1.f,"A legally placed emplacement passed through the deck");

    if(std::getenv("OPENBF42_AUDIT_MOVE_DECK")){
        const auto bridge=bf::vehicleEntryPoint(g,0);
        bf::demand(bridge.has_value(),"No authored carrier bridge entrance");
        auto door=human.state().object.worldTransform();
        door.columns[3].xyz=g.nodes[*bridge]->object.worldPosition();
        human.relocateLiving(door);
        input={};input.use=true;tick(input);
        bf::demand(world.drivenModel()==ship&&world.occupiedControlNode()==0,"Could not enter carrier bridge");
        const auto initialShip=root.worldPosition();bf::V3 travelled{};
        input={};input.landSea.throttle=1;input.soldier.forward=1;
        for(unsigned i=0;i<600&&simd_length(travelled)<6.f;++i){
            tick(input);travelled=root.worldPosition()-initialShip;
        }
        auto finalMortar=world.modelWorld(*deployed,0).columns[3].xyz;
        const bf::V3 above{finalMortar.x,finalMortar.y+3.f,finalMortar.z};
        auto* hull=bf::objectQueryGeometry(root,context);
        bf::demand(hull&&hull->faces,"Carrier hull lacks deck geometry");
        auto deck=hull->faces->query(root.worldTransform(),above,bf::V3{0,-6,0},1);
        std::cout<<"MOVING_CARRIER ship_displacement="<<simd_length(travelled)
            <<" equipment_displacement="<<simd_distance(settled,finalMortar)
            <<" deck_clearance="<<(deck?finalMortar.y-deck->point.y:999.f)<<std::endl;
        bf::demand(simd_length(travelled)>5&&simd_dot(finalMortar-settled,simd_normalize(travelled))>4&&
            deck&&std::abs(finalMortar.y-deck->point.y)<1,
            "Deployed equipment lost physical support while driving the carrier");
    }
    std::cout<<"PASS equipment carrier "<<g.model.name<<std::endl;
}
