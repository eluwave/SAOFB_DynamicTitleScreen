#include "motion.hpp"
#include <cassert>
#include <cstdio>
int main() {
    Settings s;
    Motion m;
    for (auto size : {Point{1920,1080},Point{3440,1440},Point{1280,1024}}) {
        for(float strength : {.018f,.1f}) {
            s.strength=strength;
            m={};
            for(int i=0;i<3600;++i) {
                auto t=m.step(s,1.f/60,{1,-1},size);
                assert(t.translation.x<0 && t.translation.y>0);
                assert(-t.translation.x<size.x*(t.scale.x-1)*.5f);
                assert(t.translation.y<size.y*(t.scale.y-1)*.5f);
                if(i==0) assert(t.scale.x>1.10f);
                if(i>180) assert(t.scale.x<=1.066f);
            }
        }
    }
    s={}; s.entrance=s.drift=false; s.breathing=0;
    for(int fps : {30,60,144,240}) {
        m={};
        for(int i=0;i<fps;i++) m.step(s,1.f/fps,{1,0},{1,1});
        assert(std::abs(m.position.x+s.strength*(1-std::exp(-3.f)))<1e-6f);
    }
    s.zoom=1;
    assert(m.step(s,.01f,{1,0},{1920,1080}).translation.x==0);
    puts("Motion checks passed");
}
