#pragma once

#include "plugin.hpp"
#include "OledUi.hpp"
#include "SharedSlot.hpp"
#include "UserHold.hpp"
#include <atomic>
#include <mutex>
#include <vector>
#include <algorithm>

namespace songlink {

enum Loop { L_NONE, L_PLAY, L_STOP, L_REC, L_ONCE, L_COUNT };
static const char* const kLoopName[L_COUNT] = {"-", "PLAY", "STOP", "REC", "ONCE"};

namespace songclock {
static const int kN = 8;
struct Entry {
    std::atomic<int64_t> id{-1};
    std::atomic<uint32_t> beat{0};
    std::atomic<uint32_t> ticks{0};
    std::atomic<uint32_t> resetGen{0};
    std::atomic<int> tickInBar{-1};
    std::atomic<bool> running{false};
    std::atomic<float> bpm{120.f};
};
struct Slot { Entry e[kN]; };
inline Slot& slot() { static Slot* s = sharedslot::get<Slot>("SYNTHBLOK_SONGCLOCK_1"); return *s; }
inline Entry* find(int64_t id) {
    if (id < 0) return NULL;
    Slot& s = slot();
    for (int i = 0; i < kN; i++) if (s.e[i].id.load() == id) return &s.e[i];
    return NULL;
}
inline Entry* claim(int64_t id) {
    if (Entry* e = find(id)) return e;
    Slot& s = slot();
    for (int i = 0; i < kN; i++) {
        int64_t none = -1;
        if (s.e[i].id.compare_exchange_strong(none, id)) { s.e[i].running.store(false); return &s.e[i]; }
    }
    return NULL;
}
inline void leave(int64_t id) { if (Entry* e = find(id)) { e->running.store(false); e->id.store(-1); } }
}

struct Member {
    Module* self = NULL;
    const char* songName = "?";
    int songPatterns = 8;
    bool songHasLoop = false;

    std::atomic<int> reqPattern{-1}, reqLoop{L_NONE};
    std::atomic<bool> songMuted{false}, songLinked{false};
    std::atomic<int> songRow{-1};

    std::atomic<int64_t> songOwner{-1};
    std::atomic<float> songLevel{1.f};
    std::atomic<float> songPk{0.f};
    float songGainSm = 1.f, songDt = 1.f / 48000.f, songPkHold = 0.f;

    std::atomic<float> songFadeSec{0.f};
    float songFadeP = 1.f, songLvlSm = 1.f;

    int64_t songIdOff = 0;
    bool songNoHold = false;
    int64_t songId() const { return self ? self->id + songIdOff : -1; }

    bool cwRolls = false;
    std::atomic<int64_t> cwOwner{-1};
    std::atomic<int> cwTicks{0}, cwRollN{1}, cwLane{-1};
    std::atomic<bool> cwResetReq{false};
    std::atomic<float> cwPeriod{0.125f};
    bool cwOwned() { return cwOwner.load(std::memory_order_relaxed) >= 0; }

    static bool cwSilentStep(int& rollN) { if (rollN > 0) return false; rollN = 1; return true; }

    bool cwClock(bool jackEdge, int& rollN) {
        rollN = 1;
        if (!cwOwned()) return scOn ? scEdge : jackEdge;
        if (cwTicks.exchange(0) <= 0) return false;
        rollN = std::max(0, std::min(8, cwRollN.exchange(1)));
        return true;
    }
    bool cwReset() { return cwOwned() ? cwResetReq.exchange(false) : scOn && scRst; }

    std::atomic<int> cwStepNow{-1}, cwHitCount{0};
    void cwNote(int step, int hits = 1) { cwStepNow.store(step, std::memory_order_relaxed); cwHitCount.fetch_add(hits, std::memory_order_relaxed); }

    virtual int songPatternNow() { return -1; }

    virtual int songJamLed(int idx) { return -1; }

    virtual void songSetPattern(int p) {}
    virtual void songDoLoop(int a) {}

    float songPoll(float dt) {

        uint32_t hg = userhold::gen();
        if (hg != holdGen) { holdGen = hg; holdOn = self && !songNoHold && userhold::held(self->id); }
        int p = reqPattern.exchange(-1);
#ifdef NZT_DEMO
        if (p > 1) p = 1;
#endif
        if (p >= 0 && !holdOn) songSetPattern(p);
        int a = reqLoop.exchange(L_NONE);
        if (a != L_NONE && !holdOn) songDoLoop(a);
        songFollow(dt);
        bool on = !(songMuted.load() && !holdOn);
        float lvl = clamp(songLevel.load(), 0.f, 1.f);
        float fs = songFadeSec.load(std::memory_order_relaxed);
        if (fs > 0.f) {
            songLvlSm += (lvl - songLvlSm) * std::min(1.f, dt / 0.005f);
            songFadeP = on ? std::min(1.f, songFadeP + dt / fs) : std::max(0.f, songFadeP - dt / fs);
            songGainSm = songLvlSm * std::sin(1.5707963f * songFadeP);
        } else {
            float tg = on ? lvl : 0.f;
            songGainSm += (tg - songGainSm) * std::min(1.f, dt / 0.005f);
            songLvlSm = lvl;
            songFadeP = lvl > 1e-6f ? clamp(songGainSm / lvl, 0.f, 1.f) : (on ? 1.f : 0.f);
        }
        songDt = dt;
        return songGainSm;
    }

    void songMeter(float l, float r) {
        float a = std::max(std::fabs(l), std::fabs(r));
        songPkHold = std::max(a, songPkHold * (1.f - 2.3f * songDt));
        songPk.store(songPkHold, std::memory_order_relaxed);
    }
    virtual ~Member() {}

    uint32_t holdGen = 0;
    bool holdOn = false;

    int scClockIn = -1, scRunParam = -1, scBpmParam = -1;
    bool scOn = false, scEdge = false, scRst = false, scWaitBar = false, scRunWas = false;
    uint32_t scTicks = 0, scResets = 0, scBeat = 0;
    int64_t scOwner = -1;
    float scQuiet = 0.f, scPeriod = 0.125f;
    void songFollowSetup(int clockIn, int runParam, int bpmParam = -1) { scClockIn = clockIn; scRunParam = runParam; scBpmParam = bpmParam; }

    bool songFed() { return cwOwned() || scOn; }
    float songPeriod() { return cwOwned() ? cwPeriod.load() : scPeriod; }
    void scSetRun(bool run) {
        if (self && scRunParam >= 0) self->params[scRunParam].setValue(run ? 1.f : 0.f);
    }
    void songFollow(float dt) {
        scEdge = scRst = false;
        if (!self || scClockIn < 0) { scOn = false; return; }
        int64_t own = songOwner.load();
        songclock::Entry* e = NULL;
        if (own >= 0 && songLinked.load() && !cwOwned() && !self->inputs[scClockIn].isConnected()) e = songclock::find(own);
        if (e) {
            uint32_t b = e->beat.load();
            if (b != scBeat || own != scOwner) { scBeat = b; scQuiet = 0.f; }
            else if ((scQuiet += dt) > 0.1f) e = NULL;
        }
        if (!e) { scOn = false; return; }
        const bool run = e->running.load();
        const uint32_t rg = e->resetGen.load(), t = e->ticks.load();
        scPeriod = 15.f / std::max(1.f, e->bpm.load());
        if (!scOn || own != scOwner) {
            scOn = true; scOwner = own;
            scResets = rg; scTicks = t; scRunWas = run; scWaitBar = run;
            scSetRun(run);
        } else {
            if (run != scRunWas) { scRunWas = run; scSetRun(run); if (!run) scWaitBar = false; }
            if (rg != scResets) { scResets = rg; scRst = true; scWaitBar = false; }
            if (t != scTicks) {
                scTicks = t;
                if (!scWaitBar) scEdge = true;
                else if (e->tickInBar.load() == 0) { scWaitBar = false; scRst = scEdge = true; }
            }
        }
        if (scBpmParam >= 0 && self->paramQuantities[scBpmParam]) {
            ParamQuantity* q = self->paramQuantities[scBpmParam];
            float b = clamp(e->bpm.load(), q->getMinValue(), q->getMaxValue());
            if (std::fabs(self->params[scBpmParam].getValue() - b) > 0.01f) self->params[scBpmParam].setValue(b);
        }
    }
};

struct Spin {
    std::atomic<bool> busy{false};
    void lock() { bool e = false; while (!busy.compare_exchange_weak(e, true, std::memory_order_acquire)) e = false; }
    void unlock() { busy.store(false, std::memory_order_release); }
};
struct Registry {
    Spin m;
    std::vector<Member*> v;
};

inline Registry& reg() { static Registry* r = sharedslot::get<Registry>("SYNTHBLOK_SONGLINK_4"); return *r; }

inline void join(Member* mb, Module* self, const char* name, int patterns, bool hasLoop) {
    mb->self = self; mb->songName = name; mb->songPatterns = patterns; mb->songHasLoop = hasLoop;
    Registry& r = reg();
    std::lock_guard<Spin> lk(r.m);
    r.v.push_back(mb);
}
inline void leave(Member* mb) {
    Registry& r = reg();
    std::lock_guard<Spin> lk(r.m);
    r.v.erase(std::remove(r.v.begin(), r.v.end(), mb), r.v.end());
}

struct RollTimer {
    int left = 0;
    float every = 0.f, t = 0.f;
    void start(int n, float stepSec) { left = n - 1; every = stepSec / std::max(1, n); t = 0.f; }
    void stop() { left = 0; }
    bool tick(float dt) {
        if (left <= 0) return false;
        t += dt;
        if (t < every) return false;
        t -= every; left--;
        return true;
    }
};

struct Info { int64_t id; const char* name; int patterns; bool hasLoop; int patNow; int64_t owner; };
inline std::vector<Info> list() {
    Registry& r = reg();
    std::lock_guard<Spin> lk(r.m);
    std::vector<Info> out;
    for (Member* mb : r.v)
        if (mb->self && mb->self->id >= 0)
            out.push_back({mb->songId(), mb->songName, mb->songPatterns, mb->songHasLoop, mb->songPatternNow(), mb->songOwner.load()});
    std::sort(out.begin(), out.end(), [](const Info& a, const Info& b) { return a.id < b.id; });
    return out;
}

template <typename F> bool with(int64_t id, F f) {
    Registry& r = reg();
    std::lock_guard<Spin> lk(r.m);
    for (Member* mb : r.v) if (mb->self && mb->songId() == id) { f(*mb); return true; }
    return false;
}

inline NVGcolor rowColor(int r, int a = 255) {
    static const unsigned char C[8][3] = {{0xff, 0xd7, 0x14}, {0xff, 0xb0, 0x00}, {0xff, 0x8c, 0x00}, {0xff, 0x6a, 0x00},
                                          {0xf0, 0x40, 0x00}, {0xcc, 0x1a, 0x00}, {0xb3, 0x17, 0x00}, {0xc2, 0x1a, 0x00}};
    r = std::max(0, std::min(7, r));
    return oled::tRGBA(C[r][0], C[r][1], C[r][2], a);
}

struct RowBadge : widget::Widget {
    Member* mb = NULL;
    template <class T> static RowBadge* create(Vec panel, T* module) {
        RowBadge* b = new RowBadge;
        b->mb = module;
        b->box.size = mm2px(Vec(10.5f, 4.2f));
        b->box.pos = Vec(panel.x - mm2px(7.6f) - b->box.size.x, mm2px(1.4f));
        return b;
    }

    bool placed = false;
    void step() override {
        widget::Widget::step();
        if (placed || !parent) return;
        placed = true;
        math::Rect b = box;
        for (int k = 0; k < 6; k++) {
            bool moved = false;
            for (widget::Widget* w : parent->children) {
                if (!dynamic_cast<app::SvgScrew*>(w)) continue;
                math::Rect s = w->box.grow(Vec(mm2px(0.6f), mm2px(0.3f)));
                if (s.intersects(b)) { b.pos.x = s.pos.x - b.size.x; moved = true; }
            }
            if (!moved) break;
        }
        box = b;
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1 || !mb || !mb->songLinked.load()) return;
        int r = mb->songRow.load();
        if (r < 0) return;
        NVGcolor c = rowColor(r);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, box.size.y * 0.5f);
        nvgFillColor(args.vg, c);
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        char t[8];
        snprintf(t, sizeof t, "ROW %d", r + 1);
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, box.size.y * 0.72f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::tRGB(0x14, 0x0c, 0x04));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f + 0.5f, t, NULL);
    }
};

}

SHAREDSLOT_WARM(kSongLinkWarm, songlink::reg())
SHAREDSLOT_WARM(kSongClockWarm, songlink::songclock::slot())
