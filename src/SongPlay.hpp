#pragma once

#include <atomic>
#include <cstdint>
#include "SharedSlot.hpp"

namespace songplay {

struct Slot {
    std::atomic<int64_t> composer{-1};
    std::atomic<bool> running{false};
    std::atomic<int> presses{0};
    std::atomic<bool> clocked{false};
};
inline Slot& slot() { static Slot* s = sharedslot::get<Slot>("SYNTHBLOK_SONGPLAY_2"); return *s; }

inline bool composerPoll(int64_t id, bool running, bool clocked = false) {
    Slot& s = slot();
    int64_t none = -1;
    s.composer.compare_exchange_strong(none, id);
    if (s.composer.load() != id) return false;
    s.running.store(running);
    s.clocked.store(clocked);
    return (s.presses.exchange(0) & 1) != 0;
}
inline void composerLeave(int64_t id) {
    Slot& s = slot();
    int64_t me = id;
    if (s.composer.compare_exchange_strong(me, -1)) { s.running.store(false); s.presses.store(0); s.clocked.store(false); }
}

inline bool present() { return slot().composer.load() >= 0; }
inline bool conducts() { return present() && !slot().clocked.load(); }

inline bool pressPlay() {
    if (!conducts()) return false;
    slot().presses.fetch_add(1);
    return true;
}

inline int light(int own) { return conducts() ? (slot().running.load() ? 127 : 0) : own; }

inline bool conductsMember(int64_t owner) { return conducts() && owner >= 0 && owner == slot().composer.load(); }
inline bool pressPlay(int64_t owner) {
    if (!conductsMember(owner)) return false;
    slot().presses.fetch_add(1);
    return true;
}
inline int light(int own, int64_t owner) { return conductsMember(owner) ? (slot().running.load() ? 127 : 0) : own; }

}

SHAREDSLOT_WARM(kSongPlayWarm, songplay::slot())
