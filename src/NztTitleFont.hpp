#pragma once

#include "BoldFont.hpp"
static const char* const NZT_TITLE_NAME_TTF = "res/fonts/Orbitron-ExtraBold.ttf";
static const char* const NZT_TITLE_DESC_TTF = "res/fonts/Orbitron-Medium.ttf";
static const char* const NZT_TITLE_LICENCE = "res/fonts/Orbitron-OFL.txt";

inline std::shared_ptr<window::Font> nztOrbitron(const char* file) {
    std::shared_ptr<window::Font> f = APP->window->loadFont(asset::plugin(pluginInstance, file));
    return f && f->handle >= 0 ? f : NULL;
}

inline std::shared_ptr<window::Font> nztTitleNameFont() {
    std::shared_ptr<window::Font> f = nztOrbitron(NZT_TITLE_NAME_TTF);
    return f ? f : boldFont();
}

inline float nztTitleNameK() { return nztOrbitron(NZT_TITLE_NAME_TTF) ? 1.0907f / 0.859f : 1.f / 0.859f; }
inline float nztTitleDescK() { return nztOrbitron(NZT_TITLE_DESC_TTF) ? 1.0907f / 0.859f : 1.f / 0.859f; }

inline void nztTitleDescFace(NVGcontext* vg, const std::shared_ptr<window::Font>& ui) {
    std::shared_ptr<window::Font> f = nztOrbitron(NZT_TITLE_DESC_TTF);
    if (f) nvgFontFaceId(vg, f->handle);
    else if (ui) nvgFontFaceId(vg, ui->handle);
}

inline float nztTitleDescFit(NVGcontext* vg, const widget::Widget* w, float x0, const char* desc, float svgSize) {
    float size = svgSize * nztTitleDescK();
    if (!w || !w->parent) return size;
    float limit = w->parent->box.size.x - w->box.pos.x - 2.f * RACK_GRID_WIDTH - 6.f, b[4];
    nvgFontSize(vg, size);
    float dw = nvgTextBounds(vg, 0.f, 0.f, desc, NULL, b);
    if (x0 + dw > limit && dw > 0.f) size *= std::max(0.75f, (limit - x0) / dw);
    return size;
}

inline float nztTitleNarrowDescMax(const widget::Widget* w, float baseline) {
    if (!w || !w->parent) return 0.f;
    float cx = w->box.pos.x + w->box.size.x * 0.5f, half = 1e6f;
    for (widget::Widget* c : w->parent->children) {
        if (!c->isVisible() || !dynamic_cast<app::LightWidget*>(c)) continue;
        const math::Rect& r = c->box;
        if (r.pos.y >= baseline || r.pos.y + r.size.y <= baseline - 5.f) continue;
        float d = r.pos.x >= cx ? r.pos.x - cx : cx - (r.pos.x + r.size.x);
        if (d > 0.f) half = std::min(half, d - 2.f);
    }
    return half < 1e5f ? 2.f * half : 0.f;
}

static const float NZT_HDR_NAME_EM = 8.5f, NZT_HDR_DESC_EM = 4.f;
static const float NZT_HDR_NAME_LS = 0.9f, NZT_HDR_DESC_LS = 0.7f;
static const float NZT_HDR_BASE = 14.5f;
static const float NZT_HDR_X = 36.f;
static const float NZT_HDR_EM_K = 1.254f;

inline bool nztHeaderHasLight(const widget::Widget* mw) {
    if (!mw) return false;
    for (widget::Widget* c : mw->children) {
        if (!c->isVisible() || !dynamic_cast<app::LightWidget*>(c)) continue;
        if (c->box.pos.y < mm2px(7.f) && c->box.pos.y + c->box.size.y > 0.f) return true;
    }
    return false;
}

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
    const float x0 = 2.f * RACK_GRID_WIDTH + 2.f, x1 = W - 2.f * RACK_GRID_WIDTH - 2.f;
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
