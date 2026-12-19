#pragma once
#include "rack.hpp"
#include "NztGrayKnob.hpp"   // GRAY KNOBS (Dec 7 2026): every round knob is the gray knob
#include <set>
#include <map>
#include <vector>
#include <cstdio>
#include <cstring>

using namespace rack;


// -------------------------------------------------------------

extern Plugin* pluginInstance;

// the panel screw on every SynTHBloK module: a black-oxide socket head cap screw (knurled rim, hex socket)
struct SocketScrew : app::SvgScrew {
    SocketScrew() { setSvg(Svg::load(asset::plugin(pluginInstance, "res/SocketScrewBlack.svg"))); }
};
// (polish pass, Nov 29 2026, Nick: "VCV standard spot") The four screws where VCV's own modules put them
// (Fundamental / helper.py): 1 HP in from each side, on the top and bottom rail. Centres 7.62 mm from the
// sides, 2.54 mm from the top and bottom. Call after setPanel() (needs box.size).
inline void addStdScrews(app::ModuleWidget* mw) {
    const float W = mw->box.size.x;
    mw->addChild(createWidget<SocketScrew>(Vec(RACK_GRID_WIDTH, 0)));
    mw->addChild(createWidget<SocketScrew>(Vec(W - 2 * RACK_GRID_WIDTH, 0)));
    mw->addChild(createWidget<SocketScrew>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    mw->addChild(createWidget<SocketScrew>(Vec(W - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
}
// (Nick, Nov 29 2026) The NoiZee ToYz lettering (res/NztLettering.svg, 2.3 mm tall, ~20 mm wide) on the bottom rail,
// centred, level with the bottom screws' centres. Replaces the small grey "NoiZee ToyZ" footer text. After setPanel().
inline widget::SvgWidget* addNztFooter(app::ModuleWidget* mw) {   // returns the lettering (LIGHT PANEL swaps its svg)
    widget::SvgWidget* w = createWidget<widget::SvgWidget>(Vec(0, 0));
    w->setSvg(APP->window->loadSvg(asset::plugin(pluginInstance, "res/NztLettering.svg")));
    w->box.pos = Vec(std::round((mw->box.size.x - w->box.size.x) * 0.5f), RACK_GRID_HEIGHT - RACK_GRID_WIDTH * 0.5f - w->box.size.y * 0.5f);
    mw->addChild(w);
    // (Nick, Nov 29 2026, "no borders on faceplates") hide Rack's default grey panel edge line on our SVG panels
    if (app::SvgPanel* sp = dynamic_cast<app::SvgPanel*>(mw->getPanel())) {
        if (sp->panelBorder) sp->panelBorder->hide();
        if (sp->fb) sp->fb->setDirty();
    }
    return w;
}
// (Nick, Nov 29 2026, "add behind all the audio outs", colour B) OUTPUT PLATE: VCV's convention of putting outputs on a
// contrasting plate. Lightens whatever is already drawn under it by `lift` per channel (card #141414 + 13 -> #212121, the
// DUAL FILTER shade, Nov 29 2026; white labels and the orange audio-out rings stay as they are), then a thin orange edge. Add it right after setPanel() /
// addNztFooter() and BEFORE the jacks, so the jacks draw on top. Rect in mm (x0, y0) .. (x1, y1).
// The plate fill (Dec 17 2026, Nick picked mock A for the light face, Light_outplate_v1): dark face as before (the card
// lifted by `lift`); light face: a DARK plate made by inverting what is under it (dst' = tint x (1 - dst)), so the light
// card turns near-black and the dark captions already drawn there (panel text, face-drawn captions) turn light. The tint
// takes the warm card to a neutral near-black. Captions drawn after the plate move into a dark-colour island (LightSwap).
inline void nztPlateFill(NVGcontext* vg, math::Vec size, float r, int lift, bool light) {
    nvgSave(vg);
    if (light) nvgGlobalCompositeBlendFuncSeparate(vg, NVG_ONE_MINUS_DST_COLOR, NVG_ZERO, NVG_ZERO, NVG_ONE);
    else nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 0.f, 0.f, size.x, size.y, r);
    nvgFillColor(vg, light ? nvgRGB(0xe0, 0xd9, 0xc7) : nvgRGB(lift, lift, lift));
    nvgFill(vg);
    nvgRestore(vg);
}
struct NztOutPlate : widget::TransparentWidget {
    int lift = 13;   // added per channel: card colour + lift = #212121
    bool light = false;   // LIGHT PANEL (Dec 5 2026): on a light face the plate darkens by the same share instead
    bool darkCard = false;   // (Dec 17 2026) sits on a box that stays dark on the light face too: no inversion there
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        // (Nov 29 2026, Nick) one plate colour on every module, the DUAL FILTER shade #212121. Added on top (not painted)
        // so the panel's captions under it stay visible: #141414 card + 13 = #212121 (DUAL FILTER's #0b0b0b card uses lift 22)
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);   // (Dec 17 2026) light face: the dark plate of mock A
        nvgBeginPath(a.vg);
        const float sw = mm2px(0.3f);
        nvgRoundedRect(a.vg, sw * 0.5f, sw * 0.5f, box.size.x - sw, box.size.y - sw, r);
        nvgStrokeColor(a.vg, nvgRGBA(255, 122, 0, 150));
        nvgStrokeWidth(a.vg, sw);
        nvgStroke(a.vg);
    }
};
inline NztOutPlate* addOutPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1, int lift = 13) {
    NztOutPlate* p = createWidget<NztOutPlate>(mm2px(Vec(x0, y0)));
    p->lift = lift;
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
    return p;
}
// LIGHT PANEL (Dec 5 2026, Nick): an optional light face per module, picked in its right-click menu and saved with the
// patch. Dark stays the default. createModel<WithLight<M>, W> adds the saved flag to module M (its own data is kept,
// the flag rides along in the same JSON object); addLightSwap() after addNztFooter() swaps the panel to res/X-light.svg,
// the footer lettering to NztLettering-light.svg and turns the output plates' light mode on; addLightMenu() adds the item.
// (dev builds) NZT_LIGHT_SHOTS=1 starts every module light, so Rack's screenshot mode (-t) pictures the light faces
inline bool nztLightShots() {
#if defined(SYNTHBLOK_DEV) || defined(NZT_DRM_OFF)   // the paid plugin's dev builds set NZT_DRM_OFF
    static const bool on = std::getenv("NZT_LIGHT_SHOTS") != NULL;
    return on;
#else
    return false;
#endif
}
struct LightFlag { bool lightPanel = nztLightShots(); virtual ~LightFlag() {} };
template <class M> struct WithLight : M, LightFlag {
    json_t* dataToJson() override {
        json_t* r = M::dataToJson();
        if (!r) r = json_object();
        if (json_is_object(r)) json_object_set_new(r, "lightPanel", json_boolean(lightPanel));
        return r;
    }
    void dataFromJson(json_t* r) override {
        M::dataFromJson(r);
        if (json_t* v = json_is_object(r) ? json_object_get(r, "lightPanel") : NULL) lightPanel = json_boolean_value(v);
    }
};
// Code-drawn parts on a light face (Dec 5 2026, Nick: "make sure fonts are visible"). While a light module draws,
// nztLightNow() is set (LightBegin / LightEnd children around its widgets, see addLightSwap) and every nvgFillColor /
// nvgStrokeColor in this plugin passes through nztL(): NEUTRAL greys flip (white / grey labels go dark, black pads and
// header bars go light, the same warm greys as res/*-light.svg); anything with colour (the OLED screens' dark brown and
// amber, orange, green, yellow) is left alone, so the screens stay as they are. nvgFillColorRaw() skips the map.
// HEADER = THE FIRST MOCK-UP (Dec 5 2026, Nick: "switch the LIGHT MODE headers back to the very first mock up that follows the
// VCV guidelines"): a light warm-grey bar #cdc8bf, the title near-black #1c1c1c, the name + rule in #e06a00 (KICK's first light face).
inline NVGcolor nztHdrTitle(NVGcolor dark);
inline NVGcolor nztHdrOrange(NVGcolor dark);
inline bool nztLightOf(const widget::Widget* w) {
    for (; w; w = w->parent)
        if (const app::ModuleWidget* mw = dynamic_cast<const app::ModuleWidget*>(w)) {
            LightFlag* lf = mw->module ? dynamic_cast<LightFlag*>(mw->module) : NULL;
            return lf ? lf->lightPanel : nztLightShots();
        }
    return false;
}
inline bool& nztLightNow() { static bool b = false; return b; }
// (Dec 17 2026, Nick: "make sure nothing has white screens or button layouts for sequencers") a screen / key widget
// declares one first thing in its draw: its code-drawn colours stay the dark-face ones, on a light face too
struct NztKeepDark {
    bool prev;
    NztKeepDark() : prev(nztLightNow()) { nztLightNow() = false; }
    ~NztKeepDark() { nztLightNow() = prev; }
};
inline NVGcolor nztLightColor(NVGcolor c) {
    float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)), l = (mx + mn) * 0.5f, d = mx - mn;
    float s = d <= 1e-6f ? 0.f : (l > 0.5f ? d / (2.f - mx - mn) : d / (mx + mn));
    if (s >= 0.15f) return c;   // coloured: screens, accents, LEDs stay
    {   // the MTX step grids stay dark on a light face (Nick, Dec 5 2026): idle pads #1c1c1c, held pads #101010
        int k = ((int) std::round(c.r * 255.f) << 16) | ((int) std::round(c.g * 255.f) << 8) | (int) std::round(c.b * 255.f);
        if (k == 0x1c1c1c || k == 0x101010) return c;
        if (std::max(c.r, std::max(c.g, c.b)) <= 5.f / 255.f) return c;   // near-black picture wells (DREAM LAB views) stay dark
    }
    struct P { int d, l; };
    static const P kick[] = {{0x111111, 0xdedad3}, {0x080808, 0xcdc8bf}, {0x1d1d1d, 0xf2efea}, {0x151515, 0xe7e3dc}, {0x2c2c2c, 0xbdb7ae},
                             {0x555555, 0xa39d94}, {0xffffff, 0x1c1c1c}, {0xececec, 0x141414}, {0x2a2a2a, 0xcfcac2}};
    int key = ((int) std::round(c.r * 255.f) << 16) | ((int) std::round(c.g * 255.f) << 8) | (int) std::round(c.b * 255.f);
    for (const P& p : kick) if (p.d == key) { NVGcolor o = nvgRGB((p.l >> 16) & 255, (p.l >> 8) & 255, p.l & 255); o.a = c.a; return o; }
    float nl = l < 0.5f ? 0.95f - 0.86f * l : std::max(0.09f, 0.95f - 0.88f * l);
    NVGcolor o = nvgHSL(0.11f, nl > 0.5f ? 0.10f : 0.06f, nl);
    o.a = c.a;
    return o;
}
inline NVGcolor nztHdrTitle(NVGcolor dark) { return nztLightNow() ? nvgRGB(0x1c, 0x1c, 0x1c) : dark; }
inline NVGcolor nztHdrOrange(NVGcolor dark) { return nztLightNow() ? nvgRGB(0xe0, 0x6a, 0x00) : dark; }
inline NVGcolor nztL(NVGcolor c) { return nztLightNow() ? nztLightColor(c) : c; }
// DARK FACE (Dec 12 2026, Nick: "only change the BG of faceplates", VCV-like dark grey #2b2b2b): a code-drawn face
// fills with newDark on a dark panel; a light panel still maps the old dark value, so light faces are unchanged.
// Use with nvgFillColorRaw(vg, nztFace(old, new)).
// FACEPLATE THEMES (Dec 17 2026, Nick picked them from mock-ups; BACKDROP is the one controller): the dark face takes
// the theme colour on every NoiZee ToyZ module, both plugins. BACKDROP writes the choice to a small file in the Rack
// user folder (the free plugin is a separate library, so the file is the link); every module reads it twice a second.
// No BACKDROP in the patch: the file says 0 (Studio Grey). Only the face itself turns: cards, screens, knobs, the orange
// accent, jack rings and OUT plates stay. The light face is never themed.
struct NztFaceTheme { const char* name; unsigned char r, g, b; };
static const NztFaceTheme kNztFace[] = {{"GREY", 0x2b, 0x2b, 0x2b}, {"MIDNIGHT", 0x26, 0x33, 0x4a}, {"GREEN", 0x3e, 0x44, 0x2e},
                                        {"RED", 0x4a, 0x26, 0x26}, {"STEEL", 0x4c, 0x51, 0x58}};   // (Dec 17 2026, Nick renamed them)
static const int kNztFaceN = 5;
inline int& nztFaceIdx() { static int i = 0; return i; }
inline int& nztFaceTick() { static int t = 0; return t; }   // counts the reads, so each face re-checks its colours
inline std::string nztFaceFile() { return asset::user("NoiZeeToyZ-faceplate.txt"); }
inline int nztFaceShots() {   // (dev builds) NZT_FACE_SHOTS=n pictures every module in theme n (Rack's screenshot mode)
#if defined(SYNTHBLOK_DEV) || defined(NZT_DRM_OFF)
    static const int n = std::getenv("NZT_FACE_SHOTS") ? clamp(std::atoi(std::getenv("NZT_FACE_SHOTS")), 0, kNztFaceN - 1) : -1;
    return n;
#else
    return -1;
#endif
}
// PANEL MODE from BACKDROP (Dec 17 2026, Nick: the FACES page): the same file carries "theme seq light". Each time
// BACKDROP's DARK / LIGHT key is pressed, seq goes up and every NoiZee ToyZ module takes that mode once; a module's own
// "Light panel" menu item still flips it alone afterwards, and opening a patch never forces anything.
inline int& nztPanelSeq() { static int s = 0; return s; }
inline int& nztPanelLight() { static int l = 0; return l; }
// COLOUR THEME for every module, both plugins (Dec 17 2026, Nick: "all elements on modules follow the colour themes"):
// BACKDROP's BLOX theme rides in the same file (4th number). Every colour drawn in the accent family (oranges and
// ambers, hue 22..44 deg) turns by the theme as it is drawn (the nvgFillColor / nvgStrokeColor / gradient hooks
// below); the panel SVGs turn in LightSwap. The level greens / yellows / reds and other hues stay.
struct NztBlox { const char* name; float rot, sat; };
static const NztBlox kNztBlox[10] = {{"NoiZee Amber", 0.f, 1.f}, {"Acid Lime", 32.f, 1.f}, {"Neon Magenta", 271.f, 1.f}, {"Cyan Ice", 145.f, 1.f},
    {"Red Line", -41.f, 1.f}, {"Gold Rush", 6.f, 1.f}, {"Toxic Green", 70.f, 1.f}, {"Ultraviolet", 222.f, 1.f}, {"Chrome", 0.f, 0.06f}, {"Copper", -20.f, 1.f}};
inline int& nztBloxIdx() { static int i = 0; return i; }
inline int& nztAccentOffDepth() { static int d = 0; return d; }   // BACKDROP's own pictures draw as they are
struct NztAccentOff { NztAccentOff() { nztAccentOffDepth()++; } ~NztAccentOff() { nztAccentOffDepth()--; } };
inline int& nztFireDepth();
// THEME RAMP (Dec 18 2026, Nick: "use the colours from the BACKDROP menu ... along the lines of C"): with a BACKDROP theme
// picked, the bank / button ramp (yellow .. orange .. red in NoiZee Amber) becomes a ramp of neighbouring hues round the
// theme's colour: red end = theme hue + 45, yellow end = theme hue - 45, orange (the knob rings) = the theme colour itself.
// Brightness and saturation are kept; Chrome (sat 0.06) gives a silver ramp. NoiZee Amber is unchanged. FIRE (the MTX
// modules' pads, keys, waves) follows the theme too (Dec 18 2026, Nick: every module follows the theme).
inline NVGcolor nztThemeRamp(NVGcolor c) {
    int ti = nztBloxIdx();
    if (ti <= 0 || ti >= 10) return c;
    float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)), d = mx - mn;
    if (d < 0.06f) return c;
    float h = mx == c.r ? std::fmod((c.g - c.b) / d + 6.f, 6.f) * 60.f : mx == c.g ? ((c.b - c.r) / d + 2.f) * 60.f : ((c.r - c.g) / d + 4.f) * 60.f;
    if (h >= 340.f) h -= 360.f;
    if (h < -20.f || h > 64.f) return c;                        // only the warm ramp turns
    float t = std::max(0.f, std::min(1.f, h / 55.f));          // 0 red .. 1 yellow
    float th = 30.f + kNztBlox[ti].rot;                         // the theme's own colour (amber 30 deg turned)
    float nh = std::fmod(th + 45.f - 90.f * t + 720.f, 360.f) / 60.f;
    float sv = (d / mx) * std::min(1.f, kNztBlox[ti].sat), v = mx;
    int i = (int) nh % 6; float f = nh - std::floor(nh);
    float p = v * (1.f - sv), q = v * (1.f - sv * f), u = v * (1.f - sv * (1.f - f));
    float r[6] = {v, q, p, p, u, v}, g[6] = {u, v, v, q, p, p}, b[6] = {p, p, u, v, v, q};
    return nvgRGBAf(r[i], g[i], b[i], c.a);
}
// FIRE (Dec 17 2026, Nick): BLOKMASTER's readout colours for the other modules' waves and bars: deep red, orange,
// yellow, pale. They stay fire in every colour theme (drawn with the theme hooks off).
inline NVGcolor nztFire(float k, int a = 255) {
    static const float st[4] = {0.f, 0.45f, 0.8f, 1.f};
    static const unsigned char c[4][3] = {{0x8c, 0x16, 0x08}, {0xff, 0x5a, 0x0a}, {0xff, 0xd9, 0x33}, {0xff, 0xec, 0xa0}};
    k = clamp(k, 0.f, 1.f);
    int i = k < st[1] ? 0 : k < st[2] ? 1 : 2;
    float f = (k - st[i]) / (st[i + 1] - st[i]);
    auto m = [&](int ch) { return (unsigned char) std::round(c[i][ch] + (c[i + 1][ch] - c[i][ch]) * f); };
    return nztThemeRamp(nvgRGBA(m(0), m(1), m(2), (unsigned char) a));
}
// fills the current path with fire running from p0 (fire k0) to p1 (fire k1) along x (vert false) or y (vert true);
// o0..o1 is the span across. Each colour band is its own gradient, so the oranges stay clean.
inline void nztFireAlong(NVGcontext* vg, float p0, float p1, bool vert, float o0, float o1, int a, float k0 = 0.f, float k1 = 1.f) {
    if (std::fabs(p1 - p0) < 0.01f || k1 <= k0) return;
    NztAccentOff off;
    static const float st[4] = {0.f, 0.45f, 0.8f, 1.f};
    for (int i = 0; i < 3; i++) {
        float ka = std::max(st[i], k0), kb = std::min(st[i + 1], k1);
        if (kb <= ka) continue;
        float pa = p0 + (ka - k0) / (k1 - k0) * (p1 - p0), pb = p0 + (kb - k0) / (k1 - k0) * (p1 - p0);
        float lo = std::min(pa, pb) - 0.05f, hi = std::max(pa, pb) + 0.05f;
        nvgSave(vg);
        if (vert) nvgIntersectScissor(vg, std::min(o0, o1), lo, std::fabs(o1 - o0), hi - lo);
        else nvgIntersectScissor(vg, lo, std::min(o0, o1), hi - lo, std::fabs(o1 - o0));
        nvgFillPaint(vg, vert ? nvgLinearGradient(vg, 0.f, pa, 0.f, pb, nztFire(ka, a), nztFire(kb, a))
                              : nvgLinearGradient(vg, pa, 0.f, pb, 0.f, nztFire(ka, a), nztFire(kb, a)));
        nvgFill(vg);
        nvgRestore(vg);
    }
}
// BANK COLOURS (Dec 17 2026, Nick, back from the original fire theme): one colour per pattern 1..8 / bank A..H,
// yellow to deep red, the JAM scene row order and COMPOSER's row colours (Matrix8_ui.hpp kPatOnColor)
inline NVGcolor nztBankCol(int i, int a = 255) {
    static const unsigned char c[8][3] = {{0xff, 0xd7, 0x14}, {0xff, 0xb0, 0x00}, {0xff, 0x8c, 0x00}, {0xff, 0x6a, 0x00},
                                          {0xf0, 0x40, 0x00}, {0xcc, 0x1a, 0x00}, {0xb3, 0x17, 0x00}, {0xc2, 0x1a, 0x00}};
    int k = ((i % 8) + 8) % 8;
    return nztThemeRamp(nvgRGBA(c[k][0], c[k][1], c[k][2], (unsigned char) a));
}
inline NVGcolor nztBankInk(int i) {   // a bank's label colour on its softly lit key (reds lifted so they read)
    static const unsigned char c[8][3] = {{0xff, 0xd7, 0x14}, {0xff, 0xb0, 0x00}, {0xff, 0x8c, 0x00}, {0xff, 0x6a, 0x00},
                                          {0xff, 0x5a, 0x1e}, {0xff, 0x38, 0x14}, {0xff, 0x2d, 0x24}, {0xff, 0x26, 0x4e}};
    int k = ((i % 8) + 8) % 8;
    return nvgLerpRGBA(nztThemeRamp(nvgRGB(c[k][0], c[k][1], c[k][2])), nvgRGB(0xff, 0xff, 0xff), 0.15f);
}
// a soft glow round a lit key or pad (drawn before it, spills a little past its edge)
inline void nztPadGlow(NVGcontext* vg, Vec size, NVGcolor col) {
    NztAccentOff off;
    NVGpaint g = nvgBoxGradient(vg, 0.f, 0.f, size.x, size.y, 2.f, 6.f, nvgTransRGBA(col, 150), nvgTransRGBA(col, 0));
    nvgBeginPath(vg); nvgRect(vg, -6.f, -6.f, size.x + 12.f, size.y + 12.f); nvgFillPaint(vg, g); nvgFill(vg);
}
// a pattern / bank key: softly lit in its colour; selected (pressed) lit bright with a glow
inline void nztBankButton(const widget::Widget::DrawArgs& args, Vec size, int i, bool sel, const char* label, float fontSize) {
    NztAccentOff off;
    NVGcolor col = nztBankCol(i);
    if (sel) nztPadGlow(args.vg, size, col);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.4f);
    nvgFillColor(args.vg, sel ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.18f) : nvgLerpRGBA(nvgRGB(0x2e, 0x2e, 0x30), col, 0.28f));
    nvgFill(args.vg);
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!label || !label[0] || !font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, sel ? ((((i % 8) + 8) % 8) < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : nztBankInk(i));
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
}
// TRANSPORT KEYS (Dec 18 2026, Nick: "play and record need to be green and red, as well as runs and resets; lit a bit and
// more when pressed"): RUN / PLAY green, RESET / RST / REC red; softly lit in their colour, on (or pressed) bright with a glow.
// Every button type calls this first with its label; it draws the key and returns true for those words, false otherwise.
inline int nztTransportKind(const char* l) {
    if (!l) return 0;
    if (!std::strcmp(l, "RUN") || !std::strcmp(l, "PLAY")) return 1;
    if (!std::strcmp(l, "RESET") || !std::strcmp(l, "RST") || !std::strcmp(l, "REC")) return 2;
    return 0;
}
inline bool nztTransportKey(const widget::Widget::DrawArgs& args, Vec size, const char* label, bool on, float fontSize, bool jackOn = false) {
    int kind = nztTransportKind(label);
    if (!kind) return false;
    NztAccentOff off;
    NVGcolor col = kind == 1 ? nvgRGB(0x40, 0xd9, 0x66) : nvgRGB(0xff, 0x33, 0x26);
    if (on) nztPadGlow(args.vg, size, col);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.3f);
    nvgFillColor(args.vg, on ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.15f) : nvgLerpRGBA(nvgRGB(0x2e, 0x2e, 0x30), col, 0.3f));
    nvgFill(args.vg);
    NVGcolor ink = on ? nvgRGB(0x10, 0x10, 0x10) : nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.2f);
    if (jackOn) { nvgBeginPath(args.vg); nvgCircle(args.vg, size.x - 2.4f, 2.4f, 1.1f); nvgFillColor(args.vg, ink); nvgFill(args.vg); }
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return true;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, ink);
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
    return true;
}
// COLOUR KEYS (Dec 18 2026, Nick approved the MTX-ECHO / MTX-DRUM mock-ups): any key in its own colour, softly lit,
// on (or pressed) bright with a glow, as the bank and transport keys.
inline void nztColourKey(const widget::Widget::DrawArgs& args, Vec size, NVGcolor col, bool on, const char* label, float fontSize,
                         bool jackOn = false, float soft = 0.28f) {
    NztAccentOff off;
    if (on) nztPadGlow(args.vg, size, col);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.3f);
    nvgFillColor(args.vg, on ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.15f) : nvgLerpRGBA(nvgRGB(0x2e, 0x2e, 0x30), col, soft));
    nvgFill(args.vg);
    float lum = 0.3f * col.r + 0.59f * col.g + 0.11f * col.b;
    NVGcolor ink = on ? (lum > 0.4f ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.2f);
    if (jackOn) { nvgBeginPath(args.vg); nvgCircle(args.vg, size.x - 2.4f, 2.4f, 1.1f); nvgFillColor(args.vg, ink); nvgFill(args.vg); }
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!label || !label[0] || !font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, ink);
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
}
// t 0..1 along the bank colours, yellow to deep red (MTX-ECHO's length and delay-type keys)
inline NVGcolor nztRampCol(float t) {
    t = std::max(0.f, std::min(1.f, t)) * 6.f;   // banks 1..7 (the 8th is the 7th's red again)
    int k = std::min(5, (int) t);
    return nvgLerpRGBA(nztBankCol(k), nztBankCol(k + 1), t - k);
}
// a wave round yc (half height hh): red at its edges, burning to pale at the centre line
inline void nztFireWave(NVGcontext* vg, float x0, float x1, float yc, float hh, int a) {
    nztFireAlong(vg, yc - hh, yc, true, x0, x1, a, 0.f, 1.f);
    nztFireAlong(vg, yc + hh, yc, true, x0, x1, a, 0.f, 1.f);
}
// hue turn + saturation scale (BLOX themes.js nzShiftRGB), any colour
inline NVGcolor nztRotate(NVGcolor c, float rot, float sat) {
    if (rot == 0.f && sat == 1.f) return c;
    float R = c.r, G = c.g, B = c.b, mx = std::max(R, std::max(G, B)), mn = std::min(R, std::min(G, B)), l = (mx + mn) * 0.5f, d = mx - mn;
    if (d < 0.04f) return c;
    float sv = l > 0.5f ? d / (2.f - mx - mn) : d / (mx + mn), h;
    if (mx == R) h = ((G - B) / d + (G < B ? 6.f : 0.f)) * 60.f; else if (mx == G) h = ((B - R) / d + 2.f) * 60.f; else h = ((R - G) / d + 4.f) * 60.f;
    h = std::fmod(std::fmod(h + rot, 360.f) + 360.f, 360.f); sv = std::min(1.f, sv * sat);
    float q = l < 0.5f ? l * (1.f + sv) : l + sv - l * sv, pp = 2.f * l - q;
    auto f = [&](float k) { k = k - std::floor(k); return k < 1.f / 6.f ? pp + (q - pp) * 6.f * k : k < 0.5f ? q : k < 2.f / 3.f ? pp + (q - pp) * (2.f / 3.f - k) * 6.f : pp; };
    return nvgRGBAf(f(h / 360.f + 1.f / 3.f), f(h / 360.f), f(h / 360.f - 1.f / 3.f), c.a);
}
// the accent family only (hue 22..44 deg, not grey): the theme's colour
inline int& nztFireDepth() { static int d = 0; return d; }   // FIRE MODE: buttons / pads / readouts drawn in fire
struct NztFireMode { NztFireMode() { nztFireDepth()++; } ~NztFireMode() { nztFireDepth()--; } };
inline NVGcolor nztAccent(NVGcolor c, bool allowFire = true) {   // strokes pass allowFire false: knob rings keep the theme orange
    if (nztAccentOffDepth() > 0) return c;
    int ti = nztBloxIdx();
    bool fire = allowFire && nztFireDepth() > 0;
    if (!fire && (ti <= 0 || ti >= 10)) return c;
    if (ti > 0 && ti < 10) {   // THEME RAMP (Dec 18 2026): every warm colour (fire included) takes the theme's ramp
        if (fire) {
            float mx0 = std::max(c.r, std::max(c.g, c.b)), mn0 = std::min(c.r, std::min(c.g, c.b));
            float h0 = mx0 - mn0 < 0.06f || mx0 != c.r ? -1.f : (c.g - c.b) / (mx0 - mn0) * 60.f;
            if (h0 >= 22.f && h0 <= 44.f) { NVGcolor f = nztFire(0.72f, 255); return nvgRGBAf(f.r * mx0, f.g * mx0, f.b * mx0, c.a); }
        }
        return nztThemeRamp(c);
    }
    float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)), d = mx - mn;
    if (d < 0.06f || mx != c.r) return c;
    float h = (c.g - c.b) / d * 60.f;
    if (h < 22.f || h > 44.f) return c;
    if (fire) {   // (Dec 17 2026, Nick) the fire orange, at this colour's own brightness; stays fire in every theme
        NVGcolor f = nztFire(0.72f, 255);
        return nvgRGBAf(f.r * mx, f.g * mx, f.b * mx, c.a);
    }
    return nztRotate(c, kNztBlox[ti].rot, kNztBlox[ti].sat);
}
inline void nztFaceRead(int& i) {
    i = 0;
    if (FILE* f = std::fopen(nztFaceFile().c_str(), "r")) {
        int s = 0, l = 0, b = 0;
        int n = std::fscanf(f, "%d %d %d %d", &i, &s, &l, &b);
        if (n < 1) i = 0;
        if (n >= 3) { nztPanelSeq() = s; nztPanelLight() = l ? 1 : 0; }
        (void) b; nztBloxIdx() = 0;   // COLOUR THEMES pulled for now (Dec 18 2026, Nick: "pull theme out for now, keep faceplate changer")
        std::fclose(f);
    }
}
inline void nztFaceSave(int i) {
    if (FILE* f = std::fopen(nztFaceFile().c_str(), "w")) { std::fprintf(f, "%d %d %d %d\n", i, nztPanelSeq(), nztPanelLight(), nztBloxIdx()); std::fclose(f); }
}
inline void nztFaceWrite(int i) {
    if (nztFaceShots() >= 0) return;
    i = clamp(i, 0, kNztFaceN - 1);
    nztFaceSave(i);
    nztFaceIdx() = i;
    nztFaceTick()++;
}
inline void nztPanelWrite(bool light) {   // BACKDROP's DARK / LIGHT key: every module, once
    if (nztFaceShots() >= 0) return;
    int i = 0; nztFaceRead(i);
    nztPanelSeq()++; nztPanelLight() = light ? 1 : 0;
    nztFaceSave(clamp(i, 0, kNztFaceN - 1));
}
inline void nztFacePoll() {   // at most twice a second, whoever calls
    static double next = 0.0;
    double now = system::getTime();
    if (now < next) return;
    next = now + 0.5;
    int i = 0;
    if (nztFaceShots() >= 0) i = nztFaceShots();
    else nztFaceRead(i);
    nztFaceIdx() = clamp(i, 0, kNztFaceN - 1);
    nztFaceTick()++;
}
// a face grey turned to theme fi, keeping its shade (the face colours are #2b2b2b and the #262626 / #222222 family)
inline int& nztPreviewDepth() { static int d = 0; return d; }   // drawing a module browser preview: default face
inline NVGcolor nztFaceTintIdx(NVGcolor c, int fi) {
    if (fi <= 0 || fi >= kNztFaceN || nztPreviewDepth() > 0) return c;
    float k = ((c.r + c.g + c.b) / 3.f) / (43.f / 255.f);
    const NztFaceTheme& t = kNztFace[fi];
    return nvgRGBAf(std::min(1.f, t.r / 255.f * k), std::min(1.f, t.g / 255.f * k), std::min(1.f, t.b / 255.f * k), c.a);
}
inline NVGcolor nztFaceTint(NVGcolor c) { return nztFaceTintIdx(c, nztFaceIdx()); }
// the face colours of a panel SVG (its fills of #2b2b2b, #262626, #222222) set to theme fi, from their own colours
inline std::map<unsigned int*, unsigned int>& nztFaceOrig() { static std::map<unsigned int*, unsigned int> m; return m; }
inline bool nztFaceApply(NSVGimage* im, int fi) {
    if (!im) return false;
    bool ch = false;
    std::map<unsigned int*, unsigned int>& orig = nztFaceOrig();
    auto b8 = [](float v) { return (unsigned int) clamp((int) std::round(v * 255.f), 0, 255); };
    for (NSVGshape* sh = im->shapes; sh; sh = sh->next) {
        NSVGpaint* p = &sh->fill;
        std::vector<unsigned int*> ps;
        if (p->type == NSVG_PAINT_COLOR) ps.push_back(&p->color);
        else if ((p->type == NSVG_PAINT_LINEAR_GRADIENT || p->type == NSVG_PAINT_RADIAL_GRADIENT) && p->gradient)
            for (int i = 0; i < p->gradient->nstops; i++) ps.push_back(&p->gradient->stops[i].color);
        for (unsigned int* q : ps) {
            auto it = orig.find(q);
            if (it == orig.end()) {
                unsigned int rgb = *q & 0xffffffu;
                if (rgb != 0x2b2b2bu && rgb != 0x262626u && rgb != 0x222222u) continue;
                it = orig.emplace(q, *q).first;
            }
            unsigned int o = it->second, v = o;
            if (fi > 0) {
                NVGcolor c = nztFaceTintIdx(nvgRGB(o & 255, (o >> 8) & 255, (o >> 16) & 255), fi);
                v = (o & 0xff000000u) | (b8(c.b) << 16) | (b8(c.g) << 8) | b8(c.r);
            }
            if (*q != v) { *q = v; ch = true; }
        }
    }
    return ch;
}
// COLOUR THEME on the panel art (Dec 17 2026): every SVG under a module turns by the theme from its own colours
// (kept here, per library), skipping the face greys the faceplate themes own
inline std::map<NSVGimage*, std::vector<unsigned int>>& nztBloxOrig() { static std::map<NSVGimage*, std::vector<unsigned int>> m; return m; }
inline void nztSvgPaints(NSVGimage* im, std::vector<unsigned int*>& out) {
    for (NSVGshape* sh = im->shapes; sh; sh = sh->next)
        for (NSVGpaint* pt : {&sh->fill, &sh->stroke}) {
            if (pt->type == NSVG_PAINT_COLOR) out.push_back(&pt->color);
            else if ((pt->type == NSVG_PAINT_LINEAR_GRADIENT || pt->type == NSVG_PAINT_RADIAL_GRADIENT) && pt->gradient)
                for (int k = 0; k < pt->gradient->nstops; k++) out.push_back(&pt->gradient->stops[k].color);
        }
}
inline unsigned int nztBloxAbgr(unsigned int abgr, int ti) {
    NVGcolor o = nztRotate(nvgRGBA(abgr & 255, (abgr >> 8) & 255, (abgr >> 16) & 255, 255), kNztBlox[ti].rot, kNztBlox[ti].sat);
    auto b8 = [](float v) { return (unsigned int) clamp((int) std::round(v * 255.f), 0, 255); };
    return (abgr & 0xff000000u) | (b8(o.b) << 16) | (b8(o.g) << 8) | b8(o.r);
}
inline void nztBloxWalk(widget::Widget* w, int ti) {
    if (widget::SvgWidget* sw = dynamic_cast<widget::SvgWidget*>(w)) if (sw->svg && sw->svg->handle) {
        NSVGimage* im = sw->svg->handle;
        std::vector<unsigned int*> ps; nztSvgPaints(im, ps);
        auto it = nztBloxOrig().find(im);
        if (it == nztBloxOrig().end()) { std::vector<unsigned int> o; for (unsigned int* q : ps) o.push_back(*q); it = nztBloxOrig().emplace(im, o).first; }
        const auto& face = nztFaceOrig();
        if (it->second.size() == ps.size())
            for (size_t k = 0; k < ps.size(); k++) {
                if (face.count(ps[k])) continue;   // a face grey: the faceplate theme's
                *ps[k] = ti > 0 && ti < 10 ? nztBloxAbgr(it->second[k], ti) : it->second[k];
            }
    }
    if (widget::FramebufferWidget* fb = dynamic_cast<widget::FramebufferWidget*>(w)) fb->setDirty();
    for (widget::Widget* c : w->children) nztBloxWalk(c, ti);
}
inline NVGcolor nztFace(NVGcolor oldDark, NVGcolor newDark) { return nztLightNow() ? nztLightColor(oldDark) : nztFaceTint(newDark); }
// a module that draws its own face in draw(): NztLightScope s(this); first thing in draw() (children reset it to this)
inline bool& nztScopeLight() { static bool b = false; return b; }
struct NztLightScope {
    bool prev;
    explicit NztLightScope(const widget::Widget* w) { prev = nztScopeLight(); nztScopeLight() = nztLightNow() = nztLightOf(w); }
    ~NztLightScope() { nztScopeLight() = prev; nztLightNow() = prev; }
};
inline void nvgFillColorRaw(NVGcontext* vg, NVGcolor c) { nvgFillColor(vg, nztAccent(c)); }   // no light map; the theme still
inline void nvgStrokeColorRaw(NVGcontext* vg, NVGcolor c) { nvgStrokeColor(vg, nztAccent(c, false)); }
inline void nztFillColorMapped(NVGcontext* vg, NVGcolor c) { nvgFillColor(vg, nztAccent(nztL(c))); }
inline void nztStrokeColorMapped(NVGcontext* vg, NVGcolor c) { nvgStrokeColor(vg, nztAccent(nztL(c), false)); }   // (Dec 17 2026, Nick: "leave knobs orange": lines are never fire)
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
#define nvgLinearGradient(vg, sx, sy, ex, ey, ic, oc) (nvgLinearGradient)(vg, sx, sy, ex, ey, nztAccent(ic), nztAccent(oc))
#define nvgBoxGradient(vg, x, y, w, h, r, f, ic, oc) (nvgBoxGradient)(vg, x, y, w, h, r, f, nztAccent(ic), nztAccent(oc))
#define nvgRadialGradient(vg, cx, cy, inr, outr, ic, oc) (nvgRadialGradient)(vg, cx, cy, inr, outr, nztAccent(ic), nztAccent(oc))
struct LightBegin : widget::Widget {   // first child: from here on this module's code-drawn colours follow its face
    void draw(const DrawArgs& args) override { nztLightNow() = nztLightOf(this); }
    void drawLayer(const DrawArgs& args, int layer) override { nztLightNow() = nztLightOf(this); }
};
struct LightEnd : widget::Widget {     // last child (LightSwap keeps it last): back to normal for everything after
    void draw(const DrawArgs& args) override { nztLightNow() = nztScopeLight(); }
    void drawLayer(const DrawArgs& args, int layer) override { nztLightNow() = nztScopeLight(); }
};
inline void nztDirtyAll(widget::Widget* w) {
    if (widget::FramebufferWidget* fb = dynamic_cast<widget::FramebufferWidget*>(w)) fb->setDirty();
    for (widget::Widget* c : w->children) nztDirtyAll(c);
}
// OUT PLATE LABELS ON A LIGHT FACE (Dec 17 2026, Nick picked mock A, Light_outplate_v1): the output plates stay dark on a
// light face, so the captions on them ("L OUT R") keep their DARK-face colours. While the face is light, LightSwap moves
// every caption whose centre sits on a plate to just after that plate, between a NztDarkOn / NztDarkOff pair (code-drawn
// colours unmapped in between); going back to dark puts the children back in their original order.
struct NztDarkOn : widget::Widget {
    void draw(const DrawArgs& args) override { nztLightNow() = false; }
    void drawLayer(const DrawArgs& args, int layer) override { nztLightNow() = false; }
};
struct NztDarkOff : widget::Widget {
    void draw(const DrawArgs& args) override { nztLightNow() = nztLightOf(this); }
    void drawLayer(const DrawArgs& args, int layer) override { nztLightNow() = nztLightOf(this); }
};
inline bool nztPlateCaption(widget::Widget* c) {
    return !dynamic_cast<app::PortWidget*>(c) && !dynamic_cast<app::ParamWidget*>(c) && !dynamic_cast<app::LightWidget*>(c)
        && !dynamic_cast<NztOutPlate*>(c) && !dynamic_cast<LightBegin*>(c) && !dynamic_cast<LightEnd*>(c)
        && !dynamic_cast<NztDarkOn*>(c) && !dynamic_cast<NztDarkOff*>(c) && !dynamic_cast<app::SvgPanel*>(c)
        && !dynamic_cast<app::SvgScrew*>(c) && c->visible;
}
// LIBRARY PREVIEWS (Dec 18 2026, Nick: "always show the DEFAULT colour regardless of the faceplate in the rack"): a module
// in the module browser (no module) draws with the default face. The panel SVG is shared with the rack's modules, so its
// face greys go back to default just for the preview's own drawing (first child) and are put back after it (last child).
struct NztPreviewFaceBegin : widget::Widget {
    NSVGimage* im = NULL;
    void draw(const DrawArgs& args) override { nztPreviewDepth() = 1; if (im) nztFaceApply(im, 0); }
};
struct NztPreviewFaceEnd : widget::Widget {
    NSVGimage* im = NULL;
    void draw(const DrawArgs& args) override { nztPreviewDepth() = 0; if (im) nztFaceApply(im, nztFaceIdx()); }
};
struct LightSwap : widget::Widget {   // no size, draws nothing: watches its module's flag and swaps the faces
    std::shared_ptr<window::Svg> dark, light, darkFoot, lightFoot;
    LightEnd* end = NULL;
    bool shown = false;
    int faceTick = -1, faceShown = 0;   // FACEPLATE THEMES: the last read seen, the theme shown
    int panelSeen = -1;   // PANEL MODE: the last BACKDROP DARK / LIGHT press seen
    int bloxShown = 0;    // COLOUR THEME: the theme this module's panel art wears
    bool previewFace = false;   // LIBRARY PREVIEWS: the default-face widgets are in
    std::list<widget::Widget*> darkOrder;   // the children's order before the plate captions moved (empty: not moved)
    // (Widget::step is walking mw->children while this runs: nodes are only spliced or erased, never reallocated)
    static std::list<widget::Widget*>::iterator nztFind(std::list<widget::Widget*>& l, widget::Widget* w) {
        return std::find(l.begin(), l.end(), w);
    }
    void movePlateCaptions(app::ModuleWidget* mw, bool toLight) {
        std::list<widget::Widget*>& ch = mw->children;
        if (!toLight) {   // back to the original order, markers removed
            if (darkOrder.empty()) return;
            for (auto it = ch.begin(); it != ch.end();) {
                if (dynamic_cast<NztDarkOn*>(*it) || dynamic_cast<NztDarkOff*>(*it)) { widget::Widget* w = *it; it = ch.erase(it); w->parent = NULL; delete w; }
                else ++it;
            }
            for (widget::Widget* c : darkOrder) {   // splice each into place, in the saved order
                auto it = nztFind(ch, c);
                if (it != ch.end()) ch.splice(ch.end(), ch, it);
            }
            if (end) { auto it = nztFind(ch, end); if (it != ch.end()) ch.splice(ch.end(), ch, it); }
            darkOrder.clear();
            return;
        }
        if (!darkOrder.empty()) return;
        darkOrder = ch;
        std::vector<NztOutPlate*> plates;
        for (widget::Widget* c : ch) if (NztOutPlate* p = dynamic_cast<NztOutPlate*>(c)) plates.push_back(p);
        bool moved = false;
        for (NztOutPlate* p : plates) {
            std::vector<widget::Widget*> caps;
            for (widget::Widget* c : ch) {
                if (c == this || !nztPlateCaption(c)) continue;
                if (c->box.size.x > p->box.size.x * 2.5f || c->box.size.y > p->box.size.y) continue;   // not a caption
                if (p->box.contains(c->box.getCenter())) caps.push_back(c);
            }
            if (caps.empty()) continue;
            auto after = nztFind(ch, p); ++after;
            NztDarkOn* on = new NztDarkOn; on->parent = mw;
            NztDarkOff* off = new NztDarkOff; off->parent = mw;
            ch.insert(after, on);
            for (widget::Widget* c : caps) ch.splice(after, ch, nztFind(ch, c));
            ch.insert(after, off);
            moved = true;
        }
        if (!moved) darkOrder.clear();
    }
    void step() override {
        widget::Widget::step();
        app::ModuleWidget* mw = dynamic_cast<app::ModuleWidget*>(parent);
        if (!mw) return;
        if (end && !mw->children.empty() && mw->children.back() != end) { mw->removeChild(end); mw->addChild(end); }
        if (!mw->module && !previewFace) {   // LIBRARY PREVIEWS: the default face in the module browser
            previewFace = true;
            NztPreviewFaceBegin* b = new NztPreviewFaceBegin; b->im = dark ? dark->handle : NULL;
            b->parent = mw; mw->children.push_front(b);
            NztPreviewFaceEnd* e = new NztPreviewFaceEnd; e->im = b->im;
            if (end) { auto it = std::find(mw->children.begin(), mw->children.end(), (widget::Widget*) end); e->parent = mw; mw->children.insert(it, e); }
            else mw->addChild(e);
        }
        {   // FACEPLATE THEMES (Dec 17 2026): follow BACKDROP's choice (the file), re-checked at each read
            nztFacePoll();
            if (faceTick != nztFaceTick()) {
                faceTick = nztFaceTick();
                bool ch = dark && dark->handle && nztFaceApply(dark->handle, nztFaceIdx());
                if (ch || faceShown != nztFaceIdx()) { faceShown = nztFaceIdx(); nztDirtyAll(mw); }
            }
        }
        if (bloxShown != nztBloxIdx()) {   // COLOUR THEME (Dec 17 2026): the panel art, knobs, switches and jacks turn
            bloxShown = nztBloxIdx();
            for (widget::Widget* c : mw->children) nztBloxWalk(c, bloxShown);
            nztDirtyAll(mw);
        }
        LightFlag* lf = mw->module ? dynamic_cast<LightFlag*>(mw->module) : NULL;
        if (panelSeen < 0) panelSeen = nztPanelSeq();   // a module added or loaded keeps its own mode
        else if (panelSeen != nztPanelSeq()) { panelSeen = nztPanelSeq(); if (lf) lf->lightPanel = nztPanelLight() != 0; }   // BACKDROP: DARK / LIGHT
        bool want = (lf ? lf->lightPanel : nztLightShots()) && (light || !dark);
        if (want == shown) return;
        shown = want;
        if (app::SvgPanel* sp = light ? dynamic_cast<app::SvgPanel*>(mw->getPanel()) : NULL) {
            sp->setBackground(want ? light : dark);
            if (sp->panelBorder) sp->panelBorder->hide();
        }
        for (widget::Widget* c : mw->children) {
            if (widget::SvgWidget* sw = dynamic_cast<widget::SvgWidget*>(c)) {
                if (darkFoot && lightFoot && (sw->svg == darkFoot || sw->svg == lightFoot)) sw->setSvg(want ? lightFoot : darkFoot);
            }
            if (NztOutPlate* p = dynamic_cast<NztOutPlate*>(c)) p->light = want;
        }
        movePlateCaptions(mw, want);
        nztDirtyAll(mw);   // cached drawings redraw in the new colours
    }
};
inline std::shared_ptr<window::Svg> loadSvgIf(const std::string& rel) {
    // (Dec 6 2026) files only: on Linux a folder path passed exists() and nanosvg crashed reading it (fuzz, 11 modules)
    if (rel.empty()) return std::shared_ptr<window::Svg>();
    std::string p = asset::plugin(pluginInstance, rel);
    return system::isFile(p) ? APP->window->loadSvg(p) : std::shared_ptr<window::Svg>();
}
inline void addLightSwap(app::ModuleWidget* mw, const std::string& darkRes) {
    LightSwap* s = new LightSwap;
    s->dark = loadSvgIf(darkRes);
    std::string lightRes = darkRes;
    size_t dot = lightRes.rfind(".svg");
    if (dot != std::string::npos) lightRes.insert(dot, "-light");
    s->light = loadSvgIf(lightRes);
    s->darkFoot = loadSvgIf("res/NztLettering.svg");
    s->lightFoot = loadSvgIf("res/NztLettering-light.svg");
    if (!s->dark) s->light.reset();   // never swap without a way back
    mw->addChildBottom(new LightBegin);
    s->end = new LightEnd;
    mw->addChild(s);
    mw->addChild(s->end);
}
inline void addLightMenu(ui::Menu* menu, engine::Module* m) {
    if (LightFlag* lf = dynamic_cast<LightFlag*>(m)) menu->addChild(createBoolPtrMenuItem("Light panel", "", &lf->lightPanel));
}
// The same lettering drawn straight into a face that draws itself (DREAM LAB), centred on width W.
inline void drawNztFooter(NVGcontext* vg, float W) {
    static std::shared_ptr<window::Svg> svD, svL;
    if (!svD) svD = window::Svg::load(asset::plugin(pluginInstance, "res/NztLettering.svg"));
    if (!svL && system::exists(asset::plugin(pluginInstance, "res/NztLettering-light.svg"))) svL = window::Svg::load(asset::plugin(pluginInstance, "res/NztLettering-light.svg"));
    std::shared_ptr<window::Svg> sv = (nztLightNow() && svL) ? svL : svD;   // LIGHT PANEL
    if (!sv || !sv->handle) return;
    math::Vec s = sv->getSize();
    nvgSave(vg);
    nvgTranslate(vg, std::round((W - s.x) * 0.5f), RACK_GRID_HEIGHT - RACK_GRID_WIDTH * 0.5f - s.y * 0.5f);
    window::svgDraw(vg, sv->handle);
    nvgRestore(vg);
}

extern Model* modelSynTHBloK;
extern Model* modelSynTHBloKBackdrop;
extern Model* modelSynTHBloKBlank;
extern Model* modelSynTHBloKPoly;
extern Model* modelSynTHBloKStereo;
extern Model* modelSynTHBloKFX;
extern Model* modelSynTHBloKMix24;
extern Model* modelNoizeeFlagshipFilter;
extern Model* modelSynTHBloKFilter;
extern Model* modelBloKMaster;
extern Model* modelSynTHBloKPlayer;
extern Model* modelSynTHBloKKick;
extern Model* modelSynTHBloKPlayerView;
extern Model* modelSynTHBloKSnareHat;
extern Model* modelSynTHBloKEuclid;
extern Model* modelSynTHBloKJamProbe;
extern Model* modelSynTHBloKJam;
extern Model* modelSynTHBloKMatrix8;
extern Model* modelSynTHBloKGrainForge;
extern Model* modelSynTHBloKMatrixForge;
extern Model* modelSynTHBloKDuo;
extern Model* modelSynTHBloKDrum;
extern Model* modelSynTHBloKMix12;
extern Model* modelSynTHBloKMix8;
extern Model* modelSynTHBloKEcho;
extern Model* modelSynTHBloKMatrixFx;
extern Model* modelSynTHBloKMatrixSong;
extern Model* modelSynTHBloKLoop;
extern Model* modelSynTHBloKMtxQuad;
extern Model* modelSynTHBloKDualFilter;
extern Model* modelSynTHBloKRandroyd;
extern Model* modelNoizeePatchGen;
// the module ids PATCH GEN placed (src/NoizeePatchGen.cpp): RANDROYD never patches into them
std::set<int64_t>& patchGenOwned();
// RANDY LINK (Dec 9 2026): PATCH GEN asks RANDROYD for tracks (SynTHBloKRandroyd.cpp, UI thread)
bool randyRequestNewTrack(engine::Module* randroyd, int genre, int size);
int randyBuildCount(engine::Module* randroyd);
std::string randyTrackJson(engine::Module* randroyd);
std::vector<std::pair<int, std::string>> randyGenreList();
// HIDDEN RANDY (Dec 9 2026): PATCH GEN's own RANDROYD (module made with modelSynTHBloKRandroyd->createModule())
app::ModuleWidget* randyHeadlessCreate(engine::Module* inner, app::ModuleWidget* host);
void randyHeadlessStep(app::ModuleWidget* w, app::ModuleWidget* host);
void randyHeadlessDestroy(app::ModuleWidget* w);
bool randyRequest(engine::Module* randroyd, int what, float amount);   // 0 ROLL, 1 MUTATE
std::string randyNotice(engine::Module* randroyd);
// BIG BUTTONS (Dec 9 2026)
void randyHeadlessTransport(app::ModuleWidget* w, bool run);
int randyRunState(engine::Module* randroyd);
int64_t randyPart(engine::Module* randroyd, int which);
// LOCK (Dec 9 2026)
int randyPartInfo(engine::Module* randroyd, int t, std::string& name);
void randyHeadlessToggleLock(app::ModuleWidget* w, int t);
// ONE RIG: set by a RANDROYD in the rack; PATCH GEN calls it so its patch packs into RANDROYD's rig
#include <functional>
std::function<void(history::ComplexAction*)>& randroydPackHook();

// VCV-size jack (23.7 px, the same as Rack's PJ301M): black body with a silver ring.
// Used on every module but the JAM and MIX-24.
// JACK RINGS (Nov 26 2026, Nick): every jack draws its own ring, one size on every module, coloured by what it carries
// (src/JackRings.hpp: audio in gold, audio out orange, the rest grey). Panels no longer draw jack rings.
#include "JackRings.hpp"
struct RingPort : app::SvgPort {
    int ringKind = -1;   // resolved lazily in draw(): Rack -t screenshots and browser previews draw before any step()
    void resolveRing() {  // (Gemini review, Nov 26): module may be null there, the ModuleWidget's model is set by then
        app::ModuleWidget* mw = getAncestorOfType<app::ModuleWidget>();
        if (mw && mw->model) ringKind = jackrings::kindOf(mw->model->slug, type == engine::Port::OUTPUT, portId);
    }
    void draw(const DrawArgs& args) override {
        app::SvgPort::draw(args);   // jack + its shadow first, so the ring stays crisp (it clears the 2.5 mm jack body)
        if (ringKind < 0) resolveRing();
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, mm2px(jackrings::RING_R_MM));
        nvgStrokeWidth(args.vg, mm2px(jackrings::RING_W_MM));
        nvgStrokeColor(args.vg, jackrings::colour(ringKind < 0 ? jackrings::GREY : (jackrings::Kind)ringKind));
        nvgStroke(args.vg);
    }
};

struct BlackJack : RingPort {
    // (Nov 14 2026, Nick: "make all the jacks match small jacks": every module's jacks are the 5.2 mm small jack now; the
    // 8 mm black / silver art stays in res/ in case it comes back. Jacks are placed by their centre, so they stay put.)
    BlackJack() { setSvg(APP->window->loadSvg(asset::plugin(pluginInstance, "res/JackSmall.svg"))); }
};

// Small version of BlackJack (5.2 mm), for the JAM and MIX-24 modules.
struct SmallJack : RingPort {
    SmallJack() { setSvg(APP->window->loadSvg(asset::plugin(pluginInstance, "res/JackSmall.svg"))); }
};

struct MainToPoly {
    int   chainId;
    bool reset = false;
    float spread = 0.f;
    float cutoff = 0.f;  
    float env = 0.f;
    float vca = 0.f;
    float resonance;
    float drive;
    float filterMode; 
};

struct PolyToMain {
    float pitch[8];
    float env[8];
    float vca[8];
    float flt[8];
    int voices;
};

struct MainToStereo {
    float env;
    float accent;
    float postVCA;
};
// -------------------------------------------------------------
// INTERNAL 6‑STEM STEREO BUS (GLOBAL SHARED MIX BUS)
// -------------------------------------------------------------
struct SynTHBloKInternalBus {
    float L[6];
    float R[6];
};


// NoiZee ToyZ DEMO build (demo/NoiZeeToyZDemo, -DNZT_DEMO): wraps every module with random mutes + no saving
#ifdef NZT_DEMO
#include "DemoLimit.hpp"
#endif
