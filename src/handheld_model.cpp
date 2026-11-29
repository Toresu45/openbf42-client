// SPDX-License-Identifier: GPL-3.0-or-later
#include "handheld_model.hpp"
#include "soldier_kit_geometry.hpp"
#include "object_template_registry.hpp"
#include "template_child_transform.hpp"
#include "binary.hpp"
#include "vehicle_model.hpp"
#include "collision_transform.hpp"
#include <algorithm>
#include <set>
#include <sstream>
namespace bf {
namespace {
void require(bool ok,const std::string& reason){if(!ok)throw std::runtime_error(reason);}
struct Command {std::string key,args;size_t sourceLine;};
using Commands=std::vector<Command>;
Commands commands(const std::string& text) {
    Commands out;std::istringstream in(text);std::string line;bool block=false;size_t sourceLine=0;
    while(std::getline(in,line)) {
        ++sourceLine;
        std::istringstream words(line);std::string key,args;words>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}
        if(block||key.empty()||key=="rem")continue;
        std::getline(words,args);auto first=args.find_first_not_of(" \t\r");
        args=first==std::string::npos?"":args.substr(first,args.find_last_not_of(" \t\r")-first+1);
        if(args.size()>1&&args.front()=='"'&&args.back()=='"')args=args.substr(1,args.size()-2);
        out.push_back({key,args,sourceLine});
    }require(!block,"Unclosed handheld comment");return out;
}
std::vector<std::string> words(const std::string& value){std::vector<std::string> out;std::string s;std::istringstream in(value);while(in>>s)out.push_back(s);return out;}
struct Child {std::string name,bone;V3 position={0,0,0},rotation={0,0,0};int variants=0;};
struct Object {std::string type,skeleton,geometry,selector;bool main=false;std::vector<Child> children;int activeChild=-1;};
}
HandheldVisualDefinition HandheldVisualDefinition::load(Vfs& v,const std::string& name,const std::string& source,
    std::shared_ptr<const SoldierKitGeometryCatalog> geometry) {
    HandheldVisualDefinition out;out.name=canonical(name);
    std::map<std::string,Object> objects;
    std::map<std::string,SkeletalPose> bindingSkeletons;
    std::set<std::string> visited,stack;std::string activeObject;
    std::function<void(std::string)> read;
    read=[&](std::string path) {
        path=canonical(path);if(visited.count(path))return;require(stack.size()<32&&stack.insert(path).second,"Recursive handheld include");
        for(const auto& [key,args,sourceLine]:commands(v.text(path))) {
            auto w=words(args);
            if(key=="run"||key=="include") {require(w.size()==1,"Unresolved handheld include arguments");auto child=(std::filesystem::path(path).parent_path()/w[0]).lexically_normal();if(!child.has_extension())child+=".con";read(child.generic_string());}
            // Original console lookup rejects these unregistered punctuation
            // tokens with status 2 and executeLines continues. Keep this lexical
            // class bounded to the two recovered punctuation tokens; operators,
            // aliases and unsupported alphabetic control flow still fail below.
            else if(key=="**"||key=="`")
                out.unresolved.push_back(path+":"+std::to_string(sourceLine)+": unknown console command "+key+" (continues at next line)");
            else if(key=="objecttemplate.create") {require(w.size()==2,"Invalid handheld object");activeObject=canonical(w[1]);objects[activeObject]=Object{};objects[activeObject].type=canonical(w[0]);}
            else if(key=="objecttemplate.active")activeObject=canonical(args);
            else if(key=="lodselectortemplate.hasfirstpersonlod"){
                // Retail contains hasDestroyedLod and addLodDistance, but no
                // first-person selector property. OldConsole reports the
                // unknown method and leaves the selected template unchanged.
                out.unresolved.push_back(path+":"+std::to_string(sourceLine)+": unknown console command "+key+" (continues at next line)");
            }
            else if(key.rfind("lodselectortemplate.",0)==0)continue; // Resolved by the mounted selector manager below.
            else if(key.rfind("objecttemplate.",0)==0) {
                require(objects.count(activeObject),"Unknown active handheld object: "+activeObject+" in "+path);auto& o=objects.at(activeObject);auto p=key.substr(15);
                if(p=="geometry"||p=="setgeometry"){if(!w.empty())o.geometry=canonical(w.front());}else if(p=="createskeleton")o.skeleton=canonical(args);
                else if(p=="useskeletonpartasmain")o.main=true;else if(p=="lodselector")o.selector=canonical(args);
                else if(p=="addtemplate"){Child c;c.name=canonical(args);o.children.push_back(c);o.activeChild=int(o.children.size())-1;}
                else if(p=="setactivetemplate"){require(w.size()==1,"Invalid active handheld child");o.activeChild=std::stoi(w[0]);}
                else if(p=="setrandomgeometries"){
                    require(w.size()==1||w.size()==2,"Invalid handheld child variant arguments");
                    const int member=w.size()==2?std::stoi(w[1]):o.activeChild;
                    if(member>=0&&size_t(member)<o.children.size())o.children[size_t(member)].variants=std::stoi(w[0]);
                }
                else if(p=="bindtoskeletonpart"&&o.type!="animatedbundle"&&o.type!="handfirearms"&&o.type!="firearms") {
                    // Console validator0x1204a0 requires AnimatedBundleTemplate.
                    // SimpleObject/LodObject do not inherit that implementation;
                    // original rejection leaves their authored child unbound.
                    out.unresolved.push_back(path+":"+std::to_string(sourceLine)+": bindToSkeletonPart rejected for "+o.type+" "+activeObject+" (continues at next line)");
                }
                else if(p=="setposition"||p=="setrotation")
                    applyTemplateChildTransform(p,args,o.activeChild,o.children);
                else if(p=="bindtoskeletonpart"){
                    require(!o.children.empty()&&w.size()==1,"Unsupported AnimatedBundle child binding");
                    // AnimatedBundleTemplate::bindToSkeletonPart (0xc8dd0)
                    // appends only when its currently loaded skeleton resolves
                    // the bone. A failed lookup preserves any earlier binding.
                    if(o.skeleton.empty()||!v.contains(o.skeleton))continue;
                    auto pose=bindingSkeletons.find(o.skeleton);
                    if(pose==bindingSkeletons.end())
                        pose=bindingSkeletons.emplace(o.skeleton,decodeSkeleton(v.read(o.skeleton))).first;
                    auto bone=canonical(w.front());
                    std::replace(bone.begin(),bone.end(),'_',' ');
                    if(pose->second.find(bone)>=0)o.children.back().bone=std::move(bone);
                }
            }else require(key.rfind("geometrytemplate.",0)==0||key=="geometry.scale"||key.rfind("sound.",0)==0,"Unsupported handheld model control flow: "+key);
        }
        stack.erase(path);visited.insert(path);
    };
    // The common selectors are authored component definitions, not an item-name
    // lookup. Root files stay isolated from unrelated gameplay declarations.
    auto common=std::filesystem::path(source).parent_path().parent_path()/"common/objects.con";
    auto commonGeometry=common.parent_path()/"geometries.con";
    if(v.contains(commonGeometry.generic_string()))read(commonGeometry.generic_string());
    if(v.contains(common.generic_string()))read(common.generic_string());
    auto geometryFile=std::filesystem::path(source).parent_path()/"geometries.con";
    if(v.contains(geometryFile.generic_string()))read(geometryFile.generic_string());read(source);
    require(objects.count(out.name),"Missing handheld root");
    std::function<void(const std::string&,int,const Child*,unsigned,const std::string&)> add;
    add=[&](const std::string& id,int parent,const Child* child,unsigned depth,const std::string& key) {
        if(child&&child->variants>0){
            require(child->variants<256,"Handheld variant count exceeds native projection");
            HandheldVisualDefinition::Variant group;group.node=out.nodes.size();group.key=key;
            Child leaf=*child;leaf.variants=0;
            for(int i=1;i<=child->variants;++i){const auto selected=id+std::to_string(i);
                const auto found=objects.find(selected);require(found!=objects.end()&&found->second.children.empty(),"Missing or non-leaf handheld child variant");
                const size_t before=out.nodes.size();add(selected,parent,&leaf,depth,key);
                require(out.nodes.size()==before+1,"Unresolved handheld variant topology");group.alternatives.push_back(out.nodes.back());out.nodes.pop_back();
            }
            auto placeholder=group.alternatives.front();
            for(const auto& alternative:group.alternatives)require(alternative.type==placeholder.type&&alternative.skeleton==placeholder.skeleton&&alternative.mainBone==placeholder.mainBone,"Handheld variants change animation component metadata");
            placeholder.name=id;placeholder.mesh.clear();out.nodes.push_back(std::move(placeholder));out.variants.push_back(std::move(group));return;
        }
        require(depth<32,"Recursive handheld hierarchy");auto found=objects.find(id);
        if(found==objects.end()){out.unresolved.push_back("External nonvisual child: "+id);return;}
        const auto& o=found->second;
        require(o.type=="handfirearms"||o.type=="simpleobject"||o.type=="animatedbundle"||o.type=="lodobject","Unsupported handheld visual object: "+o.type);
        HandheldVisualNode node;node.name=id;node.type=o.type;node.parent=parent;node.skeleton=o.skeleton;node.mainBone=o.main;
        if(child){node.relative=placementTransform(child->position,child->rotation);node.boundBone=child->bone;}
        if(!o.geometry.empty()){
            // SimpleObjectTemplate resolves its GeometryTemplate through the
            // mounted manager. A mod may share the same magazine or trigger
            // between weapons declared in different directories.
            if(!geometry)geometry=SoldierKitGeometryCatalog::load(v);
            const auto found=geometry->definitions.find(o.geometry);
            if(found==geometry->definitions.end()){
                // setGeometry (0x1bbff4) returns false on unknown ordinary
                // names. SimpleObject keeps its children and existing pose.
                require(o.geometry.find(':')==std::string::npos,"Unrecovered dynamic handheld geometry: "+o.geometry);
                out.unresolved.push_back("Missing handheld geometry: "+o.geometry+" on "+id);
            }else{
                const auto& g=found->second;
                require(g.type=="standardmesh","Unrecovered handheld skinned geometry");
                node.mesh=g.file;node.scale=g.scale;if(node.mesh.rfind("standardmesh/",0)!=0)node.mesh="standardmesh/"+node.mesh;
                if(std::filesystem::path(node.mesh).extension()!=".sm")node.mesh+=".sm";
            }
        }
        size_t index=out.nodes.size();out.nodes.push_back(std::move(node));
        if(o.type=="lodobject") {
            if(!geometry)geometry=SoldierKitGeometryCatalog::load(v);
            const auto selector=geometry->lodSelectors->findLodSelector(o.selector);
            require(selector&&selector->unappliedCommands.empty(),"Incomplete handheld LOD selector: "+o.selector);
            require(canonical(selector->type)=="distcompareselector2"&&selector->path.empty()&&!selector->hasDestroyedLod&&
                o.children.size()==selector->distances.size()+1,"Unrecovered handheld selector path or destroyed branch");
            for(float distance:selector->distances)out.nodes[index].lodSquaredDistances.push_back(distance*distance);
            require(std::is_sorted(out.nodes[index].lodSquaredDistances.begin(),out.nodes[index].lodSquaredDistances.end()),
                "Unrecovered handheld negative distance ordering");
            for(size_t n=0;n<o.children.size();++n){const auto& c=o.children[n];add(c.name,int(index),&c,depth+1,id+"/"+std::to_string(n));}
        }else for(size_t n=0;n<o.children.size();++n){const auto& c=o.children[n];add(c.name,int(index),&c,depth+1,id+"/"+std::to_string(n));}
    };
    add(out.name,-1,nullptr,0,{});return out;
}
M4 animatedBundleBoundChild(const M4& bone) {
    // c7aa4..c877c uses the LOCAL bone (+8), not Skeleton's absolute (+48).
    auto basis=animatedBundleBoneBasis();
    return originalMatrixMultiply(basis,originalMatrixMultiply(bone,basis));
}
HandheldModel::HandheldModel(Vfs& v,HandheldVisualDefinition d,const AnimationStates& s):assets(&v),states(&s),definition(std::move(d)) {
    require(!definition.nodes.empty(),"Empty handheld model");
    for(size_t i=0;i<definition.nodes.size();++i) {
        const auto& node=definition.nodes[i];transforms.push_back(node.relative);
        if(!node.skeleton.empty()){auto pose=decodeSkeleton(v.read(node.skeleton));skeletons.emplace(i,Skeleton{pose,pose,{}});}
        if(!node.mesh.empty())geometry.emplace(i,loadVehicleMesh(v,node.mesh));
    }
    for(const auto& group:definition.variants)for(const auto& alternative:group.alternatives)
        if(!alternative.mesh.empty()&&!variantMeshes.count(alternative.mesh))variantMeshes.emplace(alternative.mesh,loadVehicleMesh(v,alternative.mesh));
    require(definition.nodes[0].mainBone&&skeletons.count(0)&&skeletons.at(0).pose.bones.size()>=2,"Unrecovered handheld root without main skeleton");
    // Original main-root dispatch follows exactly two first-child links.
    auto first=[&](size_t p){for(size_t n=0;n<definition.nodes.size();++n)if(definition.nodes[n].parent==int(p))return n;throw std::runtime_error("Missing handheld command child");};
    commandNode=first(first(0));require(definition.nodes[commandNode].type=="animatedbundle"&&skeletons.count(commandNode),"Unrecovered handheld state recipient");
    for(const auto& n:definition.nodes)if(!n.boundBone.empty())require(n.parent>=0&&skeletons.count(n.parent)&&skeletons.at(n.parent).pose.find(n.boundBone)>=0,"Unresolved handheld bone binding");
}
void HandheldModel::selectChildVariants(const std::map<std::string,std::string>& selected){
    for(const auto& group:definition.variants){
        const auto name=selected.find(group.key);require(name!=selected.end(),"Handheld variant lacks actual item construction choice");
        const auto alternative=std::find_if(group.alternatives.begin(),group.alternatives.end(),[&](const auto& node){return node.name==name->second;});
        require(alternative!=group.alternatives.end(),"Handheld variant differs from retained child declarations");
        if(definition.nodes[group.node].name==alternative->name)continue;
        definition.nodes[group.node]=*alternative;
        if(alternative->mesh.empty())geometry.erase(group.node);else geometry[group.node]=variantMeshes.at(alternative->mesh);
    }
}
const BoneAnimation& HandheldModel::clip(const AnimationClip& c) {
    auto path=canonical(c.path);if(std::filesystem::path(path).extension()!=".baf")path+=".baf";
    auto i=clips.find(path);if(i==clips.end())i=clips.emplace(path,decodeBoneAnimation(assets->read(path))).first;return i->second;
}
void HandheldModel::reset(){for(auto& [node,s]:skeletons){(void)node;s.pose=s.bind;s.animation.reset();}for(size_t n=0;n<transforms.size();++n)transforms[n]=definition.nodes[n].relative;}
void HandheldModel::sample(size_t n){
    // ASM updateAnimations 0x3a8a0c..18 guards the current reference, not its
    // contained animation. 0x3a8a6c separately tests the current animation.
    auto& s=skeletons.at(n);if(!s.animation||!s.animation->canSample(0))return;
    if(auto* previous=s.animation->previousAnimationClip())clip(*previous).apply(s.pose,s.animation->previousPhase,1-s.animation->blend,previous->loop);
    if(auto* current=s.animation->activeClip())clip(*current).apply(s.pose,s.animation->phase,s.animation->blend,current->loop);
}
void HandheldModel::updateSkeleton(size_t n,float dt,const AnimationRandom& next) {
    auto& s=skeletons.at(n);
    if(s.animation){
        s.animation->checkTransitions(next);
        // updateState returns the OUTER state's newly-entered reset flag
        // (0x3a8e10..0x3a9160), ignoring the recursive call's return value.
        const bool reset=s.animation->current!=s.animation->previousState&&
            states->states.at(s.animation->current).resetSkeleton;
        s.animation->update(dt,0,next,definition.nodes[n].name);if(reset)s.pose=s.bind;
    }
    sample(n);s.pose.transform();
}
void HandheldModel::setAnimationState(int state,const AnimationRandom& next) {
    require(state>=0&&size_t(state)<states->states.size(),"Unresolved handheld animation command");
    auto& s=skeletons.at(commandNode);
    if(!s.animation)s.animation=std::make_unique<AnimationInstance>(*states,0);
    if(s.animation->setCurrent(state))updateSkeleton(commandNode,0,next);
}
void HandheldModel::advance(float dt,const AnimationRandom& next) {
    require(std::isfinite(dt)&&dt>=0,"Invalid handheld display clock");
    updateSkeleton(commandNode,dt,next);
}
void HandheldModel::update(const M4& hand) {
    auto& root=skeletons.at(0).pose;root.bones[0].local=hand;
    transforms[0]=animatedBundleMainRoot(root.bones[0].local,root.bones[1].local);
    for(size_t n=1;n<definition.nodes.size();++n) {
        const auto& d=definition.nodes[n];auto relative=d.relative;
        if(!d.boundBone.empty()){const auto& p=skeletons.at(d.parent).pose;relative=animatedBundleBoundChild(p.bones.at(p.find(d.boundBone)).local);}
        transforms[n]=originalMatrixMultiply(relative,transforms.at(d.parent));
    }
}
const AnimationInstance* HandheldModel::animation() const {return skeletons.at(commandNode).animation.get();}
const SkeletalPose* HandheldModel::skeleton(size_t n) const {auto i=skeletons.find(n);return i==skeletons.end()?nullptr:&i->second.pose;}
bool HandheldModel::nodeVisible(size_t node,const M4& world,V3 camera,float fov,float factor,bool comparison,bool highest) const {
    require(node<definition.nodes.size()&&std::isfinite(factor)&&std::isfinite(fov),"Invalid handheld draw context");
    size_t child=node;
    for(int parent=definition.nodes[child].parent;parent>=0;child=size_t(parent),parent=definition.nodes[child].parent) {
        const auto& p=definition.nodes[size_t(parent)];if(p.type!="lodobject")continue;
        size_t requested=0;
        if(comparison&&!highest) {
            const V3 position=originalTransformPoint(world,transforms.at(size_t(parent)).columns[3].xyz);
            const V3 d=camera-position;
            const float squared=std::fma(d.z,d.z,std::fma(d.x,d.x,d.y*d.y));
            const float scaled=squared*factor,fovSquared=fov*fov,metric=scaled*fovSquared;
            requested=size_t(std::lower_bound(p.lodSquaredDistances.begin(),p.lodSquaredDistances.end(),metric)-p.lodSquaredDistances.begin());
        }
        size_t ordinal=0;
        for(size_t n=0;n<child;++n)if(definition.nodes[n].parent==parent)++ordinal;
        if(ordinal!=requested)return false;
    }
    return true;
}
}
