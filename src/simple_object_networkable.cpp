// SPDX-License-Identifier: GPL-3.0-or-later
#include "simple_object_networkable.hpp"
#include "networkable_info.hpp"
#include "object_free_camera_owner.hpp"
#include "vehicle_damage.hpp"
#include "vehicle_physics.hpp"
#include "object_physics_owner140.hpp"
#include "skeletal_animation.hpp"
#include <cmath>
#include <cstring>
namespace bf {
SimpleObjectNetworkable::SimpleObjectNetworkable(FreeCameraNetworkMemory& memory):
    memory_(memory),allocation_(memory.allocateObject(0x60)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
SimpleObjectNetworkable::~SimpleObjectNetworkable(){
    if(update_)memory_.releaseUpdate(update_);
    memory_.releaseObject(allocation_,state_.pooledRelease!=0);
}
void SimpleObjectNetworkable::initialize(ObjectNode& root,const VehicleRootPhysics* body,const ArmorState* armor){
    object_=&root;body_=body;armor_=armor;state_.objectInterfacePublished=true;
    using Storage=SimpleObjectBaselineStorage;
    update_=memory_.allocateUpdate(Storage::count*Storage::stride);
    baseline_.reset(new Storage(update_));
    auto& baseline=*baseline_;
    for(size_t i=0;i<Storage::count;++i){
        // UPDATE C1 writes two identity poses and six zero vectors. The two
        // header words and the health/sleep/trailing bytes remain unwritten.
        for(size_t offset=8;offset<=0x84;offset+=4)
            baseline.putFloat(i,offset,(offset==0x20||offset==0x3c)?1.f:0.f);
    }
    const auto& initialPose=root.parent?root.relativeTransform():root.worldTransform();
    const auto rotation=originalFreeCameraNetworkQuaternion(initialPose);
    for(size_t i=0;i<4;++i)baseline.putFloat(0,0x14+i*4,rotation[i]);
    const auto copyVector=[&](size_t offset,V3 v){
        for(size_t i=0;i<3;++i)baseline.putFloat(0,offset+4*i,v[i]);
    };
    copyVector(8,initialPose.columns[3].xyz);
    if(body){
        copyVector(0x40,body->linear.velocity);
        copyVector(0x4c,body->linear.acceleration);
        copyVector(0x64,body->angular.velocity);
        copyVector(0x70,body->angular.acceleration);
        copyVector(0x58,body->linear.friction);
        copyVector(0x7c,body->linear.rotationalFriction);
        baseline.put(0,0x8c,uint8_t(body->sleepiness<=0),1);
    }
    if(dynamicBody_){
        copyVector(0x40,dynamicBody_->linear.velocity);copyVector(0x4c,dynamicBody_->linear.acceleration);
        copyVector(0x64,dynamicBody_->rotationalSpeed);copyVector(0x70,dynamicBody_->rotationalAcceleration);
        copyVector(0x58,dynamicBody_->linear.friction);copyVector(0x7c,dynamicBody_->linear.rotationalFriction);
        baseline.put(0,0x8c,uint8_t(dynamicBody_->sleepiness<=0),1);
    }
    if(armor){
        // ceil -> frsp -> 7a4420. The conversion saturates both ends and
        // maps an unordered input to UINT_MAX.
        const float hp=std::ceil(armor->hitpoints);
        const uint32_t bits=hp<0.f?0u:(!(double(hp)<4294967296.)?UINT32_MAX:uint32_t(hp));
        baseline.put(0,0x88,bits);
    }
    baseline.put(0,0x8d,0,1);
    previousInterpolation_=currentInterpolation_=-1; // init7705c..77068.
}
std::unique_ptr<SimpleObjectNetworkable> SimpleObjectNetworkable::attachRootPco(ObjectNode& root,
        const std::string& declaration,const ObjectFreeCameraNetworkServices& services,
        const VehicleRootPhysics* body,const ArmorState* armor){
    demand(!root.parent&&root.templateClass==playerControlTemplateClass,"SimpleObject root network factory requires a root PCO");
    return attach(root,declaration,services,body,nullptr,armor);
}
std::unique_ptr<SimpleObjectNetworkable> SimpleObjectNetworkable::attachObject(ObjectNode& root,
        const std::string& declaration,const ObjectFreeCameraNetworkServices& services,
        DynamicPhysicsConstruction140* body,ArmorState* armor){
    demand(!body||body->owner==&root,"SimpleObject network factory requires its direct actual PhysicsNode");
    return attach(root,declaration,services,nullptr,body,armor);
}
std::unique_ptr<SimpleObjectNetworkable> SimpleObjectNetworkable::attach(ObjectNode& root,
        const std::string& declaration,const ObjectFreeCameraNetworkServices& services,
        const VehicleRootPhysics* body,const DynamicPhysicsConstruction140* dynamic,const ArmorState* armor){
    if(declaration.empty())return {};
    demand(bool(services.infoManager),"Missing root network declaration manager binding");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Missing SimpleObject network class registration");
    const auto registration=services.classInfo(classId);
    if(!registration)return {};
    demand(registration->classId==classId&&registration->factoryAddress==0x80c938,"Unrecognized SimpleObject network factory");
    demand(services.memory,"Missing NetworkableBase pool for root equipment");
    std::unique_ptr<SimpleObjectNetworkable> component(new SimpleObjectNetworkable(*services.memory));
    component->dynamicBody_=dynamic;component->initialize(root,body,armor);
    auto* manager=services.infoManager();
    demand(manager,"SimpleObject network declaration manager disappeared during initialization");
    auto& state=component->state_;
    state.info=manager->getInfo(declaration);
    if(!state.info)return {};
    state.priority=state.info->priority();
    // setComponent retains one reference and the factory reference is dropped.
    return component;
}
void SimpleObjectNetworkable::bindReceiveServices(SimpleObjectNetworkReceiveServices services){
    demand(services.body==body_&&services.dynamicBody==dynamicBody_&&services.armor==armor_,
        "SimpleObject receive bindings differ from its actual initialized components");
    receive_=std::move(services);
}
net::SimpleObjectBaselineReferences140 SimpleObjectNetworkable::controlBaseline()const{
    // getBaseLine (77088) copies its newest ring entry. A later delta reads
    // these three vectors from +0, +0xc and +0x24 of the external slot.
    const auto sample=state_.baselineIndex;
    const auto read=[&](size_t offset)->std::array<float,3>{
        return {baseline_->readFloat(sample,offset),baseline_->readFloat(sample,offset+4),
                baseline_->readFloat(sample,offset+8)};
    };
    return {read(8),read(0x40),read(0x64)};
}
net::SimpleObjectNetworkUpdate140 SimpleObjectNetworkable::decodeReceive(net::NetworkBitReader& source,
        const std::array<float,3>& origin,float time,bool initial,bool fullPrecision,
        const std::optional<net::SimpleObjectBaselineReferences140>& refs)const{
    demand(object_&&baseline_&&state_.info&&receive_,"SimpleObject receive requires initialized actual owners and metadata");
    demand(std::isfinite(time),"Invalid remote object timestamp");
    net::SimpleObjectWireContext140 context;context.compressionOrigin=origin;
    context.mobile=body_!=nullptr||dynamicBody_!=nullptr;context.fullPrecision=fullPrecision;context.baseline=refs;
    if(armor_){const float hp=armor_->maxHitpoints;
        context.maximumHitpoints=hp<0?0u:(!(double(hp)<4294967296.)?UINT32_MAX:uint32_t(hp));}
    auto bits=source;auto update=net::readSimpleObjectNetworkUpdate140(bits,context);
    const auto finite=[](const auto& value){if(value)for(float n:*value)demand(std::isfinite(n),"Invalid remote object vector");};
    finite(update.position);finite(update.orientation);finite(update.linearVelocity);finite(update.linearAcceleration);
    finite(update.angularVelocity);finite(update.angularAcceleration);finite(update.friction);finite(update.rotationalFriction);
    initial=initial||state_.field1d||state_.info->predictionMode()==3;
    if(initial&&update.sleeping&&!*update.sleeping&&!state_.field14)
        demand(bool(receive_->framesBeforeSleep),"Remote object wake requires actual PhysicsNodeManager setting");
    if(update.objectField102)demand(bool(receive_->writeObjectField10a),"Remote object requires its actual field10a setter");
    // Unlike the retail sticky-error path, invalid inputs cannot partly mutate
    // the live receive ring. The original pose fields are already initialized.
    source=bits;return update;
}
void SimpleObjectNetworkable::validateNetworkUpdate(net::NetworkBitReader& source,
        const std::array<float,3>& origin,float time,bool initial,bool fullPrecision,
        const std::optional<net::SimpleObjectBaselineReferences140>& refs,std::optional<std::array<float,3>>* receivedVelocity)const{
    const auto update=decodeReceive(source,origin,time,initial,fullPrecision,refs);
    if(receivedVelocity)*receivedVelocity=update.linearVelocity;
}
void SimpleObjectNetworkable::receiveNetworkUpdate(net::NetworkBitReader& source,
        const std::array<float,3>& origin,float time,bool initial,bool fullPrecision,
        const std::optional<net::SimpleObjectBaselineReferences140>& refs,std::optional<float> debugTime){
    auto bits=source;const auto start=bits.position();
    const auto update=decodeReceive(bits,origin,time,initial,fullPrecision,refs);
    if(debugTime)demand(std::isfinite(*debugTime),"Invalid remote object debug timestamp");
    auto& state=state_;auto& b=*baseline_;
    initial=initial||state.field1d||state.info->predictionMode()==3;
    state.field1d=0;state.field30=uint32_t(start);
    if(initial)state.field24=0;
    size_t previous=state.baselineIndex;
    if(!state.field24){state.baselineIndex=state.field2c=0;previous=0;state.field24=1;}
    else{if(state.field24==16){state.field2c=(state.field2c+1)&15;--state.field24;}
        state.baselineIndex=(state.baselineIndex+1)&15;++state.field24;}
    const size_t index=state.baselineIndex;
    if(previous!=index){std::memcpy(b.bytes_+index*0x90,b.bytes_+previous*0x90,0x90);
        for(size_t i=0;i<0x90;++i)b.written_.set(index*0x90+i,b.written_.test(previous*0x90+i));}
    b.putFloat(index,4,time);if(debugTime)b.putFloat(index,0,*debugTime);
    const auto store=[&](size_t offset,const auto& value){if(value)for(size_t i=0;i<value->size();++i)b.putFloat(index,offset+4*i,(*value)[i]);};
    store(8,update.position);store(0x14,update.orientation);store(0x40,update.linearVelocity);store(0x4c,update.linearAcceleration);
    store(0x64,update.angularVelocity);store(0x70,update.angularAcceleration);store(0x58,update.friction);store(0x7c,update.rotationalFriction);
    if(update.sleeping)b.put(index,0x8c,*update.sleeping,1); // Wire boolean is isSleeping, not isAwake.
    if(update.hitpoints)b.put(index,0x88,*update.hitpoints);
    if(update.objectField102)b.put(index,0x8d,*update.objectField102,1);
    if(initial){
        simd::float4 q;for(size_t i=0;i<4;++i)q[i]=b.readFloat(index,0x14+4*i);
        auto pose=skeletonQuaternionMatrix(q);for(size_t i=0;i<3;++i)pose.columns[3][i]=b.readFloat(index,8+4*i);
        (object_->parent?object_->relative:object_->world)=pose;object_->updatePoseFlags(0x00500020);
        if(auto* body=receive_->body){
            const auto assign=[](V3& target,const auto& value){if(value)target={(*value)[0],(*value)[1],(*value)[2]};};
            assign(body->linear.velocity,update.linearVelocity);assign(body->linear.acceleration,update.linearAcceleration);
            assign(body->angular.velocity,update.angularVelocity);assign(body->angular.acceleration,update.angularAcceleration);
            assign(body->linear.friction,update.friction);assign(body->linear.rotationalFriction,update.rotationalFriction);
            if(update.sleeping&&!state.field14)body->sleepiness=*update.sleeping?-1:receive_->framesBeforeSleep();
        }
        if(auto* body=receive_->dynamicBody){
            const auto assign=[](V3& target,const auto& value){if(value)target={(*value)[0],(*value)[1],(*value)[2]};};
            assign(body->linear.velocity,update.linearVelocity);assign(body->linear.acceleration,update.linearAcceleration);
            assign(body->rotationalSpeed,update.angularVelocity);assign(body->rotationalAcceleration,update.angularAcceleration);
            assign(body->linear.friction,update.friction);assign(body->linear.rotationalFriction,update.rotationalFriction);
            if(update.sleeping&&!state.field14)body->sleepiness=*update.sleeping?-1:receive_->framesBeforeSleep();
        }
        state.field44=-1;
    }
    if(update.hitpoints&&!state.field14)receive_->armor->setHitpoints(float(*update.hitpoints));
    if(update.objectField102)receive_->writeObjectField10a(*update.objectField102);
    source=bits;
}
void SimpleObjectNetworkable::predictNetwork(float time,uint32_t interpolation,uint32_t extrapolation,uint32_t globalMode){
    if(state_.field1d)return;
    demand(receive_&&baseline_&&object_&&state_.info,"SimpleObject prediction requires actual initialized owners");
    demand(std::isfinite(time),"Invalid remote object prediction timestamp");
    auto& b=*baseline_;const size_t newest=state_.baselineIndex;
    auto* linear=receive_->body?&receive_->body->linear:receive_->dynamicBody?&receive_->dynamicBody->linear:nullptr;
    auto* angular=receive_->body?&receive_->body->angular.velocity:receive_->dynamicBody?&receive_->dynamicBody->rotationalSpeed:nullptr;
    auto* angularAcceleration=receive_->body?&receive_->body->angular.acceleration:receive_->dynamicBody?&receive_->dynamicBody->rotationalAcceleration:nullptr;
    auto* sleep=receive_->body?&receive_->body->sleepiness:receive_->dynamicBody?&receive_->dynamicBody->sleepiness:nullptr;
    if(linear){
        if(b.read(newest,0x8c,1)||state_.field40)*sleep=-1;
        else{demand(bool(receive_->framesBeforeSleep),"Object prediction requires actual wake setting");*sleep=receive_->framesBeforeSleep();}
        (void)object_->worldPosition(); // Original PhysicsNode::getAbsolutePosition virtual+2c.
    }
    int mode=state_.info->predictionMode();if(mode==1&&globalMode==2)mode=2;
    if(mode<0||mode>2)return;
    auto position=[&](size_t i){return V3{b.readFloat(i,8),b.readFloat(i,12),b.readFloat(i,16)};};
    auto quaternion=[&](size_t i){return simd::float4{b.readFloat(i,0x14),b.readFloat(i,0x18),b.readFloat(i,0x1c),b.readFloat(i,0x20)};};
    auto stamp=[&](size_t i){return b.readFloat(i,4);};
    auto clearForces=[&]{if(linear){linear->acceleration=linear->friction=linear->rotationalFriction={0,0,0};*angular=*angularAcceleration={0,0,0};}};
    auto apply=[&](V3 p,simd::float4 q){
        demand(simd::all(simd::isfinite(p))&&simd::all(simd::isfinite(q)),"Invalid original object prediction pose");
        auto pose=skeletonQuaternionMatrix(q);pose.columns[3].xyz=p;
        (object_->parent?object_->relative:object_->world)=pose;object_->updatePoseFlags(0x00500020);
    };
    if(mode==0){apply(position(newest),quaternion(newest));clearForces();return;}
    const float targetFloat=time-float(interpolation);
    if(mode==1){
        const double target=targetFloat;predictionTime_=target;
        float interval=0;
        if(linear){
            V3 velocity={0,0,0};
            if(state_.field24>=2){const size_t older=(newest+15)&15;interval=stamp(newest)-stamp(older);
                if(interval>0){const float scale=1.f/(interval/1000.f);velocity=(position(newest)-position(older))*scale;}}
            for(size_t k=0;k<3;++k)b.putFloat(newest,0x40+4*k,velocity[k]);
            linear->velocity=velocity;
        }
        clearForces();if(!linear)return; // Original mode1 static-node branch has no pose write.
        const double newestTime=stamp(newest);
        if(target>newestTime){
            const double beyond=target-newestTime;
            if(beyond<=double(extrapolation)){
                if(interval==0)interval=float(extrapolation);
                const float scale=interval/1000.f,fraction=float(beyond/double(interval));V3 p=position(newest);
                for(size_t k=0;k<3;++k){const float displacement=b.readFloat(newest,0x40+k*4)*scale;p[k]=p[k]+displacement*fraction;}
                apply(p,quaternion(newest));currentInterpolation_=-1;state_.field44=1;return;
            }
        }else{
            previousInterpolation_=currentInterpolation_;
            if(state_.field24>=2&&stamp(state_.field2c)<=target){
                size_t older=state_.field2c;
                for(size_t i=1;i<state_.field24;++i){const size_t newer=(state_.field2c+i)&15;
                    if(target<=double(stamp(newer))){
                        currentInterpolation_=int32_t(older);const float span=stamp(newer)-stamp(older);
                        if(span>0&&span<500.f){
                            if(currentInterpolation_!=previousInterpolation_){
                                const auto& oldPose=object_->parent?object_->relativeTransform():object_->worldTransform();
                                const auto oldQ=originalFreeCameraNetworkQuaternion(oldPose);
                                for(size_t k=0;k<3;++k)b.putFloat(older,0x24+k*4,oldPose.columns[3][k]);
                                for(size_t k=0;k<4;++k)b.putFloat(older,0x30+k*4,oldQ[k]);
                            }
                            const float fraction=span<=1.f?1.f:float((target-double(stamp(older)))/double(span));
                            const V3 a=position(older),z=position(newer);V3 p;
                            for(size_t k=0;k<3;++k){const float delta=z[k]-a[k],scaled=delta*fraction;p[k]=a[k]+scaled;}
                            apply(p,skeletonSlerp(quaternion(older),quaternion(newer),fraction));state_.field44=2;return;
                        }
                        break;
                    }
                    older=newer;
                }
            }
        }
        apply(position(newest),quaternion(newest));currentInterpolation_=-1;state_.field44=0;return;
    }
    // Mode2 deliberately truncates its delayed timestamp through original
    // __cvt_fp2unsigned; mode1 above retains the floating timestamp.
    const uint32_t integerTarget=targetFloat<0?0u:(!(double(targetFloat)<4294967296.)?UINT32_MAX:uint32_t(targetFloat));
    const float target=float(integerTarget);clearForces();
    if(target>stamp(newest)){
        const float beyond=target-stamp(newest);
        if(beyond<=float(extrapolation)){
            const float fraction=beyond/float(extrapolation);V3 p=position(newest);
            for(size_t k=0;k<3;++k)p[k]=p[k]+b.readFloat(newest,0x40+k*4)*fraction;
            apply(p,quaternion(newest));return;
        }
    }else if(state_.field24>=4&&stamp(state_.field2c)<=target){
        size_t older=state_.field2c;
        for(size_t i=1;i<state_.field24;++i){const size_t newer=(state_.field2c+i)&15;
            if(target<=stamp(newer)){
                if(newer!=newest&&older!=state_.field2c){
                    const float fraction=(target-stamp(older))/(stamp(newer)-stamp(older));
                    const float square=fraction*fraction,cube=square*fraction,threeSquare=3.f*square,twoCube=2.f*cube;
                    const V3 a=position(older),z=position(newer),left=a-position((older+15)&15),right=position((newer+1)&15)-z;
                    const float hz=-twoCube+threeSquare,ha=1.f+(twoCube-threeSquare);
                    const float hl=fraction+std::fma(-2.f,square,cube),hr=cube-square;V3 p;
                    for(size_t k=0;k<3;++k){const float aPart=a[k]*ha,zPart=z[k]*hz,leftPart=left[k]*hl,rightPart=right[k]*hr;
                        p[k]=((aPart+zPart)+leftPart)+rightPart;}
                    apply(p,skeletonSlerp(quaternion(older),quaternion(newer),fraction));return;
                }
                break;
            }
            older=newer;
        }
    }
    apply(position(newest),quaternion(newest));
}
}
