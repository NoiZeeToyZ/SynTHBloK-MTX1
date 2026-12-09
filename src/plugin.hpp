#pragma once
#include "rack.hpp"
#include "NztGrayKnob.hpp"   // GRAY KNOBS (Dec 7 2026): every round knob is the gray knob
#include <set>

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
struct NztOutPlate : widget::TransparentWidget {
    int lift = 13;   // added per channel: card colour + lift = #212121
    bool light = false;   // LIGHT PANEL (Dec 5 2026): on a light face the plate darkens by the same share instead
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        // (Nov 29 2026, Nick) one plate colour on every module, the DUAL FILTER shade #212121. Added on top (not painted)
        // so the panel's captions under it stay visible: #141414 card + 13 = #212121 (DUAL FILTER's #0b0b0b card uses lift 22)
        nvgSave(a.vg);
        if (light) nvgGlobalCompositeBlendFuncSeparate(a.vg, NVG_ZERO, NVG_ONE_MINUS_SRC_COLOR, NVG_ZERO, NVG_ONE);   // dst x (1 - lift/255)
        else nvgGlobalCompositeOperation(a.vg, NVG_LIGHTER);
        nvgBeginPath(a.vg);
        nvgRoundedRect(a.vg, 0.f, 0.f, box.size.x, box.size.y, r);
        nvgFillColor(a.vg, nvgRGB(lift, lift, lift));
        nvgFill(a.vg);
        nvgRestore(a.vg);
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
// a module that draws its own face in draw(): NztLightScope s(this); first thing in draw() (children reset it to this)
inline bool& nztScopeLight() { static bool b = false; return b; }
struct NztLightScope {
    bool prev;
    explicit NztLightScope(const widget::Widget* w) { prev = nztScopeLight(); nztScopeLight() = nztLightNow() = nztLightOf(w); }
    ~NztLightScope() { nztScopeLight() = prev; nztLightNow() = prev; }
};
inline void nvgFillColorRaw(NVGcontext* vg, NVGcolor c) { nvgFillColor(vg, c); }
inline void nztFillColorMapped(NVGcontext* vg, NVGcolor c) { nvgFillColor(vg, nztL(c)); }
inline void nztStrokeColorMapped(NVGcontext* vg, NVGcolor c) { nvgStrokeColor(vg, nztL(c)); }
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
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
struct LightSwap : widget::Widget {   // no size, draws nothing: watches its module's flag and swaps the faces
    std::shared_ptr<window::Svg> dark, light, darkFoot, lightFoot;
    LightEnd* end = NULL;
    bool shown = false;
    void step() override {
        widget::Widget::step();
        app::ModuleWidget* mw = dynamic_cast<app::ModuleWidget*>(parent);
        if (!mw) return;
        if (end && !mw->children.empty() && mw->children.back() != end) { mw->removeChild(end); mw->addChild(end); }
        LightFlag* lf = mw->module ? dynamic_cast<LightFlag*>(mw->module) : NULL;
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
