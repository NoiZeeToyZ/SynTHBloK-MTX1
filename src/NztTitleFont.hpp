#pragma once
// HEADER TITLE FONT (Dec 17 2026, Nick approved the mock forge_orb / kick_orb): the module name and description in the
// header use the brand lettering of the NoiZee ToyZ footer, Orbitron (SIL OFL 1.1, res/fonts/Orbitron-OFL.txt):
// the name in Orbitron ExtraBold (wght 800), the description in Orbitron Medium (wght 500). Static instances, since
// NanoVG cannot use a variable font. Only the header titles use these (not the panel labels, screens or the footer).
// Sizes: every title keeps its old SVG size and the same cap height. NanoVG sizes a face by ascent - descent, so
// DejaVu (cap 0.6263 of that) was drawn at svg / 0.859 and Orbitron (cap 0.5742 of that) at svg * 1.0907 / 0.859.
// If a plugin lacks the files the title falls back to the old faces (DejaVu Sans Bold / Rack's UI font) at the old sizes.
// (tools/make_plugins.py ships the three res/ files below with every plugin whose sources include this header.)
#include "BoldFont.hpp"
static const char* const NZT_TITLE_NAME_TTF = "res/fonts/Orbitron-ExtraBold.ttf";
static const char* const NZT_TITLE_DESC_TTF = "res/fonts/Orbitron-Medium.ttf";
static const char* const NZT_TITLE_LICENCE = "res/fonts/Orbitron-OFL.txt";

// the Orbitron face, or NULL if the file is missing (Rack caches loadFont by path, a missing file too: never keep the handle)
inline std::shared_ptr<window::Font> nztOrbitron(const char* file) {
    std::shared_ptr<window::Font> f = APP->window->loadFont(asset::plugin(pluginInstance, file));
    return f && f->handle >= 0 ? f : NULL;
}
// the face for the module name: Orbitron ExtraBold, else the old bold face
inline std::shared_ptr<window::Font> nztTitleNameFont() {
    std::shared_ptr<window::Font> f = nztOrbitron(NZT_TITLE_NAME_TTF);
    return f ? f : boldFont();
}
// NanoVG size per SVG size for the name / the description (same cap height in either face)
inline float nztTitleNameK() { return nztOrbitron(NZT_TITLE_NAME_TTF) ? 1.0907f / 0.859f : 1.f / 0.859f; }
inline float nztTitleDescK() { return nztOrbitron(NZT_TITLE_DESC_TTF) ? 1.0907f / 0.859f : 1.f / 0.859f; }
// sets the description face: Orbitron Medium, else Rack's UI font `ui` (as before)
inline void nztTitleDescFace(NVGcontext* vg, const std::shared_ptr<window::Font>& ui) {
    std::shared_ptr<window::Font> f = nztOrbitron(NZT_TITLE_DESC_TTF);
    if (f) nvgFontFaceId(vg, f->handle);
    else if (ui) nvgFontFaceId(vg, ui->handle);
}
// One-line titles: the NanoVG size for the description (SVG size `svgSize`, its face and spacing already set) drawn from
// x `x0` in the title widget `w`: the normal size, or smaller only if the text would reach the top-right screw spot
// (2 HP from the module's right edge, 6 px clear). Orbitron is wider than DejaVu, so a few small modules need this.
inline float nztTitleDescFit(NVGcontext* vg, const widget::Widget* w, float x0, const char* desc, float svgSize) {
    float size = svgSize * nztTitleDescK();
    if (!w || !w->parent) return size;
    float limit = w->parent->box.size.x - w->box.pos.x - 2.f * RACK_GRID_WIDTH - 6.f, b[4];
    nvgFontSize(vg, size);
    float dw = nvgTextBounds(vg, 0.f, 0.f, desc, NULL, b);
    if (x0 + dw > limit && dw > 0.f) size *= std::max(0.75f, (limit - x0) / dw);
    return size;
}
// Narrow (centred, two-line) titles: the widest the centred description may be so it stays 2 px clear of any light in the
// header beside it (KICK / SNARE-HAT's TRIG light); 0 = no light there. `baseline` = the description's baseline (px).
inline float nztTitleNarrowDescMax(const widget::Widget* w, float baseline) {
    if (!w || !w->parent) return 0.f;
    float cx = w->box.pos.x + w->box.size.x * 0.5f, half = 1e6f;
    for (widget::Widget* c : w->parent->children) {
        if (!c->isVisible() || !dynamic_cast<app::LightWidget*>(c)) continue;
        const math::Rect& r = c->box;
        if (r.pos.y >= baseline || r.pos.y + r.size.y <= baseline - 5.f) continue;   // not level with the description
        float d = r.pos.x >= cx ? r.pos.x - cx : cx - (r.pos.x + r.size.x);
        if (d > 0.f) half = std::min(half, d - 2.f);
    }
    return half < 1e5f ? 2.f * half : 0.f;
}

// ===== THE HEADER TITLE (Dec 17 2026, Nick approved the mock Header_split_v1): ONE rule for every module =====
// No black header strip (the header is the panel face); the screws and the orange rail stay. One size everywhere:
// the name in Orbitron ExtraBold 8.5 px (em), letter spacing 0.9 px, white (light face: its title colour); the
// description in Orbitron Medium 4 px (em), spacing 0.7 px, #9a9a9a (light face: its darker grey). Both sit on the
// same baseline, 14.5 px from the top. Layout, chosen here and nowhere else:
//   SPLIT   - the name left-aligned at x 36 px, the description right-aligned ending at W - 36 px, when the name +
//             20 px + the description fit between the screws (x 32 .. W - 32, less 8 px) and no light sits in the header;
//   CENTRED - otherwise: the name alone, centred on the panel (no description).
// Every title widget (and the code-drawn faces that draw their own title) calls nztHeaderTitle / nztHeaderTitleAt,
// so the titles can't drift apart again.
static const float NZT_HDR_NAME_EM = 8.5f, NZT_HDR_DESC_EM = 4.f;     // Rack px per em (the mock's 17 / 8 at 2x)
static const float NZT_HDR_NAME_LS = 0.9f, NZT_HDR_DESC_LS = 0.7f;    // letter spacing, px
static const float NZT_HDR_BASE = 14.5f;                              // the baseline of both, px from the top
static const float NZT_HDR_X = 36.f;                                  // the split form's margin, px from each edge
static const float NZT_HDR_EM_K = 1.254f;   // NanoVG sizes a face by ascent - descent: Orbitron's is 1.254 em (hhea 1011 / -243)

// true if a light (e.g. KICK / SNARE-HAT's TRIG) sits in the header band (above the rail at 7 mm) of module widget `mw`
inline bool nztHeaderHasLight(const widget::Widget* mw) {
    if (!mw) return false;
    for (widget::Widget* c : mw->children) {
        if (!c->isVisible() || !dynamic_cast<app::LightWidget*>(c)) continue;
        if (c->box.pos.y < mm2px(7.f) && c->box.pos.y + c->box.size.y > 0.f) return true;
    }
    return false;
}
// Draws the header title in PANEL coordinates (0, 0 = the panel's top-left corner; `W` = the panel width, px).
// `centredOnly`: a light in the header (the centred form, whatever the widths).
inline void nztHeaderTitleAt(NVGcontext* vg, float W, const char* name, const char* desc, bool centredOnly) {
    if (!name || !*name) return;
    std::shared_ptr<window::Font> ui = APP->window->uiFont;
    std::shared_ptr<window::Font> nf = nztTitleNameFont();
    int nameFace = nf && nf->handle >= 0 ? nf->handle : (ui ? ui->handle : -1);
    if (nameFace < 0) return;
    float b[4];
    nvgSave(vg);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFontFaceId(vg, nameFace);
    nvgFontSize(vg, NZT_HDR_NAME_EM * NZT_HDR_EM_K);
    nvgTextLetterSpacing(vg, NZT_HDR_NAME_LS);
    float nw = nvgTextBounds(vg, 0.f, 0.f, name, NULL, b);
    float dw = 0.f;
    bool hasDesc = desc && *desc;
    if (hasDesc) {
        nztTitleDescFace(vg, ui);
        nvgFontSize(vg, NZT_HDR_DESC_EM * NZT_HDR_EM_K);
        nvgTextLetterSpacing(vg, NZT_HDR_DESC_LS);
        dw = nvgTextBounds(vg, 0.f, 0.f, desc, NULL, b);
    }
    const float x0 = 2.f * RACK_GRID_WIDTH + 2.f, x1 = W - 2.f * RACK_GRID_WIDTH - 2.f;   // between the screws (32 .. W - 32)
    bool split = hasDesc && !centredOnly && nw + 20.f + dw <= (x1 - x0) - 8.f;
    nvgFontFaceId(vg, nameFace);
    nvgFontSize(vg, NZT_HDR_NAME_EM * NZT_HDR_EM_K);
    nvgTextLetterSpacing(vg, NZT_HDR_NAME_LS);
    nvgFillColorRaw(vg, nztHdrTitle(nvgRGB(0xff, 0xff, 0xff)));
    if (split) {
        nvgText(vg, NZT_HDR_X, NZT_HDR_BASE, name, NULL);
        nztTitleDescFace(vg, ui);
        nvgFontSize(vg, NZT_HDR_DESC_EM * NZT_HDR_EM_K);
        nvgTextLetterSpacing(vg, NZT_HDR_DESC_LS);
        nvgFillColorRaw(vg, nztLightNow() ? nvgRGB(0x5e, 0x5a, 0x54) : nvgRGB(0x9a, 0x9a, 0x9a));
        nvgText(vg, W - NZT_HDR_X - dw, NZT_HDR_BASE, desc, NULL);
    }
    else nvgText(vg, std::round((W - nw) * 0.5f), NZT_HDR_BASE, name, NULL);
    nvgRestore(vg);
}
// The same from any widget on the module (a title widget, or a panel-drawing widget): finds the module widget, draws in
// its coordinates (wherever `w` sits) and looks for a light in its header.
inline void nztHeaderTitle(NVGcontext* vg, widget::Widget* w, const char* name, const char* desc) {
    if (!w) return;
    app::ModuleWidget* mw = dynamic_cast<app::ModuleWidget*>(w);
    if (!mw) mw = w->getAncestorOfType<app::ModuleWidget>();
    math::Vec off = mw && mw != w ? w->getRelativeOffset(math::Vec(0.f, 0.f), mw) : math::Vec(0.f, 0.f);
    float W = mw ? mw->box.size.x : w->box.size.x;
    nvgSave(vg);
    nvgTranslate(vg, -off.x, -off.y);
    nztHeaderTitleAt(vg, W, name, desc, nztHeaderHasLight(mw));
    nvgRestore(vg);
}
