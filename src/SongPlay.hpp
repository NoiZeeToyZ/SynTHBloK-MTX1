#pragma once
// PLAY plays the song (Nick, Nov 16 2026): with a COMPOSER in the patch, the controller's PLAY on any MTX module
// (the JAM's PLAY button, or the PLAY of any GridController.hpp profile) toggles the COMPOSER's RUN, which starts
// the whole song from the top, and every PLAY light shows the COMPOSER's run state. No COMPOSER: PLAY is the
// module's own (RUN; LOOP plays its loop), as before.
// The COMPOSER claims the slot from its process() and lets go when bypassed or deleted; the members only read it
// and leave PLAY presses for the COMPOSER to take in its own process(), so nothing crosses threads unguarded.
// One object per Rack process (SharedSlot.hpp), so the free MTX-8 finds a COMPOSER in the paid plugin.
// (Dec 3 2026, Nick: "composer works the way it's supposed to, but PLAY still works when the other modules are synced")
// A COMPOSER whose CLOCK jack is patched follows another module's clock (e.g. MTX-1's CLOCK OUT): then PLAY is the
// module's own again (the module that has the JAM starts / stops, the COMPOSER follows its clock). (Slot v2: new name.)
// GPL-3.0-or-later like the free singles.
#include <atomic>
#include <cstdint>
#include "SharedSlot.hpp"

namespace songplay {

struct Slot {
    std::atomic<int64_t> composer{-1};   // module id of the COMPOSER in the patch (-1: none)
    std::atomic<bool> running{false};    // its RUN
    std::atomic<int> presses{0};         // PLAY presses waiting for it
    std::atomic<bool> clocked{false};    // its CLOCK jack is patched: it follows, so PLAY stays the module's own
};
inline Slot& slot() { static Slot* s = sharedslot::get<Slot>("SYNTHBLOK_SONGPLAY_2"); return *s; }

// --- the COMPOSER, every sample: publishes its RUN; true = PLAY was pressed (an odd number of times): toggle RUN
inline bool composerPoll(int64_t id, bool running, bool clocked = false) {
    Slot& s = slot();
    int64_t none = -1;
    s.composer.compare_exchange_strong(none, id);
    if (s.composer.load() != id) return false;   // another COMPOSER has it (the first one in the patch)
    s.running.store(running);
    s.clocked.store(clocked);
    return (s.presses.exchange(0) & 1) != 0;
}
inline void composerLeave(int64_t id) {
    Slot& s = slot();
    int64_t me = id;
    if (s.composer.compare_exchange_strong(me, -1)) { s.running.store(false); s.presses.store(0); s.clocked.store(false); }
}

// --- the members
inline bool present() { return slot().composer.load() >= 0; }
inline bool conducts() { return present() && !slot().clocked.load(); }   // the COMPOSER runs on its own clock
// the controller's PLAY: true = it went to the COMPOSER (the module does nothing itself)
inline bool pressPlay() {
    if (!conducts()) return false;   // no COMPOSER, or it follows a clock: PLAY is the module's own
    slot().presses.fetch_add(1);
    return true;
}
// the PLAY light: the COMPOSER's run state when there is one, else the module's own
inline int light(int own) { return conducts() ? (slot().running.load() ? 127 : 0) : own; }
// (Dec 17 2026, Nick: "the RUN button isn't connecting to PLAY") A member passes its songOwner (the COMPOSER on whose
// row it sits, -1: none): PLAY goes to the COMPOSER only when that COMPOSER conducts THIS module. A module that is not
// on the COMPOSER's rows (or no COMPOSER, or a COMPOSER that follows a CLOCK cable) starts / stops itself.
inline bool conductsMember(int64_t owner) { return conducts() && owner >= 0 && owner == slot().composer.load(); }
inline bool pressPlay(int64_t owner) {
    if (!conductsMember(owner)) return false;
    slot().presses.fetch_add(1);
    return true;
}
inline int light(int own, int64_t owner) { return conductsMember(owner) ? (slot().running.load() ? 127 : 0) : own; }

}  // namespace songplay

SHAREDSLOT_WARM(kSongPlayWarm, songplay::slot())
