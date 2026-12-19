#pragma once
// SynTHBloK OLED look (first used on MATRIX-DUO): amber text on dark brown, thin amber outline,
// faint divider lines, lit cells orange (RUN: green) with dark ink. Reuse these so every module's
// displays and display buttons match.
//
// Design rules:
//  - a display is oled::box() (2 px corners, 0.8 px outline at amber alpha 80), inset 1.5 mm from a
//    section's edge; it draws in the lit layer (drawLayer 1), so it glows in a dark room
//  - info OLED: one line per item, rows kRow (4.4 mm) tall, divided by oled::divider(); dim 6 px names,
//    amber 7.5 px values (8 px for the headline, e.g. BPM); text inset 4 px; clickable values step
//    forward on click / scroll up, back on right-click / scroll down
//  - MIDI rows: oled::midiLine() ("IN" / "OUT" + device), click = oled::midiMenu()
//  - buttons inside a display: oled::Cell ParamWidgets laid over the box (so tooltips and param menus
//    still work), 4.4 mm tall, 0.9 mm row gap, 1 mm column gap, 2 mm side padding, 6.5 px labels
//    (6 px in tight stacks). A button-only panel is oled::Box with Cells on it; size it to the
//    controls beside it (e.g. as tall as a knob's ring)
#include "plugin.hpp"
#include <string>
#include <cmath>
#include <algorithm>

namespace oled {

static const float kRow = 4.4f;      // info line height, mm
static const float kCellH = 4.4f;    // button cell height, mm

// BACKDROP RECOLOUR step 2 (Nov 20 2026): BACKDROP can hand every NoiZee ToyZ screen its theme colour (off: the usual amber)
struct Theme { bool on = false; float r = 1.f, g = 0.745f, b = 0.353f; float rot = 0.f, sat = 1.f; };   // (BLOX THEMES: rot / sat)
inline Theme& theme() { static Theme t; return t; }
inline NVGcolor accent(int a) { const Theme& t = theme(); return nvgRGBA((int) (t.r * 255.f), (int) (t.g * 255.f), (int) (t.b * 255.f), a); }
// BLOX THEMES (Nov 20 2026): BLOX's colour turn (themes.js nzShiftRGB): hue + rot, saturation x sat; near-greys stay
inline NVGcolor shift(NVGcolor c) {
    return c;   // (Dec 17 2026) the theme now turns colours where they are drawn (plugin.hpp nztAccent hooks), in both libraries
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
// PAD COLOURS (Dec 12 2026, Nick: the FX OLED in the MTX units "use these colors"): while a PadPal scope is open the OLED
// draws in the pad palette: cream #ffcb8c text, bright orange #ff8c00 lit (FX ON too, not green), brown #774911 off segments
inline bool& padPal() { static bool p = false; return p; }
struct PadPal { bool was; PadPal(bool on = true) : was(padPal()) { if (on) padPal() = true; } ~PadPal() { padPal() = was; } };
inline NVGcolor palMap(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    if (padPal()) {
        if ((r == 255 && g == 180 && b == 90) || (r == 255 && g == 190 && b == 90)) return nvgRGBA(0xff, 0xcb, 0x8c, a);
        if (r == 255 && g == 112 && b == 15) return nvgRGBA(0xff, 0x8c, 0x00, a);
        if (r == 46 && g == 29 && b == 10) return nvgRGBA(0x3c, 0x25, 0x09, a);   // the brown at half strength (unlit meter segments)
    }
    return nvgRGBA(r, g, b, a);
}
// (BLOX THEMES on the MTX parts) colour makers that follow the BACKDROP theme
inline NVGcolor tRGB(unsigned char r, unsigned char g, unsigned char b) { return shift(palMap(r, g, b, 255)); }
inline NVGcolor tRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { return shift(palMap(r, g, b, a)); }
inline NVGcolor amber(int a = 255) { return shift(palMap(255, 190, 90, a)); }
inline NVGcolor dim() { return shift(palMap(255, 190, 90, 185)); }   // polish Nov 29 2026: alpha 130 -> 185 = 3.75 -> 6.6:1 on the OLED body
inline NVGcolor green() { return shift(padPal() ? nvgRGBA(0xff, 0x8c, 0x00, 255) : nvgRGBA(120, 230, 90, 255)); }
inline NVGcolor outline(int a = 80) { return shift(palMap(255, 180, 90, a)); }
inline NVGcolor litFill() { return shift(palMap(255, 112, 15, 235)); }
inline NVGcolor offFill() { return shift(padPal() ? nvgRGBA(0x2a, 0x1a, 0x06, 255) : nvgRGBA(40, 25, 8, 255)); }
inline NVGcolor ink() { return nvgRGBA(20, 10, 2, 255); }

// The display body.
inline void box(const widget::Widget::DrawArgs& args, float W, float H, NVGcolor stroke = outline(), float strokeW = 0.8f) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
    nvgFillColor(args.vg, nvgRGBA(14, 9, 3, 255));
    nvgFill(args.vg);
    nvgStrokeWidth(args.vg, strokeW);
    nvgStrokeColor(args.vg, stroke);
    nvgStroke(args.vg);
}

// Faint divider line (add to the current path, stroke with dividerStroke()).
inline void divider(const widget::Widget::DrawArgs& args, float x0, float y0, float x1, float y1) {
    nvgMoveTo(args.vg, x0, y0);
    nvgLineTo(args.vg, x1, y1);
}
inline void dividerStroke(const widget::Widget::DrawArgs& args) {
    nvgStrokeColor(args.vg, outline(40));
    nvgStrokeWidth(args.vg, 0.6f);
    nvgStroke(args.vg);
}

// One MIDI line: dim title, then the device (the preview name in the module browser). Font must be set.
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

// The port menu a MIDI line opens.
// The MTX header title, as on MTX-ECHO / MTX-DRUM: "SynTHBloK" in white, the module's name in spaced orange under it,
// left at 8.5 mm (Nick, Nov 12 2026: every new module's faceplate title matches the others)
inline void mtxTitle(NVGcontext* vg, const char* name) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFontSize(vg, 11.f);
    nvgTextLetterSpacing(vg, 0.f);
    nvgFillColorRaw(vg, nztHdrTitle(nvgRGB(0xff, 0xff, 0xff)));   // LIGHT PANEL: the first mock-up's light header, title near-black
    nvgText(vg, mm2px(11.5f), mm2px(3.5f), "SynTHBloK", NULL);   // polish Nov 29 2026: 8.5 -> 11.5 mm, clear of VCV's top-left screw spot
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

// A bare display for Cells to sit on.
struct Box : TransparentWidget {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer == 1) oled::box(args, box.size.x, box.size.y);
        Widget::drawLayer(args, layer);
    }
};

// A button cell drawn in the lit layer. setTo >= 0: a press sets that value (lit while it holds it:
// view / mode selectors); else latch toggles, or momentary (1 while held, so SchmittTriggers see a
// press). green = lit green (RUN). jack: a patched input shows a dot; flash: lit while *flash > 0.
// (Dec 3 2026) stateId >= 0: the button shows that param and its own param is momentary; the module toggles stateId
// on each press, so a MIDI-MAP'd controller button starts / stops RUN (a held CC no longer means "run while held").
struct StateRedirect { int stateId = -1; };
struct Cell : app::ParamWidget, StateRedirect {
    Module* module = NULL;
    const char* label = "";
    int setTo = -1;
    bool latch = false, green = false;
    bool padPal = false;   // (Dec 12 2026) draw in the pad palette (the FORGE FX OLED's cells)
    int jack = -1;
    const float* flash = NULL;
    float fontSize = 6.5f;
    bool keyTint = false;   // (Dec 18 2026) drawn as a colour key in keyCol (nztColourKey)
    NVGcolor keyCol = nvgRGB(0xff, 0x8c, 0x00);
    bool lit() {
        ParamQuantity* pq = getParamQuantity();
        if (!module || !pq) return setTo == 0 || green;
        if (flash && *flash > 0.f) return true;
        if (stateId >= 0) return module->params[stateId].getValue() > 0.5f;   // (Dec 3 2026: RUN shows its state)
        if (setTo >= 0) return (int)std::round(pq->getValue()) == setTo;
        return pq->getValue() > 0.5f;
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        PadPal pal(padPal);
        bool on = lit();
        if (nztTransportKey(args, box.size, label, on, fontSize, module && jack >= 0 && module->inputs[jack].isConnected())) return;   // TRANSPORT KEYS (Dec 18 2026)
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
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP / MIDI-CAT learn (Dec 3 2026, RdUi's fix): this click skips ParamWidget::onButton, which is where Rack does it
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


// (Dec 3 2026) Point every RUN button of a module widget at its momentary proxy param (see StateRedirect).
inline int redirectRun(app::ModuleWidget* mw, int runId, int proxyId) {
    int n = 0;
    for (app::ParamWidget* pw : mw->getParams())
        if (pw->paramId == runId)
            if (StateRedirect* r = dynamic_cast<StateRedirect*>(pw)) { pw->paramId = proxyId; r->stateId = runId; pw->initParamQuantity(); n++; }
    return n;
}
} // namespace oled
