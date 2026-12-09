#pragma once
// Grid controller profiles: lets the JAM modules (MTX-8, FORGE, DUO, DRUM, MTX-FX, LOOP, COMPOSER, JAM, GLITCH-ECHO)
// run on other 8x8 grid controllers, not only the Native Instruments Maschine JAM: built-in profiles below, plus
// the user's own JSON profiles (GridProfiles.hpp, docs/CONTROLLER_PROFILES.md).
//
// How it works: the modules keep speaking "JAM space", the MIDI of the Maschine JAM with the Controller Editor
// template "JAM Template 4 Rack" (tools/JAM Template 4 Rack.ncmj): pad note = padBase + col - 8*row (row 0 = top,
// padBase = the module's page, 56 on page 1), scene buttons CC 0-7, group buttons CC 8-15, touch strips CC 48+,
// knob CC 42-45 (push 46), side / bottom buttons CC 16-24 and 112-119; LED colour = the JAM's indexed palette
// (velocity / 4 = hue, velocity % 4 = brightness, white = 68-71). A profile translates a device's MIDI into
// logical events (pad row / col, scene i, group i, button, strip i, knob) and those into JAM-space messages, and
// the modules' JAM-space LED messages back into the device's. The JAM profile does nothing at all: its bytes
// pass straight through (GridPort.hpp sends them untouched), so the JAM path is the old one byte for byte.
//
// Every profile, built in or loaded from a user's JSON file (GridProfiles.hpp), is one Def record: which device
// number each pad sends, the buttons (Bind), the connect messages and how its lights take colours. The Translator
// only reads the Def, so a user profile works exactly like a built-in one.
//
// Pure C++ (no Rack headers) so tools/gridctl_test/ can test it offline. GPL-3.0-or-later like the free singles.
//
// Sources (checked Nov 16 2026; every number below comes from these):
//  - Akai Professional, "APC mini mk2 - Communication Protocol - v1.0" (PDF,
//    https://cdn.inmusicbrands.com/akai/attachments/APC%20mini%20mk2%20-%20Communication%20Protocol%20-%20v1.0.pdf):
//    pads = notes 0x00-0x3F, track buttons 0x64-0x6B (red LED), scene launch 0x70-0x77 (green LED), shift 0x7A
//    (no LED), faders 1-9 = CC 0x30-0x38 on channel 0; pad LED = note-on, channel 0-6 = solid at 10/25/50/65/75/90/100 %
//    (7-15 pulse / blink), velocity = 128-entry palette (table below, copied from the PDF); single LEDs = 90 nn 00 off /
//    01 on / 02 blink; Introduction message F0 47 7F 4F 60 00 04 00 <maj> <min> <bugfix> F7 is sent "before any other
//    device-specific message". The PDF does not number the pad corners: note 0 = bottom-left comes from the APC mini
//    (mk1) layout the mk2 keeps (Bome forum "initial LED mapping summary") and the apc-mini-mk2 npm package
//    (github.com/DJj123dj/apc-mini-mk2: x = note % 8, y = note / 8 from the bottom). Confirm on hardware.
//  - Novation, "Launchpad Mini [MK3] Programmer's Reference Manual", "Launchpad X Programmer's Reference Manual",
//    "Launchpad Pro [MK3] Programmer's Reference Guide" (fael-downloads-prod.focusrite.com): SysEx header
//    F0 00 20 29 02 <0D Mini MK3 | 0C X | 0E Pro MK3>; Programmer / Live mode switch = header 0E <1 = programmer> F7;
//    Programmer layout (manual figure): grid notes 11-88 (11 = bottom-left, 81 = top-left, 18 = bottom-right), top row
//    CC 91-98, right column CC 89, 79 ... 19, logo CC 99; Pro MK3 adds shift CC 90, left column CC 80 ... 10, and two
//    bottom rows CC 101-108 and CC 1-8. LEDs: note-on / CC on channel 1 = static palette colour (2 flash, 3 pulse),
//    the device sends note-on velocity 0 for releases. The palette chart in these manuals has the same index layout
//    as Akai's table above (0-3 greys / white, 5 red, 9 orange, 13 yellow, 21 green, 41 / 45 blue, 53 magenta, 72 red,
//    87 green, 96 amber ...), so one table serves both makers.
//  - Button labels used for the Pro MK3 left column / bottom row (Up, Down, Clear, Duplicate, Quantise, Fixed Length,
//    Play, Record; Record Arm, Mute, Solo ...) are from the device's printed panel, not its manual: check on hardware.
//  - Added Nov 30 2026 (all beta, built from these documents, none tried on the hardware yet):
//    * Akai APC mini (mk1): no official PDF; community maps (Akai forum "MIDI information for APC mini", the
//      apc-mini gists by asus4 / JamesTheBard / trevd): pads notes 0-63 (0 = bottom-left, 56-63 = top row), track
//      buttons notes 64-71 (red LED), scene launch notes 82-89 (green LED, 82 = top), shift note 98 (no LED), faders
//      CC 48-56; pad LED velocity 0 off, 1 green, 2 green blink, 3 red, 4 red blink, 5 yellow, 6 yellow blink;
//      single LEDs 0 off / 1 on / 2 blink.
//    * Novation, "Launchpad Programmer's Reference" (original Launchpad; the Launchpad S and Launchpad Mini MK1 / MK2
//      use the same protocol, "Launchpad S Programmer's Reference Manual" v1.02): X-Y layout key = 16 x row + column
//      (row 0 = top), column 8 = the round scene buttons on the right, top row = CC 104-111; LED velocity =
//      16 x green + red + 12 (flags), red / green 0-3; B0 00 00 resets, B0 00 01 selects the X-Y layout.
//    * Novation, "Launchpad MK2 Programmer's Reference Manual" v1.03: Session layout notes 11-88 (11 = bottom-left),
//      right column notes 89, 79 ... 19, top row CC 104-111; layout select F0 00 20 29 02 18 22 <0 = Session> F7;
//      128-colour palette (same index layout as the table below: 5 red, 13 yellow, 21 green, 45 blue).
//    * Novation, "Launchpad Pro Programmer's Reference Guide" v1.01 (the original 2015 Launchpad Pro; Novation never
//      sold a "Pro MK2"): standalone port pair; Programmer layout F0 00 20 29 02 10 2C <03> F7, standalone mode
//      F0 00 20 29 02 10 21 <01> F7; grid notes 11-88, top row CC 91-98, right column CC 89 ... 19, left column CC
//      80 ... 10, bottom row CC 1-8; same palette.
//    * DJ TechTools, "Midi Fighter 64 User Guide" v1.04 (24 Jul 2017 firmware) and the open-source launchpad.py
//      (github.com/FMMT666/launchpad.py, class MidiFighter64): bank 1 = notes 36-99 on channel 3; left half
//      note = 36 + x + 4 x (7 - y), right half note = 68 + (x - 4) + 4 x (7 - y) (y 0 = top); LED colour = note-on
//      of the same note on channel 3, velocity = colour from its table (velocity 5 = bright red, like the palette
//      below, so the palette is used; check on hardware), velocity 0 = back to its own colours. No other buttons.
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

// ---------------------------------------------------------------------------------------------- kinds
// A kind is a profile number. Built-ins keep their numbers for ever (JAM PROBE and old patches save them); new
// built-ins only ever go at the end. User profiles (JSON files) come after them: kind = NUM_BUILTIN + slot.
enum Kind { JAM = 0, APC_MINI_MK2, LP_MINI_MK3, LP_X, LP_PRO_MK3,
            APC_MINI, LP_CLASSIC, LP_MK2, LP_PRO, MF64, NUM_BUILTIN };
static const int NUM_KINDS = NUM_BUILTIN;   // the built-ins (old name); numKinds() adds the user profiles
static const int AUTO = -1;
static const int MAX_USER = 64;             // user profile slots (a reload of a changed file takes a new slot)

// ---------------------------------------------------------------------------------------------- JAM space
namespace jam {
// "JAM Template 4 Rack" numbers (same as Matrix8_ui.hpp / SynTHBloKJam.cpp)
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
}  // namespace jam

// A small MIDI message (3-byte channel messages, or a connect SysEx up to 16 bytes)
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

// ---------------------------------------------------------------------------------------------- logical events
enum Target : int16_t {
    T_NONE = 0,
    T_SCENE = 100,    // + 0..7 : JAM scene buttons (CC 0-7)
    T_GROUP = 200,    // + 0..7 : JAM group buttons A-H (CC 8-15)
    T_STRIP = 300,    // + 0..7 : JAM touch strips (CC 48-55, strip page 1)
    T_BTN = 400,      // + JAM CC : side / bottom buttons (jam::SONG ...)
    T_KNOB = 600,     // the JAM knob (CC 42, MST page)
    T_KNOBPUSH = 601, // the knob push (CC 46)
    T_SHIFT = 700,    // the profile's own shift (not sent to the modules)
};
struct Event {
    enum Type { NONE, PAD, CONTROL } type = NONE;
    int row = 0, col = 0;        // PAD: row 0 = top, col 0 = left
    int target = T_NONE;         // CONTROL
    int value = 0;               // velocity (PAD) or 0-127 (CONTROL); 0 = release
    bool noteOff = false;        // PAD released with a note-off (0x80) rather than note-on velocity 0
};

// JAM-space message for an event (what the JAM itself would have sent)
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

// What a JAM-space LED message lights (the inverse view, for the modules' outgoing messages)
struct Led {
    enum Type { NONE, PAD, SCENE, GROUP, BUTTON, STRIP, KNOB } type = NONE;
    int row = 0, col = 0, index = 0;   // PAD row/col; SCENE / GROUP / STRIP index; BUTTON = JAM CC
    int value = 0;                     // JAM palette index (pads, scenes, groups) or brightness / level
};
inline Led jamToLed(const uint8_t* b, int n, int padBase) {
    Led l;
    if (n < 3) return l;
    int st = b[0] & 0xf0, a = b[1], v = b[2];
    if (st == 0x90 || st == 0x80) {
        int d = a - padBase + 56;   // 0..63 on this page
        if (d < 0 || d > 63) return l;   // the Template 1 Live notes (91-95) above the grid: no LED elsewhere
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
    return l;   // DUO's OLED CCs (17, 18, 25-36) stay NONE: only the JAM has those buttons
}

// ---------------------------------------------------------------------------------------------- colours
// Akai APC mini mk2 palette, velocity 0-127 -> RGB (Communication Protocol v1.0, "Velocity to RGB Color Chart";
// the Launchpad MK3 / X palette chart has the same index layout).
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

// The JAM's indexed palette: velocity / 4 = hue (0 = off, 1 red ... 17 white), velocity % 4 = brightness (3 = full).
// Hues 1-5 and white are the ones the modules use (Matrix8_ui.hpp: red 4-7, orange 8-11, light orange 12-15, warm
// yellow 16-19, yellow 20-23, white 68-71); their RGB follows the panel colours they stand for. 6-16 follow NI's
// 16-colour order (lime ... fuchsia) and only show up through MTX-8's custom LED colour sliders.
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
        long d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;   // weighted RGB distance
        if (bestD < 0 || d < bestD) { bestD = d; best = i; }
    }
    return best;
}
inline int jamHue(int v) { return v <= 0 ? 0 : (v / 4 > 17 ? 17 : v / 4); }
inline int jamLevel(int v) { return v > 71 ? 3 : v % 4; }
// JAM palette value -> Launchpad / APC palette index (0 stays off; anything lit stays lit)
inline int paletteForJam(int v) {
    int h = jamHue(v);
    if (h == 0) return 0;
    return nearestPalette(scaleRgb(kJamHue[h], kJamLevel[jamLevel(v)]), false);
}
// JAM palette value -> APC full-brightness colour (the brightness goes in the MIDI channel instead)
inline int apcHueForJam(int v) {
    int h = jamHue(v);
    return h == 0 ? 0 : nearestPalette(kJamHue[h], false);
}
// brightness 0..3 -> APC note-on status (channel 0 = 10 %, 1 = 25 %, 3 = 65 %, 6 = 100 %)
inline uint8_t apcStatusForLevel(int lv) { static const uint8_t s[4] = {0x90, 0x91, 0x93, 0x96}; return s[lv & 3]; }
// a JAM button light (0 off .. 127 full, one colour) -> Launchpad palette, in the panels' amber
inline int paletteForButton(int v) {
    if (v <= 0) return 0;
    return nearestPalette(scaleRgb(0xFF8000, std::fmax(0.12f, v / 127.f)), false);
}
// single-colour LEDs (APC track / scene buttons): JAM palette value -> lit? Dim (brightness 0-1) = off, so the
// selected scene / group stands out the way it does on the JAM (kJamBright vs kJamDim).
inline bool singleOnForJam(int v) { return v > 0 && (v > 71 || v % 4 >= 2); }
// ---------------------------------------------------------------------------------------------- device bindings
enum CtlType : uint8_t { C_NOTE = 0, C_CC = 1 };
struct Bind {
    uint8_t type;    // C_NOTE / C_CC
    uint8_t num;     // note or CC number on the device
    int16_t normal;  // target without shift
    int16_t shifted; // target with the profile's shift held (T_NONE = nothing)
};
#define GC_B(t, n, a, s) {t, n, (int16_t)(a), (int16_t)(s)}
// APC mini mk2: scenes = scene launch, groups (strip banks / LOOP + COMPOSER row mutes) = track buttons, strips =
// faders 1-8, knob = fader 9; SHIFT + the labelled soft keys = the JAM's side buttons. SHIFT + DRUM / NOTE are left
// alone: the APC's own firmware uses them to change its pad mode.
static const Bind kApcBinds[] = {
    GC_B(C_NOTE, 0x70, T_SCENE + 0, T_BTN + jam::CLEAR),      // CLIP STOP
    GC_B(C_NOTE, 0x71, T_SCENE + 1, T_BTN + jam::SOLO),       // SOLO
    GC_B(C_NOTE, 0x72, T_SCENE + 2, T_BTN + jam::REC),        // REC ARM
    GC_B(C_NOTE, 0x73, T_SCENE + 3, T_BTN + jam::MUTE),       // MUTE
    GC_B(C_NOTE, 0x74, T_SCENE + 4, T_BTN + jam::GRID),       // SELECT
    GC_B(C_NOTE, 0x75, T_SCENE + 5, T_NONE),                  // DRUM (firmware)
    GC_B(C_NOTE, 0x76, T_SCENE + 6, T_NONE),                  // NOTE (firmware)
    GC_B(C_NOTE, 0x77, T_SCENE + 7, T_BTN + jam::PLAY),       // STOP ALL CLIPS
    GC_B(C_NOTE, 0x64, T_GROUP + 0, T_BTN + jam::PREV),       // VOLUME
    GC_B(C_NOTE, 0x65, T_GROUP + 1, T_BTN + jam::NEXT),       // PAN
    GC_B(C_NOTE, 0x66, T_GROUP + 2, T_BTN + jam::DUPLICATE),  // SEND
    GC_B(C_NOTE, 0x67, T_GROUP + 3, T_BTN + jam::TEMPO),      // DEVICE
    GC_B(C_NOTE, 0x68, T_GROUP + 4, T_BTN + jam::UP),         // up arrow
    GC_B(C_NOTE, 0x69, T_GROUP + 5, T_BTN + jam::DOWN),       // down arrow
    GC_B(C_NOTE, 0x6A, T_GROUP + 6, T_BTN + jam::LEFT),       // left arrow
    GC_B(C_NOTE, 0x6B, T_GROUP + 7, T_BTN + jam::RIGHT),      // right arrow
    GC_B(C_NOTE, 0x7A, T_SHIFT, T_SHIFT),                     // SHIFT
    GC_B(C_CC, 0x30, T_STRIP + 0, T_STRIP + 0), GC_B(C_CC, 0x31, T_STRIP + 1, T_STRIP + 1),
    GC_B(C_CC, 0x32, T_STRIP + 2, T_STRIP + 2), GC_B(C_CC, 0x33, T_STRIP + 3, T_STRIP + 3),
    GC_B(C_CC, 0x34, T_STRIP + 4, T_STRIP + 4), GC_B(C_CC, 0x35, T_STRIP + 5, T_STRIP + 5),
    GC_B(C_CC, 0x36, T_STRIP + 6, T_STRIP + 6), GC_B(C_CC, 0x37, T_STRIP + 7, T_STRIP + 7),
    GC_B(C_CC, 0x38, T_KNOB, T_KNOB),                         // fader 9 (master)
};
// Launchpad Mini MK3 / X: right column = scenes (with the top row's last button held as SHIFT: groups A-H),
// top row = arrows + PLAY / REC / CLEAR (with SHIFT: SOLO / MUTE / PREV / NEXT / TEMPO / GRID / DUPLICATE).
static const Bind kLpBinds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_GROUP + 0), GC_B(C_CC, 79, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_GROUP + 2), GC_B(C_CC, 59, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_GROUP + 4), GC_B(C_CC, 39, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_GROUP + 6), GC_B(C_CC, 19, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 91, T_BTN + jam::UP, T_BTN + jam::SOLO),        // up arrow
    GC_B(C_CC, 92, T_BTN + jam::DOWN, T_BTN + jam::MUTE),      // down arrow
    GC_B(C_CC, 93, T_BTN + jam::LEFT, T_BTN + jam::PREV),      // left arrow
    GC_B(C_CC, 94, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),     // right arrow
    GC_B(C_CC, 95, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),     // Session
    GC_B(C_CC, 96, T_BTN + jam::REC, T_BTN + jam::GRID),       // Drums (Mini) / Note (X)
    GC_B(C_CC, 97, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE),// Keys (Mini) / Custom (X)
    GC_B(C_CC, 98, T_SHIFT, T_SHIFT),                          // User (Mini) / Capture MIDI (X)
};
// Launchpad Pro MK3: enough buttons for everything without a shift layer.
static const Bind kLpProBinds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_SCENE + 0), GC_B(C_CC, 79, T_SCENE + 1, T_SCENE + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_SCENE + 2), GC_B(C_CC, 59, T_SCENE + 3, T_SCENE + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_SCENE + 4), GC_B(C_CC, 39, T_SCENE + 5, T_SCENE + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_SCENE + 6), GC_B(C_CC, 19, T_SCENE + 7, T_SCENE + 7),
    GC_B(C_CC, 101, T_GROUP + 0, T_GROUP + 0), GC_B(C_CC, 102, T_GROUP + 1, T_GROUP + 1),
    GC_B(C_CC, 103, T_GROUP + 2, T_GROUP + 2), GC_B(C_CC, 104, T_GROUP + 3, T_GROUP + 3),
    GC_B(C_CC, 105, T_GROUP + 4, T_GROUP + 4), GC_B(C_CC, 106, T_GROUP + 5, T_GROUP + 5),
    GC_B(C_CC, 107, T_GROUP + 6, T_GROUP + 6), GC_B(C_CC, 108, T_GROUP + 7, T_GROUP + 7),
    GC_B(C_CC, 80, T_BTN + jam::UP, T_BTN + jam::UP),               // Up
    GC_B(C_CC, 70, T_BTN + jam::DOWN, T_BTN + jam::DOWN),           // Down
    GC_B(C_CC, 60, T_BTN + jam::CLEAR, T_BTN + jam::CLEAR),         // Clear
    GC_B(C_CC, 50, T_BTN + jam::DUPLICATE, T_BTN + jam::DUPLICATE), // Duplicate
    GC_B(C_CC, 40, T_BTN + jam::GRID, T_BTN + jam::GRID),           // Quantise
    GC_B(C_CC, 30, T_BTN + jam::SONG, T_BTN + jam::SONG),           // Fixed Length
    GC_B(C_CC, 20, T_BTN + jam::PLAY, T_BTN + jam::PLAY),           // Play
    GC_B(C_CC, 10, T_BTN + jam::REC, T_BTN + jam::REC),             // Record
    GC_B(C_CC, 91, T_BTN + jam::LEFT, T_BTN + jam::LEFT),           // left arrow
    GC_B(C_CC, 92, T_BTN + jam::RIGHT, T_BTN + jam::RIGHT),         // right arrow
    GC_B(C_CC, 93, T_BTN + jam::PREV, T_BTN + jam::PREV),           // Session
    GC_B(C_CC, 94, T_BTN + jam::NEXT, T_BTN + jam::NEXT),           // Note
    GC_B(C_CC, 95, T_BTN + jam::TEMPO, T_BTN + jam::TEMPO),         // Chord
    GC_B(C_CC, 2, T_BTN + jam::MUTE, T_BTN + jam::MUTE),            // Mute
    GC_B(C_CC, 3, T_BTN + jam::SOLO, T_BTN + jam::SOLO),            // Solo
};
// APC mini (mk1): the mk2's layout on the mk1's numbers. Scene launch 82-89 (top to bottom) = scenes, SHIFT + the
// labelled scene keys = CLEAR / SOLO / REC / MUTE / GRID ... PLAY; track buttons 64-71 = groups, SHIFT + the arrows /
// VOLUME / PAN / SEND / DEVICE = the JAM's arrows, PREV, NEXT, DUPLICATE, TEMPO.
static const Bind kApc1Binds[] = {
    GC_B(C_NOTE, 82, T_SCENE + 0, T_BTN + jam::CLEAR),        // CLIP STOP
    GC_B(C_NOTE, 83, T_SCENE + 1, T_BTN + jam::SOLO),         // SOLO
    GC_B(C_NOTE, 84, T_SCENE + 2, T_BTN + jam::REC),          // REC ARM
    GC_B(C_NOTE, 85, T_SCENE + 3, T_BTN + jam::MUTE),         // MUTE
    GC_B(C_NOTE, 86, T_SCENE + 4, T_BTN + jam::GRID),         // SELECT
    GC_B(C_NOTE, 87, T_SCENE + 5, T_NONE),
    GC_B(C_NOTE, 88, T_SCENE + 6, T_NONE),
    GC_B(C_NOTE, 89, T_SCENE + 7, T_BTN + jam::PLAY),         // STOP ALL CLIPS
    GC_B(C_NOTE, 64, T_GROUP + 0, T_BTN + jam::UP),           // up arrow
    GC_B(C_NOTE, 65, T_GROUP + 1, T_BTN + jam::DOWN),         // down arrow
    GC_B(C_NOTE, 66, T_GROUP + 2, T_BTN + jam::LEFT),         // left arrow
    GC_B(C_NOTE, 67, T_GROUP + 3, T_BTN + jam::RIGHT),        // right arrow
    GC_B(C_NOTE, 68, T_GROUP + 4, T_BTN + jam::PREV),         // VOLUME
    GC_B(C_NOTE, 69, T_GROUP + 5, T_BTN + jam::NEXT),         // PAN
    GC_B(C_NOTE, 70, T_GROUP + 6, T_BTN + jam::DUPLICATE),    // SEND
    GC_B(C_NOTE, 71, T_GROUP + 7, T_BTN + jam::TEMPO),        // DEVICE
    GC_B(C_NOTE, 98, T_SHIFT, T_SHIFT),                       // SHIFT
    GC_B(C_CC, 48, T_STRIP + 0, T_STRIP + 0), GC_B(C_CC, 49, T_STRIP + 1, T_STRIP + 1),
    GC_B(C_CC, 50, T_STRIP + 2, T_STRIP + 2), GC_B(C_CC, 51, T_STRIP + 3, T_STRIP + 3),
    GC_B(C_CC, 52, T_STRIP + 4, T_STRIP + 4), GC_B(C_CC, 53, T_STRIP + 5, T_STRIP + 5),
    GC_B(C_CC, 54, T_STRIP + 6, T_STRIP + 6), GC_B(C_CC, 55, T_STRIP + 7, T_STRIP + 7),
    GC_B(C_CC, 56, T_KNOB, T_KNOB),                           // fader 9 (master)
};
// Red / green Launchpads (original, S, Mini MK1 / MK2): the Mini MK3's layout. Round scene buttons on the right =
// notes 8, 24 ... 120 (scenes; SHIFT: groups), top row CC 104-111 = arrows, PLAY (Session), REC (User 1), CLEAR
// (User 2), SHIFT (Mixer).
static const Bind kLpClassicBinds[] = {
    GC_B(C_NOTE, 8, T_SCENE + 0, T_GROUP + 0), GC_B(C_NOTE, 24, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_NOTE, 40, T_SCENE + 2, T_GROUP + 2), GC_B(C_NOTE, 56, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_NOTE, 72, T_SCENE + 4, T_GROUP + 4), GC_B(C_NOTE, 88, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_NOTE, 104, T_SCENE + 6, T_GROUP + 6), GC_B(C_NOTE, 120, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 104, T_BTN + jam::UP, T_BTN + jam::SOLO),       // up arrow
    GC_B(C_CC, 105, T_BTN + jam::DOWN, T_BTN + jam::MUTE),     // down arrow
    GC_B(C_CC, 106, T_BTN + jam::LEFT, T_BTN + jam::PREV),     // left arrow
    GC_B(C_CC, 107, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),    // right arrow
    GC_B(C_CC, 108, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),    // Session
    GC_B(C_CC, 109, T_BTN + jam::REC, T_BTN + jam::GRID),      // User 1
    GC_B(C_CC, 110, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE), // User 2
    GC_B(C_CC, 111, T_SHIFT, T_SHIFT),                         // Mixer
};
// Launchpad MK2 (Session layout): the same jobs as the red / green ones, on the MK2's numbers (right column notes).
static const Bind kLpMk2Binds[] = {
    GC_B(C_NOTE, 89, T_SCENE + 0, T_GROUP + 0), GC_B(C_NOTE, 79, T_SCENE + 1, T_GROUP + 1),
    GC_B(C_NOTE, 69, T_SCENE + 2, T_GROUP + 2), GC_B(C_NOTE, 59, T_SCENE + 3, T_GROUP + 3),
    GC_B(C_NOTE, 49, T_SCENE + 4, T_GROUP + 4), GC_B(C_NOTE, 39, T_SCENE + 5, T_GROUP + 5),
    GC_B(C_NOTE, 29, T_SCENE + 6, T_GROUP + 6), GC_B(C_NOTE, 19, T_SCENE + 7, T_GROUP + 7),
    GC_B(C_CC, 104, T_BTN + jam::UP, T_BTN + jam::SOLO),       // up arrow
    GC_B(C_CC, 105, T_BTN + jam::DOWN, T_BTN + jam::MUTE),     // down arrow
    GC_B(C_CC, 106, T_BTN + jam::LEFT, T_BTN + jam::PREV),     // left arrow
    GC_B(C_CC, 107, T_BTN + jam::RIGHT, T_BTN + jam::NEXT),    // right arrow
    GC_B(C_CC, 108, T_BTN + jam::PLAY, T_BTN + jam::TEMPO),    // Session
    GC_B(C_CC, 109, T_BTN + jam::REC, T_BTN + jam::GRID),      // User 1
    GC_B(C_CC, 110, T_BTN + jam::CLEAR, T_BTN + jam::DUPLICATE), // User 2
    GC_B(C_CC, 111, T_SHIFT, T_SHIFT),                         // Mixer
};
// Launchpad Pro (original): enough buttons for everything without a shift layer, like the Pro MK3.
static const Bind kLpPro1Binds[] = {
    GC_B(C_CC, 89, T_SCENE + 0, T_SCENE + 0), GC_B(C_CC, 79, T_SCENE + 1, T_SCENE + 1),
    GC_B(C_CC, 69, T_SCENE + 2, T_SCENE + 2), GC_B(C_CC, 59, T_SCENE + 3, T_SCENE + 3),
    GC_B(C_CC, 49, T_SCENE + 4, T_SCENE + 4), GC_B(C_CC, 39, T_SCENE + 5, T_SCENE + 5),
    GC_B(C_CC, 29, T_SCENE + 6, T_SCENE + 6), GC_B(C_CC, 19, T_SCENE + 7, T_SCENE + 7),
    GC_B(C_CC, 1, T_GROUP + 0, T_GROUP + 0), GC_B(C_CC, 2, T_GROUP + 1, T_GROUP + 1),
    GC_B(C_CC, 3, T_GROUP + 2, T_GROUP + 2), GC_B(C_CC, 4, T_GROUP + 3, T_GROUP + 3),
    GC_B(C_CC, 5, T_GROUP + 4, T_GROUP + 4), GC_B(C_CC, 6, T_GROUP + 5, T_GROUP + 5),
    GC_B(C_CC, 7, T_GROUP + 6, T_GROUP + 6), GC_B(C_CC, 8, T_GROUP + 7, T_GROUP + 7),
    GC_B(C_CC, 91, T_BTN + jam::UP, T_BTN + jam::UP),               // up arrow
    GC_B(C_CC, 92, T_BTN + jam::DOWN, T_BTN + jam::DOWN),           // down arrow
    GC_B(C_CC, 93, T_BTN + jam::LEFT, T_BTN + jam::LEFT),           // left arrow
    GC_B(C_CC, 94, T_BTN + jam::RIGHT, T_BTN + jam::RIGHT),         // right arrow
    GC_B(C_CC, 95, T_BTN + jam::PREV, T_BTN + jam::PREV),           // Session
    GC_B(C_CC, 96, T_BTN + jam::NEXT, T_BTN + jam::NEXT),           // Note
    GC_B(C_CC, 97, T_BTN + jam::TEMPO, T_BTN + jam::TEMPO),         // Device
    GC_B(C_CC, 80, T_BTN + jam::SONG, T_BTN + jam::SONG),           // Shift
    GC_B(C_CC, 70, T_BTN + jam::SOLO, T_BTN + jam::SOLO),           // Click
    GC_B(C_CC, 60, T_BTN + jam::CLEAR, T_BTN + jam::CLEAR),         // Undo
    GC_B(C_CC, 50, T_BTN + jam::MUTE, T_BTN + jam::MUTE),           // Delete
    GC_B(C_CC, 40, T_BTN + jam::GRID, T_BTN + jam::GRID),           // Quantise
    GC_B(C_CC, 30, T_BTN + jam::DUPLICATE, T_BTN + jam::DUPLICATE), // Duplicate
    GC_B(C_CC, 20, T_BTN + jam::PLAY, T_BTN + jam::PLAY),           // Double
    GC_B(C_CC, 10, T_BTN + jam::REC, T_BTN + jam::REC),             // Record
};
#undef GC_B

// ---------------------------------------------------------------------------------------------- the profile record
// How a profile's lights take colours. Pads: the 128-colour palette (Launchpad / APC style), the APC mini mk2 (palette
// colour + brightness in the MIDI channel), or a list of velocity -> colour (red / green Launchpads, APC mini mk1,
// user lists). Buttons: palette, list, or one-colour on / off.
enum PadLed : uint8_t { PL_PALETTE = 0, PL_APC_MK2, PL_LIST };
enum BtnLed : uint8_t { BL_PALETTE = 0, BL_ONOFF, BL_LIST };
struct ColorEntry { uint8_t vel; uint32_t rgb; };

struct Def {
    std::string id;          // saved in the patch ("user:..." for user files)
    std::string label;       // menu text ("(beta)" = never tried on the real controller)
    std::string portHint;    // which MIDI port to choose
    std::string playHint;    // the button that is the JAM's PLAY (runs the module, or the COMPOSER's song)
    std::string file;        // user profiles: the file it came from
    std::string source;      // user profiles: the file's text (a reload skips unchanged files)
    std::vector<std::string> match;   // MIDI device-name pieces (lower case) that pick this profile under Auto
    bool user = false;
    // the grid
    uint8_t padType = C_NOTE;   // pads send notes or CCs
    int padChannel = -1;        // only pads on this MIDI channel (0-15), -1 = any
    int16_t pad[8][8];          // device number per pad, row 0 = top; -1 = none
    int8_t padAt[128];          // device number -> row * 8 + col, -1 = not a pad
    // buttons, connect messages, lights
    std::vector<Bind> binds;
    std::vector<Msg> connect;
    uint8_t padLed = PL_PALETTE, btnLed = BL_PALETTE;
    uint8_t ledChannel = 0;     // MIDI channel of the lights (pads and buttons)
    std::vector<ColorEntry> colors;   // PL_LIST / BL_LIST: lit colours (nearest one wins)
    uint8_t offVel = 0;               // PL_LIST / BL_LIST: the "off" velocity
    uint8_t btnOn = 1, btnOff = 0;    // BL_ONOFF velocities

    Def() { for (auto& r : pad) for (auto& x : r) x = -1; for (auto& x : padAt) x = -1; }
    // fill padAt from pad (false = a number used twice or out of range)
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
    // pads laid out in a straight line: top-left number, +colStep to the right, +rowStep one row down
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

// ---------------------------------------------------------------------------------------------- built-in profiles
inline std::vector<Def> makeBuiltins() {
    std::vector<Def> v(NUM_BUILTIN);
    auto lp = [](Def& d) {   // Novation programmer / session layout: 11 = bottom-left, 81 = top-left
        d.linearGrid(81, 1, -10);
    };
    // Novation: the MIDI interface (programmer mode) is the SECOND USB interface on Windows ("MIDIIN2 (LPX MIDI)" /
    // "MIDIOUT2 (...)"), "... MIDI In / Out" on macOS; the first / "DAW" one is for DAW scripts.
    { Def& d = v[JAM]; d.id = "jam"; d.label = "Maschine JAM"; d.match = {"maschine jam"};
      d.portHint = "Controller Editor template \"JAM Template 4 Rack\""; d.playHint = "PLAY"; }
    { Def& d = v[APC_MINI_MK2]; d.id = "apcminimk2"; d.label = "APC mini mk2 (beta)"; d.match = {"apc mini mk2", "apc mini mkii"};
      d.portHint = "the APC mini mk2's first port"; d.playHint = "SHIFT + STOP ALL CLIPS";
      d.linearGrid(56, 1, -8); d.setBinds(kApcBinds); d.padLed = PL_APC_MK2; d.btnLed = BL_ONOFF;
      d.addSysex({0xF0, 0x47, 0x7F, 0x4F, 0x60, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00, 0xF7}); }   // Introduction, app 1.0.0
    { Def& d = v[LP_MINI_MK3]; d.id = "lpminimk3"; d.label = "Launchpad Mini MK3 (beta)"; d.match = {"lpminimk3", "launchpad mini mk3"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPMiniMK3 MIDI); Mac: LPMiniMK3 MIDI"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0D, 0x0E, 0x01, 0xF7});   // Programmer mode
      d.connect.push_back(Msg(0xB0, 98, 1)); }                              // SHIFT (top-right button) shows dim grey
    { Def& d = v[LP_X]; d.id = "lpx"; d.label = "Launchpad X (beta)"; d.match = {"lpx midi", "lpx daw", "launchpad x"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPX MIDI); Mac: LPX MIDI"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0C, 0x0E, 0x01, 0xF7});
      d.connect.push_back(Msg(0xB0, 98, 1)); }
    { Def& d = v[LP_PRO_MK3]; d.id = "lppromk3"; d.label = "Launchpad Pro MK3 (beta)"; d.match = {"lppromk3", "launchpad pro mk3"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (LPProMK3 MIDI); Mac: LPProMK3 MIDI"; d.playHint = "Play (left column, 7th)";
      lp(d); d.setBinds(kLpProBinds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x0E, 0x0E, 0x01, 0xF7}); }
    // ---- added Nov 30 2026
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
      d.connect.push_back(Msg(0xB0, 0, 0));   // reset
      d.connect.push_back(Msg(0xB0, 0, 1)); } // X-Y layout
    { Def& d = v[LP_MK2]; d.id = "lpmk2"; d.label = "Launchpad MK2 (beta)"; d.match = {"launchpad mk2"};
      d.portHint = "Launchpad MK2"; d.playHint = "Session (top row, 5th)";
      lp(d); d.setBinds(kLpMk2Binds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x18, 0x22, 0x00, 0xF7});   // Session layout
      d.connect.push_back(Msg(0xB0, 111, 1)); }                             // SHIFT (Mixer) shows dim grey
    { Def& d = v[LP_PRO]; d.id = "lppro"; d.label = "Launchpad Pro, original 2015 model (beta)"; d.match = {"launchpad pro"};
      d.portHint = "Windows: MIDIIN2 / MIDIOUT2 (Launchpad Pro); Mac: Launchpad Pro Standalone Port"; d.playHint = "Double (left column, 7th)";
      lp(d); d.setBinds(kLpPro1Binds);
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x10, 0x21, 0x01, 0xF7});   // standalone mode
      d.addSysex({0xF0, 0x00, 0x20, 0x29, 0x02, 0x10, 0x2C, 0x03, 0xF7}); } // Programmer layout
    { Def& d = v[MF64]; d.id = "mf64"; d.label = "Midi Fighter 64 (beta)"; d.match = {"midi fighter 64", "fighter 64"};
      d.portHint = "Midi Fighter 64 (bank 1)"; d.playHint = "none: start it from the module";
      for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++)
          d.pad[r][c] = (int16_t)(c < 4 ? 36 + c + 4 * (7 - r) : 68 + (c - 4) + 4 * (7 - r));
      d.index(); d.ledChannel = 2; }
    return v;
}
inline const std::vector<Def>& builtins() { static const std::vector<Def> b = makeBuiltins(); return b; }

// ---------------------------------------------------------------------------------------------- user profiles
// Fixed slots so the audio thread can read a profile while the UI thread adds one: a slot is filled first, then the
// count goes up. Slots are never changed or removed while Rack runs (a reloaded file takes a new slot).
inline Def* userSlots() { static Def s[MAX_USER]; return s; }
inline std::atomic<int>& userCount() { static std::atomic<int> n{0}; return n; }
inline std::atomic<int>& registryGen() { static std::atomic<int> g{0}; return g; }   // goes up when profiles are added
inline int numKinds() { return NUM_BUILTIN + userCount().load(); }
inline bool validKind(int k) { return k >= 0 && k < numKinds(); }
inline const Def& def(int k) {
    if (k >= 0 && k < NUM_BUILTIN) return builtins()[k];
    int u = k - NUM_BUILTIN;
    if (u >= 0 && u < userCount().load()) return userSlots()[u];
    return builtins()[JAM];
}
// newest slot with this id, or -1
inline int userKindById(const std::string& id) {
    for (int u = userCount().load() - 1; u >= 0; u--) if (userSlots()[u].id == id) return NUM_BUILTIN + u;
    return -1;
}
// add a user profile (UI thread). Returns its kind; an unchanged file returns the kind it already has; -1 = full.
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
// the user profiles to list in menus: the newest slot of each id
inline std::vector<int> userKindsForMenu() {
    std::vector<int> out;
    int n = userCount().load();
    for (int u = 0; u < n; u++) if (userKindById(userSlots()[u].id) == NUM_BUILTIN + u) out.push_back(NUM_BUILTIN + u);
    return out;
}

// ---------------------------------------------------------------------------------------------- lookups
inline const char* kindId(int k) { return k == AUTO ? "auto" : (validKind(k) ? def(k).id.c_str() : "jam"); }
inline const char* kindLabel(int k) { return k == AUTO ? "Auto (by MIDI device name)" : (validKind(k) ? def(k).label.c_str() : "?"); }
// a saved id -> kind; missing = the JAM (old patches); an unknown id (a user file that is not there) = -2
inline int kindFromId(const char* s) {
    if (!s) return JAM;
    if (!strcmp(s, "auto")) return AUTO;
    for (int k = 0; k < NUM_BUILTIN; k++) if (def(k).id == s) return k;
    int u = userKindById(s);
    return u >= 0 ? u : -2;
}
// Auto: the profile with the longest name piece found in the MIDI device name (so "apc mini mk2" beats "apc mini");
// a tie goes to the later profile. -1 = none (the caller falls back to the JAM).
inline int kindFromDeviceName(const std::string& name) {
    std::string n;
    for (char ch : name) n += (char)std::tolower((unsigned char)ch);
    int best = -1;
    size_t bestLen = 0;
    int nk = numKinds();
    for (int k = 0; k < nk; k++) {
        const Def& d = def(k);
        if (d.user && userKindById(d.id) != k) continue;   // an older copy of a reloaded file
        for (const std::string& m : d.match)
            if (!m.empty() && n.find(m) != std::string::npos && m.size() >= bestLen) { best = k; bestLen = m.size(); }
    }
    return best;
}

// old names, kept for code written before profiles were records (dev/gridctl_test, older modules):
// kProfiles[k].label / .id / .portHint / .playHint, and binds(kind, &n)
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

// the device control that shows a target's light (its unshifted binding), or -1
inline int bindFor(int kind, int target, uint8_t* type) {
    for (const Bind& b : def(kind).binds) if (b.normal == target) { *type = b.type; return b.num; }
    return -1;
}
// grid: device number <-> row (0 = top) / col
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
// connect messages: put the device where the profile expects it
inline void connectMsgs(int kind, MsgList* out) {
    for (const Msg& m : def(kind).connect) out->add(m);
}

// list colours: the lit entry nearest to an RGB colour (same weighting as the palette)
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
// RGB a profile's light velocity stands for (JAM PROBE's decoder)
inline uint32_t rgbOf(const Def& d, int vel) {
    if (d.padLed == PL_LIST) {
        for (const ColorEntry& e : d.colors) if (e.vel == vel) return e.rgb;
        return 0;
    }
    return kPalette[vel & 127];
}

// ---------------------------------------------------------------------------------------------- translator
// One per module. In: device MIDI -> JAM-space MIDI. Out: the module's JAM-space LED messages -> device MIDI.
// Buttons with a SHIFT function show that function's light while SHIFT is held (e.g. PLAY on the APC's STOP ALL
// CLIPS), so the translator keeps the last light of every scene / group / button and repaints on SHIFT.
struct Translator {
    int kind = JAM;
    bool shift = false;
    int16_t held[2][128];   // target each pressed device control went to, so its release goes to the same one
    int16_t light[800];     // last JAM-space light per target (-1 = never sent)
    // SOFT TAKEOVER (Gemini's review): a fader (APC strips 1-8, knob = fader 9) only takes over once it reaches the
    // module's value (the strip / knob light the module sends back), so moving it never jumps a value
    int16_t faderPos[9], faderSent[9];
    bool picked[9];
    static int faderIdx(int t) { return t == T_KNOB ? 8 : t - T_STRIP; }
    static bool isFaderTarget(int t) { return t == T_KNOB || (t >= T_STRIP && t < T_STRIP + 8); }
    bool pickup(int t, int v) {
        int i = faderIdx(t), c = light[t];
        if (c < 0) picked[i] = true;   // the module never said: follow the fader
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

    // device MIDI -> logical event (false = nothing for the modules). A SHIFT change fills `repaint`.
    bool toEvent(const uint8_t* b, int n, Event* e, MsgList* repaint = nullptr) {
        if (kind == JAM || n < 3) return false;
        const Def& d = def(kind);
        int st = b[0] & 0xf0, ch = b[0] & 15, a = b[1] & 127, v = b[2] & 127;
        bool isNote = st == 0x90 || st == 0x80;
        if (!isNote && st != 0xB0) return false;   // aftertouch, pitch bend ...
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
            if (isFader) { t = bd.normal; if (!pickup(t, v)) return false; }   // absolute values, no press / release
            else if (press) { t = shift ? bd.shifted : bd.normal; held[type][a] = (int16_t)t; }
            else { t = held[type][a]; held[type][a] = T_NONE; }
            if (t == T_NONE) return false;
            e->type = Event::CONTROL; e->target = t;
            e->value = isFader ? v : (press ? 127 : 0);
            return true;
        }
        return false;
    }
    // device MIDI -> JAM-space MIDI for the modules
    bool toJam(const uint8_t* b, int n, int padBase, Msg* out, MsgList* repaint = nullptr) {
        Event e;
        return toEvent(b, n, &e, repaint) && eventToJam(e, padBase, out);
    }

    // the light a bound device button shows now (its target in the current SHIFT layer)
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
        if (bd.normal >= T_STRIP && bd.normal < T_STRIP + 8) return false;   // faders
        (void)kind;
        return true;
    }
    void repaintAll(MsgList* out) {
        for (const Bind& bd : def(kind).binds)
            if (hasLight(kind, bd) && bd.normal != bd.shifted) out->add(bindLight(bd));
    }
    // a module's JAM-space LED message -> the device's (0 or more messages)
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
            case Led::STRIP: case Led::KNOB: {   // no lights for these on the devices: kept for SOFT TAKEOVER
                t = l.type == Led::KNOB ? T_KNOB : T_STRIP + l.index;
                int i = faderIdx(t);
                light[t] = (int16_t)v;
                // a value the fader did not just send (bank change, panel knob, patch load): pick it up again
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
// stateless form (no SHIFT layer): what a light looks like with SHIFT up
inline void ledToDevice(int kind, const uint8_t* b, int n, int padBase, MsgList* out) {
    Translator tr; tr.kind = kind; tr.ledToDevice(b, n, padBase, out);
}

// ---------------------------------------------------------------------------------------------- target names
// The names JSON profiles use for what a button does ("PLAY", "SCENE 3", "GROUP B", "STRIP 1", "KNOB", "SHIFT" ...)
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
// a name -> target (case and extra spaces ignored); T_NONE for "", "-" or "NONE"; -1 = not a name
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

// one line for a device message (JAM PROBE's decoder)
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

}  // namespace gridctl
