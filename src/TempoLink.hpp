#pragma once

#include <atomic>
#include <cstdint>
#include "SharedSlot.hpp"

namespace tempolink {

struct Shared {
    std::atomic<int64_t> leader{-1};
    std::atomic<uint32_t> tick{0};
    std::atomic<uint32_t> beat{0};
    std::atomic<uint32_t> resetGen{0};
    std::atomic<float> bpm{120.f};
};
inline Shared& shared() { static Shared* s = sharedslot::get<Shared>("SYNTHBLOK_TEMPOLINK_1"); return *s; }

struct Out { bool clock = false; bool reset = false; };

struct Link {
    double timer = 0.0;
    uint32_t lastTick = 0, lastReset = 0, lastBeat = 0;
    float lastBpm = -1.f;
    float quiet = 0.f;
    bool joined = false;

    Out process(int64_t id, float dt, float& bpm, bool reset) {
        Shared& S = shared();
        Out o;
        if (!joined) {
            joined = true;
            lastTick = S.tick.load(); lastReset = S.resetGen.load(); lastBeat = S.beat.load(); quiet = 0.f;
            lastBpm = -1.f;
        }

        if (lastBpm >= 0.f && bpm != lastBpm) S.bpm.store(bpm);
        else if (S.bpm.load() != bpm) {
            if (S.leader.load() < 0 && lastBpm < 0.f) S.bpm.store(bpm);
            else bpm = S.bpm.load();
        }
        lastBpm = bpm;

        int64_t none = -1;
        S.leader.compare_exchange_strong(none, id);
        uint32_t b = S.beat.load();
        if (b != lastBeat) { lastBeat = b; quiet = 0.f; } else quiet += dt;
        if (S.leader.load() != id && quiet > 0.1f) { S.leader.store(id); timer = 0.0; }
        bool lead = S.leader.load() == id;
        if (reset) S.resetGen.fetch_add(1);
        uint32_t rg = S.resetGen.load();
        bool anyReset = rg != lastReset;
        lastReset = rg;
        o.reset = anyReset && !reset;
        if (lead) {
            S.beat.fetch_add(1);
            lastBeat = S.beat.load();
            if (anyReset) timer = 0.0;
            double step = 15.0 / std::max(1.f, S.bpm.load());
            timer += dt;
            if (timer >= step) { timer = std::min(timer - step, step); S.tick.fetch_add(1); }
        }
        uint32_t t = S.tick.load();
        o.clock = t != lastTick;
        lastTick = t;
        return o;
    }

    void leave(int64_t id) {
        if (!joined) return;
        joined = false;
        int64_t me = id;
        shared().leader.compare_exchange_strong(me, -1);
    }
};

}

SHAREDSLOT_WARM(kTempoLinkWarm, tempolink::shared())
