#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <atomic>

namespace gridctl {

enum Kind { JAM = 0, APC_MINI_MK2, LP_MINI_MK3, LP_X, LP_PRO_MK3,
            APC_MINI, LP_CLASSIC, LP_MK2, LP_PRO, MF64, NUM_BUILTIN };
static const int NUM_KINDS = NUM_BUILTIN;
static const int AUTO = -1;
static const int MAX_USER = 64;

namespace jam {

enum { SONG = 16, CLEAR = 19, DUPLICATE = 20, UP = 21, LEFT = 22, RIGHT = 23, DOWN = 24,
       PLAY = 112, REC = 113, PREV = 114, NEXT = 115, TEMPO = 116, GRID = 117, SOLO = 118, MUTE = 119 };
static const int kKnobFirstCC = 42, kKnobLastCC = 45, kKnobPushCC = 46;
inline const char* buttonName(int cc) {
    switch (cc) {
        case SONG: return "SONG"; case CLEAR: return "CLEAR"; case DUPLICATE: return "DUPLICATE"; case UP: return "UP";
        case LEFT: return "LEFT"; case RIGHT: return "RIGHT"; case DOWN: return "DOWN"; case PLAY: return "PLAY";
        case REC: return "REC"; case PREV: return "PREV"; case NEXT: return "NEXT"; case TEMPO: return "TEMPO";
        case GRID: return "GRID"; case SOLO: return "SOLO"; case MUTE: return "MUTE";
    }
    return nullptr;
}
}

struct Msg {
    uint8_t b[16];
    uint8_t n = 0;
    Msg() {}
    Msg(uint8_t a, uint8_t c, uint8_t d) { b[0] = a; b[1] = c; b[2] = d; n = 3; }
    bool operator==(const Msg& o) const { return n == o.n && !memcmp(b, o.b, n); }
};
struct MsgList {
    Msg m[24];
    int n = 0;
    void add(const Msg& x) { if (n < 24) m[n++] = x; }
};

enum Target : int16_t {
    T_NONE = 0,
    T_SCENE = 100,
    T_GROUP = 200,
    T_STRIP = 300,
    T_BTN = 400,
    T_KNOB = 600,
    T_KNOBPUSH = 601,
    T_SHIFT = 700,
};
struct Event {
    enum Type { NONE, PAD, CONTROL } type = NONE;
    int row = 0, col = 0;
    int target = T_NONE;
    int value = 0;
    bool noteOff = false;
};

inline bool eventToJam(const Event& e, int padBase, Msg* out) {
    if (e.type == Event::PAD) {
        int note = padBase + e.col - 8 * e.row;
        if (note < 0 || note > 127) return false;
        *out = Msg(e.noteOff ? 0x80 : 0x90, (uint8_t)note, (uint8_t)e.value);
        return true;
    }
    if (e.type != Event::CONTROL) return false;
    int t = e.target, cc = -1;
    if (t >= T_SCENE && t < T_SCENE + 8) cc = t - T_SCENE;
    else if (t >= T_GROUP && t < T_GROUP + 8) cc = 8 + t - T_GROUP;
    else if (t >= T_STRIP && t < T_STRIP + 8) cc = 48 + t - T_STRIP;
    else if (t >= T_BTN && t < T_BTN + 128) cc = t - T_BTN;
    else if (t == T_KNOB) cc = jam::kKnobFirstCC;
    else if (t == T_KNOBPUSH) cc = jam::kKnobPushCC;
    if (cc < 0) return false;
    *out = Msg(0xB0, (uint8_t)cc, (uint8_t)e.value);
    return true;
}

struct Led {
    enum Type { NONE, PAD, SCENE, GROUP, BUTTON, STRIP, KNOB } type = NONE;
    int row = 0, col = 0, index = 0;
    int value = 0;
};
inline Led jamToLed(const uint8_t* b, int n, int padBase) {
    Led l;
    if (n < 3) return l;
    int st = b[0] & 0xf0, a = b[1], v = b[2];
    if (st == 0x90 || st == 0x80) {
        int d = a - padBase + 56;
        if (d < 0 || d > 63) return l;
        l.type = Led::PAD; l.row = 7 - d / 8; l.col = d % 8; l.value = st == 0x80 ? 0 : v;
        return l;
    }
    if (st != 0xB0) return l;
    l.value = v;
    if (a < 8) { l.type = Led::SCENE; l.index = a; }
    else if (a < 16) { l.type = Led::GROUP; l.index = a - 8; }
    else if (jam::buttonName(a)) { l.type = Led::BUTTON; l.index = a; }
    else if (a >= jam::kKnobFirstCC && a <= jam::kKnobLastCC) l.type = Led::KNOB;
    else if (a >= 48 && a < 112) { l.type = Led::STRIP; l.index = (a - 48) % 8; }
    return l;
}

static const uint32_t kPalette[128] = {
    0x000000,0x1E1E1E,0x7F7F7F,0xFFFFFF,0xFF4C4C,0xFF0000,0x590000,0x190000,0xFFBD6C,0xFF5400,0x591D00,0x271B00,
    0xFFFF4C,0xFFFF00,0x595900,0x191900,0x88FF4C,0x54FF00,0x1D5900,0x142B00,0x4CFF4C,0x00FF00,0x005900,0x001900,
    0x4CFF5E,0x00FF19,0x00590D,0x001902,0x4CFF88,0x00FF55,0x00591D,0x001F12,0x4CFFB7,0x00FF99,0x005935,0x001912,
    0x4CC3FF,0x00A9FF,0x004152,0x001019,0x4C88FF,0x0055FF,0x001D59,0x000819,0x4C4CFF,0x0000FF,0x000059,0x000019,
    0x874CFF,0x5400FF,0x190064,0x0F0030,0xFF4CFF,0xFF00FF,0x590059,0x190019,0xFF4C87,0xFF0054,0x59001D,0x220013,
    0xFF1500,0x993500,0x795100,0x436400,0x033900,0x005735,0x00547F,0x0000FF,0x00454F,0x2500CC,0x7F7F7F,0x202020,
    0xFF0000,0xBDFF2D,0xAFED06,0x64FF09,0x108B00,0x00FF87,0x00A9FF,0x002AFF,0x3F00FF,0x7A00FF,0xB21A7D,0x402100,
    0xFF4A00,0x88E106,0x72FF15,0x00FF00,0x3BFF26,0x59FF71,0x38FFCC,0x5B8AFF,0x3151C6,0x877FE9,0xD31DFF,0xFF005D,
    0xFF7F00,0xB9B000,0x90FF00,0x835D07,0x392B00,0x144C10,0x0D5038,0x15152A,0x16205A,0x693C1C,0xA8000A,0xDE513D,
    0xD86A1C,0xFFE126,0x9EE12F,0x67B50F,0x1E1E30,0xDCFF6B,0x80FFBD,0x9A99FF,0x8E66FF,0x404040,0x757575,0xE0FFFF,
    0xA00000,0x350000,0x1AD000,0x074200,0xB9B000,0x3F3100,0xB35F00,0x4B1502};

static const uint32_t kJamHue[18] = {
    0x000000, 0xFF1000, 0xFF5000, 0xFF8000, 0xFFB000, 0xFFE000, 0xA0FF00, 0x00FF00, 0x00FF80,
    0x00FFFF, 0x00A0FF, 0x0000FF, 0x6000FF, 0xA000FF, 0xE000FF, 0xFF00C0, 0xFF0060, 0xFFFFFF};
static const float kJamLevel[4] = {0.12f, 0.3f, 0.6f, 1.f};

inline uint32_t scaleRgb(uint32_t c, float f) {
    int r = (int)std::lround(((c >> 16) & 255) * f), g = (int)std::lround(((c >> 8) & 255) * f), b = (int)std::lround((c & 255) * f);
    return (uint32_t)(r << 16 | g << 8 | b);
}
inline int nearestPalette(uint32_t c, bool allowOff) {
    int best = allowOff ? 0 : 1;
    long bestD = -1;
    for (int i = allowOff ? 0 : 1; i < 128; i++) {
        long dr = (long)((kPalette[i] >> 16) & 255) - (long)((c >> 16) & 255);
        long dg = (long)((kPalette[i] >> 8) & 255) - (long)((c >> 8) & 255);
        long db = (long)(kPalette[i] & 255) - (long)(c & 255);
        long d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
        if (bestD < 0 || d < bestD) { bestD = d; best = i; }
    }
    return best;
}
inline int jamHue(int v) { return v <= 0 ? 0 : (v / 4 > 17 ? 17 : v / 4); }
inline int jamLevel(int v) { return v > 71 ? 3 : v % 4; }

inline int paletteForJam(int v) {
    int h = jamHue(v);
    if (h == 0) return 0;
    return nearestPalette(scaleRgb(kJamHue[h], kJamLevel[jamLevel(v)]), false);
}

inline int apcHueForJam(int v) {
    int h = jamHue(v);
    return h == 0 ? 0 : nearestPalette(kJamHue[h], false);
}

inline uint8_t apcStatusForLevel(int lv) { static const uint8_t s[4] = {0x90, 0x91, 0x93, 0x96}; return s[lv & 3]; }

inline int paletteForButton(int v) {
    if (v <= 0) return 0;
    return nearestPalette(scaleRgb(0xFF8000, std::fmax(0.12f, v / 127.f)), false);
}

inline bool singleOnForJam(int v) { return v > 0 && (v > 71 || v % 4 >= 2); }

enum CtlType : uint8_t { C_NOTE = 0, C_CC = 1 };
struct Bind {
    uint8_t type;
    uint8_t num;
    int16_t normal;
    int16_t shifted;
};
#define GC_B(t, n, a, s) {t, n, (int16_t)(a), (int16_t)(s)}

static const Bind kApcBinds[] = {
    GC_B(C_NOTE, 0x70, T_SCENE + 0, T_BTN + jam::CLEAR),
    GC_B(C_NOTE, 0x71, T_SCENE + 1, T_BTN + jam::SOLO),
    GC_B(C_NOTE, 0x72, T_SCENE + 2, T_BTN + jam::REC),
    GC_B(C_NOTE, 0x73, T_SCENE + 3, T_BTN + jam::MUTE),
    GC_B(C_NOTE, 0x74, T_SCENE + 4, T_BTN + jam::GRID),
    GC_B(C_NOTE, 0x75, T_SCENE + 5, T_NONE),
    GC_B(C_NOTE, 0x76, T_SCENE + 6, T_NONE),
    GC_B(C_NOTE, 0x77, T_SCENE + 7, T_BTN + jam::PLAY),
    GC_B(C_NOTE, 0x64, T_GROUP + 0, T_BTN + jam::PREV),
    GC_B(C_NOTE, 0x65, T_GROUP + 1, T_BTN + jam::NEXT),
    GC_B(C_NOTE, 0x66, T_GROUP + 2, T_BTN + jam::DUPLICATE),
    GC_B(C_NOTE, 0x67, T_GROUP + 3, T_BTN + jam::TEMPO),
    GC_B(C_NOTE, 0x68, T_GROUP + 4, T_BTN + jam::UP),
    GC_B(C_NOTE, 0x69, T_GROUP + 5, T_BTN + jam::DOWN),
    GC_B(C_NOTE, 0x6A, T_GROUP + 6, T_BTN + jam::LEFT),
    GC_B(C_NOTE, 0x6B, T_GROUP + 7, T_BTN + jam::RIGHT),
    GC_B(C_NOTE, 0x7A, T_SHIFT, T_SHIFT),
    GC_B(C_CC, 0x30, T_STRIP + 0, T_STRIP + 0), GC_B(C_CC, 0x31, T_STRIP + 1, T_STRIP + 1),
    GC_B(C_CC, 0x32, T_STRIP + 2, T_STRIP + 2), GC_B(C_CC, 0x33, T_STRIP + 3, T_STRIP + 3),
    GC_B(C_CC, 0x34, T_STRIP + 4, T_STRIP + 4), GC_B(C_CC, 0x35, T_STRIP + 5, T_STRIP + 5),
    GC_B(C_CC, 0x36, T_STRIP + 6, T_STRIP + 6), GC_B(C_CC, 0x37, T_STRIP + 7, T_STRIP + 7),
    GC_B(C_CC, 0x38, T_KNOB, T_KNOB),
};

static const Bind kLpBinds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_GROUP + 0), GC_B(C_CC, 79, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_GROUP + 2), GC_B(C_CC, 59, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_GROUP + 4), GC_B(C_CC, 39, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_GROUP + 6), GC_B(C_CC, 19, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 91, T_BTN + jam::UP, T_BTN + jam::SOLO),
    GC_B(C_CC, 92, T_BTN + jam::DOWN, T_BTN + jam::MUTE),
    GC_B(C_CC, 93, T_BTN + jam::LEFT, T_BTN + jam::PREV),
    GC_B(C_CC, 94, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),
    GC_B(C_CC, 95, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),
    GC_B(C_CC, 96, T_BTN + jam::REC, T_BTN + jam::GRID),
    GC_B(C_CC, 97, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE),
    GC_B(C_CC, 98, T_SHIFT, T_SHIFT),
};

static const Bind kLpProBinds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_SCENE + 0), GC_B(C_CC, 79, T_SCENE + 1, T_SCENE + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_SCENE + 2), GC_B(C_CC, 59, T_SCENE + 3, T_SCENE + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_SCENE + 4), GC_B(C_CC, 39, T_SCENE + 5, T_SCENE + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_SCENE + 6), GC_B(C_CC, 19, T_SCENE + 7, T_SCENE + 7),
    GC_B(C_CC, 101, T_GROUP + 0, T_GROUP + 0), GC_B(C_CC, 102, T_GROUP + 1, T_GROUP + 1),
    GC_B(C_CC, 103, T_GROUP + 2, T_GROUP + 2), GC_B(C_CC, 104, T_GROUP + 3, T_GROUP + 3),
    GC_B(C_CC, 105, T_GROUP + 4, T_GROUP + 4), GC_B(C_CC, 106, T_GROUP + 5, T_GROUP + 5),
    GC_B(C_CC, 107, T_GROUP + 6, T_GROUP + 6), GC_B(C_CC, 108, T_GROUP + 7, T_GROUP + 7),
    GC_B(C_CC, 80, T_BTN + jam::UP, T_BTN + jam::UP),
    GC_B(C_CC, 70, T_BTN + jam::DOWN, T_BTN + jam::DOWN),
    GC_B(C_CC, 60, T_BTN + jam::CLEAR, T_BTN + jam::CLEAR),
    GC_B(C_CC, 50, T_BTN + jam::DUPLICATE, T_BTN + jam::DUPLICATE),
    GC_B(C_CC, 40, T_BTN + jam::GRID, T_BTN + jam::GRID),
    GC_B(C_CC, 30, T_BTN + jam::SONG, T_BTN + jam::SONG),
    GC_B(C_CC, 20, T_BTN + jam::PLAY, T_BTN + jam::PLAY),
    GC_B(C_CC, 10, T_BTN + jam::REC, T_BTN + jam::REC),
    GC_B(C_CC, 91, T_BTN + jam::LEFT, T_BTN + jam::LEFT),
    GC_B(C_CC, 92, T_BTN + jam::RIGHT, T_BTN + jam::RIGHT),
    GC_B(C_CC, 93, T_BTN + jam::PREV, T_BTN + jam::PREV),
    GC_B(C_CC, 94, T_BTN + jam::NEXT, T_BTN + jam::NEXT),
    GC_B(C_CC, 95, T_BTN + jam::TEMPO, T_BTN + jam::TEMPO),
    GC_B(C_CC, 2, T_BTN + jam::MUTE, T_BTN + jam::MUTE),
    GC_B(C_CC, 3, T_BTN + jam::SOLO, T_BTN + jam::SOLO),
};

static const Bind kApc1Binds[] = {
    GC_B(C_NOTE, 82, T_SCENE + 0, T_BTN + jam::CLEAR),
    GC_B(C_NOTE, 83, T_SCENE + 1, T_BTN + jam::SOLO),
    GC_B(C_NOTE, 84, T_SCENE + 2, T_BTN + jam::REC),
    GC_B(C_NOTE, 85, T_SCENE + 3, T_BTN + jam::MUTE),
    GC_B(C_NOTE, 86, T_SCENE + 4, T_BTN + jam::GRID),
    GC_B(C_NOTE, 87, T_SCENE + 5, T_NONE),
    GC_B(C_NOTE, 88, T_SCENE + 6, T_NONE),
    GC_B(C_NOTE, 89, T_SCENE + 7, T_BTN + jam::PLAY),
    GC_B(C_NOTE, 64, T_GROUP + 0, T_BTN + jam::UP),
    GC_B(C_NOTE, 65, T_GROUP + 1, T_BTN + jam::DOWN),
    GC_B(C_NOTE, 66, T_GROUP + 2, T_BTN + jam::LEFT),
    GC_B(C_NOTE, 67, T_GROUP + 3, T_BTN + jam::RIGHT),
    GC_B(C_NOTE, 68, T_GROUP + 4, T_BTN + jam::PREV),
    GC_B(C_NOTE, 69, T_GROUP + 5, T_BTN + jam::NEXT),
    GC_B(C_NOTE, 70, T_GROUP + 6, T_BTN + jam::DUPLICATE),
    GC_B(C_NOTE, 71, T_GROUP + 7, T_BTN + jam::TEMPO),
    GC_B(C_NOTE, 98, T_SHIFT, T_SHIFT),
    GC_B(C_CC, 48, T_STRIP + 0, T_STRIP + 0), GC_B(C_CC, 49, T_STRIP + 1, T_STRIP + 1),
    GC_B(C_CC, 50, T_STRIP + 2, T_STRIP + 2), GC_B(C_CC, 51, T_STRIP + 3, T_STRIP + 3),
    GC_B(C_CC, 52, T_STRIP + 4, T_STRIP + 4), GC_B(C_CC, 53, T_STRIP + 5, T_STRIP + 5),
    GC_B(C_CC, 54, T_STRIP + 6, T_STRIP + 6), GC_B(C_CC, 55, T_STRIP + 7, T_STRIP + 7),
    GC_B(C_CC, 56, T_KNOB, T_KNOB),
};

static const Bind kLpClassicBinds[] = {
    GC_B(C_NOTE, 8, T_SCENE + 0, T_GROUP + 0), GC_B(C_NOTE, 24, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_NOTE, 40, T_SCENE + 2, T_GROUP + 2), GC_B(C_NOTE, 56, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_NOTE, 72, T_SCENE + 4, T_GROUP + 4), GC_B(C_NOTE, 88, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_NOTE, 104, T_SCENE + 6, T_GROUP + 6), GC_B(C_NOTE, 120, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 104, T_BTN + jam::UP, T_BTN + jam::SOLO),
    GC_B(C_CC, 105, T_BTN + jam::DOWN, T_BTN + jam::MUTE),
    GC_B(C_CC, 106, T_BTN + jam::LEFT, T_BTN + jam::PREV),
    GC_B(C_CC, 107, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),
    GC_B(C_CC, 108, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),
    GC_B(C_CC, 109, T_BTN + jam::REC, T_BTN + jam::GRID),
    GC_B(C_CC, 110, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE),
    GC_B(C_CC, 111, T_SHIFT, T_SHIFT),
};

static const Bind kLpMk2Binds[] = {
    GC_B(C_NOTE, 89, T_SCENE + 0, T_GROUP + 0), GC_B(C_NOTE, 79, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_NOTE, 69, T_SCENE + 2, T_GROUP + 2), GC_B(C_NOTE, 59, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_NOTE, 49, T_SCENE + 4, T_GROUP + 4), GC_B(C_NOTE, 39, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_NOTE, 29, T_SCENE + 6, T_GROUP + 6), GC_B(C_NOTE, 19, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 104, T_BTN + jam::UP, T_BTN + jam::SOLO),
    GC_B(C_CC, 105, T_BTN + jam::DOWN, T_BTN + jam::MUTE),
    GC_B(C_CC, 106, T_BTN + jam::LEFT, T_BTN + jam::PREV),
    GC_B(C_CC, 107, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),
    GC_B(C_CC, 108, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),
    GC_B(C_CC, 109, T_BTN + jam::REC, T_BTN + jam::GRID),
    GC_B(C_CC, 110, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE),
    GC_B(C_CC, 111, T_SHIFT, T_SHIFT),
};

static const Bind kLpPro1Binds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_SCENE + 0), GC_B(C_CC, 79, T_SCENE + 1, T_SCENE + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_SCENE + 2), GC_B(C_CC, 59, T_SCENE + 3, T_SCENE + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_SCENE + 4), GC_B(C_CC, 39, T_SCENE + 5, T_SCENE + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_SCENE + 6), GC_B(C_CC, 19, T_SCENE + 7, T_SCENE + 7),
    GC_B(C_CC, 1, T_GROUP + 0, T_GROUP + 0), GC_B(C_CC, 2, T_GROUP + 1, T_GROUP + 1),
    GC_B(C_CC, 3, T_GROUP + 2, T_GROUP + 2), GC_B(C_CC, 4, T_GROUP + 3, T_GROUP + 3),
    GC_B(C_CC, 5, T_GROUP + 4, T_GROUP + 4), GC_B(C_CC, 6, T_GROUP + 5, T_GROUP + 5),
    GC_B(C_CC, 7, T_GROUP + 6, T_GROUP + 6), GC_B(C_CC, 8, T_GROUP + 7, T_GROUP + 7),
    GC_B(C_CC, 91, T_BTN + jam::UP, T_BTN + jam::UP),
    GC_B(C_CC, 92, T_BTN + jam::DOWN, T_BTN + jam::DOWN),
    GC_B(C_CC, 93, T_BTN + jam::LEFT, T_BTN + jam::LEFT),
    GC_B(C_CC, 94, T_BTN + jam::RIGHT, T_BTN + jam::RIGHT),
    GC_B(C_CC, 95, T_BTN + jam::PREV, T_BTN + jam::PREV),
    GC_B(C_CC, 96, T_BTN + jam::NEXT, T_BTN + jam::NEXT),
    GC_B(C_CC, 97, T_BTN + jam::TEMPO, T_BTN + jam::TEMPO),
    GC_B(C_CC, 80, T_BTN + jam::SONG, T_BTN + jam::SONG),
    GC_B(C_CC, 70, T_BTN + jam::SOLO, T_BTN + jam::SOLO),
    GC_B(C_CC, 60, T_BTN + jam::CLEAR, T_BTN + jam::CLEAR),
    GC_B(C_CC, 50, T_BTN + jam::MUTE, T_BTN + jam::MUTE),
    GC_B(C_CC, 40, T_BTN + jam::GRID, T_BTN + jam::GRID),
    GC_B(C_CC, 30, T_BTN + jam::DUPLICATE, T_BTN + jam::DUPLICATE),
    GC_B(C_CC, 20, T_BTN + jam::PLAY, T_BTN + jam::PLAY),
    GC_B(C_CC, 10, T_BTN + jam::REC, T_BTN + jam::REC),
};
#undef GC_B

enum PadLed : uint8_t { PL_PALETTE = 0, PL_APC_MK2, PL_LIST };
enum BtnLed : uint8_t { BL_PALETTE = 0, BL_ONOFF, BL_LIST };
struct ColorEntry { uint8_t vel; uint32_t rgb; };

struct Def {
    std::string id;
    std::string label;
    std::string portHint;
    std::string playHint;
    std::string file;
    std::string source;
    std::vector<std::string> match;
    bool user = false;

    uint8_t padType = C_NOTE;
    int padChannel = -1;
    int16_t pad[8][8];
    int8_t padAt[128];

    std::vector<Bind> binds;
    std::vector<Msg> connect;
    uint8_t padLed = PL_PALETTE, btnLed = BL_PALETTE;
    uint8_t ledChannel = 0;
    std::vector<ColorEntry> colors;
    uint8_t offVel = 0;
    uint8_t btnOn = 1, btnOff = 0;

    Def() { for (auto& r : pad) for (auto& x : r) x = -1; for (auto& x : padAt) x = -1; }

    bool index() {
        for (auto& x : padAt) x = -1;
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
            int n = pad[r][c];
            if (n < 0) continue;
            if (n > 127 || padAt[n] >= 0) return false;
            padAt[n] = (int8_t)(r * 8 + c);
        }
        return true;
    }

    void linearGrid(int topLeft, int colStep, int rowStep) {
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pad[r][c] = (int16_t)(topLeft + c * colStep + r * rowStep);
        index();
    }
    template <size_t N> void setBinds(const Bind (&b)[N]) { binds.assign(b, b + N); }
    void addSysex(std::initializer_list<uint8_t> bytes) {
        Msg m; m.n = 0;
        for (uint8_t x : bytes) if (m.n < 16) m.b[m.n++] = x;
        connect.push_back(m);
    }
};

inline std::vector<Def> makeBuiltins() {
    std::vector<Def> v(NUM_BUILTIN);
    auto lp = [](Def& d) {
        d.linearGrid(81, 1, -10);
    };

    { Def& d = v[JAM]; d.id = "jam"; d.label = "Maschine JAM"; d.match = {"maschine jam"};
      d.portHint = "Controller Editor template \"JAM Template 4 Rack\""; d.playHint = "PLAY"; }
    { Def& d = v[APC_MINI_MK2]; d.id = "apcminimk2"; d.label = "APC mini mk2 (beta)"; d.match = {"apc mini mk2", "apc mini mkii"};
      d.portHint = "the APC mini mk2's first port"; d.playHint = "SHIFT + STOP ALL CLIPS";
      d.linearGrid(56, 1, -8); d.setBinds(kApcBinds); d.padLed = PL_APC_MK2; d.btnLed = BL_ONOFF;
      d.addSysex({0xF0, 0x47, 0x7F, 0x4F, 0x60, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00, 0xF7}); }
    { Def& d = v[LP_MINI_MK3]; d.id = "lpminimk3"; d.label = "Launchpad Mini MK3 (beta)"; d.match = {"lpminimk3", "launchpad mini mk3"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPMiniMK3 MIDI); Mac: LPMiniMK3 MIDI"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0D, 0x0E, 0x01, 0xF7});
      d.connect.push_back(Msg(0xB0, 98, 1)); }
    { Def& d = v[LP_X]; d.id = "lpx"; d.label = "Launchpad X (beta)"; d.match = {"lpx midi", "lpx daw", "launchpad x"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPX MIDI); Mac: LPX MIDI"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0C, 0x0E, 0x01, 0xF7});
      d.connect.push_back(Msg(0xB0, 98, 1)); }
    { Def& d = v[LP_PRO_MK3]; d.id = "lppromk3"; d.label = "Launchpad Pro MK3 (beta)"; d.match = {"lppromk3", "launchpad pro mk3"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPProMK3 MIDI); Mac: LPProMK3 MIDI"; d.playHint = "Play (left column, 7th)";
      lp(d); d.setBinds(kLpProBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0E, 0x0E, 0x01, 0xF7}); }

    { Def& d = v[APC_MINI]; d.id = "apcmini"; d.label = "APC mini, first model (beta)"; d.match = {"apc mini"};
      d.portHint = "APC MINI"; d.playHint = "SHIFT + STOP ALL CLIPS";
      d.linearGrid(56, 1, -8); d.setBinds(kApc1Binds); d.padLed = PL_LIST; d.btnLed = BL_ONOFF;
      d.colors = {{1, 0x00FF00}, {3, 0xFF0000}, {5, 0xFFFF00}}; d.offVel = 0; }
    { Def& d = v[LP_CLASSIC]; d.id = "lpclassic"; d.label = "Launchpad red / green: original, S, Mini MK1 / MK2 (beta)";
      d.match = {"launchpad s", "launchpad mini"};
      d.portHint = "Launchpad / Launchpad S / Launchpad Mini"; d.playHint = "Session (top row, 5th)";
      d.linearGrid(0, 1, 16); d.setBinds(kLpClassicBinds); d.padLed = PL_LIST; d.btnLed = BL_LIST;
      for (int g = 0; g < 4; g++) for (int r = 0; r < 4; r++)
          if (g || r) d.colors.push_back({(uint8_t)(16 * g + r + 12), (uint32_t)((r * 85) << 16 | (g * 85) << 8)});
      d.offVel = 12;
      d.connect.push_back(Msg(0xB0, 0, 0));
      d.connect.push_back(Msg(0xB0, 0, 1)); }
    { Def& d = v[LP_MK2]; d.id = "lpmk2"; d.label = "Launchpad MK2 (beta)"; d.match = {"launchpad mk2"};
      d.portHint = "Launchpad MK2"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpMk2Binds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x18, 0x22, 0x00, 0xF7});
      d.connect.push_back(Msg(0xB0, 111, 1)); }
    { Def& d = v[LP_PRO]; d.id = "lppro"; d.label = "Launchpad Pro, original 2015 model (beta)"; d.match = {"launchpad pro"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (Launchpad Pro); Mac: Launchpad Pro Standalone Port"; d.playHint = "Double (left column, 7th)";
      lp(d); d.setBinds(kLpPro1Binds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x10, 0x21, 0x01, 0xF7});
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x10, 0x2C, 0x03, 0xF7}); }
    { Def& d = v[MF64]; d.id = "mf64"; d.label = "Midi Fighter 64 (beta)"; d.match = {"midi fighter 64", "fighter 64"};
      d.portHint = "Midi Fighter 64 (bank 1)"; d.playHint = "none: start it from the module";
      for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++)
          d.pad[r][c] = (int16_t)(c < 4 ? 36 + c + 4 * (7 - r) : 68 + (c - 4) + 4 * (7 - r));
      d.index(); d.ledChannel = 2; }
    return v;
}
inline const std::vector<Def>& builtins() { static const std::vector<Def> b = makeBuiltins(); return b; }

inline Def* userSlots() { static Def s[MAX_USER]; return s; }
inline std::atomic<int>& userCount() { static std::atomic<int> n{0}; return n; }
inline std::atomic<int>& registryGen() { static std::atomic<int> g{0}; return g; }
inline int numKinds() { return NUM_BUILTIN + userCount().load(); }
inline bool validKind(int k) { return k >= 0 && k < numKinds(); }
inline const Def& def(int k) {
    if (k >= 0 && k < NUM_BUILTIN) return builtins()[k];
    int u = k - NUM_BUILTIN;
    if (u >= 0 && u < userCount().load()) return userSlots()[u];
    return builtins()[JAM];
}

inline int userKindById(const std::string& id) {
    for (int u = userCount().load() - 1; u >= 0; u--) if (userSlots()[u].id == id) return NUM_BUILTIN + u;
    return -1;
}

inline int addUser(Def&& d) {
    int same = userKindById(d.id);
    if (same >= 0 && def(same).source == d.source) return same;
    int n = userCount().load();
    if (n >= MAX_USER) return -1;
    d.user = true;
    userSlots()[n] = std::move(d);
    userCount().store(n + 1);
    registryGen().fetch_add(1);
    return NUM_BUILTIN + n;
}

inline std::vector<int> userKindsForMenu() {
    std::vector<int> out;
    int n = userCount().load();
    for (int u = 0; u < n; u++) if (userKindById(userSlots()[u].id) == NUM_BUILTIN + u) out.push_back(NUM_BUILTIN + u);
    return out;
}

inline const char* kindId(int k) { return k == AUTO ? "auto" : (validKind(k) ? def(k).id.c_str() : "jam"); }
inline const char* kindLabel(int k) { return k == AUTO ? "Auto (by MIDI device name)" : (validKind(k) ? def(k).label.c_str() : "?"); }

inline int kindFromId(const char* s) {
    if (!s) return JAM;
    if (!strcmp(s, "auto")) return AUTO;
    for (int k = 0; k < NUM_BUILTIN; k++) if (def(k).id == s) return k;
    int u = userKindById(s);
    return u >= 0 ? u : -2;
}

inline int kindFromDeviceName(const std::string& name) {
    std::string n;
    for (char ch : name) n += (char)std::tolower((unsigned char)ch);
    int best = -1;
    size_t bestLen = 0;
    int nk = numKinds();
    for (int k = 0; k < nk; k++) {
        const Def& d = def(k);
        if (d.user && userKindById(d.id) != k) continue;
        for (const std::string& m : d.match)
            if (!m.empty() && n.find(m) != std::string::npos && m.size() >= bestLen) { best = k; bestLen = m.size(); }
    }
    return best;
}

struct ProfileView { const char* id; const char* label; const char* portHint; const char* playHint; };
struct ProfileTable {
    ProfileView operator[](int k) const { const Def& d = def(k); return {d.id.c_str(), d.label.c_str(), d.portHint.c_str(), d.playHint.c_str()}; }
};
static const ProfileTable kProfiles{};
inline const Bind* binds(int kind, int* n) {
    const Def& d = def(kind);
    *n = (int)d.binds.size();
    return d.binds.empty() ? nullptr : d.binds.data();
}

inline int bindFor(int kind, int target, uint8_t* type) {
    for (const Bind& b : def(kind).binds) if (b.normal == target) { *type = b.type; return b.num; }
    return -1;
}

inline int gridNote(int kind, int r, int c) {
    if (r < 0 || r > 7 || c < 0 || c > 7) return -1;
    return def(kind).pad[r][c];
}
inline bool gridPos(int kind, int note, int* r, int* c) {
    if (note < 0 || note > 127) return false;
    int p = def(kind).padAt[note];
    if (p < 0) return false;
    *r = p / 8; *c = p % 8;
    return true;
}

inline void connectMsgs(int kind, MsgList* out) {
    for (const Msg& m : def(kind).connect) out->add(m);
}

inline int nearestList(const Def& d, uint32_t c) {
    int best = d.colors.empty() ? d.offVel : d.colors[0].vel;
    long bestD = -1;
    for (const ColorEntry& e : d.colors) {
        long dr = (long)((e.rgb >> 16) & 255) - (long)((c >> 16) & 255);
        long dg = (long)((e.rgb >> 8) & 255) - (long)((c >> 8) & 255);
        long db = (long)(e.rgb & 255) - (long)(c & 255);
        long dd = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
        if (bestD < 0 || dd < bestD) { bestD = dd; best = e.vel; }
    }
    return best;
}
inline int listForJam(const Def& d, int v) {
    int h = jamHue(v);
    if (h == 0) return d.offVel;
    return nearestList(d, scaleRgb(kJamHue[h], kJamLevel[jamLevel(v)]));
}
inline int listForButton(const Def& d, int v) {
    if (v <= 0) return d.offVel;
    return nearestList(d, scaleRgb(0xFF8000, std::fmax(0.12f, v / 127.f)));
}

inline uint32_t rgbOf(const Def& d, int vel) {
    if (d.padLed == PL_LIST) {
        for (const ColorEntry& e : d.colors) if (e.vel == vel) return e.rgb;
        return 0;
    }
    return kPalette[vel & 127];
}

struct Translator {
    int kind = JAM;
    bool shift = false;
    int16_t held[2][128];
    int16_t light[800];

    int16_t faderPos[9], faderSent[9];
    bool picked[9];
    static int faderIdx(int t) { return t == T_KNOB ? 8 : t - T_STRIP; }
    static bool isFaderTarget(int t) { return t == T_KNOB || (t >= T_STRIP && t < T_STRIP + 8); }
    bool pickup(int t, int v) {
        int i = faderIdx(t), c = light[t];
        if (c < 0) picked[i] = true;
        else if (!picked[i] && (std::abs(v - c) <= 4 || (faderPos[i] >= 0 && (faderPos[i] - c) * (v - c) <= 0))) picked[i] = true;
        faderPos[i] = (int16_t)v;
        if (picked[i]) faderSent[i] = (int16_t)v;
        return picked[i];
    }
    Translator() { reset(); }
    void reset() {
        shift = false;
        for (auto& t : held) for (auto& x : t) x = T_NONE;
        for (auto& x : light) x = -1;
        for (int i = 0; i < 9; i++) { faderPos[i] = -1; faderSent[i] = -1; picked[i] = true; }
    }

    bool toEvent(const uint8_t* b, int n, Event* e, MsgList* repaint = nullptr) {
        if (kind == JAM || n < 3) return false;
        const Def& d = def(kind);
        int st = b[0] & 0xf0, ch = b[0] & 15, a = b[1] & 127, v = b[2] & 127;
        bool isNote = st == 0x90 || st == 0x80;
        if (!isNote && st != 0xB0) return false;
        bool press = st != 0x80 && v > 0;
        bool padMsg = (d.padType == C_NOTE ? isNote : st == 0xB0) && (d.padChannel < 0 || d.padChannel == ch);
        int r, c;
        if (padMsg && gridPos(kind, a, &r, &c)) {
            e->type = Event::PAD; e->row = r; e->col = c; e->value = st == 0x80 ? 0 : v; e->noteOff = st == 0x80;
            return true;
        }
        uint8_t type = isNote ? C_NOTE : C_CC;
        for (const Bind& bd : d.binds) {
            if (bd.type != type || bd.num != a) continue;
            if (bd.normal == T_SHIFT) {
                if (shift != press) { shift = press; if (repaint) repaintAll(repaint); }
                return false;
            }
            int t;
            bool isFader = type == C_CC && isFaderTarget(bd.normal);
            if (isFader) { t = bd.normal; if (!pickup(t, v)) return false; }
            else if (press) { t = shift ? bd.shifted : bd.normal; held[type][a] = (int16_t)t; }
            else { t = held[type][a]; held[type][a] = T_NONE; }
            if (t == T_NONE) return false;
            e->type = Event::CONTROL; e->target = t;
            e->value = isFader ? v : (press ? 127 : 0);
            return true;
        }
        return false;
    }

    bool toJam(const uint8_t* b, int n, int padBase, Msg* out, MsgList* repaint = nullptr) {
        Event e;
        return toEvent(b, n, &e, repaint) && eventToJam(e, padBase, out);
    }

    Msg bindLight(const Bind& bd) const {
        const Def& d = def(kind);
        int t = shift ? bd.shifted : bd.normal;
        int v = t > T_NONE && t < 800 && light[t] > 0 ? light[t] : 0;
        bool isBtn = t >= T_BTN && t < T_BTN + 128;
        uint8_t st = (uint8_t)((bd.type == C_CC ? 0xB0 : 0x90) | (d.ledChannel & 15));
        switch (d.btnLed) {
            case BL_ONOFF: return Msg(st, bd.num, (isBtn ? v > 0 : singleOnForJam(v)) ? d.btnOn : d.btnOff);
            case BL_LIST: return Msg(st, bd.num, (uint8_t)(isBtn ? listForButton(d, v) : listForJam(d, v)));
            default: return Msg(st, bd.num, (uint8_t)(isBtn ? paletteForButton(v) : paletteForJam(v)));
        }
    }
    static bool hasLight(int kind, const Bind& bd) {
        if (bd.normal == T_SHIFT || bd.normal == T_KNOB) return false;
        if (bd.normal >= T_STRIP && bd.normal < T_STRIP + 8) return false;
        (void)kind;
        return true;
    }
    void repaintAll(MsgList* out) {
        for (const Bind& bd : def(kind).binds)
            if (hasLight(kind, bd) && bd.normal != bd.shifted) out->add(bindLight(bd));
    }

    void ledToDevice(const uint8_t* b, int n, int padBase, MsgList* out) {
        if (kind == JAM) { Msg m; int k = n > 16 ? 16 : n; memcpy(m.b, b, k); m.n = (uint8_t)k; out->add(m); return; }
        const Def& d = def(kind);
        Led l = jamToLed(b, n, padBase);
        int v = l.value;
        int t = T_NONE;
        switch (l.type) {
            case Led::PAD: {
                int note = gridNote(kind, l.row, l.col);
                if (note < 0) return;
                uint8_t st = (uint8_t)((d.padType == C_CC ? 0xB0 : 0x90) | (d.ledChannel & 15));
                if (d.padLed == PL_APC_MK2) out->add(v > 0 ? Msg(apcStatusForLevel(jamLevel(v)), (uint8_t)note, (uint8_t)apcHueForJam(v)) : Msg(0x90, (uint8_t)note, 0));
                else if (d.padLed == PL_LIST) out->add(Msg(st, (uint8_t)note, (uint8_t)listForJam(d, v)));
                else out->add(Msg(st, (uint8_t)note, (uint8_t)paletteForJam(v)));
                return;
            }
            case Led::SCENE: t = T_SCENE + l.index; break;
            case Led::GROUP: t = T_GROUP + l.index; break;
            case Led::BUTTON: t = T_BTN + l.index; break;
            case Led::STRIP: case Led::KNOB: {
                t = l.type == Led::KNOB ? T_KNOB : T_STRIP + l.index;
                int i = faderIdx(t);
                light[t] = (int16_t)v;

                if (faderSent[i] < 0 || std::abs(v - faderSent[i]) > 8) picked[i] = false;
                return;
            }
            default: return;
        }
        light[t] = (int16_t)v;
        for (const Bind& bd : d.binds)
            if (hasLight(kind, bd) && (shift ? bd.shifted : bd.normal) == t) out->add(bindLight(bd));
    }
};

inline void ledToDevice(int kind, const uint8_t* b, int n, int padBase, MsgList* out) {
    Translator tr; tr.kind = kind; tr.ledToDevice(b, n, padBase, out);
}

inline std::string targetName(int t) {
    char tb[24];
    if (t >= T_SCENE && t < T_SCENE + 8) { snprintf(tb, sizeof tb, "SCENE %d", t - T_SCENE + 1); return tb; }
    if (t >= T_GROUP && t < T_GROUP + 8) { snprintf(tb, sizeof tb, "GROUP %c", 'A' + t - T_GROUP); return tb; }
    if (t >= T_STRIP && t < T_STRIP + 8) { snprintf(tb, sizeof tb, "STRIP %d", t - T_STRIP + 1); return tb; }
    if (t >= T_BTN && t < T_BTN + 128) { const char* s = jam::buttonName(t - T_BTN); return s ? s : "-"; }
    if (t == T_KNOB) return "KNOB";
    if (t == T_KNOBPUSH) return "KNOB PUSH";
    if (t == T_SHIFT) return "SHIFT";
    return "-";
}

inline int targetFromName(const std::string& s0) {
    std::string s;
    for (char ch : s0) if (ch != ' ' && ch != '_' && ch != '-') s += (char)std::toupper((unsigned char)ch);
    if (s.empty() || s == "NONE") return T_NONE;
    auto num = [&](const char* pre, int lo, int hi) -> int {
        size_t L = strlen(pre);
        if (s.compare(0, L, pre) != 0 || s.size() != L + 1) return -1;
        int x = s[L] - '0';
        return x >= lo && x <= hi ? x : -1;
    };
    int x;
    if ((x = num("SCENE", 1, 8)) >= 0) return T_SCENE + x - 1;
    if ((x = num("STRIP", 1, 8)) >= 0) return T_STRIP + x - 1;
    if ((x = num("FADER", 1, 8)) >= 0) return T_STRIP + x - 1;
    if (s.size() == 6 && s.compare(0, 5, "GROUP") == 0 && s[5] >= 'A' && s[5] <= 'H') return T_GROUP + s[5] - 'A';
    if (s == "KNOB" || s == "MASTER") return T_KNOB;
    if (s == "KNOBPUSH") return T_KNOBPUSH;
    if (s == "SHIFT") return T_SHIFT;
    static const int cc[] = {jam::SONG, jam::CLEAR, jam::DUPLICATE, jam::UP, jam::LEFT, jam::RIGHT, jam::DOWN, jam::PLAY,
                             jam::REC, jam::PREV, jam::NEXT, jam::TEMPO, jam::GRID, jam::SOLO, jam::MUTE};
    for (int c : cc) if (s == jam::buttonName(c)) return T_BTN + c;
    return -1;
}

inline std::string describe(int kind, const uint8_t* b, int n) {
    if (n < 1) return "";
    char buf[96];
    if (b[0] == 0xF0) {
        MsgList c; connectMsgs(kind, &c);
        for (int i = 0; i < c.n; i++) if (c.m[i].n == n && !memcmp(c.m[i].b, b, n)) return "connect SysEx";
        return "SysEx";
    }
    if (n < 3) return "";
    const Def& d = def(kind);
    int st = b[0] & 0xf0, ch = b[0] & 15, a = b[1], v = b[2];
    if (kind == JAM) {
        Led l = jamToLed(b, n, 56);
        if (l.type == Led::PAD) { snprintf(buf, sizeof buf, "pad r%d c%d (page 1) %d", l.row + 1, l.col + 1, v); return buf; }
        if (l.type == Led::SCENE) { snprintf(buf, sizeof buf, "scene %d", l.index + 1); return buf; }
        if (l.type == Led::GROUP) { snprintf(buf, sizeof buf, "group %c", 'A' + l.index); return buf; }
        if (l.type == Led::BUTTON) return jam::buttonName(l.index);
        if (l.type == Led::STRIP) { snprintf(buf, sizeof buf, "strip %d", l.index + 1); return buf; }
        if (l.type == Led::KNOB) return "knob";
        return "";
    }
    int r, c;
    bool padMsg = d.padType == C_NOTE ? (st == 0x90 || st == 0x80) : st == 0xB0;
    if (padMsg && gridPos(kind, a, &r, &c)) {
        if (d.padLed == PL_APC_MK2 && st == 0x90 && ch <= 6) {
            static const int pct[7] = {10, 25, 50, 65, 75, 90, 100};
            snprintf(buf, sizeof buf, "pad r%d c%d colour %d #%06X %d%%", r + 1, c + 1, v, (unsigned)kPalette[v & 127], pct[ch]);
        } else snprintf(buf, sizeof buf, "pad r%d c%d %s %d #%06X", r + 1, c + 1, st == 0x80 || !v ? "off" : "on", v, (unsigned)rgbOf(d, v & 127));
        return buf;
    }
    for (const Bind& bd : d.binds) {
        if (bd.num != a || bd.type != (st == 0xB0 ? C_CC : C_NOTE)) continue;
        auto tname = [&](int t) -> std::string {
            char tb[24];
            if (t >= T_SCENE && t < T_SCENE + 8) { snprintf(tb, sizeof tb, "scene %d", t - T_SCENE + 1); return tb; }
            if (t >= T_GROUP && t < T_GROUP + 8) { snprintf(tb, sizeof tb, "group %c", 'A' + t - T_GROUP); return tb; }
            if (t >= T_STRIP && t < T_STRIP + 8) { snprintf(tb, sizeof tb, "strip %d", t - T_STRIP + 1); return tb; }
            if (t >= T_BTN && t < T_BTN + 128) { const char* s = jam::buttonName(t - T_BTN); return s ? s : "?"; }
            if (t == T_KNOB) return "knob";
            if (t == T_SHIFT) return "SHIFT";
            return "-";
        };
        std::string s = tname(bd.normal);
        if (bd.shifted != bd.normal) s += " / shift: " + tname(bd.shifted);
        snprintf(buf, sizeof buf, " = %d", v);
        return s + buf;
    }
    return "";
}

}
