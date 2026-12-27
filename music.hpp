#pragma once
#include <cmath>
#include <cstdint>

struct Levels {
    float bgm{}, se{};
    bool valid() const {
        return bgm>=0 && bgm<=1 && se>=0 && se<=1;
    }
    bool matches(Levels other) const {
        return std::abs(bgm-other.bgm)<.0001f && std::abs(se-other.se)<.0001f;
    }
};

struct TitleAudio {
    Levels saved{}, candidate{-1,-1};
    bool applying{}, tracking{}, seen{};
    std::uint64_t nextSample{};

    void enter(bool title) {
        applying=title;
        seen=false;
        if(title) tracking=false;
        candidate={-1,-1};
    }
    void observeMenu(std::uint64_t now, bool prompt, bool menu) {
        if(prompt) seen=true;
        if(applying && !prompt && menu) {
            applying=false;
            tracking=true;
            nextSample=now+1000;
        }
    }
    // Require two matching samples so a transient slider movement isn't persisted.
    bool sample(std::uint64_t now, Levels live) {
        if(!tracking || now<nextSample) return false;
        nextSample=now+250;
        if(!live.valid() || !live.matches(candidate)) {
            candidate=live;
            return false;
        }
        if(saved.matches(live)) return false;
        saved=live;
        return true;
    }
};
