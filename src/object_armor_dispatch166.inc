// SPDX-License-Identifier: GPL-3.0-or-later
// ObjectSimpleOwner136::Impl. Armor::status sends synchronously, before storing HP.
    Impl* ownerOf(ObjectNode& node){
        if(&node==&object)return this;
        auto* live=services.simpleOwner?services.simpleOwner(node):nullptr;
        return live?live->impl_.get():nullptr;
    }
    ArmorState* nearestArmor(){
        for(auto* node=&object;node;node=node->parent){
            auto* live=ownerOf(*node);
            if(live&&live->armor)return &live->armor->state;
        }
        return nullptr;
    }
    bool nearestPcoOccupied(){
        for(auto* node=&object;node;node=node->parent){
            auto* live=ownerOf(*node);
            if(live&&live->pco)return live->pco->player!=nullptr;
        }
        return false;
    }
    void releaseDestroyedPart(){
        object.updateFlags(0x1000);
        auto* parent=object.parent;
        if(!parent)return;
        detach();
        auto& root=parent->root();
        const float height=2.f*root.boundingRadius(*services.traversal);
        auto direction=object.worldPosition();
        direction.y+=height;
        direction-=root.worldPosition();
        const float squared=simd_length_squared(direction);
        if(std::abs(squared-1.f)>=std::numeric_limits<float>::epsilon()){
            if(squared>=std::numeric_limits<float>::epsilon())direction*=1.f/std::sqrt(squared);
            else direction={0,0,0};
        }
        if(mobilePhysics){
            mobilePhysics->linear.velocity=direction*10.f;
            mobilePhysics->rotationalSpeed={0,0,0};
        }else if(pointPhysics)pointPhysics->linear.velocity=direction*10.f;
        if(services.armorPartDetached)services.armorPartDetached(object);
    }
    void receiveArmorMessage(unsigned message){
        // Kit, Projectile and SupplyDepot override the virtual and consume these
        // three messages on a pure client. Emitter accepts only its start/stop.
        if(kit||projectile||supplyDepot||emitter)return;
        if(soldier&&message!=21)return;
        if(firearm&&!originalFirearmPassesArmorMessage166(*firearm))return;
        if(effect&&(definition->effect->minimumDepth>=0||
                    (services.effects.particlesDisabled&&services.effects.particlesDisabled())))return;
        auto* nearest=nearestArmor();
        if(originalHandleLeafArmorMessage166(message,nearest,object,*services.traversal,tail->destroyedBytes,
            bool(mobilePhysics||pointPhysics),spring?&*spring:nullptr,wing?&*wing:nullptr,floater?&*floater:nullptr))return;

        // Original Bundle calls the selected child's virtual, then reads its
        // live sibling link. A detachable child can change that link mid-call.
        if(originalTemplateHasBundleBase(definition->templateClass)){
            for(auto* child=object.child(*services.traversal);child;child=child->sibling)
                if(auto* live=ownerOf(*child))live->receiveArmorMessage(message);
            if(message==21&&definition->explodePartAtDestroy&&nearest&&nearest->sendingMessage){
                releaseDestroyedPart();
                nearest=nearestArmor();
            }
        }
        if(nearest&&nearest->sendingMessage){
            auto& bytes=tail->destroyedBytes;
            if(message==21){
                bytes[0]=1;
                if(definition->noCollisionAsDestroyed)object.updateFlags(0,0x200);
            }else{
                bytes[0]=0;
                bytes[1]=message==20;
            }
        }
        if(message==21&&!soldier&&tail->sound){
            tail->sound->release();
            tail->sound.reset();
        }
        if(engine)originalHandleEngineArmorMessage166(*engine,message,nearest,message==19&&nearestPcoOccupied());
    }
