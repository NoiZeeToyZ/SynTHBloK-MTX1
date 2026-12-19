#pragma once

#include <atomic>
#include <cstdint>
#include "SharedSlot.hpp"

namespace userhold {

static const int kMax = 128;
struct Table {
    std::atomic<int64_t> ids[kMax];
    std::atomic<uint32_t> gen{1};
    Table() { for (int i = 0; i < kMax; i++) ids[i].store(-1); }
};
inline Table& get() { static Table* t = sharedslot::get<Table>("SYNTHBLOK_USERHOLD_1"); return *t; }

inline uint32_t gen() { return get().gen.load(std::memory_order_acquire); }
inline bool held(int64_t id) {
    if (id < 0) return false;
    Table& t = get();
    for (int i = 0; i < kMax; i++) if (t.ids[i].load(std::memory_order_relaxed) == id) return true;
    return false;
}

inline bool hold(int64_t id) {
    if (id < 0 || held(id)) return false;
    Table& t = get();
    for (int i = 0; i < kMax; i++) if (t.ids[i].load() < 0) { t.ids[i].store(id); t.gen.fetch_add(1, std::memory_order_release); return true; }
    return false;
}
inline int count() {
    Table& t = get();
    int n = 0;
    for (int i = 0; i < kMax; i++) n += t.ids[i].load(std::memory_order_relaxed) >= 0 ? 1 : 0;
    return n;
}
inline void clear() {
    Table& t = get();
    for (int i = 0; i < kMax; i++) t.ids[i].store(-1);
    t.gen.fetch_add(1, std::memory_order_release);
}

}
