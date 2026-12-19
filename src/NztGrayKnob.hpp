#pragma once

#include <rack.hpp>
#include <fstream>
#include <memory>
#include <regex>
#include <sstream>
#include <string>
#include <cmath>
#include <map>
#include <vector>

namespace nztgk {

inline void replaceAll(std::string& s, const std::string& a, const std::string& b) {
    for (size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + b.size())) s.replace(p, a.size(), b);
}

inline std::string recolor(std::string t) {
    static const char* M[][2] = {{"1E1D1E", "808083"}, {"1F1E1F", "8A8A8D"}, {"232223", "929295"}, {"000000", "5E5E62"}};
    for (auto& m : M) {
        std::string a = m[0], al = a;
        for (char& c : al) c = (char) std::tolower((unsigned char) c);
        replaceAll(t, "#" + a, std::string("#") + m[1]);
        replaceAll(t, "#" + al, std::string("#") + m[1]);
    }
    replaceAll(t, "<path opacity=\"0.5\" d=", "<path opacity=\"0.2\" d=");
    return t;
}

inline std::shared_ptr<rack::window::Svg> knobSvg(int k, bool bg) {
    static std::shared_ptr<rack::window::Svg> cache[6][2];
    if (k < 0 || k > 5) k = 2;
    std::shared_ptr<rack::window::Svg>& c = cache[k][bg ? 1 : 0];
    if (c) return c;
    static const char* names[6] = {"RoundSmallBlackKnob", "RoundSmallBlackKnob", "RoundBlackKnob", "RoundLargeBlackKnob",
                                   "RoundBigBlackKnob", "RoundHugeBlackKnob"};
    std::string path = rack::asset::system(std::string("res/ComponentLibrary/") + names[k] + (bg ? "_bg" : "") + ".svg");
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string t = recolor(ss.str());
    if (k == 0) {
        t = std::regex_replace(t, std::regex("width=\"[0-9.]+px\""), "width=\"17.85552px\"", std::regex_constants::format_first_only);
        t = std::regex_replace(t, std::regex("height=\"[0-9.]+px\""), "height=\"17.85552px\"", std::regex_constants::format_first_only);
    }
    c = std::make_shared<rack::window::Svg>();
    if (!t.empty()) c->loadString(t);
    return c;
}

inline bool ringTickOnly(const std::string& slug) {
    return slug == "Resonator" || slug == "Poly" || slug == "NoizeeFlagshipFilter" || slug == "Quad";
}

struct PanelRing { float cx, cy, r, w; };
inline std::vector<PanelRing>& panelRings(rack::window::Svg* svg, rack::widget::FramebufferWidget* fb) {
    static std::map<const void*, std::vector<PanelRing>> seen;
    auto it = seen.find(svg->handle);
    if (it != seen.end()) return it->second;
    std::vector<PanelRing>& v = seen[svg->handle];
    for (NSVGshape* sh = svg->handle->shapes; sh; sh = sh->next) {
        if (sh->stroke.type != NSVG_PAINT_COLOR || (sh->stroke.color & 0xffffff) != 0x007aff) continue;
        float w = sh->bounds[2] - sh->bounds[0], h = sh->bounds[3] - sh->bounds[1];
        if (w < 6.f || std::fabs(w - h) > 1.f) continue;
        v.push_back({0.5f * (sh->bounds[0] + sh->bounds[2]), 0.5f * (sh->bounds[1] + sh->bounds[3]), 0.5f * w, sh->strokeWidth});
        sh->stroke.type = NSVG_PAINT_NONE;
    }
    if (!v.empty() && fb) fb->setDirty();
    return v;
}

template <int K>
struct GrayKnob : rack::app::SvgKnob {
    rack::widget::SvgWidget* bg;
    float ringR = -1.f, ringW = 0.f;
    const void* ringSvgSeen = nullptr;
    bool ringScanned = false;
    GrayKnob() {
        float a = (K == 0 ? 0.75f : 0.83f) * (float) M_PI;
        minAngle = -a;
        maxAngle = a;
        bg = new rack::widget::SvgWidget;
        fb->addChildBelow(bg, tw);
        setSvg(knobSvg(K, false));
        bg->setSvg(knobSvg(K, true));
    }

    void ringScan() {
        rack::app::ModuleWidget* mw = getAncestorOfType<rack::app::ModuleWidget>();
        if (!mw) return;
        rack::app::SvgPanel* sp = dynamic_cast<rack::app::SvgPanel*>(mw->getPanel());
        rack::window::Svg* svg = (sp && sp->svg) ? sp->svg.get() : nullptr;
        if (!svg || !svg->handle) return;
        if (ringScanned && svg == ringSvgSeen) return;
        ringScanned = true;
        ringSvgSeen = svg;
        if (parent != mw) return;
        rack::math::Vec c = box.getCenter();
        for (const PanelRing& pr : panelRings(svg, sp->fb)) {
            if (std::fabs(pr.cx - c.x) > 2.f || std::fabs(pr.cy - c.y) > 2.f) continue;
            ringR = pr.r;
            ringW = pr.w;
        }
        if (ringR < 0.f && mw->model && ringTickOnly(mw->model->slug)) {
            ringR = 0.5f * box.size.x + rack::mm2px(0.48f);
            ringW = rack::mm2px(0.5f);
        }
    }

    void onAdd(const AddEvent& e) override {
        rack::app::SvgKnob::onAdd(e);
        ringScan();
    }
    void draw(const DrawArgs& args) override {
        rack::app::SvgKnob::draw(args);
        ringScan();
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        rack::app::SvgKnob::drawLayer(args, layer);
        if (layer != 1 || ringR <= 0.f) return;
        rack::engine::ParamQuantity* pq = getParamQuantity();
        float v = pq ? rack::math::clamp(pq->getScaledValue(), 0.f, 1.f) : 0.5f;
        float cx = 0.5f * box.size.x, cy = 0.5f * box.size.y;
        float a0 = (float) M_PI * 0.75f, a1 = (float) M_PI * 2.25f;
        nvgLineCap(args.vg, NVG_ROUND);
        nvgStrokeWidth(args.vg, ringW);
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, ringR, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, nvgRGBA(0xff, 0x7a, 0x00, 56));
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, ringR, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, nvgRGB(0xff, 0x7a, 0x00));
            nvgStroke(args.vg);
        }
    }
};
template <int K>
struct GraySnapKnob : GrayKnob<K> {
    GraySnapKnob() { this->snap = true; }
};

}

using NztGK_T = nztgk::GrayKnob<0>;
using NztGK_S = nztgk::GrayKnob<1>;
using NztGK_M = nztgk::GrayKnob<2>;
using NztGK_L = nztgk::GrayKnob<3>;
using NztGK_B = nztgk::GrayKnob<4>;
using NztGK_H = nztgk::GrayKnob<5>;
using NztGK_MSnap = nztgk::GraySnapKnob<2>;
