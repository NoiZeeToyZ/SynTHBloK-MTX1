#pragma once

#include <atomic>
#include <cstdint>
#include "SharedSlot.hpp"

namespace jamown {

struct Owner { std::atomic<int64_t> o{-1}; };
inline std::atomic<int64_t>& owner() { static Owner* w = sharedslot::get<Owner>("SYNTHBLOK_JAMOWNER_1"); return w->o; }

struct Link {
    bool active = false, wasEnabled = false;

    int update(int64_t id, bool enabled) {
        std::atomic<int64_t>& o = owner();
        if (enabled && !wasEnabled) o = id;
        if (!enabled && o == id) o = -1;
        int64_t none = -1;
        if (enabled) o.compare_exchange_strong(none, id);
        wasEnabled = enabled;
        bool a = enabled && o == id;
        int r = a == active ? 0 : a ? 1 : -1;
        active = a;
        return r;
    }
};
inline void claim(int64_t id) { owner() = id; }
inline void release(int64_t id) { int64_t me = id; owner().compare_exchange_strong(me, -1); }

}

SHAREDSLOT_WARM(kJamOwnerWarm, jamown::owner())
