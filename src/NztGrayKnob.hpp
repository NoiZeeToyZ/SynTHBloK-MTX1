#pragma once
// GRAY KNOBS (Dec 7 2026). v2, Nick: "what I'd really like is a grey version of the black one I was using ... the middle
// one": every round knob on his modules is VCV's own round knob (RoundSmall/Round/RoundLarge/RoundBig/RoundHugeBlackKnob)
// recoloured GRAY at load time: body #808083, cap gradient #929295 -> #8a8a8d, rim shade #5e5e62, the cap's dark facets
// softened (opacity 0.5 -> 0.2); the white pointer and highlights stay. Trimpot spots get the same gray round knob at the
// Trimpot's size. The art is read from Rack's own res/ComponentLibrary and recoloured in memory (no extra res/ files).
// Licence note: VCV's ComponentLibrary art, recoloured: fine for the free plugin and for paid sales through the VCV Library;
// selling outside the Library needs VCV's permission (told Nick Dec 7 2026).
// Same knob on the dark and the light face. Mock-up: "Gray version of the black knob.png" (approved).
#include <rack.hpp>
#include <fstream>
#include <memory>
#include <regex>
#include <sstream>
#include <string>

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
    replaceAll(t, "<path opacity=\"0.5\" d=", "<path opacity=\"0.2\" d=");   // the cap's dark facets, softer on gray
    return t;
}

// 0 = Trimpot spot (the small round knob drawn at the Trimpot's 17.86 px), 1..5 = RoundSmall / Round / RoundLarge / RoundBig / RoundHuge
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
    if (k == 0) {   // shrink to the Trimpot's size (the svg has a viewBox, so only the outer size changes)
        t = std::regex_replace(t, std::regex("width=\"[0-9.]+px\""), "width=\"17.85552px\"", std::regex_constants::format_first_only);
        t = std::regex_replace(t, std::regex("height=\"[0-9.]+px\""), "height=\"17.85552px\"", std::regex_constants::format_first_only);
    }
    c = std::make_shared<rack::window::Svg>();
    if (!t.empty()) c->loadString(t);
    return c;
}

template <int K>
struct GrayKnob : rack::app::SvgKnob {
    rack::widget::SvgWidget* bg;
    GrayKnob() {
        float a = (K == 0 ? 0.75f : 0.83f) * (float) M_PI;   // turning range unchanged (Trimpot +-0.75 pi, round knobs +-0.83 pi)
        minAngle = -a;
        maxAngle = a;
        bg = new rack::widget::SvgWidget;
        fb->addChildBelow(bg, tw);
        setSvg(knobSvg(K, false));
        bg->setSvg(knobSvg(K, true));
    }
};
template <int K>
struct GraySnapKnob : GrayKnob<K> {
    GraySnapKnob() { this->snap = true; }
};

}  // namespace nztgk

using NztGK_T = nztgk::GrayKnob<0>;            // was Trimpot
using NztGK_S = nztgk::GrayKnob<1>;            // was RoundSmallBlackKnob
using NztGK_M = nztgk::GrayKnob<2>;            // was RoundBlackKnob
using NztGK_L = nztgk::GrayKnob<3>;            // was RoundLargeBlackKnob
using NztGK_B = nztgk::GrayKnob<4>;            // was RoundBigBlackKnob
using NztGK_H = nztgk::GrayKnob<5>;            // was RoundHugeBlackKnob
using NztGK_MSnap = nztgk::GraySnapKnob<2>;    // was RoundBlackSnapKnob
