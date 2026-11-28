// CYN environmental acoustics. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <vector>

class CynNatureDsp {
    static constexpr unsigned N=32;
    std::array<float,8> env{};
    std::array<float,N> low{}, bass{}, damp{}, reflections{};
    std::vector<float> history;
    unsigned channels=0, rate=0, length=0, cursor=0;
    static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
    float tap(unsigned c,unsigned delay) const {
        return history[((cursor+length-delay)%length)*channels+c];
    }
public:
    void process(float* audio,int frames,unsigned ch,unsigned hz,std::uint64_t packed) {
        if(!audio||frames<=0||!ch||ch>N||hz<8000||hz>384000)return;
        if(channels!=ch||rate!=hz){
            channels=ch;rate=hz;length=hz/4+1;cursor=0;
            try{history.assign(static_cast<std::size_t>(length)*channels,0.f);}
            catch(...){channels=rate=length=0;return;}
            env.fill(0);low.fill(0);bass.fill(0);damp.fill(0);reflections.fill(0);
        }
        std::array<float,8> target{};
        for(unsigned i=0;i<8;++i)target[i]=float((packed>>(i*8))&255)/255.f;
        // Environment variables: depth, enclosure, size, hard surfaces,
        // vegetation, rain, movement/exposure, dimension.
        const float smooth=1.f-std::exp(-1.f/(.24f*hz));
        const float fast=1.f-std::exp(-1.f/(.12f*hz));
        const float bPole=1.f-std::exp(-6.2831853f*170.f/hz);
        const unsigned d1=hz*19/1000,d2=hz*43/1000,d3=hz*83/1000,d4=hz*149/1000;
        for(int f=0;f<frames;++f){
            for(unsigned i=0;i<8;++i)env[i]+=(target[i]-env[i])*(i==0?fast:smooth);
            float water=clamp(env[0]*16.f,0.f,1.f);
            float depth=env[0], enclosure=env[1], space=env[2], hard=env[3], plants=env[4], rain=env[5], wind=env[6], dimension=env[7];
            float room=clamp(enclosure*(.12f+.72f*hard)*(1.f-.72f*plants),0.f,1.f);
            float cave=room*space;
            float nether=clamp(1.f-std::abs(dimension-.5f)*2.f,0.f,1.f);
            float end=clamp((dimension-.5f)*2.f,0.f,1.f);
            float reflectionMix=clamp(.32f*room+.22f*cave+.12f*nether+.23f*end+.46f*water,0.f,.70f);
            float dark=clamp(.14f*room+.22f*plants+.12f*rain+.08f*wind,0.f,.40f);
            float cutoff=18000.f*(1.f-dark)*(1.f-water)+(1050.f-650.f*depth)*water;
            float pole=1.f-std::exp(-6.2831853f*clamp(cutoff,300.f,18000.f)/hz);
            float feedback=clamp(.18f+.29f*room+.17f*cave+.12f*end+.14f*water,0.f,.72f);
            for(unsigned c=0;c<ch;++c){
                unsigned peer=ch==2?1-c:c;
                float earlyReflection=.57f*tap(c,d1)+.43f*tap(peer,d2);
                float lateReflection=.55f*tap(c,d3)+.45f*tap(peer,d4);
                reflections[c]=(1.f-space)*earlyReflection+space*lateReflection;
                // Water adds short pressure-like reflections even in open ocean.
                reflections[c]=(1.f-.42f*water)*reflections[c]+.42f*water*(.6f*earlyReflection+.4f*lateReflection);
            }
            for(unsigned c=0;c<ch;++c){
                float& sample=audio[f*ch+c];
                float dry=std::isfinite(sample)?sample:0.f;
                low[c]+=pole*(dry-low[c]);
                bass[c]+=bPole*(dry-bass[c]);
                // Preserve body and some consonants instead of simply reducing volume.
                float wetWater=.79f*low[c]+.18f*bass[c]+.12f*dry;
                float direct=(1.f-water)*(dry+dark*(low[c]-dry))+water*wetWater;
                damp[c]+=.12f*(reflections[c]-damp[c]);
                float echo=(1.f-water)*reflections[c]+water*damp[c];
                history[cursor*ch+c]=clamp(direct+feedback*echo,-2.f,2.f);
                float out=direct*(1.f-.18f*reflectionMix)+reflectionMix*echo;
                // A small decorrelated stereo reflection, no fabricated ambient noise.
                if(ch==2)out+=.06f*(1.f-enclosure)*wind*(reflections[c]-reflections[1-c]);
                if(water<.0001f&&reflectionMix<.0001f&&dark<.0001f&&wind<.0001f)sample=dry;
                else sample=clamp(out,-1.f,1.f);
            }
            if(++cursor==length)cursor=0;
        }
    }
};
