#pragma once

#include "plugin.hpp"
#include "OledUi.hpp"
#include <cmath>
#include <string>

namespace {

static const int kJamBright[8] = {23, 19, 15, 11, 7, 7, 6, 7};
static const int kJamDim[8] = {21, 17, 13, 9, 5, 4, 4, 4};
static const int kJamWhite = 71;

enum JamButtonCC {
    CC_SONG = 16, CC_CLEAR = 19, CC_DUPLICATE = 20,
    CC_UP = 21, CC_LEFT = 22, CC_RIGHT = 23, CC_DOWN = 24,
    CC_PLAY = 112, CC_REC = 113, CC_PREV = 114, CC_NEXT = 115,
    CC_TEMPO = 116, CC_GRID = 117, CC_SOLO = 118, CC_MUTE = 119
};
static const int kBtnCC[] = {CC_SONG, CC_CLEAR, CC_DUPLICATE, CC_UP, CC_LEFT, CC_RIGHT, CC_DOWN,
                             CC_PLAY, CC_REC, CC_PREV, CC_NEXT, CC_TEMPO, CC_GRID, CC_SOLO, CC_MUTE};
static const int kNumBtn = sizeof(kBtnCC) / sizeof(kBtnCC[0]);

static const int kBtnNote[][2] = {{91, CC_PREV}, {92, CC_NEXT}, {93, CC_TEMPO}, {94, CC_PLAY}, {95, CC_REC}};
static int btnNoteFor(int cc) {
    for (auto& n : kBtnNote) if (n[1] == cc) return n[0];
    return -1;
}

static const int kKnobFirstCC = 42, kKnobLastCC = 45, kKnobPushCC = 46;
static const int kKnobLed = 88 + kNumBtn;
static const int kNumLed = kKnobLed + 1;

static const NVGcolor kPatColor[8] = {
    oled::tRGB(0xff, 0xd7, 0x14), oled::tRGB(0xff, 0xb0, 0x00), oled::tRGB(0xff, 0x8c, 0x00), oled::tRGB(0xff, 0x6a, 0x00),
    oled::tRGB(0xf0, 0x40, 0x00), oled::tRGB(0xcc, 0x1a, 0x00), oled::tRGB(0x99, 0x00, 0x00), oled::tRGB(0x5c, 0x00, 0x00)};

static const NVGcolor kPatOnColor[8] = {
    oled::tRGB(0xff, 0xd7, 0x14), oled::tRGB(0xff, 0xb0, 0x00), oled::tRGB(0xff, 0x8c, 0x00), oled::tRGB(0xff, 0x6a, 0x00),
    oled::tRGB(0xf0, 0x40, 0x00), oled::tRGB(0xcc, 0x1a, 0x00), oled::tRGB(0xb3, 0x17, 0x00), oled::tRGB(0xc2, 0x1a, 0x00)};
static const NVGcolor kIdle = nvgRGB(0x1c, 0x1c, 0x1c);

static const NVGcolor kPatInk[8] = {
    oled::tRGB(0xff, 0xd7, 0x14), oled::tRGB(0xff, 0xb0, 0x00), oled::tRGB(0xff, 0x8c, 0x00), oled::tRGB(0xff, 0x6a, 0x00),
    oled::tRGB(0xff, 0x5a, 0x1e), oled::tRGB(0xff, 0x38, 0x14), oled::tRGB(0xff, 0x2d, 0x24), oled::tRGB(0xff, 0x26, 0x4e)};
static inline NVGcolor patInk(int i, bool sel) {
    if (!sel) return kPatInk[i];
    return i >= 5 ? oled::tRGB(0xff, 0xf4, 0xe8) : oled::tRGB(0x10, 0x10, 0x10);
}

static void drawColorButton(const widget::Widget::DrawArgs& args, Vec size, int i, bool sel, char ch, float fontSize) {
    NVGcolor col = sel ? kPatOnColor[i] : kPatColor[i];
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.4f);
    nvgFillColor(args.vg, sel ? col : kIdle);
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, col);
    nvgStrokeWidth(args.vg, sel ? 1.2f : 0.8f);
    nvgStroke(args.vg);
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!ch || !font) return;
    char label[2] = {ch, 0};
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, patInk(i, sel));
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
}

struct JRandBtn : app::ParamWidget {
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        ParamQuantity* pq = getParamQuantity();
        bool held = pq && pq->getValue() > 0.5f;
        NVGcolor g = oled::tRGB(120, 230, 90);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.4f);
        nvgFillColor(args.vg, held ? g : kIdle);
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, g);
        nvgStrokeWidth(args.vg, held ? 1.2f : 0.8f);
        nvgStroke(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 6.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, held ? oled::tRGB(0x10, 0x10, 0x10) : g);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, "RAND", NULL);
    }

    json_t* undoOld = NULL;
    int undoWait = -1;
    ~JRandBtn() { if (undoOld) json_decref(undoOld); }
    void step() override {
        ParamWidget::step();
        if (undoWait > 0) { undoWait--; return; }
        if (undoWait == 0) {
            undoWait = -1;
            Module* m = module;
            if (m && undoOld) {
                history::ModuleChange* h = new history::ModuleChange;
                h->name = "Random grooves";
                h->moduleId = m->id;
                h->oldModuleJ = undoOld;
                h->newModuleJ = m->toJson();
                APP->history->push(h);
                undoOld = NULL;
            }
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);
            if (module) { if (undoOld) json_decref(undoOld); undoOld = module->toJson(); undoWait = -1; }
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
            if (undoOld) undoWait = 3;
        }
    }

    static JRandBtn* create(float x, float y, Module* module, int param) {
        JRandBtn* b = createParam<JRandBtn>(mm2px(Vec(x - 3.3f, y)), module, param);
        b->box.size = mm2px(Vec(6.6f, 6.6f));
        return b;
    }
};

struct JMidiDisplay : TransparentWidget {
    midi::Port* in = NULL;
    midi::Port* out = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillColor(args.vg, oled::tRGBA(14, 9, 3, 255));
        nvgFill(args.vg);
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, 5.f, H * 0.5f);
        nvgLineTo(args.vg, W - 5.f, H * 0.5f);
        nvgStrokeWidth(args.vg, 0.6f);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 40));
        nvgStroke(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            nvgScissor(args.vg, 0, 0, W, H);
            nvgFontFaceId(args.vg, font->handle);
            drawPort(args, in, "MIDI IN", 0.f, W, H * 0.5f);
            drawPort(args, out, "MIDI OUT", H * 0.5f, W, H * 0.5f);
            nvgResetScissor(args.vg);
        }
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.5f, 0.5f, W - 1.f, H - 1.f, 2.f);
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 80));
        nvgStroke(args.vg);
    }
    void drawPort(const DrawArgs& args, midi::Port* port, const char* title, float y, float W, float h) {
        std::string drv = "", dev = "(no device)";
        if (port) {
            if (midi::Driver* d = port->getDriver()) drv = d->getName();
            if (port->getDeviceId() >= 0) dev = port->getDeviceName(port->getDeviceId());
        } else dev = "Maschine Jam - 1";
        NVGcolor dim = oled::tRGBA(255, 190, 90, 130);
        nvgFontSize(args.vg, 6.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, dim);
        nvgText(args.vg, 5.f, y + h * 0.3f, title, NULL);
        nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgText(args.vg, W - 5.f, y + h * 0.3f, drv.c_str(), NULL);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::tRGBA(255, 190, 90, 255));
        nvgText(args.vg, 5.f, y + h * 0.68f, dev.c_str(), NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            midi::Port* port = e.pos.y < box.size.y * 0.5f ? in : out;
            if (port) {
                ui::Menu* menu = createMenu();
                menu->addChild(createMenuLabel(port == in ? "MIDI IN port" : "MIDI OUT port"));
                appendMidiMenu(menu, port);
            }
            e.consume(this);
        }
    }
};

struct JLabel : TransparentWidget {
    std::string text;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 7.f);
        nvgTextLetterSpacing(args.vg, 0.6f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::tRGB(0xbb, 0xbb, 0xbb));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, text.c_str(), NULL);
    }
};

template <class M>
struct JAmberBtn : app::ParamWidget, oled::StateRedirect {
    M* jam = NULL;
    const char* label = "";
    bool latch = false, green = false;
    int jack = -1;
    float fontSize = 8.f;
    JAmberBtn() { box.size = mm2px(Vec(10.25f, 6.f)); }
    bool jackPatched() { return jam && jack >= 0 && jam->inputs[jack].isConnected(); }
    bool lit() {
        if (!jam) return green;
        if (jack == M::RESET_INPUT && jam->resetFlash > 0.f) return true;
        if (stateId >= 0) return jam->params[stateId].getValue() > 0.5f;
        ParamQuantity* pq = getParamQuantity();
        return pq && pq->getValue() > 0.5f;
    }
    void draw(const DrawArgs& args) override {
        bool on = lit();
        NVGcolor onFill = green ? oled::tRGBA(120, 230, 90, 235) : oled::tRGBA(255, 112, 15, 235);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.4f);
        nvgFillColor(args.vg, on ? onFill : oled::tRGBA(40, 25, 8, 255));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, on ? 255 : 120));
        nvgStrokeWidth(args.vg, on ? 1.2f : 0.8f);
        nvgStroke(args.vg);
        if (jackPatched()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, box.size.x - 2.6f, 2.6f, 1.3f);
            nvgFillColor(args.vg, on ? oled::tRGBA(20, 10, 2, 255) : oled::tRGBA(255, 190, 90, 255));
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? oled::tRGBA(20, 10, 2, 255) : oled::tRGBA(255, 190, 90, 255));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, label, NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(latch && stateId < 0 ? (pq->getValue() > 0.5f ? 0.f : 1.f) : 1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if ((!latch || stateId >= 0) && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

template <class M>
struct JKnobRing : TransparentWidget {
    M* module = NULL;
    int param = M::KNOB_PARAM;
    JKnobRing() { box.size = mm2px(Vec(19.f, 19.f)); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float v = module ? module->params[param].getValue() : 0.6f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - 2.f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 40));
        nvgStrokeWidth(args.vg, 2.f);
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, oled::tRGBA(255, 112, 15, 235));
            nvgStrokeWidth(args.vg, 2.f);
            nvgStroke(args.vg);
        }
    }
};

template <class M>
struct JLoopArrow : app::ParamWidget {
    M* mod = NULL;
    int dir = 1;
    int maxLen = 8;
    float flash = 0.f;
    void draw(const DrawArgs& args) override {
        float W = box.size.x, H = box.size.y;
        bool on = flash > 0.f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.4f);
        nvgFillColor(args.vg, on ? oled::tRGBA(255, 112, 15, 235) : oled::tRGBA(40, 25, 8, 255));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, on ? 255 : 120));
        nvgStrokeWidth(args.vg, on ? 1.2f : 0.8f);
        nvgStroke(args.vg);
        float cx = W * 0.5f, cy = H * 0.5f, s = std::min(W, H) * 0.22f;
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, cx, cy - dir * s);
        nvgLineTo(args.vg, cx + s * 1.2f, cy + dir * s);
        nvgLineTo(args.vg, cx - s * 1.2f, cy + dir * s);
        nvgClosePath(args.vg);
        nvgFillColor(args.vg, on ? oled::tRGBA(20, 10, 2, 255) : oled::tRGBA(255, 190, 90, 255));
        nvgFill(args.vg);
        flash = std::max(0.f, flash - 0.1f);
        ParamWidget::draw(args);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            mmPress();
            flash = 1.f;
            e.consume(this);
        }
    }
    void mmPress() { if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); } }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

template <class M>
struct JLoopDisplay : OpaqueWidget {
    M* module = NULL;
    int maxLen = 8;
    int len() { return module ? clamp((int)module->params[M::LEN_PARAM].getValue(), 1, maxLen) : 6; }
    int half() { return (maxLen > 8 && module && module->step >= 8) ? 8 : 0; }
    void draw(const DrawArgs& args) override {
        NztKeepDark keepDark;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillColor(args.vg, oled::tRGBA(14, 9, 3, 255));
        nvgFill(args.vg);
        int n = len();
        int step = module ? module->step : 2;
        bool run = module ? module->running : true;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        float top = 2.f;
        if (font) {
            char b[4]; snprintf(b, sizeof b, "%d", n);
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 11.f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
            nvgFillColor(args.vg, oled::tRGBA(255, 190, 90, 255));
            nvgText(args.vg, W * 0.5f, top, b, NULL);
            top += 12.f;
        }

        float ch = (H - top - 2.f) / 8.f;
        int off = half();
        for (int i = 0; i < 8; i++) {
            bool in = i + off < n, head = run && step == i + off;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 3.f, top + i * ch + 0.6f, W - 6.f, ch - 1.2f, 0.8f);
            nvgFillColor(args.vg, head ? oled::tRGBA(255, 255, 255, 235) : in ? oled::tRGBA(255, 112, 15, 220) : oled::tRGBA(40, 25, 8, 255));
            nvgFill(args.vg);
        }
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.5f, 0.5f, W - 1.f, H - 1.f, 2.f);
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 80));
        nvgStroke(args.vg);
    }

    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            float top = 14.f, ch = (box.size.y - top - 2.f) / 8.f;
            if (module && e.pos.y >= top) {
                int i = clamp((int)((e.pos.y - top) / ch), 0, 7);

                module->paramQuantities[M::LEN_PARAM]->setValue((float)(i + 1 + half()));
            }
            e.consume(this);
        }
    }
};

}
