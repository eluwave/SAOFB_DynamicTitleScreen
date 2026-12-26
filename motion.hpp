#pragma once
#include <algorithm>
#include <cmath>

struct Settings {
    bool enabled=true, quietTitle=true, mouse=true, controller=false, drift=true, entrance=true;
    float strength=.018f, speed=3, zoom=1.05f, breathing=.015f, frequency=.15f;
    float amplitude=.005f, duration=3;
};
struct Point { float x{},y{}; };
struct Transform {
    Point translation, scale, shear;
    float angle{};
};
static_assert(sizeof(Transform)==28);

struct Motion {
    float time{}, idle{};
    Point last{}, position{};
    Transform step(const Settings& s, float dt, Point input, Point size) {
        dt=std::clamp(dt,0.f,.1f);
        time+=dt;
        if (std::abs(last.x-input.x)>.001f || std::abs(last.y-input.y)>.001f) {
            last=input;
            idle=0;
        } else idle+=dt;
        float drift=s.drift?s.amplitude*std::clamp(idle-2.f,0.f,1.f):0.f;
        float alpha=1-std::exp(-s.speed*dt);
        position.x+=alpha*(-input.x*s.strength+drift*std::sin(time*.45f)-position.x);
        position.y+=alpha*(-input.y*s.strength+drift*std::sin(time*.63f)-position.y);
        float intro=s.entrance?std::max(0.f,1-time/s.duration):0;
        float scale=s.zoom+.06f*intro*intro+.5f*s.breathing*(1-std::cos(time*s.frequency));
        // Reserve a small inset for pixel rounding, even with extreme INI values.
        float limit=std::max(0.f,(scale-1)*.5f-.001f);
        return {{std::clamp(position.x,-limit,limit)*size.x,
                 std::clamp(position.y,-limit,limit)*size.y},{scale,scale},{},0};
    }
};
