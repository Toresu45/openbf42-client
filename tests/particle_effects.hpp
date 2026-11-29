// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/particle_effects.hpp"
#include "../src/armor_effect_selection.hpp"
static void particleEffectTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    test("Particle random retains PPC two-round generator and uniform endpoints",[]{
        ParticleRandom random;
        for(float numerator:{6719744.f,10294256.f,7274552.f,6425842.f,8491558.f,11897048.f,3105378.f,13985656.f})
            check(random.uniform()==numerator/16777216.f,"PPC integer generator sequence changed");
        ParticleRandom zero(0);check(zero.uniform()==2.f/16777216.f,"Zero seed retains positive minimum");
    });
    test("Particle distributions preserve ignored operands and sign draw order",[]{
        ParticleRandom random,control;
        check(random.sample(ParticleDistribution::parse("CRD_NONE/4/99/0"))==4);
        check(random.uniform()==control.uniform(),"NONE unexpectedly consumed random input");
        ParticleRandom signedRandom;
        check(signedRandom.sample(ParticleDistribution::parse("CRD_UNIFORM/2/6/1"))==-std::fma(4.f,10294256.f/16777216.f,2.f));
        ParticleRandom exponential;
        check(exponential.sample(ParticleDistribution::parse("CRD_EXPONENTIAL/0/180/0"))==0,"Exponential second argument is ignored in original");
        check(exponential.uniform()==10294256.f/16777216.f);
    });
    test("Particle normal distribution uses cached second sample",[]{
        ParticleRandom random,control;
        auto normal=ParticleDistribution::parse("CRD_NORMAL/0/1/0");
        float first=random.sample(normal),second=random.sample(normal);
        control.uniform();control.uniform();
        check(first<0&&second>0&&std::isfinite(first)&&std::isfinite(second));
        check(random.uniform()==control.uniform(),"Cached normal consumed another pair");
    });
    test("Particle time curves preserve authored keys and sampled interpolation",[]{
        auto curve=ParticleCurve::parse("0/0|20/8|80/2|100/0");
        check(curve.samples[10]==4&&curve.samples[20]==8&&curve.samples[50]==5&&curve.samples[80]==2);
        check(curve.at(.125f)==5&&curve.at(0)==0&&curve.at(1)==0);
        check(ParticleCurve::parse("0/2|100/2").at(.7234f)==2);
    });
    test("Particle atlas preserves original grid multiplier and wrapping",[]{
        auto a=originalParticleUV(16,1),b=originalParticleUV(16,1.25f),c=originalParticleUV(16,8);
        check(a[0].x==0&&a[0].y==.25f&&a[2].x==.25f&&a[2].y==.5f);
        check(b[0].x==.25f&&b[0].y==.25f);
        check(c[0].x==0&&c[0].y==0,"Original initial frame 8 wraps to tile zero");
        check(originalParticleUV(8,1)[2].x==.5f,"Original non-square grid uses remainder branch");
        check(originalParticleUV(0,1)[2].x==1&&originalParticleUV(0,1)[2].y==1);
    });
    test("Particle color console keeps complete tuples and stops at trailing fields",[]{
        auto clean=originalParticleColorCurves("0/212/208/200/255|100/200/200/200/0");
        auto extra=originalParticleColorCurves("0/212/208/200/255|100/200/200/200/0/0/0/0");
        for(unsigned i=0;i<4;++i)check(clean[i].samples==extra[i].samples,"Trailing Hellfire fields discarded authored smoke color");
        auto aircraft=originalParticleColorCurves("0/141/125/95/0|6/195/180/152/150|82/198/186/150/67|150/51/35/5/200");
        check(aircraft[0].at(.82f)==198&&aircraft[3].at(1)==67,"Out-of-range stock aircraft dust key discarded valid render samples");
        auto stopped=originalParticleColorCurves("0/1/2/3/4/9|100/8/8/8/8");
        check(stopped[0].at(1)==1&&stopped[3].at(1)==4,"Extra field must stop the whole original stream");
        auto space=originalParticleColorCurves("0/1/2/3/4 |100/8/8/8/8");
        check(space[0].at(1)==1,"Unformatted continuation skipped whitespace");
        bool rejected=false;try{(void)originalParticleColorCurves("0/1/2");}catch(const std::exception&){rejected=true;}check(rejected,"Unwritten tuple values were invented");
    });
    test("Visual and sound Armor stages share original strict death selector",[]{
        const std::map<int,int> stages={{-45,1},{-1,2},{0,3},{20,4},{50,5}};
        check(originalArmorEffectStage(stages,20.f,-1,false)->first==20);
        check(originalArmorEffectStage(stages,std::nextafter(20.f,21.f),-1,false)->first==50);
        check(originalArmorEffectStage(stages,51.f,-1,false)==stages.end());
        check(originalArmorEffectStage(stages,0,45,false)->first==-45);
        check(originalArmorEffectStage(stages,0,99,true)->first==-1);
        check(originalArmorEffectStage(stages,0,99,false)->first==0);
    });
    test("Emitter visibility uses the original first-person FOV branch",[]{
        check(originalEmitterVisible(-1,false,true)&&!originalEmitterVisible(-1,true,false));
        check(originalEmitterVisible(0,false,true)&&!originalEmitterVisible(0,true,false));
        check(!originalEmitterVisible(std::nextafter(0.f,1.f),false,true)&&originalEmitterVisible(1,true,false));
        check(originalEmitterVisible(-1,false,false)&&originalEmitterVisible(1,false,false));
        check(!originalEmitterVisible(-1,true,true)&&!originalEmitterVisible(1,true,true));
    });
    test("Empty particle scene is independent from audio and supports lifecycle cleanup",[]{
        ParticleEffects effects;ParticleScene scene(effects);scene.start(1,"missing",matrix_identity_float4x4);
        scene.update(1.f/30,-14.73f);check(scene.sprites(matrix_identity_float4x4).empty());
        scene.stop(1);scene.reset();check(scene.activeParticles()==0&&scene.activeEmitters()==0);
    });
}
