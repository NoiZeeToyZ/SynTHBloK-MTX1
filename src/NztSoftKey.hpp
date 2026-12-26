#pragma once
#include "plugin.hpp"

namespace nztsoft {

struct Key {
    bool born = false;
    float press = 0.f, glow = 0.f;
    double until = -100.0;

    static NVGcolor dim(NVGcolor c, float k) {
        NVGcolor o = nvgRGBf(std::min(1.f, c.r * k), std::min(1.f, c.g * k), std::min(1.f, c.b * k));
        o.a = c.a;
        return o;
    }
    static NVGcolor black(float a) { return nvgRGBAf(0.f, 0.f, 0.f, a); }
    static bool held(widget::Widget* w) {
        return APP->event && APP->event->draggedWidget == w && APP->event->dragButton == GLFW_MOUSE_BUTTON_LEFT;
    }
    static void fill(NVGcontext* vg, float x, float y, float w, float h, float r, NVGpaint p) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, r);
        nvgFillPaint(vg, p);
        nvgFill(vg);
    }
    void run(widget::Widget* w, float lit, bool down = false) {
        const double now = system::getTime();
        if (held(w) || down) until = std::max(until, now + 0.07);
        const float p = now < until ? 1.f : 0.f;
        if (!born) { born = true; press = p; glow = lit; return; }
        const float dt = clamp((float) APP->window->getLastFrameDuration(), 0.001f, 0.1f);
        press += (p - press) * (1.f - std::exp(-dt / (p > press ? 0.012f : 0.035f)));
        glow += (lit - glow) * (1.f - std::exp(-dt / (lit > glow ? 0.008f : 0.04f)));
        if (std::fabs(p - press) < 0.004f) press = p;
        if (std::fabs(lit - glow) < 0.004f) glow = lit;
    }
    float dip() const { return 0.65f * press; }
    void paint(NVGcontext* vg, Vec s, NVGcolor base, NVGcolor bright, float r = 2.f) {
        NztAccentOff off;
        const float y = dip(), w = s.x, h = s.y - 0.25f * press, k = 1.f - 0.2f * press;
        const float z = clamp(std::min(s.x, s.y) / 18.f, 0.6f, 1.f);
        const float f = (3.4f - 1.6f * press) * z, d = (0.8f - 0.4f * press) * z;
        nvgBeginPath(vg);
        nvgRect(vg, -f, -f, w + 2.f * f, s.y + 2.f * f + 1.f);
        nvgFillPaint(vg, nvgBoxGradient(vg, 0.f, y + d, w, h, r, f, black(0.40f - 0.1f * press), black(0.f)));
        nvgFill(vg);
        if (glow > 0.f) {
            NVGcolor a = bright, b = bright;
            a.a = 0.5f * glow;
            b.a = 0.f;
            const float g = 6.f * z;
            nvgBeginPath(vg);
            nvgRect(vg, -g, -g, w + 2.f * g, h + 2.f * g);
            nvgFillPaint(vg, nvgBoxGradient(vg, 0.f, y, w, h, 2.f, g, a, b));
            nvgFill(vg);
        }
        if (glow < 1.f) fill(vg, 0.f, y, w, h, r, nvgLinearGradient(vg, 0.f, y, 0.f, y + h, dim(base, 1.18f * k), dim(base, 1.02f * k)));
        if (glow > 0.f) {
            NVGcolor a = dim(bright, 1.03f), b = dim(bright, 0.88f);
            a.a = b.a = glow;
            fill(vg, 0.f, y, w, h, r, nvgBoxGradient(vg, w * 0.2f, y + h * 0.3f, w * 0.6f, h * 0.4f, h * 0.18f, h * 0.7f, a, b));
        }
        fill(vg, 0.f, y, w, h, r, nvgBoxGradient(vg, 0.3f, y - 0.8f, w - 0.6f, h + 0.1f, r, 1.6f, black(0.f), black(0.42f - 0.2f * glow)));
    }
};

inline NVGcolor soft(NVGcolor col, float t) { return nvgLerpRGBA(nvgRGB(0x2e, 0x2e, 0x30), col, t); }
inline NVGcolor hot(NVGcolor col, float t = 0.15f) { return nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), t); }
inline NVGcolor inkOn(NVGcolor col) {
    return 0.3f * col.r + 0.59f * col.g + 0.11f * col.b > 0.4f ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8);
}
inline void text(NVGcontext* vg, float x, float y, float size, NVGcolor c, const char* s, float maxW = 0.f, int align = NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!s || !s[0] || !font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    if (maxW > 0.f) {
        float w = nvgTextBounds(vg, 0.f, 0.f, s, NULL, NULL);
        if (w > maxW) nvgFontSize(vg, size * maxW / w);
    }
    nvgTextAlign(vg, align);
    nvgFillColorRaw(vg, c);
    nvgText(vg, x, y, s, NULL);
}
inline void dot(NVGcontext* vg, float x, float y, NVGcolor c) {
    nvgBeginPath(vg);
    nvgCircle(vg, x, y, 1.1f);
    nvgFillColorRaw(vg, c);
    nvgFill(vg);
}
inline void face(NVGcontext* vg, widget::Widget* w, Key& k, NVGcolor col, bool on, const char* label, float fs, float softness = 0.28f, bool jackOn = false, bool down = false) {
    NztAccentOff off;
    k.run(w, on ? 1.f : 0.f, down);
    k.paint(vg, w->box.size, soft(col, softness), hot(col));
    NVGcolor ink = on ? inkOn(col) : hot(col, 0.2f);
    if (jackOn) dot(vg, w->box.size.x - 2.6f, 2.6f + k.dip(), ink);
    text(vg, w->box.size.x * 0.5f, w->box.size.y * 0.5f + k.dip(), fs, ink, label, w->box.size.x - 2.5f);
}
inline void plain(NVGcontext* vg, widget::Widget* w, Key& k, NVGcolor acc, bool on, const char* label, float fs, bool jackOn = false, bool down = false) {
    NztAccentOff off;
    k.run(w, on ? 1.f : 0.f, down);
    k.paint(vg, w->box.size, nvgRGB(0x2c, 0x2c, 0x2f), acc);
    NVGcolor ink = on ? nvgRGB(0x14, 0x0a, 0x02) : nvgRGB(0xd0, 0xd0, 0xd0);
    if (jackOn) dot(vg, w->box.size.x - 2.6f, 2.6f + k.dip(), ink);
    text(vg, w->box.size.x * 0.5f, w->box.size.y * 0.5f + k.dip(), fs, ink, label, w->box.size.x - 2.5f);
}
inline void bank(NVGcontext* vg, widget::Widget* w, Key& k, int n, bool on, const char* label, float fs, bool down = false) {
    NztAccentOff off;
    NVGcolor col = nztBankCol(n);
    k.run(w, on ? 1.f : 0.f, down);
    k.paint(vg, w->box.size, soft(col, 0.28f), hot(col, 0.18f));
    text(vg, w->box.size.x * 0.5f, w->box.size.y * 0.5f + k.dip(), fs, on ? (n < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : nztBankInk(n), label);
}
inline void cap(NVGcontext* vg, Vec size, Key& k, NVGcolor col, bool on, const char* label, float fs, float softness = 0.28f, float r = 2.f) {
    NztAccentOff off;
    k.paint(vg, size, soft(col, softness), hot(col), r);
    text(vg, size.x * 0.5f, size.y * 0.5f + k.dip(), fs, on ? inkOn(col) : hot(col, 0.2f), label, size.x - 2.f);
}

}
