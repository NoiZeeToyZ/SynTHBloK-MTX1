#pragma once

#include "plugin.hpp"

static const char* const BOLDFONT_LICENCE = "res/fonts/DejaVu-LICENSE.txt";

inline std::shared_ptr<window::Font> boldFont() {
    return APP->window->loadFont(asset::plugin(pluginInstance, "res/fonts/DejaVuSans-Bold.ttf"));
}

inline void drawSectionHeader(NVGcontext* vg, float x, float y, const char* s, float size) {
    nvgSave(vg);
    std::shared_ptr<window::Font> b = boldFont();
    nvgFontSize(vg, size * 1.22f);
    nvgFillColor(vg, nvgRGB(0xec, 0xec, 0xec));
    if (b && b->handle >= 0) {
        nvgFontFaceId(vg, b->handle);
        nvgText(vg, x, y, s, NULL);
    } else {
        nvgText(vg, x - 0.125f, y, s, NULL);
        nvgText(vg, x + 0.125f, y, s, NULL);
    }
    nvgRestore(vg);
}

#include "NztTitleFont.hpp"
