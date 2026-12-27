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
    Levels saved{}, pending{-1,-1}, target{}, candidate{-1,-1};
    bool early{}, applying{}, tracking{}, seen{}, waiting{};
    std::uint64_t nextSample{};

    // Read before travel tears down the old world. Never persist an unconfirmed sample.
    void beforeTravel(Levels live) {
        pending=tracking && !waiting && live.valid() ? live : Levels{-1,-1};
    }
    void enter(bool title) {
        target=pending.valid() ? pending : saved;
        pending={-1,-1};
        applying=title;
        early=seen=waiting=false;
        if(title) tracking=false;
        candidate={-1,-1};
    }
    bool acceptEarly(Levels live) {
        // A missing profile can leave the uninitialized 1/1 defaults intact.
        if(!applying || seen || !live.valid() || live.matches({1,1})) return false;
        target=live;
        early=true;
        return true;
    }
    void observeMenu(std::uint64_t now, bool prompt, bool menu) {
        if(prompt) seen=true;
        if(applying && !prompt && menu) {
            applying=false;
            tracking=waiting=true;
            nextSample=now+1000;
        }
    }
    void transition(Levels live) {
        // Menu visibility can precede deserialization. The empty profile also reports 1/1.
        // Confirmation can expose the preloaded values before a second load
        // resets them. Keep protecting the mixer until stable menu samples.
        if(early || !live.valid() || live.matches({1,1})) return;
        if(waiting || (applying && seen)) target=live;
        waiting=false;
    }
    // Require two matching samples so a transient slider movement isn't persisted.
    bool sample(std::uint64_t now, Levels live) {
        if(!tracking || now<nextSample) return false;
        nextSample=now+250;
        if(!live.valid() || !live.matches(candidate)) {
            candidate=live;
            return false;
        }
        if(waiting) { target=live; waiting=false; }
        if(saved.matches(live)) return false;
        saved=live;
        return true;
    }
};
