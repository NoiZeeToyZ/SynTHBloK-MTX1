#pragma once

#include "plugin.hpp"
#include <string>
#include <cmath>
#include <algorithm>

namespace oled {

static const float kRow = 4.4f;
static const float kCellH = 4.4f;

struct Theme { bool on = false; float r = 1.f, g = 0.745f, b = 0.353f; float rot = 0.f, sat = 1.f; };
inline Theme& theme() { static Theme t; return t; }
inline NVGcolor accent(int a) { const Theme& t = theme(); return nvgRGBA((int) (t.r * 255.f), (int) (t.g * 255.f), (int) (t.b * 255.f), a); }

inline NVGcolor shift(NVGcolor c) {
    return c;
    const Theme& t = theme();
    if (t.rot == 0.f && t.sat == 1.f) return c;
    float R = c.r, G = c.g, B = c.b, mx = std::max(R, std::max(G, B)), mn = std::min(R, std::min(G, B)), l = (mx + mn) * 0.5f, d = mx - mn;
    if (d < 0.04f) return c;
    float sv = l > 0.5f ? d / (2.f - mx - mn) : d / (mx + mn), h;
    if (mx == R) h = ((G - B) / d + (G < B ? 6.f : 0.f)) * 60.f; else if (mx == G) h = ((B - R) / d + 2.f) * 60.f; else h = ((R - G) / d + 4.f) * 60.f;
    h = std::fmod(std::fmod(h + t.rot, 360.f) + 360.f, 360.f); sv = std::min(1.f, sv * t.sat);
    float q = l < 0.5f ? l * (1.f + sv) : l + sv - l * sv, p = 2.f * l - q;
    auto f = [&](float k) { k = k - std::floor(k); return k < 1.f / 6.f ? p + (q - p) * 6.f * k : k < 0.5f ? q : k < 2.f / 3.f ? p + (q - p) * (2.f / 3.f - k) * 6.f : p; };
    return nvgRGBAf(f(h / 360.f + 1.f / 3.f), f(h / 360.f), f(h / 360.f - 1.f / 3.f), c.a);
}

inline bool& padPal() { static bool p = false; return p; }
struct PadPal { bool was; PadPal(bool on = true) : was(padPal()) { if (on) padPal() = true; } ~PadPal() { padPal() = was; } };
inline NVGcolor palMap(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    if (padPal()) {
        if ((r == 255 && g == 180 && b == 90) || (r == 255 && g == 190 && b == 90)) return nvgRGBA(0xff, 0xcb, 0x8c, a);
        if (r == 255 && g == 112 && b == 15) return nvgRGBA(0xff, 0x8c, 0x00, a);
        if (r == 46 && g == 29 && b == 10) return nvgRGBA(0x3c, 0x25, 0x09, a);
    }
    return nvgRGBA(r, g, b, a);
}

inline NVGcolor tRGB(unsigned char r, unsigned char g, unsigned char b) { return shift(palMap(r, g, b, 255)); }
inline NVGcolor tRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { return shift(palMap(r, g, b, a)); }
inline NVGcolor amber(int a = 255) { return shift(palMap(255, 190, 90, a)); }
inline NVGcolor dim() { return shift(palMap(255, 190, 90, 185)); }
inline NVGcolor green() { return shift(padPal() ? nvgRGBA(0xff, 0x8c, 0x00, 255) : nvgRGBA(120, 230, 90, 255)); }
inline NVGcolor outline(int a = 80) { return shift(palMap(255, 180, 90, a)); }
inline NVGcolor litFill() { return shift(palMap(255, 112, 15, 235)); }
inline NVGcolor offFill() { return shift(padPal() ? nvgRGBA(0x2a, 0x1a, 0x06, 255) : nvgRGBA(40, 25, 8, 255)); }
inline NVGcolor ink() { return nvgRGBA(20, 10, 2, 255); }

inline void box(const widget::Widget::DrawArgs& args, float W, float H, NVGcolor stroke = outline(), float strokeW = 0.8f) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
    nvgFillColor(args.vg, nvgRGBA(14, 9, 3, 255));
    nvgFill(args.vg);
    nvgStrokeWidth(args.vg, strokeW);
    nvgStrokeColor(args.vg, stroke);
    nvgStroke(args.vg);
}

inline void divider(const widget::Widget::DrawArgs& args, float x0, float y0, float x1, float y1) {
    nvgMoveTo(args.vg, x0, y0);
    nvgLineTo(args.vg, x1, y1);
}
inline void dividerStroke(const widget::Widget::DrawArgs& args) {
    nvgStrokeColor(args.vg, outline(40));
    nvgStrokeWidth(args.vg, 0.6f);
    nvgStroke(args.vg);
}

inline void midiLine(const widget::Widget::DrawArgs& args, midi::Port* port, const char* title, float y,
                     const char* preview = "Maschine Jam - 1") {
    std::string dev = "(no device)";
    if (port) { if (port->getDeviceId() >= 0) dev = port->getDeviceName(port->getDeviceId()); }
    else dev = preview;
    float yc = y + mm2px(kRow * 0.5f);
    nvgFontSize(args.vg, 6.f);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, dim());
    nvgText(args.vg, 4.f, yc, title, NULL);
    nvgFontSize(args.vg, 7.5f);
    nvgFillColor(args.vg, amber());
    nvgText(args.vg, mm2px(6.5f), yc, dev.c_str(), NULL);
}

inline void mtxTitle(NVGcontext* vg, const char* name) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFontSize(vg, 11.f);
    nvgTextLetterSpacing(vg, 0.f);
    nvgFillColorRaw(vg, nztHdrTitle(nvgRGB(0xff, 0xff, 0xff)));
    nvgText(vg, mm2px(11.5f), mm2px(3.5f), "SynTHBloK", NULL);
    nvgFontSize(vg, 10.f);
    nvgTextLetterSpacing(vg, 0.8f);
    nvgFillColor(vg, nztHdrOrange(shift(nvgRGB(0xff, 0x7a, 0x00))));
    nvgText(vg, mm2px(11.5f), mm2px(6.4f), name, NULL);
    nvgTextLetterSpacing(vg, 0.f);
}
inline void midiMenu(midi::Port* port, const char* title) {
    if (!port) return;
    ui::Menu* menu = createMenu();
    menu->addChild(createMenuLabel(title));
    appendMidiMenu(menu, port);
}

struct Box : TransparentWidget {
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer == 1) oled::box(args, box.size.x, box.size.y);
        Widget::drawLayer(args, layer);
    }
};

struct StateRedirect { int stateId = -1; };
struct Cell : app::ParamWidget, StateRedirect {
    Module* module = NULL;
    const char* label = "";
    int setTo = -1;
    bool latch = false, green = false;
    bool padPal = false;
    int jack = -1;
    const float* flash = NULL;
    float fontSize = 6.5f;
    bool keyTint = false;
    NVGcolor keyCol = nvgRGB(0xff, 0x8c, 0x00);
    bool lit() {
        ParamQuantity* pq = getParamQuantity();
        if (!module || !pq) return setTo == 0 || green;
        if (flash && *flash > 0.f) return true;
        if (stateId >= 0) return module->params[stateId].getValue() > 0.5f;
        if (setTo >= 0) return (int)std::round(pq->getValue()) == setTo;
        return pq->getValue() > 0.5f;
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        PadPal pal(padPal);
        bool on = lit();
        if (nztTransportKey(args, box.size, label, on, fontSize, module && jack >= 0 && module->inputs[jack].isConnected())) return;
        if (keyTint) { nztColourKey(args, box.size, keyCol, on, label, fontSize, module && jack >= 0 && module->inputs[jack].isConnected()); return; }
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, on ? (green ? oled::green() : litFill()) : offFill());
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, outline(on ? 255 : 110));
        nvgStrokeWidth(args.vg, 0.7f);
        nvgStroke(args.vg);
        if (module && jack >= 0 && module->inputs[jack].isConnected()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, W - 2.4f, 2.4f, 1.1f);
            nvgFillColor(args.vg, on ? ink() : amber());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? ink() : amber());
        nvgText(args.vg, W * 0.5f, H * 0.5f, label, NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            if (ParamQuantity* pq = getParamQuantity()) {
                if (setTo >= 0) pq->setValue((float)setTo);
                else pq->setValue(latch && stateId < 0 ? (pq->getValue() > 0.5f ? 0.f : 1.f) : 1.f);
            }
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (setTo < 0 && (!latch || stateId >= 0) && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

inline int redirectRun(app::ModuleWidget* mw, int runId, int proxyId) {
    int n = 0;
    for (app::ParamWidget* pw : mw->getParams())
        if (pw->paramId == runId)
            if (StateRedirect* r = dynamic_cast<StateRedirect*>(pw)) { pw->paramId = proxyId; r->stateId = runId; pw->initParamQuantity(); n++; }
    return n;
}
}
