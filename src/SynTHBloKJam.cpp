#include "plugin.hpp"
#include <cmath>
#include <cstdio>
#include <string>

#include "JamOwner.hpp"
#include "TempoLink.hpp"
#include "OledUi.hpp"
#include "KnobTicks.hpp"
#include "Matrix8_ui.hpp"
#include "JackLed.hpp"
#include "BoldFont.hpp"
#include "GridPort.hpp"
#include "SongPlay.hpp"
#include "SongLink.hpp"
#include "NztSoftKey.hpp"
#define NZT_SOFT_KEYS
#include <thread>
#include <chrono>
namespace {

struct SynTHBloKJam : Module, songlink::Member {
    enum ParamIds { LEN_PARAM, PAT_PARAM, PAGE_PARAM, OFFC_PARAM, ONC_PARAM, HEADC_PARAM, HITC_PARAM, CLEAR_PARAM, LEARN_PARAM,
                    BANK_PARAM, RANGE_PARAM, BONC_PARAM, BOFFC_PARAM, RUN_PARAM, RESET_PARAM, KNOB_PARAM, BPM_PARAM,
                    SWING_PARAM, DIR_PARAM, CHANCE_PARAM, RAND_PARAM, LINK_PARAM, MIDI_ON_PARAM, ACCENT_PARAM,

                    MM_PAT_PARAM, MM_BANK_PARAM = MM_PAT_PARAM + 8, MM_STRIP_PARAM = MM_BANK_PARAM + 8, MM_PAD_PARAM = MM_STRIP_PARAM + 8,
                    MM_LEN_PARAM = MM_PAD_PARAM + 64,
                    MM_RUN_PARAM = MM_LEN_PARAM + 2,
                    NUM_PARAMS = MM_RUN_PARAM + 1 };
    enum InputIds { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, DIR_INPUT, NUM_INPUTS };
    enum OutputIds { TRIG_OUTPUT, STRIP_OUTPUT = TRIG_OUTPUT + 8, KNOB_OUTPUT = STRIP_OUTPUT + 8, ACC_OUTPUT, CLOCK_OUTPUT, NUM_OUTPUTS };
    enum LightIds { NUM_LIGHTS };

    midi::InputQueue midiIn;
    midi::Output midiOut;
    gridctl::Port ctl;
    bool slowSend = false;
    jamown::Link jam;

    bool pat[8][8][8];
    bool acc[8][8] = {};
    float accHold = 0.f, accLevel = 0.f;
    dsp::PulseGenerator clkOut;
    tempolink::Link tlink;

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
            if (linkShadow[i] < 0.f || std::fabs(std::round(linkShadow[i]) - v) > 0.5f) linkShadow[i] = v;
            linkShadow[i] = clamp(linkShadow[i] + d * (q->getMaxValue() - q->getMinValue()), q->getMinValue(), q->getMaxValue());
            params[linkParam(i)].setValue(q->snapEnabled ? std::round(linkShadow[i]) : linkShadow[i]);
        }
    }
    dsp::SchmittTrigger randTrig;
    int pingDir = 1, swingStep = 0;
    int dirNow = 0;
    float swingWait = 0.f;

    void fireStep(int st) {
        if (acc[curPat()][st]) { accHold = 0.5f * clockPeriod; accLevel = params[ACCENT_PARAM].getValue() * 10.f; }
        float ch = params[CHANCE_PARAM].getValue();
        for (int r = 0; r < 8; r++)
            if (pat[curPat()][r][st] && trackOn(r) && (ch >= 1.f || (r == 0 && st == 0) || random::uniform() < ch)) pulse[r].trigger(0.01f);
    }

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
        for (int c = 0; c < 8; c++) acc[p][c] = c < len && chance(c % 4 == 0 ? 0.5f : 0.15f);
    }
    float val[8][8];
    float sm[8];
    int step = -1;
    bool pendingReset = false;
    dsp::SchmittTrigger clkTrig, rstTrig, rstBtnTrig, runTrig, clrTrig;
    dsp::PulseGenerator pulse[8];

    bool running = true;
    bool runOnWas = false;
    float resetFlash = 0.f;
    float sinceClock = 1e9f, clockPeriod = 0.f;

    bool mute[8] = {}, solo[8] = {};
    bool muteHeld = false, soloHeld = false, jamReset = false;
    int knobCC = kKnobFirstCC;
    float knobSm = 0.f;

    int lastLed[kNumLed];
    bool matchColors = true;
    int ledScan = 0, lastBank = -1, lastPage = -1;
    int stripPage = 0, lastStripPage = -1;
    float tokens = 4.f, resync = 0.f;

    SynTHBloKJam() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configButton(MM_RUN_PARAM, "Run: press to start / stop"); paramQuantities[MM_RUN_PARAM]->randomizeEnabled = false; paramQuantities[MM_RUN_PARAM]->resetEnabled = false;

        for (int i = 0; i < 8; i++) {
            configButton(MM_PAT_PARAM + i, string::f("Pattern %d", i + 1));
            configButton(MM_BANK_PARAM + i, string::f("Strip bank %c", 'A' + i));
            configParam(MM_STRIP_PARAM + i, 0.f, 1.f, 0.f, string::f("Touch strip %d (selected bank)", i + 1), "%", 0.f, 100.f);
        }
        for (int k = 0; k < 64; k++) configButton(MM_PAD_PARAM + k, string::f("Pad: row %d, step %d", k / 8 + 1, k % 8 + 1));
        configButton(MM_LEN_PARAM + 0, "LOOP longer"); configButton(MM_LEN_PARAM + 1, "LOOP shorter");
        for (int i = MM_PAT_PARAM; i < NUM_PARAMS; i++) { paramQuantities[i]->randomizeEnabled = false; paramQuantities[i]->resetEnabled = false; }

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

        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "Internal tempo (when CLOCK is unpatched)", " BPM");
        paramQuantities[BPM_PARAM]->snapEnabled = true;

        configParam(SWING_PARAM, 0.f, 1.f, 0.f, "Swing (the off-beat 16ths come later)", "%", 0.f, 100.f);
        configSwitch(DIR_PARAM, 0.f, 3.f, 0.f, "Direction", {"Forward", "Reverse", "Ping-pong", "Random"});
        configParam(CHANCE_PARAM, 0.f, 1.f, 1.f, "Chance (how often a set step plays; the first step of track 1 always does)", "%", 0.f, 100.f);
        configButton(RAND_PARAM, "Random: a new pattern on this pattern slot (Ctrl+Z takes it back)");

        configParam(ACCENT_PARAM, 0.f, 1.f, 0.8f, "Accent level (ACC out on accented steps; Ctrl-click a pad to accent its step)", " V", 0.f, 10.f);
        configOutput(ACC_OUTPUT, "Accent (the ACCENT level on accented steps, for half a step)");
        configOutput(CLOCK_OUTPUT, "Clock out (a 16th pulse from MTX-1's clock while it runs: its own tempo, or CLOCK in)");
        configSwitch(MIDI_ON_PARAM, 0.f, 1.f, 1.f, "JAM MIDI (off = ignore the JAM, its lights dark)", {"Off", "On"});
        configSwitch(LINK_PARAM, 0.f, 1.f, 0.f, "(unused: the LINK screen picks the JAM KNOB's links)", {"Off", "On"});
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

    void jamButton(int cc, int b) {
        bool down = b > 0;
        if (cc == CC_SOLO) { soloHeld = down; return; }
        if (cc == CC_MUTE) { muteHeld = down; return; }
        if (!down) return;
        switch (cc) {
            case CC_SONG: randomPattern(curPat()); break;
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
            case CC_PLAY: if (songplay::pressPlay(songOwner.load())) break; params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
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

    void onReset() override { for (float& v : mmLast) v = -1.f;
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

    ~SynTHBloKJam() { tlink.leave(id); songlink::leave(this); if (jam.active) { slowSend = true; clearLeds(); } jamown::release(id); }

    int desiredLed(int idx, bool running) {
        if (idx == kKnobLed) return (int)std::round(params[KNOB_PARAM].getValue() * 127.f);
        if (idx >= 88) {
            switch (kBtnCC[idx - 88]) {
                case CC_PLAY: return songplay::light(running ? 127 : 0, songOwner.load());
                case CC_REC: return params[LEARN_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_TEMPO: return resetFlash > 0.f ? 127 : 0;
                case CC_GRID: return params[RANGE_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_SOLO: return soloHeld || anySolo() ? 127 : 0;
                case CC_MUTE: return muteHeld || anyMute() ? 127 : 0;
                default: return 127;
            }
        }
        if (matchColors && (idx < 72 || idx >= 80)) {
            if (idx < 64) {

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

            int note = btnNoteFor(cc);
            if (note >= 0 && note > padNote(0, 7)) sendNote(note, d);
        }
    }

    dsp::BooleanTrigger mmPatTrig[8], mmBankTrig[8], mmPadTrig[64];
    float mmLast[8] = {-1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f};
    dsp::BooleanTrigger mmLenTrig[2];
    dsp::BooleanTrigger mmRunTrig;
    void mmPanelParams() {
        if (mmRunTrig.process(params[MM_RUN_PARAM].getValue() > 0.5f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        for (int i = 0; i < 2; i++) if (mmLenTrig[i].process(params[MM_LEN_PARAM + i].getValue() > 0.5f)) {
            ParamQuantity* pq = paramQuantities[LEN_PARAM];
            pq->setValue((float)clamp((int)std::round(pq->getValue()) + (i == 0 ? 1 : -1), 1, (int)pq->getMaxValue()));
        }
        for (int i = 0; i < 8; i++) if (mmPatTrig[i].process(params[MM_PAT_PARAM + i].getValue() > 0.5f)) { params[PAT_PARAM].setValue((float)(i + 1)); }
        for (int i = 0; i < 8; i++) if (mmBankTrig[i].process(params[MM_BANK_PARAM + i].getValue() > 0.5f)) { params[BANK_PARAM].setValue((float)(i + 1)); }
        for (int k = 0; k < 64; k++) if (mmPadTrig[k].process(params[MM_PAD_PARAM + k].getValue() > 0.5f)) { int r = k / 8, c = k % 8; togglePad(r, c); }
        for (int i = 0; i < 8; i++) {
            Param& sp = params[MM_STRIP_PARAM + i];
            if (mmLast[i] >= 0.f && sp.getValue() != mmLast[i]) { float v = clamp(sp.getValue(), 0.f, 1.f); val[bank()][i] = v; }
            else { float v = val[bank()][i]; if (sp.getValue() != v) sp.setValue(v); }
            mmLast[i] = sp.getValue();
        }
    }
    void process(const ProcessArgs& args) override {
        mmPanelParams();
        const float songG = songPoll(args.sampleTime);
        int own = jam.update(id, params[MIDI_ON_PARAM].getValue() > 0.5f);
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
                    lastLed[kKnobLed] = b;
                }
                else if (a == kKnobPushCC && b > 0) params[KNOB_PARAM].setValue(0.f);
                else if (a >= 0 && a < 8 && b > 0) params[PAT_PARAM].setValue((float)(a + 1));
                else if (a >= 8 && a < 16 && b > 0) params[BANK_PARAM].setValue((float)(a - 8 + 1));
                else if (a >= 48 && a < 112) {

                    stripPage = (a - 48) / 8;
                    val[bank()][(a - 48) % 8] = b / 127.f;
                }
            }
        }

        if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
            params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        running = params[RUN_PARAM].getValue() > 0.5f;

        if (runOnWas && !running) { step = -1; pendingReset = true; swingWait = 0.f; }
        runOnWas = running;
        bool rst = rstTrig.process(inputs[RESET_INPUT].getVoltage()) | rstBtnTrig.process(params[RESET_PARAM].getValue()) | jamReset;
        jamReset = false;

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
        bool clk = ext ? clkTrig.process(inputs[CLOCK_INPUT].getVoltage()) : lo.clock;
        sinceClock += args.sampleTime;
        if (clk) { if (sinceClock < 4.f) clockPeriod = sinceClock; sinceClock = 0.f; }
        if (!ext) clockPeriod = 15.f / params[BPM_PARAM].getValue();
        if (randTrig.process(params[RAND_PARAM].getValue())) randomPattern(curPat());

        dirNow = inputs[DIR_INPUT].isConnected() ? clamp((int) (inputs[DIR_INPUT].getVoltage() / 2.5f), 0, 3)
                                                 : clamp((int) std::round(params[DIR_PARAM].getValue()), 0, 3);
        if (clk && running) clkOut.trigger(1e-3f);
        if (clk && running) {
            int len = clamp((int)params[LEN_PARAM].getValue(), 1, 8);
            int dir = dirNow;
            bool first = pendingReset || step < 0;
            pendingReset = false;
            if (step >= len) step = len - 1;
            if (dir == 0) step = first ? 0 : (step + 1) % len;
            else if (dir == 1) step = first ? len - 1 : (step - 1 + len) % len;
            else if (dir == 2) {
                if (first) { step = 0; pingDir = 1; }
                else if (len > 1) { if (step + pingDir < 0 || step + pingDir >= len) pingDir = -pingDir; step += pingDir; }
                else step = 0;
            }
            else step = first ? 0 : (int) (random::u32() % (uint32_t) len);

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
    void dataFromJson(json_t* r) override { for (float& v : mmLast) v = -1.f;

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

#include "PolishTheme.hpp"

typedef SynTHBloKJam LM;
enum { L_PAT = LM::MM_PAT_PARAM, L_BANK = LM::MM_BANK_PARAM, L_STRIP = LM::MM_STRIP_PARAM, L_PAD = LM::MM_PAD_PARAM };
static bool mlAccent(LM* m, int c, bool flip) {
    if (!m) return c % 4 == 0;
    bool& a = m->acc[m->curPat()][c];
    if (!flip) return a;
    a = !a;
    return true;
}
static void mlLines(LM* m, std::string& r2, std::string& l3, std::string& r3) {
    static const char* const way[4] = {"FWD", "REV", "PING", "RAND"};
    const bool ext = m && m->inputs[LM::CLOCK_INPUT].isConnected();
    r2 = string::f("%s %s", m && m->inputs[LM::DIR_INPUT].isConnected() ? "CV" : "DIR", way[m ? clamp((int) m->dirNow, 0, 3) : 0]);
    l3 = string::f("BANK %c  %s", 'A' + (m ? m->bank() : 0), m && m->params[LM::RANGE_PARAM].getValue() > 0.5f ? "\xC2\xB1" "5 V" : "0-10 V");
    r3 = !ext ? "INT CLOCK" : m->clockPeriod > 0.f && m->sinceClock < 2.f ? "EXT CLOCK" : "NO CLOCK";
}
static bool mlStep(LM* m, int row, float x, int d) {
    if (row != 2 || x < 0.68f) return false;
    if (!m->inputs[LM::DIR_INPUT].isConnected()) m->params[LM::DIR_PARAM].setValue((float) (((int) std::round(m->params[LM::DIR_PARAM].getValue()) + d + 4) % 4));
    return true;
}
#include "MtxLook.hpp"

struct M1Link : OpaqueWidget {
    LM* module = NULL;
    static constexpr float TOP = 0.24f;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NztAccentOff none;
        const float W = box.size.x, H = box.size.y, rh = H * (1.f - TOP) / 4.f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillColorRaw(args.vg, nvgRGB(0x08, 0x08, 0x08));
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFillColor(args.vg, nvgRGB(0xe6, 0xe6, 0xe6));
        nvgFontSize(args.vg, 5.8f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgText(args.vg, W * 0.5f, H * TOP * 0.58f, "LINK", NULL);
        static const char* const name[4] = {"TEMPO", "SWING", "LENGTH", "CHANCE"};
        const int mask = module ? module->linkMask : 5;
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        for (int i = 0; i < 4; i++) {
            const float y = H * TOP + rh * (i + 0.4f);
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, 4.6f, y, 1.5f);
            if (mask >> i & 1) { nvgFillColorRaw(args.vg, nvgRGB(0xff, 0x7a, 0x00)); nvgFill(args.vg); }
            else { nvgStrokeColorRaw(args.vg, nvgRGB(0xb0, 0xb0, 0xb0)); nvgStrokeWidth(args.vg, 0.6f); nvgStroke(args.vg); }
            nvgFillColor(args.vg, nvgRGB(0xe6, 0xe6, 0xe6));
            nvgText(args.vg, 8.6f, y, name[i], NULL);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) { OpaqueWidget::onButton(e); return; }
        const float t = box.size.y * TOP - 2.f;
        if (module && e.pos.y >= t) module->linkMask ^= 1 << clamp((int) ((e.pos.y - t) / (box.size.y * (1.f - TOP) / 4.f)), 0, 3);
        e.consume(this);
    }
};

struct SynTHBloKJamWidget : MlWidget {
    SynTHBloKJamWidget(LM* m) {
        face(m, "res/NztMtx1Look.svg", "MTX-1", "JAM SEQUENCER");
        left(m);
        cap(3, 0, LM::MIDI_ON_PARAM, "MIDI", nztBankCol(2), true, true);
        cap(0, 1, LM::DIR_PARAM, "DIR", kFsGrey, false)->count = 4;
        cap(1, 1, LM::LEARN_PARAM, "LEARN", kFsGrey, true);
        cap(2, 1, LM::RANGE_PARAM, "\xC2\xB1" "5V", kFsGrey, true);
        title(747.f, 160.4f, "TIMING");
        knob(777.f, 194.f, LM::BPM_PARAM, "TEMPO", 224.5f, true, 0.5f);
        knob(823.f, 194.f, LM::SWING_PARAM, "SWING", 216.5f, false, 0.1f, 0.1f);
        knob(855.5f, 194.f, LM::LEN_PARAM, "LENGTH", 216.5f, false, 0.9f, 0.1f);
        knob(888.f, 194.f, LM::CHANCE_PARAM, "CHANCE", 216.5f, false, 0.9f, 0.1f);
        title(747.f, 251.f, "JAM KNOB");
        M1Link* ls = createWidget<M1Link>(mp(748.f + S, 269.f));
        ls->box.size = mp(39.f, 51.f); ls->module = m;
        fsAddScreen(this, ls);
        dlTurn(this, m, mp(824.5f + S, 297.5f), LM::KNOB_PARAM, true, 1.f, 0.8f);
        knob(879.f, 297.5f, LM::ACCENT_PARAM, "ACCENT", 319.5f, false, 0.25f);
        in(764.f, 371.f, LM::CLOCK_INPUT, "CLK I");
        out(804.3f, 371.f, LM::CLOCK_OUTPUT, "CLK O");
        in(844.6f, 371.f, LM::RESET_INPUT, "RST");
        in(884.9f, 371.f, LM::RUN_INPUT, "RUN");
        out(764.f, 410.f, LM::ACC_OUTPUT, "ACC");
        out(804.3f, 410.f, LM::KNOB_OUTPUT, "KNOB");
        in(844.6f, 410.f, LM::DIR_INPUT, "DIR");
        oled::redirectRun(this, LM::RUN_PARAM, LM::MM_RUN_PARAM);
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);
        SynTHBloKJam* m = getModule<SynTHBloKJam>();
        if (!m) return;
        menu->addChild(new MenuSeparator);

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
        m->ctl.appendMenu(menu);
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

}

Model* modelSynTHBloKJam = createModel<WithLight<SynTHBloKJam>, SynTHBloKJamWidget>("Jam");
