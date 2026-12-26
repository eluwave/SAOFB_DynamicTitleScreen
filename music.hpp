#pragma once
#include <cstdint>

struct TitleMusic {
    bool started{}, active{}, owned{}, seen{}, closing{};
    std::uint64_t closedAt{};

    // The profile mix can arrive several frames after PressStart disappears.
    bool ready(std::uint64_t now, bool prompt, bool menu, float volume) {
        if(prompt) {
            seen=true;
            closing=false;
            return false;
        }
        if(!seen) return false;
        if(!closing) {
            closing=true;
            closedAt=now;
        }
        auto elapsed=now-closedAt;
        return volume==0 || (menu && elapsed>=2000) || elapsed>=10000;
    }
};
