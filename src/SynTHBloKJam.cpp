// ============================================================================
// SynTHBloK-K  JAM  (sequencer + touch strips in one module)
//  Native Instruments Maschine JAM, Controller Editor "Template 4", MIDI channel 1.
//   SEQ   : 8 tracks x 8 steps. pad note = min(127, 12*(PAGE-1) + 56 + col(A..H=0..7) - 8*(row-1)),
//           row 1 = top. LED = same note, velocity = colour index. Scene buttons CC 0..7 pick 1 of 8 patterns.
//   STRIPS: touch strip CC = 48 + 8*bank + strip. 8 CV outs, 8 banks (A..H). Group buttons CC 8..15 = bank.
//  Panel: pattern buttons 1..8 and bank buttons A..H; length, page, bank and LED colours
//  are in the right-click menu. All JAM lights go dark when the module is removed or bypassed.
// ============================================================================
#include "plugin.hpp"
#include <cmath>
#include <cstdio>
#include <string>

#include "JamOwner.hpp"
#include "TempoLink.hpp"
#include "OledUi.hpp"
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title
#include "GridPort.hpp"
#include "SongPlay.hpp"
#include "SongLink.hpp"   // (Nov 30 2026, Nick: "set up the COMPOSER to trigger the MTX-1") a COMPOSER row: its banks per section
#include <thread>
#include <chrono>
namespace {

// JAM Indexed-palette values matching the panel's yellow -> deep dark red colours
// (each JAM hue is 4 values dim -> bright: red 4-7, orange 8-11, light orange 12-15,
// warm yellow 16-19, yellow 20-23). Index = pattern 1..8 / strip bank A..H.
static const int kJamBright[8] = {23, 19, 15, 11, 7, 7, 6, 7};   // 8 uses full red so it can be seen
static const int kJamDim[8] = {21, 17, 13, 9, 5, 4, 4, 4};
static const int kJamWhite = 71;

// JAM side and bottom buttons ("JAM Template 4 Rack" numbers). Each one's light is driven
// by sending its CC back: 127 = on, 0 = off.
enum JamButtonCC {
    CC_SONG = 16, CC_CLEAR = 19, CC_DUPLICATE = 20,
    CC_UP = 21, CC_LEFT = 22, CC_RIGHT = 23, CC_DOWN = 24,
    CC_PLAY = 112, CC_REC = 113, CC_PREV = 114, CC_NEXT = 115,
    CC_TEMPO = 116, CC_GRID = 117, CC_SOLO = 118, CC_MUTE = 119
};
static const int kBtnCC[] = {CC_SONG, CC_CLEAR, CC_DUPLICATE, CC_UP, CC_LEFT, CC_RIGHT, CC_DOWN,
                             CC_PLAY, CC_REC, CC_PREV, CC_NEXT, CC_TEMPO, CC_GRID, CC_SOLO, CC_MUTE};
static const int kNumBtn = sizeof(kBtnCC) / sizeof(kBtnCC[0]);
// "JAM Template 1 Live" (the Ableton template) sends the bottom row as Mackie notes instead:
// {note, the CC it stands for}. Its grid sits on page 1 (notes 0-63), so these never clash there.
static const int kBtnNote[][2] = {{91, CC_PREV}, {92, CC_NEXT}, {93, CC_TEMPO}, {94, CC_PLAY}, {95, CC_REC}};
static int btnNoteFor(int cc) {
    for (auto& n : kBtnNote) if (n[1] == cc) return n[0];
    return -1;
}
// JAM knob: turning sends CC 42..45 (one per MST/GRP/IN1/CUE page), push sends CC 46.
// The JAM's level meter lights follow the same CC, so sending the value back shows it there.
static const int kKnobFirstCC = 42, kKnobLastCC = 45, kKnobPushCC = 46;
static const int kKnobLed = 88 + kNumBtn;
static const int kNumLed = kKnobLed + 1;   // 0..63 pads, 64..71 scenes, 72..79 strips, 80..87 groups, buttons, knob

struct SynTHBloKJam : Module, songlink::Member {
    enum ParamIds { LEN_PARAM, PAT_PARAM, PAGE_PARAM, OFFC_PARAM, ONC_PARAM, HEADC_PARAM, HITC_PARAM, CLEAR_PARAM, LEARN_PARAM,
                    BANK_PARAM, RANGE_PARAM, BONC_PARAM, BOFFC_PARAM, RUN_PARAM, RESET_PARAM, KNOB_PARAM, BPM_PARAM,
                    SWING_PARAM, DIR_PARAM, CHANCE_PARAM, RAND_PARAM, LINK_PARAM, MIDI_ON_PARAM, ACCENT_PARAM,
                    // (Dec 3 2026, MIDI-MAP: the panel's own buttons as params, appended so older patches line up)
                    MM_PAT_PARAM, MM_BANK_PARAM = MM_PAT_PARAM + 8, MM_STRIP_PARAM = MM_BANK_PARAM + 8, MM_PAD_PARAM = MM_STRIP_PARAM + 8,
                    MM_LEN_PARAM = MM_PAD_PARAM + 64,   // (Dec 3 2026: the LOOP arrows)
                    MM_RUN_PARAM = MM_LEN_PARAM + 2,   // (Dec 3 2026: RUN as a press)
                    NUM_PARAMS = MM_RUN_PARAM + 1 };   // (BPM on: MTX-1, Nov 16 2026)
    enum InputIds { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, DIR_INPUT, NUM_INPUTS };   // (DIR: MTX-1, Nov 16 2026)
    enum OutputIds { TRIG_OUTPUT, STRIP_OUTPUT = TRIG_OUTPUT + 8, KNOB_OUTPUT = STRIP_OUTPUT + 8, ACC_OUTPUT, CLOCK_OUTPUT, NUM_OUTPUTS };   // (ACC: MTX-1)
    enum LightIds { NUM_LIGHTS };

    midi::InputQueue midiIn;
    midi::Output midiOut;
    gridctl::Port ctl;   // which grid controller (GridPort.hpp): JAM bytes pass straight through
    bool slowSend = false;
    jamown::Link jam;   // the JAM follows the last clicked module (JamOwner.hpp)

    bool pat[8][8][8];
    bool acc[8][8] = {};   // accented steps, per pattern [pattern][step]
    float accHold = 0.f, accLevel = 0.f;
    dsp::PulseGenerator clkOut;   // CLOCK OUT
    tempolink::Link tlink;   // the shared internal clock (BPM_PARAM, CLOCK unpatched)
    // JAM KNOB LINK: bit i = the i-th of TEMPO / SWING / LENGTH / CHANCE follows the JAM KNOB's moves (relative: a turn of the
    // whole JAM KNOB moves a linked knob across its whole range; each keeps its own place). Float shadows so LENGTH's snapping
    // doesn't eat small moves.
    int linkMask = 0;
    float lastKnob = -1.f, linkShadow[4] = {-1.f, -1.f, -1.f, -1.f};
    static int linkParam(int i) { static const int P[4] = {BPM_PARAM, SWING_PARAM, LEN_PARAM, CHANCE_PARAM}; return P[i]; }
    void followKnob() {
        float k = params[KNOB_PARAM].getValue();
        if (lastKnob < 0.f) { lastKnob = k; return; }
        float d = k - lastKnob;
        lastKnob = k;
        for (int i = 0; i < 4; i++) {
            ParamQuantity* q = paramQuantities[linkParam(i)];
            float v = params[linkParam(i)].getValue();
            if (!(linkMask >> i & 1) || d == 0.f) { linkShadow[i] = v; continue; }
            if (linkShadow[i] < 0.f || std::fabs(std::round(linkShadow[i]) - v) > 0.5f) linkShadow[i] = v;   // moved by hand
            linkShadow[i] = clamp(linkShadow[i] + d * (q->getMaxValue() - q->getMinValue()), q->getMinValue(), q->getMaxValue());
            params[linkParam(i)].setValue(q->snapEnabled ? std::round(linkShadow[i]) : linkShadow[i]);
        }
    }
    dsp::SchmittTrigger randTrig;
    int pingDir = 1, swingStep = 0;
    int dirNow = 0;   // the direction in use (the DIR jack's, or the panel's)
    float swingWait = 0.f;
    // one step's hits; CHANCE thins them (track 1's first step always plays: the downbeat stays)
    void fireStep(int st) {
        if (acc[curPat()][st]) { accHold = 0.5f * clockPeriod; accLevel = params[ACCENT_PARAM].getValue() * 10.f; }
        float ch = params[CHANCE_PARAM].getValue();
        for (int r = 0; r < 8; r++)
            if (pat[curPat()][r][st] && trackOn(r) && (ch >= 1.f || (r == 0 && st == 0) || random::uniform() < ch)) pulse[r].trigger(0.01f);
    }
    // RANDOM (MTX-1): a new pattern on the current pattern slot, groove-shaped: track 1 on the beats (a kick), track 2 on
    // 2 and 4 (snare / clap), track 3 the off-beats (hats), the rest sparse; step 1 of track 1 always plays
    void randomPattern(int p) {
        int len = clamp((int) params[LEN_PARAM].getValue(), 1, 8);
        auto chance = [](float q) { return random::uniform() < q; };
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
            bool on;
            if (r == 0) on = c % 4 == 0 ? true : chance(0.12f);
            else if (r == 1) on = c % 4 == 2 ? chance(0.85f) : chance(0.08f);
            else if (r == 2) on = c % 2 == 1 ? chance(0.8f) : chance(0.2f);
            else on = chance(r < 5 ? 0.25f : 0.15f);
            pat[p][r][c] = on && c < len;
        }
        pat[p][0][0] = true;
        for (int c = 0; c < 8; c++) acc[p][c] = c < len && chance(c % 4 == 0 ? 0.5f : 0.15f);   // accents, mostly on the beats
    }
    float val[8][8];
    float sm[8];
    int step = -1;
    bool pendingReset = false;
    dsp::SchmittTrigger clkTrig, rstTrig, rstBtnTrig, runTrig, clrTrig;
    dsp::PulseGenerator pulse[8];

    // Shown on the panel: RUN/RESET light from their jacks when patched, clock tempo on the display.
    bool running = true;
    bool runOnWas = false;   // RUN last sample (stop = reset, Dec 17 2026)
    float resetFlash = 0.f;
    float sinceClock = 1e9f, clockPeriod = 0.f;

    // Track (row) mute/solo, set by holding MUTE or SOLO on the JAM and pressing a pad in that row.
    bool mute[8] = {}, solo[8] = {};
    bool muteHeld = false, soloHeld = false, jamReset = false;
    int knobCC = kKnobFirstCC;    // knob page the JAM last sent from, for the value sent back
    float knobSm = 0.f;

    int lastLed[kNumLed];
    bool matchColors = true;      // JAM lights use the panel colours; off = the LED colour sliders
    int ledScan = 0, lastBank = -1, lastPage = -1;
    int stripPage = 0, lastStripPage = -1;   // JAM touch strip page the strips last sent from
    float tokens = 4.f, resync = 0.f;

    SynTHBloKJam() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configButton(MM_RUN_PARAM, "Run: press to start / stop"); paramQuantities[MM_RUN_PARAM]->randomizeEnabled = false; paramQuantities[MM_RUN_PARAM]->resetEnabled = false;   // (Dec 3 2026)
        // (Dec 3 2026) MIDI-MAP / MIDI-CAT can learn the panel buttons, pads and strips
        for (int i = 0; i < 8; i++) {
            configButton(MM_PAT_PARAM + i, string::f("Pattern %d", i + 1));
            configButton(MM_BANK_PARAM + i, string::f("Strip bank %c", 'A' + i));
            configParam(MM_STRIP_PARAM + i, 0.f, 1.f, 0.f, string::f("Touch strip %d (selected bank)", i + 1), "%", 0.f, 100.f);
        }
        for (int k = 0; k < 64; k++) configButton(MM_PAD_PARAM + k, string::f("Pad: row %d, step %d", k / 8 + 1, k % 8 + 1));
        configButton(MM_LEN_PARAM + 0, "LOOP longer"); configButton(MM_LEN_PARAM + 1, "LOOP shorter");   // (Dec 3 2026)
        for (int i = MM_PAT_PARAM; i < NUM_PARAMS; i++) { paramQuantities[i]->randomizeEnabled = false; paramQuantities[i]->resetEnabled = false; }
        // COMPOSER row (as MTX-8): the COMPOSER picks MTX-1's pattern per section and can mute its triggers.
        // No SONG CLOCK follow: MTX-1 is usually the rig's clock (it can clock the COMPOSER from CLOCK OUT).
        songlink::join(this, this, "MTX-1", 8, false);
        configParam(LEN_PARAM, 1.f, 8.f, 8.f, "Pattern length (steps)");
        configParam(PAT_PARAM, 1.f, 8.f, 1.f, "Pattern");
        configParam(PAGE_PARAM, 1.f, 6.f, 1.f, "JAM matrix page (must match the JAM)");
        configParam(OFFC_PARAM, 0.f, 127.f, 0.f, "LED colour: empty step");
        configParam(ONC_PARAM, 0.f, 127.f, 127.f, "LED colour: active step");
        configParam(HEADC_PARAM, 0.f, 127.f, 30.f, "LED colour: playhead over empty step");
        configParam(HITC_PARAM, 0.f, 127.f, 90.f, "LED colour: playhead over active step");
        configButton(CLEAR_PARAM, "Clear current pattern");
        configSwitch(LEARN_PARAM, 0.f, 1.f, 0.f, "Learn page: then press the TOP-LEFT pad on the JAM", {"Off", "Armed"});
        configParam(BANK_PARAM, 1.f, 8.f, 1.f, "Strip bank (A..H)");
        configSwitch(RANGE_PARAM, 0.f, 1.f, 0.f, "Strip output range", {"0..10 V", "-5..+5 V"});
        configParam(BONC_PARAM, 0.f, 127.f, 127.f, "LED colour: selected bank button");
        configParam(BOFFC_PARAM, 0.f, 127.f, 20.f, "LED colour: other bank buttons");
        configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run (a trigger at the RUN jack toggles it)", {"Stopped", "Running"});
        configButton(RESET_PARAM, "Reset (a trigger at the RESET jack also resets)");
        configParam(KNOB_PARAM, 0.f, 1.f, 0.f, "JAM knob (follows the Maschine JAM's knob; push the JAM knob = 0; out at KNOB CV)", "%", 0.f, 100.f);
        // MTX-1 (Nov 16 2026, free; Nick: "make sure the JAM is ready to go and has all the functions and controls it
        // should"): its own tempo, so it plays with nothing patched (as MTX-8 / DUO / DRUM). CLOCK patched = CLOCK leads.
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "Internal tempo (when CLOCK is unpatched)", " BPM");
        paramQuantities[BPM_PARAM]->snapEnabled = true;
        // (Nick: "give some control most sequencers have", "let's give folks a little something")
        configParam(SWING_PARAM, 0.f, 1.f, 0.f, "Swing (the off-beat 16ths come later)", "%", 0.f, 100.f);
        configSwitch(DIR_PARAM, 0.f, 3.f, 0.f, "Direction", {"Forward", "Reverse", "Ping-pong", "Random"});
        configParam(CHANCE_PARAM, 0.f, 1.f, 1.f, "Chance (how often a set step plays; the first step of track 1 always does)", "%", 0.f, 100.f);
        configButton(RAND_PARAM, "Random: a new pattern on this pattern slot (Ctrl+Z takes it back)");
        // LINK (Nick: "a button that allows user to change them by choice and combos of them, keep the jack the same, some
        // art to show they are connected"): the JAM KNOB moves the linked knobs together, each from where it sits
        // ACCENT (Nick: "make sure we have accent and an accent control knob"): Ctrl-click a pad = that step accented; the ACC
        // jack gives the ACCENT level for half a step on accented steps (a VCA, a filter, drum velocity)
        configParam(ACCENT_PARAM, 0.f, 1.f, 0.8f, "Accent level (ACC out on accented steps; Ctrl-click a pad to accent its step)", " V", 0.f, 10.f);
        configOutput(ACC_OUTPUT, "Accent (the ACCENT level on accented steps, for half a step)");
        configOutput(CLOCK_OUTPUT, "Clock out (a 16th pulse from MTX-1's clock while it runs: its own tempo, or CLOCK in)");   // (Nick: "also clock out")
        configSwitch(MIDI_ON_PARAM, 0.f, 1.f, 1.f, "JAM MIDI (off = ignore the JAM, its lights dark)", {"Off", "On"});   // (as the COMPOSER, MTX-8 ...)
        configSwitch(LINK_PARAM, 0.f, 1.f, 0.f, "(unused: the LINK screen picks the JAM KNOB's links)", {"Off", "On"});   // (kept: saved patches keep their ids)
        paramQuantities[LEN_PARAM]->snapEnabled = true;
        for (int i = 0; i < CLEAR_PARAM; i++) paramQuantities[i]->snapEnabled = true;
        paramQuantities[BANK_PARAM]->snapEnabled = true;
        paramQuantities[BONC_PARAM]->snapEnabled = true;
        paramQuantities[BOFFC_PARAM]->snapEnabled = true;
        configInput(CLOCK_INPUT, "Clock");
        configInput(RESET_INPUT, "Reset (trigger: same as pressing RESET)");
        configInput(RUN_INPUT, "Run (trigger: toggles RUN, like pressing it)");
        configInput(DIR_INPUT, "Direction CV (0-2.5 V forward, 2.5-5 reverse, 5-7.5 ping-pong, 7.5-10 random)");
        for (int r = 0; r < 8; r++) configOutput(TRIG_OUTPUT + r, "Track " + std::to_string(r + 1) + " trigger");
        for (int i = 0; i < 8; i++) { configOutput(STRIP_OUTPUT + i, "Strip " + std::to_string(i + 1) + " CV (the slider below it, in the selected bank)"); sm[i] = 0.f; }
        configOutput(KNOB_OUTPUT, "JAM knob CV (0..10 V)");
        for (int p = 0; p < 8; p++) for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[p][r][c] = false;
        for (int b = 0; b < 8; b++) for (int i = 0; i < 8; i++) val[b][i] = 0.f;
        for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
    }

    bool anySolo() { for (int r = 0; r < 8; r++) if (solo[r]) return true; return false; }
    bool anyMute() { for (int r = 0; r < 8; r++) if (mute[r]) return true; return false; }
    bool trackOn(int r) { return !mute[r] && (!anySolo() || solo[r]); }
    void clearPattern(int p) { for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[p][r][c] = false; for (int c = 0; c < 8; c++) acc[p][c] = false; }
    void stepParam(int id, int delta, int lo, int hi, bool wrap) {
        int v = (int)params[id].getValue() + delta;
        if (wrap) v = lo + ((v - lo) % (hi - lo + 1) + (hi - lo + 1)) % (hi - lo + 1);
        params[id].setValue((float)clamp(v, lo, hi));
    }

    // A JAM side/bottom button was pressed (b > 0) or released (b == 0).
    void jamButton(int cc, int b) {
        bool down = b > 0;
        if (cc == CC_SOLO) { soloHeld = down; return; }
        if (cc == CC_MUTE) { muteHeld = down; return; }
        if (!down) return;
        switch (cc) {
            case CC_SONG: randomPattern(curPat()); break;   // (Dec 17 2026, Nick) JAM SONG = the RAND button
            case CC_CLEAR: clearPattern(curPat()); break;
            case CC_DUPLICATE: {
                int from = curPat(), to = (from + 1) % 8;
                for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[to][r][c] = pat[from][r][c];
                params[PAT_PARAM].setValue((float)(to + 1));
            } break;
            case CC_UP: stepParam(LEN_PARAM, 1, 1, 8, false); break;
            case CC_DOWN: stepParam(LEN_PARAM, -1, 1, 8, false); break;
            case CC_LEFT: stepParam(BANK_PARAM, -1, 1, 8, false); break;
            case CC_RIGHT: stepParam(BANK_PARAM, 1, 1, 8, false); break;
            case CC_PLAY: if (songplay::pressPlay(songOwner.load())) break; params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;   // with a COMPOSER: its RUN (SongPlay.hpp)
            case CC_REC: params[LEARN_PARAM].setValue(params[LEARN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
            case CC_PREV: stepParam(PAT_PARAM, -1, 1, 8, true); break;
            case CC_NEXT: stepParam(PAT_PARAM, 1, 1, 8, true); break;
            case CC_TEMPO: jamReset = true; break;
            case CC_GRID: params[RANGE_PARAM].setValue(params[RANGE_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
        }
    }

    int curPat() { return clamp((int)params[PAT_PARAM].getValue(), 1, 8) - 1; }
    int songPatternNow() override { return curPat(); }
    void songSetPattern(int p) override { params[PAT_PARAM].setValue((float)(clamp(p, 0, 7) + 1)); }
    int curPage() { return clamp((int)params[PAGE_PARAM].getValue(), 1, 6); }
    int bank() { return clamp((int)params[BANK_PARAM].getValue(), 1, 8) - 1; }
    int padNote(int r, int c) { return std::min(127, 12 * (curPage() - 1) + 56 + c - 8 * r); }
    void togglePad(int r, int c) { bool& b = pat[curPat()][r][c]; b = !b; }

    void onReset() override { for (float& v : mmLast) v = -1.f;   // MIDI-MAP strips re-sync (Dec 3 2026)
        step = -1; }

    void sendNote(int note, int vel) { midi::Message m; m.bytes = {0x90, (uint8_t)note, (uint8_t)clamp(vel, 0, 127)}; if (slowSend) std::this_thread::sleep_for(std::chrono::microseconds(400)); ctl.send(midiOut, m, padNote(0, 0)); }
    void sendCC(int cc, int v) { midi::Message m; m.bytes = {0xB0, (uint8_t)cc, (uint8_t)clamp(v, 0, 127)}; if (slowSend) std::this_thread::sleep_for(std::chrono::microseconds(400)); ctl.send(midiOut, m, padNote(0, 0)); }

    void clearLeds() {
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) sendNote(padNote(r, c), 0);
        for (int i = 0; i < 8; i++) { sendCC(i, 0); sendCC(8 + i, 0); sendCC(48 + 8 * stripPage + i, 0); }
        for (int i = 0; i < kNumBtn; i++) sendCC(kBtnCC[i], 0);
        for (auto& n : kBtnNote) if (n[0] > padNote(0, 7)) sendNote(n[0], 0);
        for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
    }
    void onRemove(const RemoveEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); }
    void onBypass(const BypassEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); jam.active = false; }
    void onUnBypass(const UnBypassEvent& e) override { for (int i = 0; i < kNumLed; i++) lastLed[i] = -1; resync = 0.f; }
    // Rack closing / the module deleted: lights off, paced so the JAM takes every message
    ~SynTHBloKJam() { tlink.leave(id); songlink::leave(this); if (jam.active) { slowSend = true; clearLeds(); } jamown::release(id); }

    int desiredLed(int idx, bool running) {
        if (idx == kKnobLed) return (int)std::round(params[KNOB_PARAM].getValue() * 127.f);
        if (idx >= 88) {
            switch (kBtnCC[idx - 88]) {
                case CC_PLAY: return songplay::light(running ? 127 : 0, songOwner.load());   // the COMPOSER's RUN when there is one
                case CC_REC: return params[LEARN_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_TEMPO: return resetFlash > 0.f ? 127 : 0;
                case CC_GRID: return params[RANGE_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_SOLO: return soloHeld || anySolo() ? 127 : 0;
                case CC_MUTE: return muteHeld || anyMute() ? 127 : 0;
                default: return 127;   // always available
            }
        }
        if (matchColors && (idx < 72 || idx >= 80)) {
            if (idx < 64) {
                // All pads take the loaded page's colour: its off-state (dim) = empty, bright = hit.
                // Muted tracks: hits dim, empty pads dark.
                int r = idx / 8, c = idx % 8, p = curPat();
                bool a = pat[p][r][c];
                if (!trackOn(r)) return a ? kJamDim[p] : 0;
                if (running && step >= 0 && c == step) return a ? kJamWhite : kJamWhite - 2;
                return a ? kJamBright[p] : kJamDim[p];
            }
            int i = idx < 72 ? idx - 64 : idx - 80;
            bool sel = idx < 72 ? i == curPat() : i == bank();
            return sel ? kJamBright[i] : kJamDim[i];
        }
        if (idx < 72) {
            int on = (int)params[ONC_PARAM].getValue(), off = (int)params[OFFC_PARAM].getValue();
            int head = (int)params[HEADC_PARAM].getValue(), hit = (int)params[HITC_PARAM].getValue();
            if (idx < 64) {
                int r = idx / 8, c = idx % 8;
                bool a = pat[curPat()][r][c];
                bool playing = running && step >= 0 && c == step;
                if (playing) return a ? hit : head;
                return a ? on : off;
            }
            return (idx - 64) == curPat() ? on : off;
        }
        if (idx < 80) return (int)std::round(val[bank()][idx - 72] * 127.f);
        return (idx - 80) == bank() ? (int)params[BONC_PARAM].getValue() : (int)params[BOFFC_PARAM].getValue();
    }

    void sendLed(int idx, int d) {
        if (!jam.active) return;
        if (idx < 64) sendNote(padNote(idx / 8, idx % 8), d);
        else if (idx < 72) sendCC(idx - 64, d);
        else if (idx < 80) sendCC(48 + 8 * stripPage + (idx - 72), d);
        else if (idx < 88) sendCC(8 + (idx - 80), d);
        else if (idx == kKnobLed) sendCC(knobCC, d);
        else {
            int cc = kBtnCC[idx - 88];
            sendCC(cc, d);
            // Same light for the Template 1 Live note, unless that note is a pad on this matrix page.
            int note = btnNoteFor(cc);
            if (note >= 0 && note > padNote(0, 7)) sendNote(note, d);
        }
    }

    // (Dec 3 2026) MIDI-MAP presses of the panel buttons; a click presses the same param, so only process() acts
    dsp::BooleanTrigger mmPatTrig[8], mmBankTrig[8], mmPadTrig[64];
    float mmLast[8] = {-1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f};   // -1: the strip params take the module's values first
    dsp::BooleanTrigger mmLenTrig[2];
    dsp::BooleanTrigger mmRunTrig;
    void mmPanelParams() {
        if (mmRunTrig.process(params[MM_RUN_PARAM].getValue() > 0.5f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);   // RUN: a press starts / stops (Dec 3 2026)
        for (int i = 0; i < 2; i++) if (mmLenTrig[i].process(params[MM_LEN_PARAM + i].getValue() > 0.5f)) {   // the LOOP arrows (Dec 3 2026)
            ParamQuantity* pq = paramQuantities[LEN_PARAM];
            pq->setValue((float)clamp((int)std::round(pq->getValue()) + (i == 0 ? 1 : -1), 1, (int)pq->getMaxValue()));
        }
        for (int i = 0; i < 8; i++) if (mmPatTrig[i].process(params[MM_PAT_PARAM + i].getValue() > 0.5f)) { params[PAT_PARAM].setValue((float)(i + 1)); }
        for (int i = 0; i < 8; i++) if (mmBankTrig[i].process(params[MM_BANK_PARAM + i].getValue() > 0.5f)) { params[BANK_PARAM].setValue((float)(i + 1)); }
        for (int k = 0; k < 64; k++) if (mmPadTrig[k].process(params[MM_PAD_PARAM + k].getValue() > 0.5f)) { int r = k / 8, c = k % 8; togglePad(r, c); }
        for (int i = 0; i < 8; i++) {   // a moved strip param (MIDI-MAP, host, the panel) writes the module; otherwise it follows it
            Param& sp = params[MM_STRIP_PARAM + i];
            if (mmLast[i] >= 0.f && sp.getValue() != mmLast[i]) { float v = clamp(sp.getValue(), 0.f, 1.f); val[bank()][i] = v; }
            else { float v = val[bank()][i]; if (sp.getValue() != v) sp.setValue(v); }
            mmLast[i] = sp.getValue();
        }
    }
    void process(const ProcessArgs& args) override {
        mmPanelParams();   // (Dec 3 2026) MIDI-MAP: the panel buttons / pads / strips as params
        const float songG = songPoll(args.sampleTime);   // COMPOSER: its pattern requests; a muted row sends no triggers
        int own = jam.update(id, params[MIDI_ON_PARAM].getValue() > 0.5f);   // losing the JAM goes dark, gaining it resends all (MIDI OFF: let it go)
        if (own > 0) for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
        else if (own < 0) clearLeds();
        midi::Message msg;
        while (ctl.pop(midiIn, midiOut, &msg, args.frame, padNote(0, 0), jam.active)) {
            if (!jam.active) continue;
            if (msg.bytes.size() < 3) continue;
            int st = msg.bytes[0] & 0xf0, a = msg.bytes[1], b = msg.bytes[2];
            if (st == 0x90 && b > 0) {
                if (params[LEARN_PARAM].getValue() > 0.5f) {
                    int d = a - 56;
                    if (d >= 0 && d % 12 == 0 && d / 12 <= 5) {
                        params[PAGE_PARAM].setValue((float)(d / 12 + 1));
                        params[LEARN_PARAM].setValue(0.f);
                    }
                    continue;
                }
                bool pad = false;
                for (int r = 0; r < 8 && !pad; r++) for (int c = 0; c < 8; c++)
                    if (padNote(r, c) == a) {
                        if (muteHeld) mute[r] = !mute[r];
                        else if (soloHeld) solo[r] = !solo[r];
                        else togglePad(r, c);
                        pad = true; break;
                    }
                if (!pad)
                    for (auto& n : kBtnNote) if (n[0] == a) jamButton(n[1], b);
            } else if (st == 0xB0) {
                bool isBtn = false;
                for (int i = 0; i < kNumBtn; i++) if (kBtnCC[i] == a) isBtn = true;
                if (isBtn) jamButton(a, b);
                else if (a >= kKnobFirstCC && a <= kKnobLastCC) {
                    knobCC = a;
                    params[KNOB_PARAM].setValue(b / 127.f);
                    lastLed[kKnobLed] = b;   // already showing on the JAM
                }
                else if (a == kKnobPushCC && b > 0) params[KNOB_PARAM].setValue(0.f);
                else if (a >= 0 && a < 8 && b > 0) params[PAT_PARAM].setValue((float)(a + 1));
                else if (a >= 8 && a < 16 && b > 0) params[BANK_PARAM].setValue((float)(a - 8 + 1));
                else if (a >= 48 && a < 112) {
                    // Strips always write into the bank picked with A..H; whichever JAM strip page
                    // they came from only decides where the strip LEDs are sent back to.
                    stripPage = (a - 48) / 8;
                    val[bank()][(a - 48) % 8] = b / 127.f;
                }
            }
        }

        // A patched jack overrides its button.
        // RUN and RESET jacks act like pressing their buttons: a trigger toggles RUN, or fires RESET.
        if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
            params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        running = params[RUN_PARAM].getValue() > 0.5f;
        // RUN = STOP + RESET (Dec 17 2026, Nick: as the COMPOSER / RANDROYD): stopping (RUN button, JAM PLAY, RUN jack, the
        // COMPOSER's SONG CLOCK) sends the playhead home, so the next RUN starts on step 1. Local only: no TEMPO LINK reset.
        if (runOnWas && !running) { step = -1; pendingReset = true; swingWait = 0.f; }
        runOnWas = running;
        bool rst = rstTrig.process(inputs[RESET_INPUT].getVoltage()) | rstBtnTrig.process(params[RESET_PARAM].getValue()) | jamReset;
        jamReset = false;
        // TEMPO LINK (Nov 16 2026, Nick: "lock them"): with CLOCK unpatched, one shared clock with MTX-8 & co.; a RESET
        // on any linked module resets this one too
        bool ext = inputs[CLOCK_INPUT].isConnected();
        tempolink::Out lo;
        if (ext) tlink.leave(id);
        else {
            float b = params[BPM_PARAM].getValue();
            lo = tlink.process(id, args.sampleTime, b, rst);
            if (b != params[BPM_PARAM].getValue()) params[BPM_PARAM].setValue(b);
            if (lo.reset) rst = true;
        }
        if (rst) { step = -1; pendingReset = true; resetFlash = 0.15f; }
        resetFlash = std::max(0.f, resetFlash - args.sampleTime);
        if (clrTrig.process(params[CLEAR_PARAM].getValue())) clearPattern(curPat());
        bool clk = ext ? clkTrig.process(inputs[CLOCK_INPUT].getVoltage()) : lo.clock;   // the jack, or the linked clock
        sinceClock += args.sampleTime;
        if (clk) { if (sinceClock < 4.f) clockPeriod = sinceClock; sinceClock = 0.f; }
        if (!ext) clockPeriod = 15.f / params[BPM_PARAM].getValue();
        if (randTrig.process(params[RAND_PARAM].getValue())) randomPattern(curPat());
        // DIRECTION: the DIR jack picks it when patched (four 2.5 V zones), else the panel's
        dirNow = inputs[DIR_INPUT].isConnected() ? clamp((int) (inputs[DIR_INPUT].getVoltage() / 2.5f), 0, 3)
                                                 : clamp((int) std::round(params[DIR_PARAM].getValue()), 0, 3);
        if (clk && running) clkOut.trigger(1e-3f);
        if (clk && running) {
            int len = clamp((int)params[LEN_PARAM].getValue(), 1, 8);
            int dir = dirNow;
            bool first = pendingReset || step < 0;
            pendingReset = false;
            if (step >= len) step = len - 1;
            if (dir == 0) step = first ? 0 : (step + 1) % len;                        // forward
            else if (dir == 1) step = first ? len - 1 : (step - 1 + len) % len;       // reverse
            else if (dir == 2) {                                                      // ping-pong (the ends play once)
                if (first) { step = 0; pingDir = 1; }
                else if (len > 1) { if (step + pingDir < 0 || step + pingDir >= len) pingDir = -pingDir; step += pingDir; }
                else step = 0;
            }
            else step = first ? 0 : (int) (random::u32() % (uint32_t) len);           // random
            // SWING: the off-beat 16ths (2nd, 4th ...) wait up to half a 16th
            float sw = params[SWING_PARAM].getValue();
            swingWait = (step % 2 == 1 && sw > 0.f) ? sw * 0.5f * clockPeriod : 0.f;
            swingStep = step;
            if (swingWait <= 0.f) fireStep(step);
        }
        if (swingWait > 0.f) { swingWait -= args.sampleTime; if (swingWait <= 0.f) fireStep(swingStep); }
        for (int r = 0; r < 8; r++) outputs[TRIG_OUTPUT + r].setVoltage(pulse[r].process(args.sampleTime) && songG > 0.5f ? 10.f : 0.f);
        outputs[CLOCK_OUTPUT].setVoltage(clkOut.process(args.sampleTime) ? 10.f : 0.f);
        if (accHold > 0.f) accHold -= args.sampleTime;
        outputs[ACC_OUTPUT].setVoltage(accHold > 0.f ? accLevel : 0.f);

        float k = 1.f - std::exp(-args.sampleTime * 1000.f);
        bool bip = params[RANGE_PARAM].getValue() > 0.5f;
        for (int i = 0; i < 8; i++) {
            float t = val[bank()][i] * 10.f - (bip ? 5.f : 0.f);
            sm[i] += (t - sm[i]) * k;
            outputs[STRIP_OUTPUT + i].setVoltage(sm[i]);
        }
        followKnob();
        knobSm += (params[KNOB_PARAM].getValue() * 10.f - knobSm) * k;
        outputs[KNOB_OUTPUT].setVoltage(knobSm);

        resync += args.sampleTime;
        // A new bank (or strip page) resends everything, so the strip LEDs show that bank's stored values.
        if (curPage() != lastPage || bank() != lastBank || stripPage != lastStripPage || resync > 3.f) {
            for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
            lastPage = curPage(); lastBank = bank(); lastStripPage = stripPage; resync = 0.f;
        }
        tokens = std::min(16.f, tokens + args.sampleTime * 2000.f);
        for (int n = 0; n < 3; n++) {
            int d = desiredLed(ledScan, running);
            if (d != lastLed[ledScan]) {
                if (tokens < 1.f) break;
                tokens -= 1.f;
                sendLed(ledScan, d);
                lastLed[ledScan] = d;
            }
            ledScan = (ledScan + 1) % kNumLed;
        }
    }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_t* arr = json_array();
        for (int p = 0; p < 8; p++) {
            std::string s;
            for (int i = 0; i < 64; i++) s += pat[p][i / 8][i % 8] ? '1' : '0';
            json_array_append_new(arr, json_string(s.c_str()));
        }
        json_object_set_new(r, "patterns", arr);
        json_t* va = json_array();
        for (int b = 0; b < 8; b++) for (int i = 0; i < 8; i++) json_array_append_new(va, json_real(val[b][i]));
        json_object_set_new(r, "values", va);
        json_object_set_new(r, "matchColors", json_boolean(matchColors));
        json_object_set_new(r, "link", json_integer(linkMask));
        { std::string a; for (int p = 0; p < 8; p++) for (int c = 0; c < 8; c++) a += acc[p][c] ? '1' : '0'; json_object_set_new(r, "accents", json_string(a.c_str())); }
        std::string ms, ss;
        for (int i = 0; i < 8; i++) { ms += mute[i] ? '1' : '0'; ss += solo[i] ? '1' : '0'; }
        json_object_set_new(r, "mute", json_string(ms.c_str()));
        json_object_set_new(r, "solo", json_string(ss.c_str()));
        json_object_set_new(r, "in", midiIn.toJson());
        json_object_set_new(r, "out", midiOut.toJson()); ctl.toJson(r);
        return r;
    }
    void dataFromJson(json_t* r) override { for (float& v : mmLast) v = -1.f;   // MIDI-MAP strips re-sync (Dec 3 2026)
       
        if (json_t* arr = json_object_get(r, "patterns"))
            for (int p = 0; p < 8; p++)
                if (json_t* j = json_array_get(arr, p)) {
                    const char* s = json_string_value(j);
                    if (s && strlen(s) >= 64) for (int i = 0; i < 64; i++) pat[p][i / 8][i % 8] = s[i] == '1';
                }
        if (json_t* va = json_object_get(r, "values"))
            for (int i = 0; i < 64; i++)
                if (json_t* j = json_array_get(va, i)) val[i / 8][i % 8] = (float)json_number_value(j);
        if (json_t* j = json_object_get(r, "matchColors")) matchColors = json_boolean_value(j);
        linkMask = (int) json_integer_value(json_object_get(r, "link")) & 15;
        { const char* a = json_string_value(json_object_get(r, "accents")); for (int i = 0; i < 64; i++) acc[i / 8][i % 8] = a && strlen(a) >= 64 && a[i] == '1'; }
        const char* ms = json_string_value(json_object_get(r, "mute"));
        const char* ss = json_string_value(json_object_get(r, "solo"));
        for (int i = 0; i < 8; i++) {
            mute[i] = ms && strlen(ms) >= 8 && ms[i] == '1';
            solo[i] = ss && strlen(ss) >= 8 && ss[i] == '1';
        }
        if (json_t* j = json_object_get(r, "in")) midiIn.fromJson(j);
        if (json_t* j = json_object_get(r, "out")) midiOut.fromJson(j); ctl.fromJson(r);
    }
};

// Yellow -> deep dark red, one colour per pattern 1..8 and per strip bank A..H
// (same order as the JAM scene row).
static const NVGcolor kPatColor[8] = {
    nvgRGB(0xff, 0xd7, 0x14), nvgRGB(0xff, 0xb0, 0x00), nvgRGB(0xff, 0x8c, 0x00), nvgRGB(0xff, 0x6a, 0x00),
    nvgRGB(0xf0, 0x40, 0x00), nvgRGB(0xcc, 0x1a, 0x00), nvgRGB(0x99, 0x00, 0x00), nvgRGB(0x5c, 0x00, 0x00)};
// On state (selected button, pad hit, strip fill): same as kPatColor, except 7 and 8 use
// shades of page 6's red instead of the deep reds, bright enough to read when lit.
static const NVGcolor kPatOnColor[8] = {
    nvgRGB(0xff, 0xd7, 0x14), nvgRGB(0xff, 0xb0, 0x00), nvgRGB(0xff, 0x8c, 0x00), nvgRGB(0xff, 0x6a, 0x00),
    nvgRGB(0xf0, 0x40, 0x00), nvgRGB(0xcc, 0x1a, 0x00), nvgRGB(0xb3, 0x17, 0x00), nvgRGB(0xc2, 0x1a, 0x00)};
static const NVGcolor kIdle = nvgRGB(0x1c, 0x1c, 0x1c);
// (polish pass, Nov 29 2026) Label ink, same as Matrix8_ui.hpp: idle 5-8 brighter reds (>= 4.5:1 on kIdle),
// selected 6-8 light ink (dark ink on those reds was 2.8-3.4:1).
static const NVGcolor kPatInk[8] = {
    nvgRGB(0xff, 0xd7, 0x14), nvgRGB(0xff, 0xb0, 0x00), nvgRGB(0xff, 0x8c, 0x00), nvgRGB(0xff, 0x6a, 0x00),
    nvgRGB(0xff, 0x5a, 0x1e), nvgRGB(0xff, 0x38, 0x14), nvgRGB(0xff, 0x2d, 0x24), nvgRGB(0xff, 0x26, 0x4e)};
static inline NVGcolor patInk(int i, bool sel) { return !sel ? kPatInk[i] : i >= 5 ? nvgRGB(0xff, 0xf4, 0xe8) : nvgRGB(0x10, 0x10, 0x10); }

// POLISH LOOK (Dec 16 2026, Nick's approved mock-up Jam_polish_v1): MTX-DRUM's look (mocks/POLISH_STANDARD.md), as
// PolishTheme.hpp gives the paid MTX modules. This file can't include that header (it needs Matrix8_ui.hpp, whose JAM
// names clash with this file's own copies), so the same colours and parts are local here: one accent #ff7a00 for lit /
// selected / on things, value arcs and strip fills; everything else neutral grey; no outlines or frames. Like MTX-DRUM,
// the code below draws its colours as given (no light-panel remap); the panel captions (JLabel) still follow the light face.
#undef nvgFillColor
#undef nvgStrokeColor
static inline NVGcolor m1Grey(int v, int a = 255) { return nvgRGBA(v, v, v, a); }
static inline NVGcolor m1Acc(int a = 255) { return oled::shift(nvgRGBA(0xff, 0x7a, 0x00, a)); }   // the one accent (BACKDROP themes still turn it)
static inline NVGcolor m1Txt(int a = 255) { return m1Grey(0xd6, a); }   // screen values / unlit key labels: light grey
static inline NVGcolor m1Dim() { return m1Grey(0x9a); }                 // screen names: mid grey
static inline NVGcolor m1Off() { return nvgRGB(0x2c, 0x2c, 0x2e); }      // unlit key / cell
static inline NVGcolor m1Idle() { return nvgRGB(0x2a, 0x2a, 0x2d); }     // unlit pad / pattern / bank / RAND button
static inline NVGcolor m1Ink() { return nvgRGBA(20, 10, 2, 255); }       // label on a lit key
static inline NVGcolor m1Screen() { return nvgRGB(0x0f, 0x0f, 0x10); }   // screen body: near-black neutral
static inline void m1ScreenBox(const widget::Widget::DrawArgs& args, float W, float H, float r) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, r);
    nvgFillColor(args.vg, m1Screen());
    nvgFill(args.vg);
}

// Selected = filled orange with a dark label; others = filled grey with a grey label (POLISH LOOK: no outline).
static void drawColorButton(const widget::Widget::DrawArgs& args, Vec size, int i, bool sel, char ch, float fontSize) {
    (void) i;
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.4f);
    nvgFillColor(args.vg, sel ? m1Acc() : m1Idle());
    nvgFill(args.vg);
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!ch || !font) return;
    char label[2] = {ch, 0};
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, sel ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xbb, 0xbb, 0xbb));
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
}

struct JSPad : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKJam* mod = NULL;
    int r = 0, c = 0;
    JSPad() { box.size = mm2px(Vec(6.6f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        NztAccentOff fireOff; const int fireP = mod ? clamp(mod->curPat(), 0, 7) : 0;   // BANK COLOURS (Dec 17 2026, Nick): the pads take the current pattern's colour; empty pads softly lit, hits bright with a glow
        bool on = mod ? mod->pat[mod->curPat()][r][c] : ((r == 0 && (c % 4) == 0) || (r == 1 && c == 4) || (r == 3 && (c % 2) == 1));
        bool playing = mod && mod->step >= 0 && mod->step == c;
        // All pads take the loaded page's colour; empty pads look like that page button's
        // off state (dark fill, coloured outline), hits are filled.
        int p = mod ? mod->curPat() : 0;
        // POLISH LOOK: one orange on every page, unlit = filled grey, no outline; an accented step's column is a lighter
        // grey (was a soft white outline) and its hits get a light core, as on MTX-DRUM
        bool accented = mod ? mod->acc[p][c] : (c % 4 == 0);
        NVGcolor idle = accented ? nvgRGB(0x3a, 0x3a, 0x3e) : m1Idle(), col = nztBankCol(fireP), onCol = col;
        idle = nvgLerpRGBA(idle, nztBankCol(fireP), 0.16f); onCol = nvgLerpRGBA(onCol, nvgRGB(0xff, 0xff, 0xff), 0.15f);   // BANK COLOURS: soft-lit empties, bright hits
        if (mod && !mod->trackOn(r)) {   // muted track: faded
            col = nvgLerpRGBA(idle, col, 0.35f);
            onCol = nvgLerpRGBA(idle, onCol, 0.35f);
        }
        if (on) nztPadGlow(args.vg, box.size, onCol);   // BANK COLOURS: a lit hit glows
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.6f);
        NVGcolor fill = on ? onCol : idle;
        if (playing) fill = on ? nvgLerpRGBA(onCol, nvgRGB(0xff, 0xff, 0xff), 0.55f) : nvgLerpRGBA(idle, col, 0.45f);
        nvgFillColor(args.vg, fill);
        nvgFill(args.vg);
        if (on && accented) {
            float m = box.size.x * 0.3f;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, m, m, box.size.x - 2.f * m, box.size.y - 2.f * m, 0.8f);
            nvgFillColor(args.vg, nvgLerpRGBA(onCol, nvgRGB(0xff, 0xf4, 0xd0), 0.75f));
            nvgFill(args.vg);
        }
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod) {
                if ((e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL) { bool& a = mod->acc[mod->curPat()][c]; a = !a; }   // Ctrl-click: accent this step
                else mmPress();
            }
            e.consume(this);
        }
    }
    void mmPress() { if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); } }   // process() acts
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JSTinyBtn : app::ParamWidget {
    bool latch = false;
    JSTinyBtn() { box.size = mm2px(Vec(4.4f, 4.4f)); }
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        bool on = pq && pq->getValue() > 0.5f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, cx, cy, mm2px(1.9f));
        nvgFillColor(args.vg, nvgRGB(0x1a, 0x1a, 0x1a));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, nvgRGBA(0xff, 0x7b, 0x00, 0xe0));
        nvgStrokeWidth(args.vg, 1.f);
        nvgStroke(args.vg);
        if (on) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, cx, cy, mm2px(1.15f));
            nvgFillColor(args.vg, nvgRGB(0xff, 0x7a, 0x00));
            nvgFill(args.vg);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(latch ? (pq->getValue() > 0.5f ? 0.f : 1.f) : 1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (!latch && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

// MIDI IN and OUT in one display, in the SynTHBloK MIDI + amber style.
// Click the top half to pick the input port, the bottom half for the output port.
struct JMidiDisplay : TransparentWidget {
    midi::Port* in = NULL;
    midi::Port* out = NULL;
    bool bare = false;   // MTX-1: drawn inside M1Screen's one frame (no own box)
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        if (!bare) {
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
            nvgFillColor(args.vg, m1Screen());
            nvgFill(args.vg);
        }
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, 5.f, H * 0.5f);
        nvgLineTo(args.vg, W - 5.f, H * 0.5f);
        nvgStrokeWidth(args.vg, 0.6f);
        nvgStrokeColor(args.vg, m1Grey(0xb4, 40));
        nvgStroke(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            nvgScissor(args.vg, 0, 0, W, H);
            nvgFontFaceId(args.vg, font->handle);
            drawPort(args, in, "MIDI IN", 0.f, W, H * 0.5f);
            drawPort(args, out, "MIDI OUT", H * 0.5f, W, H * 0.5f);
            nvgResetScissor(args.vg);
        }
        // POLISH LOOK: no frame
    }
    void drawPort(const DrawArgs& args, midi::Port* port, const char* title, float y, float W, float h) {
        std::string drv = "", dev = "(no device)";
        if (port) {
            if (midi::Driver* d = port->getDriver()) drv = d->getName();
            if (port->getDeviceId() >= 0) dev = port->getDeviceName(port->getDeviceId());
        } else dev = "Maschine Jam - 1";
        NVGcolor dim = m1Dim();
        nvgFontSize(args.vg, 6.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, dim);
        nvgText(args.vg, 5.f, y + h * 0.3f, title, NULL);
        nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgText(args.vg, W - 5.f, y + h * 0.3f, drv.c_str(), NULL);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, m1Txt());
        nvgText(args.vg, 5.f, y + h * 0.68f, dev.c_str(), NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            midi::Port* port = e.pos.y < box.size.y * 0.5f ? in : out;
            if (port) {
                ui::Menu* menu = createMenu();
                menu->addChild(createMenuLabel(port == in ? "MIDI IN port" : "MIDI OUT port"));
                appendMidiMenu(menu, port);
            }
            e.consume(this);
        }
    }
};

struct JPatBtn : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKJam* mod = NULL;
    int p = 0;
    JPatBtn() { box.size = mm2px(Vec(6.6f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        bool sel = mod ? mod->curPat() == p : p == 0;
        { char jl[2] = {(char)('1' + p), 0}; nztBankButton(args, box.size, p, sel, jl, 11.f); }   // BANK COLOURS (Dec 17 2026)
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            mmPress();
            e.consume(this);
        }
    }
    void mmPress() { if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); } }   // process() acts
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JStrip : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKJam* mod = NULL;
    int idx = 0;
    // hover help (Nick: "how do users know that?"): which jack it feeds, the bank, the voltage now
    ui::Tooltip* tip = NULL;
    std::string tipText() {
        bool bip = mod && mod->params[SynTHBloKJam::RANGE_PARAM].getValue() > 0.5f;
        float v = get() * 10.f - (bip ? 5.f : 0.f);
        return string::f("Strip %d, bank %c: %.2f V at the jack above it (%s). Banks A-H = 8 sets of values; the +/-5V key = the range",
                         idx + 1, 'A' + (mod ? mod->bank() : 0), v, bip ? "-5..+5 V" : "0..10 V");
    }
    void onEnter(const EnterEvent& e) override {
        if (!tip && settings::tooltips) { tip = new ui::Tooltip; tip->text = tipText(); APP->scene->addChild(tip); }
        OpaqueWidget::onEnter(e);
    }
    void onLeave(const LeaveEvent& e) override {
        if (tip) { APP->scene->removeChild(tip); delete tip; tip = NULL; }
        OpaqueWidget::onLeave(e);
    }
    ~JStrip() { if (tip) { APP->scene->removeChild(tip); delete tip; } }
    void step() override { if (tip) tip->text = tipText(); OpaqueWidget::step(); }
    JStrip() { box.size = mm2px(Vec(4.8f, 48.f)); }
    float get() { return mod && getParamQuantity() ? getParamQuantity()->getValue() : 0.25f + 0.08f * idx; }   // the param follows the module
    void set(float v) { if (mod && getParamQuantity()) getParamQuantity()->setValue(clamp(v, 0.f, 1.f)); }   // process() writes the module
    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.6f);
        nvgFillColorRaw(args.vg, nvgRGB(0x14, 0x14, 0x14));   // LIGHT PANEL: strips stay dark
        nvgFill(args.vg);
        float v = get(), h = (box.size.y - 3.f) * v;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 1.5f, box.size.y - 1.5f - h, box.size.x - 3.f, h, 1.f);
        nvgFillColor(args.vg, m1Acc());   // POLISH LOOK: orange fill, no frame
        nvgFill(args.vg);
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            set(1.f - clamp((e.pos.y - 1.5f) / (box.size.y - 3.f), 0.f, 1.f));
            e.consume(this);
        }
    }
    void onDragMove(const DragMoveEvent& e) override {
        float z = APP->scene->rackScroll->getZoom();
        set(get() - e.mouseDelta.y / z / (box.size.y - 3.f));
    }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JBankSq : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKJam* mod = NULL;
    int b = 0;
    JBankSq() { box.size = mm2px(Vec(4.8f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        bool sel = mod ? mod->bank() == b : b == 0;
        { char jl[2] = {(char)('A' + b), 0}; nztBankButton(args, box.size, b, sel, jl, 9.f); }   // BANK COLOURS (Dec 17 2026)
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            mmPress();
            e.consume(this);
        }
    }
    void mmPress() { if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); } }   // process() acts
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

// Panel caption drawn by the module (so labels follow the layout), centred on its box.
struct JLabel : TransparentWidget {
    std::string text;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 7.f);
        nvgTextLetterSpacing(args.vg, 0.6f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nztFillColorMapped(args.vg, nvgRGB(0xbb, 0xbb, 0xbb));   // (light face: mapped, as before)
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, text.c_str(), NULL);
    }
};

// LEARN / CLEAR / RUN / RESET: shaped like the page and bank buttons, coloured like the
// SynTHBloK MIDI + display (amber on dark brown, lit = orange, RUN lit = green).
// A trigger at `jack` presses the button (RUN toggles, RESET fires); a dot in the corner
// shows the jack is patched.
struct JAmberBtn : app::ParamWidget, oled::StateRedirect {
    SynTHBloKJam* jam = NULL;
    const char* label = "";
    bool latch = false, green = false;
    int jack = -1;
    float fontSize = 8.f;
    JAmberBtn() { box.size = mm2px(Vec(10.25f, 6.f)); }
    bool jackPatched() { return jam && jack >= 0 && jam->inputs[jack].isConnected(); }
    bool lit() {
        if (!jam) return green;
        if (jack == SynTHBloKJam::RESET_INPUT && jam->resetFlash > 0.f) return true;
        if (stateId >= 0) return jam->params[stateId].getValue() > 0.5f;   // (Dec 3 2026: RUN shows its state)
        ParamQuantity* pq = getParamQuantity();
        return pq && pq->getValue() > 0.5f;
    }
    void draw(const DrawArgs& args) override {
        bool on = lit();   // POLISH LOOK: lit = filled orange with dark ink (RUN too), unlit = filled grey, no outline
        if (nztTransportKey(args, box.size, label, on, fontSize, jackPatched())) return;   // TRANSPORT KEYS (Dec 18 2026)
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.4f);
        nvgFillColor(args.vg, on ? m1Acc() : m1Off());
        nvgFill(args.vg);
        if (jackPatched()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, box.size.x - 2.6f, 2.6f, 1.3f);
            nvgFillColor(args.vg, on ? m1Ink() : m1Txt());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? m1Ink() : m1Txt());
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, label, NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(latch && stateId < 0 ? (pq->getValue() > 0.5f ? 0.f : 1.f) : 1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if ((!latch || stateId >= 0) && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

// RAND (MTX-1): MTX-8's green RAND key, with its undo (the module before the press, one Ctrl+Z step after the release)
struct M1RandBtn : app::ParamWidget {
    json_t* undoOld = NULL;
    int undoWait = -1;
    M1RandBtn() { box.size = mm2px(Vec(6.6f, 6.6f)); }
    ~M1RandBtn() { if (undoOld) json_decref(undoOld); }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        ParamQuantity* pq = getParamQuantity();
        bool held = pq && pq->getValue() > 0.5f;
        drawColorButton(args, box.size, 0, held, 0, 6.f);   // POLISH LOOK: filled grey, orange while held (was green)
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 6.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, held ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xbb, 0xbb, 0xbb));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, "RAND", NULL);
    }
    void step() override {
        ParamWidget::step();
        if (undoWait > 0) { undoWait--; return; }
        if (undoWait == 0) {
            undoWait = -1;
            if (module && undoOld) {
                history::ModuleChange* h = new history::ModuleChange;
                h->name = "MTX-1 random pattern";
                h->moduleId = module->id;
                h->oldModuleJ = undoOld;
                h->newModuleJ = module->toJson();
                APP->history->push(h);
                undoOld = NULL;
            }
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            if (module) { if (undoOld) json_decref(undoOld); undoOld = module->toJson(); undoWait = -1; }
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
            if (undoOld) undoWait = 3;
        }
    }
};

// DIRECTION (MTX-1; Nick: "a DIR in jack, a smaller OLED that only shows the direction, label on the faceplate"): a small
// screen in the tempo display's style showing FWD / REV / PING / RAND; click (left = next, right = back) or scroll to change
// it; with a cable in the DIR jack the CV picks it and the screen says so
struct M1DirScreen : app::ParamWidget {
    SynTHBloKJam* jam = NULL;
    void draw(const DrawArgs& args) override {
        m1ScreenBox(args, box.size.x, box.size.y, 1.6f);   // POLISH LOOK: near-black, no outline
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        static const char* N[4] = {"FWD", "REV", "PING", "RAND"};
        int d = jam ? jam->dirNow : 0;
        bool cv = jam && jam->inputs[SynTHBloKJam::DIR_INPUT].isConnected();
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 8.5f);
        nvgTextLetterSpacing(args.vg, 1.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, m1Txt());
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.53f, N[d], NULL);
        if (cv) {
            nvgFontSize(args.vg, 5.f);
            nvgTextLetterSpacing(args.vg, 0.3f);
            nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, m1Dim());
            nvgText(args.vg, box.size.x - 2.f, box.size.y * 0.53f, "CV", NULL);
        }
    }
    void step(int by) {
        if (jam && jam->inputs[SynTHBloKJam::DIR_INPUT].isConnected()) return;   // the CV has it
        if (ParamQuantity* pq = getParamQuantity()) pq->setValue((float) ((((int) std::round(pq->getValue()) + by) % 4 + 4) % 4));
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && (e.button == GLFW_MOUSE_BUTTON_LEFT || e.button == GLFW_MOUSE_BUTTON_RIGHT)) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            step(e.button == GLFW_MOUSE_BUTTON_LEFT ? 1 : -1);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onHoverScroll(const HoverScrollEvent& e) override { step(e.scrollDelta.y > 0.f ? 1 : -1); e.consume(this); }
};

// MTX-1: the JAM KNOB's line to its KNOB CV jack (always tied; Nick: "a line to the jack it's tied to all the time"), drawn
// under the knob, ending in a dot over the jack's label
struct M1KnobWire : TransparentWidget {
    float jx = 0.f, jy = 0.f, jr = 0.f, ex = 0.f, ey = 0.f;   // px: the knob's centre / radius, the end over the jack label
    void draw(const DrawArgs& args) override {
        NVGcontext* vg = args.vg;
        float x0 = jx + jr, y0 = jy;   // from the knob's right edge across to the jack
        for (int pass = 0; pass < 2; pass++) {
            nvgBeginPath(vg);
            nvgMoveTo(vg, x0, y0);
            nvgBezierTo(vg, x0 + (ex - x0) * 0.6f, y0 + 2.f, ex, ey - (ey - y0) * 0.6f, ex, ey);
            nvgStrokeColor(vg, pass ? nvgRGBA(255, 170, 60, 220) : nvgRGBA(255, 122, 0, 60));
            nvgStrokeWidth(vg, pass ? 1.1f : 3.5f);
            nvgStroke(vg);
        }
        nvgBeginPath(vg); nvgCircle(vg, ex, ey, 1.6f); nvgFillColor(vg, nvgRGB(255, 170, 60)); nvgFill(vg);
    }
};

// MTX-1 LINK screen (Nick: "that info on an OLED next to the knob where users select preferences"): TEMPO / SWING / LENGTH /
// CHANCE, one row each; click a row to link / unlink it to the JAM KNOB (lit = linked: the JAM KNOB moves it)
struct M1LinkScreen : OpaqueWidget {
    SynTHBloKJam* module = NULL;
    static constexpr float TOP = 0.26f;   // of the height: the LINK title above the rows
    void draw(const DrawArgs& args) override {
        m1ScreenBox(args, box.size.x, box.size.y, 1.6f);   // POLISH LOOK: near-black, no outline
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y, rowH = H * (1.f - TOP) / 4.f;
        int mask = module ? module->linkMask : 5;
        nvgFontFaceId(vg, font->handle);
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFontSize(vg, 5.5f); nvgTextLetterSpacing(vg, 0.6f);
        nvgFillColor(vg, m1Dim());
        nvgText(vg, W * 0.5f, H * TOP * 0.55f, "LINK", NULL);
        static const char* N[4] = {"TEMPO", "SWING", "LENGTH", "CHANCE"};
        for (int i = 0; i < 4; i++) {
            bool on = mask >> i & 1;
            float y = H * TOP + rowH * (i + 0.5f);
            nvgBeginPath(vg); nvgCircle(vg, 4.f, y, 1.4f);
            if (on) { nvgFillColor(vg, m1Acc()); nvgFill(vg); }   // POLISH LOOK: linked = orange dot, else a grey ring
            else { nvgStrokeColor(vg, m1Grey(0x9a, 153)); nvgStrokeWidth(vg, 0.6f); nvgStroke(vg); }
            nvgFontSize(vg, 5.8f); nvgTextLetterSpacing(vg, 0.3f);
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFillColor(vg, on ? m1Txt() : m1Grey(0x9a, 191));
            nvgText(vg, 7.5f, y, N[i], NULL);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (module && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
            float H = box.size.y, rowH = H * (1.f - TOP) / 4.f;
            int i = (int) ((e.pos.y - H * TOP) / rowH);
            if (e.pos.y >= H * TOP && i >= 0 && i < 4) module->linkMask ^= 1 << i;
            e.consume(this);
            return;
        }
        OpaqueWidget::onButton(e);
    }
};

// MTX-1's one screen (Nick: "merge into one"): MIDI IN / OUT over the tempo, one box, one frame, a thin rule between
struct M1Screen : TransparentWidget {
    float split = 0.f;   // px from the top: the rule between MIDI and the tempo
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        m1ScreenBox(args, W, H, 2.f);   // POLISH LOOK: near-black, no frame; the rule stays (grey)
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, 5.f, split); nvgLineTo(args.vg, W - 5.f, split);
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStrokeColor(args.vg, m1Grey(0xb4, 70));
        nvgStroke(args.vg);
    }
};

// MTX-1 (Nov 16 2026, Nick: "should we have this on the MTX-1? ok add it"): MTX-8's length control, copied from
// Matrix8_ui.hpp (that header's JAM CC names clash with this file's)
// Arrow buttons step the length; the display shows the looped steps and the playhead.
template <class M>
struct M1LoopArrow : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    M* mod = NULL;
    int dir = 1;                  // +1 = UP (longer), -1 = DOWN (shorter)
    int maxLen = 8;               // MTX QUAD: 16
    float flash = 0.f;
    void draw(const DrawArgs& args) override {
        float W = box.size.x, H = box.size.y;
        bool on = flash > 0.f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.4f);
        nvgFillColor(args.vg, on ? m1Acc() : m1Off());   // POLISH LOOK: filled, no frame
        nvgFill(args.vg);
        float cx = W * 0.5f, cy = H * 0.5f, s = std::min(W, H) * 0.22f;
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, cx, cy - dir * s);
        nvgLineTo(args.vg, cx + s * 1.2f, cy + dir * s);
        nvgLineTo(args.vg, cx - s * 1.2f, cy + dir * s);
        nvgClosePath(args.vg);
        nvgFillColor(args.vg, on ? m1Ink() : m1Txt());
        nvgFill(args.vg);
        flash = std::max(0.f, flash - 0.1f);
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            mmPress();   // process() steps the length (MIDI-MAP can learn it)
            flash = 1.f;
            e.consume(this);
        }
    }
    void mmPress() { if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); } }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

template <class M>
struct M1LoopDisplay : OpaqueWidget {
    M* module = NULL;
    int maxLen = 8;               // MTX QUAD: 16 (the 8 cells show the half the playhead is in)
    int len() { return module ? clamp((int)module->params[M::LEN_PARAM].getValue(), 1, maxLen) : 6; }
    int half() { return (maxLen > 8 && module && module->step >= 8) ? 8 : 0; }
    void draw(const DrawArgs& args) override {
        float W = box.size.x, H = box.size.y;
        m1ScreenBox(args, W, H, 2.f);   // POLISH LOOK: near-black, no frame
        int n = len();
        int step = module ? module->step : 2;
        bool run = module ? module->running : true;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        float top = 2.f;
        if (font) {
            char b[4]; snprintf(b, sizeof b, "%d", n);
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 11.f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
            nvgFillColor(args.vg, m1Txt());
            nvgText(args.vg, W * 0.5f, top, b, NULL);
            top += 12.f;
        }
        // steps 1..8 top to bottom: lit = inside the loop, white = playhead
        float ch = (H - top - 2.f) / 8.f;
        int off = half();
        for (int i = 0; i < 8; i++) {
            bool in = i + off < n, head = run && step == i + off;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 3.f, top + i * ch + 0.6f, W - 6.f, ch - 1.2f, 0.8f);
            nvgFillColor(args.vg, head ? nvgRGBA(255, 255, 255, 235) : in ? m1Acc(220) : m1Off());
            nvgFill(args.vg);
        }
    }
    // click a step cell to loop up to it
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            float top = 14.f, ch = (box.size.y - top - 2.f) / 8.f;
            if (module && e.pos.y >= top) {
                int i = clamp((int)((e.pos.y - top) / ch), 0, 7);
                // past 8: a click on the first cell of the other half reaches 9-16 (the cells show one half)
                module->paramQuantities[M::LEN_PARAM]->setValue((float)(i + 1 + half()));
            }
            e.consume(this);
        }
    }
};


// Clock display in the MIDI + style: tempo from the CLOCK jack (16th-note clock), or the internal tempo while CLOCK is
// unpatched (MTX-1: scroll, or click left = +1 / right = -1, to change it), step and run state.
struct JClockDisplay : OpaqueWidget {
    SynTHBloKJam* module = NULL;
    void nudge(float d) {
        if (!module || module->inputs[SynTHBloKJam::CLOCK_INPUT].isConnected()) return;
        ParamQuantity* q = module->paramQuantities[SynTHBloKJam::BPM_PARAM];
        q->setValue(clamp(q->getValue() + d, 40.f, 240.f));
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && (e.button == GLFW_MOUSE_BUTTON_LEFT || e.button == GLFW_MOUSE_BUTTON_RIGHT) && module
            && !module->inputs[SynTHBloKJam::CLOCK_INPUT].isConnected()) {
            nudge(e.button == GLFW_MOUSE_BUTTON_LEFT ? 1.f : -1.f);
            e.consume(this);
            return;
        }
        OpaqueWidget::onButton(e);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (module && !module->inputs[SynTHBloKJam::CLOCK_INPUT].isConnected()) { nudge(e.scrollDelta.y > 0.f ? 1.f : -1.f); e.consume(this); return; }
        OpaqueWidget::onHoverScroll(e);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        // (MTX-1: the box is M1Screen's, shared with MIDI IN / OUT)
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            NVGcolor amb = m1Txt(), dim = m1Dim();   // POLISH LOOK: light grey values, mid-grey names
            float bigFont = std::max(11.f, H * 0.3f), smallFont = std::max(8.f, H * 0.2f);
            char bpm[24] = "--- BPM", info[32] = "NO CLOCK";
            bool run = module ? module->running : true;
            if (!module) snprintf(bpm, sizeof bpm, "120.0 BPM");
            else if (!module->inputs[SynTHBloKJam::CLOCK_INPUT].isConnected()) {   // the internal tempo (MTX-1)
                snprintf(bpm, sizeof bpm, "%.0f BPM", module->params[SynTHBloKJam::BPM_PARAM].getValue());
                int len = clamp((int)module->params[SynTHBloKJam::LEN_PARAM].getValue(), 1, 8);
                snprintf(info, sizeof info, "INT  STEP %d/%d", module->step + 1, len);
            }
            else if (module->inputs[SynTHBloKJam::CLOCK_INPUT].isConnected()) {
                if (module->clockPeriod > 0.f && module->sinceClock < 2.f)
                    snprintf(bpm, sizeof bpm, "%.1f BPM", 60.f / (module->clockPeriod * 4.f));
                int len = clamp((int)module->params[SynTHBloKJam::LEN_PARAM].getValue(), 1, 8);
                snprintf(info, sizeof info, "STEP %d/%d", module->step + 1, len);
            }
            nvgFontFaceId(args.vg, font->handle);
            nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(args.vg, bigFont);
            nvgFillColor(args.vg, amb);
            nvgText(args.vg, 5.f, H * 0.27f, bpm, NULL);
            nvgFontSize(args.vg, smallFont);
            nvgFillColor(args.vg, dim);
            nvgText(args.vg, 5.f, H * 0.57f, info, NULL);
            nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, run ? m1Acc() : dim);   // (was green)
            nvgText(args.vg, W - 5.f, H * 0.57f, run ? "RUN" : "STOP", NULL);
            // what the sliders are (Nick: "how do users know that?"): CV out of the jacks above them, the bank, the range
            int bk = module ? module->bank() : 0;
            bool bip = module && module->params[SynTHBloKJam::RANGE_PARAM].getValue() > 0.5f;
            char st[64]; snprintf(st, sizeof st, "STRIPS -> JACKS  |  BANK %c  |  %s", 'A' + bk, bip ? "+/-5 V" : "0-10 V");
            nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(args.vg, 6.5f);
            nvgTextLetterSpacing(args.vg, 0.3f);
            nvgFillColor(args.vg, dim);
            nvgText(args.vg, 5.f, H * 0.86f, st, NULL);
        }
    }
};

// Amber value arc around the knob (MIDI + colours), so its position reads like the JAM's meter.
struct JKnobRing : TransparentWidget {
    SynTHBloKJam* module = NULL;
    JKnobRing() { box.size = mm2px(Vec(19.f, 19.f)); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float v = module ? module->params[SynTHBloKJam::KNOB_PARAM].getValue() : 0.6f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - 2.f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, m1Grey(0xb4, 40));   // POLISH LOOK: grey track, orange value
        nvgStrokeWidth(args.vg, 2.f);
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, m1Acc(235));
            nvgStrokeWidth(args.vg, 2.f);
            nvgStroke(args.vg);
        }
    }
};

// The header title, one line (Nick, Dec 16 2026 21:17; the same as PolishTheme.hpp's PTTitle on DUO / FORGE / MTX QUAD):
// the name in white bold (SVG size 13.2 = NanoVG 15.37, spacing 2.6, baseline 15.6 px), then a small grey spaced
// description on the same baseline (SVG 6.0 = NanoVG 6.98, spacing 1.3, #9a9a9a, baseline 15.2 px, 35 px after the name end
// as NanoVG returns it). Replaces Mtx1Title ("SynTHBloK" over orange "MTX-1"); the old baked-in "SynTHBloK-K / JAM" shapes
// are gone from the panel SVG, so no cover is painted. The light face keeps its header rules.
struct M1Title : TransparentWidget {
    void draw(const DrawArgs& args) override {   // HEADER TITLE (Dec 17 2026): the one shared rule (NztTitleFont.hpp)
        nztHeaderTitle(args.vg, this, "MTX-1", "JAM SEQUENCER");
    }
};

// The MIDI on / off key (oled::Cell: same clicks), filled: lit orange with dark ink (was green), unlit grey, no outline.
struct M1Cell : oled::Cell {
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        bool on = lit();
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, on ? m1Acc() : m1Off());
        nvgFill(args.vg);
        if (module && jack >= 0 && module->inputs[jack].isConnected()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, W - 2.4f, 2.4f, 1.1f);
            nvgFillColor(args.vg, on ? m1Ink() : m1Txt());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? m1Ink() : m1Txt());
        nvgText(args.vg, W * 0.5f, H * 0.5f, label, NULL);
    }
};

struct SynTHBloKJamWidget : ModuleWidget {
    // FIRE (Dec 17 2026, Nick: "apply to all MTX / 8x8 grid modules"): everything this module draws in code (pads,
    // buttons, readouts, sliders, knob rings, header line) is fire; its panel art still follows the colour theme
    void draw(const DrawArgs& args) override { NztFireMode fireMode; ModuleWidget::draw(args); }
    void drawLayer(const DrawArgs& args, int layer) override { NztFireMode fireMode; ModuleWidget::drawLayer(args, layer); }
    Widget* firstRowKnob = NULL;   // (MTX-1: the LINK art goes under the knob row)
    void onButton(const ButtonEvent& e) override {   // clicking the module hands it the JAM
        SynTHBloKJam* m = getModule<SynTHBloKJam>();
        if (m && e.action == GLFW_PRESS && m->jam.wasEnabled) jamown::claim(m->id);
        ModuleWidget::onButton(e);
    }
    SynTHBloKJamWidget(SynTHBloKJam* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKJam.svg")));
        {   // POLISH LOOK: the one-line header title (was Mtx1Title over the SVG's old JAM title)
            M1Title* t = createWidget<M1Title>(mm2px(Vec(11.5f, 0.f)));
            t->box.size = mm2px(Vec(115.f, 7.f));
            addChild(t);
        }
        using namespace rack::componentlibrary;
        const float PW = 127.0f;
        (void)PW;
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKJam.svg");   // LIGHT PANEL (Dec 5 2026)

        auto label = [&](float cx, float cy, const char* text) {
            JLabel* l = createWidget<JLabel>(mm2px(Vec(cx - 12.f, cy - 2.f)));
            l->box.size = mm2px(Vec(24.f, 4.f)); l->text = text;
            addChild(l);
        };

        // ---------------- left: laid out like the JAM ----------------
        // page buttons 1..8, pad grid (with its trigger outputs), strip outputs, bank buttons A..H, touch strips.
        // Every column lines up with a pad column.
        auto colX = [](int c) { return 4.9f + 7.4f * c; };
        for (int p = 0; p < 8; p++) {
            JPatBtn* pb = createWidget<JPatBtn>(mm2px(Vec(colX(p), 10.5f)));
            pb->mod = module;
                pb->module = module; pb->paramId = SynTHBloKJam::MM_PAT_PARAM + p; pb->initParamQuantity(); pb->p = p;
            addParam(pb);
        }
        for (int r = 0; r < 8; r++)
            for (int c = 0; c < 8; c++) {
                JSPad* p = createWidget<JSPad>(mm2px(Vec(colX(c), 19.5f + 7.4f * r)));
                p->mod = module;
                p->module = module; p->paramId = SynTHBloKJam::MM_PAD_PARAM + r * 8 + c; p->initParamQuantity(); p->r = r; p->c = c;
                addParam(p);
            }
        label(69.6f, 13.8f, "OUT");
        // LOOP column beside the strips, as MTX-8's (Nick: "add it"): UP / DOWN step the length, the bar shows the loop + playhead
        label(69.6f, 81.6f, "LOOP");
        {
            M1LoopArrow<SynTHBloKJam>* up = createWidget<M1LoopArrow<SynTHBloKJam>>(mm2px(Vec(66.1f, 85.5f)));
            up->box.size = mm2px(Vec(7.f, 6.6f)); up->mod = module;
            up->module = module; up->paramId = SynTHBloKJam::MM_LEN_PARAM + 0; up->initParamQuantity(); up->dir = 1;
            addParam(up);
            M1LoopDisplay<SynTHBloKJam>* ld = createWidget<M1LoopDisplay<SynTHBloKJam>>(mm2px(Vec(66.1f, 93.5f)));
            ld->box.size = mm2px(Vec(7.f, 20.8f)); ld->module = module;
            addChild(ld);
            M1LoopArrow<SynTHBloKJam>* dn = createWidget<M1LoopArrow<SynTHBloKJam>>(mm2px(Vec(66.1f, 115.1f)));
            dn->box.size = mm2px(Vec(7.f, 6.f)); dn->mod = module;
            dn->module = module; dn->paramId = SynTHBloKJam::MM_LEN_PARAM + 1; dn->initParamQuantity(); dn->dir = -1;
            addParam(dn);
        }
        for (int r = 0; r < 8; r++)
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(69.6f, 22.8f + 7.4f * r)), module, SynTHBloKJam::TRIG_OUTPUT + r));
        for (int i = 0; i < 8; i++) {
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(colX(i) + 3.3f, 81.6f)), module, SynTHBloKJam::STRIP_OUTPUT + i));
            JBankSq* q = createWidget<JBankSq>(mm2px(Vec(colX(i), 85.5f)));
            q->box.size = mm2px(Vec(6.6f, 6.6f));
            q->mod = module;
                q->module = module; q->paramId = SynTHBloKJam::MM_BANK_PARAM + i; q->initParamQuantity(); q->b = i;
            addParam(q);
            JStrip* s = createWidget<JStrip>(mm2px(Vec(colX(i) + 0.9f, 93.5f)));
            s->box.size = mm2px(Vec(4.8f, 27.6f));   // polish: ends 121.1 (VCV screws below)
            s->mod = module;
                s->module = module; s->paramId = SynTHBloKJam::MM_STRIP_PARAM + i; s->initParamQuantity(); s->idx = i;
            addParam(s);
        }

        // ---------------- right: everything else ----------------
        const float RX = 78.f, RW = 45.6f, RC = RX + RW * 0.5f;
        M1Screen* scr = createWidget<M1Screen>(mm2px(Vec(RX, 10.5f)));   // MIDI + tempo in one screen
        scr->box.size = mm2px(Vec(RW, 32.f)); scr->split = mm2px(19.f);
        addChild(scr);
        JMidiDisplay* md = createWidget<JMidiDisplay>(mm2px(Vec(RX, 10.5f)));   // top level with the page buttons
        md->box.size = mm2px(Vec(RW, 18.f)); md->bare = true;
        md->in = module ? &module->midiIn : NULL;
        md->out = module ? &module->midiOut : NULL;
        addChild(md);
        JClockDisplay* cd = createWidget<JClockDisplay>(mm2px(Vec(RX, 30.5f)));   // tempo display under MIDI
        cd->box.size = mm2px(Vec(RW, 12.f)); cd->module = module;
        addChild(cd);
        {   // MIDI ON / OFF, the green key the COMPOSER and the other JAM modules have (top right of the tempo part)
            M1Cell* mc = createParam<M1Cell>(mm2px(Vec(RX + RW - 11.f, 31.4f)), module, SynTHBloKJam::MIDI_ON_PARAM);   // POLISH LOOK
            mc->box.size = mm2px(Vec(9.f, 4.2f)); mc->module = module; mc->label = "MIDI"; mc->latch = true; mc->green = true;
            addParam(mc);
        }

        // LEARN / CLEAR / RUN / RESET / range.
        struct BtnDef { const char* label; int param; bool latch, green; int jack; };
        const BtnDef defs[5] = {
            {"LEARN", SynTHBloKJam::LEARN_PARAM, true, false, -1},
            {"CLEAR", SynTHBloKJam::CLEAR_PARAM, false, false, -1},
            {"RUN", SynTHBloKJam::RUN_PARAM, true, true, SynTHBloKJam::RUN_INPUT},
            {"RESET", SynTHBloKJam::RESET_PARAM, false, false, SynTHBloKJam::RESET_INPUT},
            {"\xC2\xB1" "5V", SynTHBloKJam::RANGE_PARAM, true, false, -1}};
        for (int i = 0; i < 5; i++) {
            JAmberBtn* b = createParam<JAmberBtn>(mm2px(Vec(RX + 9.3f * i, 115.1f)), module, defs[i].param);   // (polish: 117.5 -> 115.1)   // bottom, level with the strips' end
            b->box.size = mm2px(Vec(8.4f, 6.f));
            b->fontSize = 6.5f;
            b->jam = module; b->label = defs[i].label; b->latch = defs[i].latch;
            b->green = defs[i].green; b->jack = defs[i].jack;
            addParam(b);
        }

        // RAND where MTX-8 / FORGE / DUO have it: after pattern 8, over the OUT column (Nick: "put random in same place as others")
        addParam(createParam<M1RandBtn>(mm2px(Vec(69.6f - 3.3f, 10.5f)), module, SynTHBloKJam::RAND_PARAM));
        // TEMPO / SWING / LENGTH / CHANCE + DIRECTION (Nick: "tempo yes, and give some control most sequencers have")
        {
            const int KP[4] = {SynTHBloKJam::BPM_PARAM, SynTHBloKJam::SWING_PARAM, SynTHBloKJam::LEN_PARAM, SynTHBloKJam::CHANCE_PARAM};
            const char* KN[4] = {"TEMPO", "SWING", "LENGTH", "CHANCE"};
            for (int i = 0; i < 4; i++) {
                float x = RX + RW * (i + 0.5f) / 4.f;
                ParamWidget* kw = createParamCentered<NztGK_S>(mm2px(Vec(x, 50.f)), module, KP[i]);
                if (i == 0) firstRowKnob = kw;
                addParam(kw);
                label(x, 56.f, KN[i]);
            }
            // DIR: the label on the faceplate, the small direction screen, the DIR CV jack
            M1DirScreen* d = createParam<M1DirScreen>(mm2px(Vec(RC - 7.5f, 61.4f)), module, SynTHBloKJam::DIR_PARAM);
            d->box.size = mm2px(Vec(15.f, 5.2f));
            d->jam = module;
            addParam(d);
            const float JC = RX + RW * 3.5f / 4.f;   // the right-hand jack column (DIR, KNOB CV, CLK OUT line up; Nick: "line jacks up")
            addInput(createInputCentered<SmallJack>(mm2px(Vec(JC, 64.f)), module, SynTHBloKJam::DIR_INPUT));
            label(JC, 68.6f, "DIR");
            // ACCENT (Nick: "organize onto the same panel"): its knob left of the DIR screen, its ACC out in the jack column
            addParam(createParamCentered<NztGK_S>(mm2px(Vec(RX + RW * 0.5f / 4.f, 63.6f)), module, SynTHBloKJam::ACCENT_PARAM));
            label(RX + RW * 0.5f / 4.f, 68.6f, "ACCENT");
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JC, 95.f)), module, SynTHBloKJam::ACC_OUTPUT));
            label(JC, 99.6f, "ACC");   // the faceplate label, under its jack (clear of the LINK wires)
        }

        // Knob synced with the JAM's knob (its CV output is in the jack row). (Nov 16 2026, Nick: "space out the knobs for some
        // balance and label knob correctly": centred in the space between DIR and the jack row, named JAM KNOB / KNOB CV)
        const float KY = 81.f;
        JKnobRing* ring = createWidgetCentered<JKnobRing>(mm2px(Vec(RC, KY)));
        ring->module = module;
        addChild(ring);
        addParam(createParamCentered<NztGK_L>(mm2px(Vec(RC, KY)), module, SynTHBloKJam::KNOB_PARAM));
        label(RC, KY + 12.5f, "JAM KNOB");
        // LINK screen left of the JAM KNOB, and the knob's line to its KNOB CV jack (under the knob)
        {
            M1LinkScreen* ls = createWidget<M1LinkScreen>(mm2px(Vec(RX + 0.6f, KY - 9.f)));
            ls->box.size = mm2px(Vec(11.f, 18.f)); ls->module = module;
            addChild(ls);
            const float JC = RX + RW * 3.5f / 4.f;   // KNOB CV right of the knob (Nick: "move knob cv next to knob"), in the jack column
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JC, KY)), module, SynTHBloKJam::KNOB_OUTPUT));
            label(JC, KY + 5.3f, "KNOB CV");
            M1KnobWire* kw = new M1KnobWire;
            kw->box.pos = mm2px(Vec(RX, KY - 12.f)); kw->box.size = mm2px(Vec(RW, 24.f));
            kw->jx = mm2px(RC - RX); kw->jy = mm2px(12.f); kw->jr = mm2px(9.5f);
            kw->ex = mm2px(JC - RX - 3.4f); kw->ey = mm2px(12.f);
            if (firstRowKnob) addChildBelow(kw, firstRowKnob); else addChild(kw);
        }

        // All right-panel jacks in one row just above the buttons, labels on top.
        const char* JNAME[4] = {"RUN", "RESET", "CLOCK", "CLK OUT"};   // (CLK OUT by CLOCK in; KNOB CV is by its knob now)
        for (int i = 0; i < 4; i++) {
            float x = RX + RW * (i + 0.5f) / 4.f;
            label(x, 105.5f, JNAME[i]);
            if (i < 3) {
                const int JIN[3] = {SynTHBloKJam::RUN_INPUT, SynTHBloKJam::RESET_INPUT, SynTHBloKJam::CLOCK_INPUT};
                addInput(createInputCentered<SmallJack>(mm2px(Vec(x, 110.5f)), module, JIN[i]));
            } else {
                addOutput(createOutputCentered<SmallJack>(mm2px(Vec(x, 110.5f)), module, SynTHBloKJam::CLOCK_OUTPUT));
            }
        }
        oled::redirectRun(this, SynTHBloKJam::RUN_PARAM, SynTHBloKJam::MM_RUN_PARAM);   // RUN: a press starts / stops (MIDI-MAP too) (Dec 3 2026)
    }

    // Settings that used to be panel knobs live in the right-click menu.
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        SynTHBloKJam* m = getModule<SynTHBloKJam>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        // MTX-1 (Nov 16 2026): the internal tempo and RANDOM (one Ctrl+Z step)
        menu->addChild(createMenuLabel("Tempo (when CLOCK is unpatched)"));
        { ui::Slider* sl = new ui::Slider; sl->quantity = m->paramQuantities[SynTHBloKJam::BPM_PARAM]; sl->box.size.x = 200.f; menu->addChild(sl); }
        menu->addChild(createMenuItem("RANDOM: a new pattern on this pattern slot", "", [m]() {
            history::ModuleChange* h = new history::ModuleChange;
            h->name = "MTX-1 random pattern";
            h->moduleId = m->id;
            h->oldModuleJ = m->toJson();
            m->randomPattern(m->curPat());
            h->newModuleJ = m->toJson();
            APP->history->push(h);
        }));
        menu->addChild(new MenuSeparator);
        m->ctl.appendMenu(menu);   // Controller: Auto / Maschine JAM / APC mini mk2 / Launchpad ...
        auto indexItem = [&](const std::string& text, int paramId, std::vector<std::string> labels) {
            menu->addChild(createIndexSubmenuItem(text, labels,
                [=]() { return (size_t)(m->params[paramId].getValue() - 1.f); },
                [=](size_t i) { m->params[paramId].setValue((float)i + 1.f); }));
        };
        indexItem("Pattern length", SynTHBloKJam::LEN_PARAM, {"1 step", "2 steps", "3 steps", "4 steps", "5 steps", "6 steps", "7 steps", "8 steps"});
        indexItem("JAM matrix page", SynTHBloKJam::PAGE_PARAM, {"1", "2", "3", "4", "5", "6"});
        indexItem("Strip bank", SynTHBloKJam::BANK_PARAM, {"A", "B", "C", "D", "E", "F", "G", "H"});
        menu->addChild(new MenuSeparator);
        menu->addChild(createBoolPtrMenuItem("JAM lights match panel colours", "", &m->matchColors));
        menu->addChild(createMenuLabel("Custom JAM LED colours (when not matching)"));
        for (int id : {SynTHBloKJam::OFFC_PARAM, SynTHBloKJam::ONC_PARAM, SynTHBloKJam::HEADC_PARAM,
                       SynTHBloKJam::HITC_PARAM, SynTHBloKJam::BONC_PARAM, SynTHBloKJam::BOFFC_PARAM}) {
            ui::Slider* s = new ui::Slider;
            s->quantity = m->paramQuantities[id];
            s->box.size.x = 220.f;
            menu->addChild(s);
        }
    }
};

} // namespace

Model* modelSynTHBloKJam = createModel<WithLight<SynTHBloKJam>, SynTHBloKJamWidget>("Jam");
