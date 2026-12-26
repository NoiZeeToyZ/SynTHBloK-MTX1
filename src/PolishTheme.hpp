#pragma once

#include "BoldFont.hpp"
#undef nvgFillColor
#undef nvgStrokeColor
namespace oled {
using namespace ::oled;
inline NVGcolor grey(int v, int a = 255) { return nvgRGBA(v, v, v, a); }
inline NVGcolor acc(int a = 255) { return ::oled::shift(nvgRGBA(0xff, 0x7a, 0x00, a)); }
inline NVGcolor tRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    switch ((r << 16) | (g << 8) | b) {
        case 0x0e0903: return nvgRGBA(0x0f, 0x0f, 0x10, a);
        case 0xffbe5a: return grey(0xd6, a);
        case 0xffb45a: return grey(0xb4, a);
        case 0xff700f: case 0xff7814: case 0xffaa46: case 0x78e65a: case 0xff281e: case 0xffb03c: return acc(a);
        case 0x281908: return nvgRGBA(0x2c, 0x2c, 0x2e, a);
        case 0x2e1d0a: return nvgRGBA(0x3a, 0x3a, 0x3d, a);
        case 0x280c06: return nvgRGBA(0x1e, 0x1e, 0x20, a);
        case 0xff5a46: return grey(0x9a, a);
        case 0xeb321e: return grey(0, 0);
        case 0xfff0c8: return grey(0xff, a);
        case 0xff9632: return acc(a);
    }
    return nvgRGBA(r, g, b, a);
}
inline NVGcolor tRGB(unsigned char r, unsigned char g, unsigned char b) { return tRGBA(r, g, b, 255); }
inline NVGcolor amber(int a = 255) { return grey(0xd6, a); }
inline NVGcolor dim() { return grey(0x9a); }
inline NVGcolor green() { return acc(); }
inline NVGcolor outline(int a = 80) { return grey(0, 0); }
inline NVGcolor litFill() { return acc(); }
inline NVGcolor offFill() { return nvgRGB(0x2c, 0x2c, 0x2e); }
inline NVGcolor idle() { return nvgRGB(0x2a, 0x2a, 0x2d); }
inline NVGcolor ink() { return nvgRGBA(20, 10, 2, 255); }
inline void box(const widget::Widget::DrawArgs& args, float W, float H, NVGcolor stroke = outline(), float strokeW = 0.8f) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
    nvgFillColor(args.vg, nvgRGB(0x0f, 0x0f, 0x10));
    nvgFill(args.vg);
}
inline void dividerStroke(const widget::Widget::DrawArgs& args) {
    nvgStrokeColor(args.vg, grey(0xb4, 40));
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

struct Cell : ::oled::Cell {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
    bool raised = false;
#endif
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        bool on = lit();
#ifdef NZT_SOFT_KEYS
        if (raised) {
            const bool jackOn = module && jack >= 0 && module->inputs[jack].isConnected();
            if (keyTint) nztsoft::face(args.vg, this, key, keyCol, on, label, fontSize, 0.28f, jackOn);
            else if (const int kind = nztTransportKind(label)) nztsoft::face(args.vg, this, key, kind == 1 ? nvgRGB(0x40, 0xd9, 0x66) : nvgRGB(0xff, 0x33, 0x26), on, label, fontSize, 0.3f, jackOn);
            else nztsoft::plain(args.vg, this, key, acc(), on, label, fontSize, jackOn);
            return;
        }
#endif

        if (keyTint) { nztColourKey(args, box.size, keyCol, on, label, fontSize, module && jack >= 0 && module->inputs[jack].isConnected()); return; }

        if (nztTransportKey(args, box.size, label, on, fontSize, module && jack >= 0 && module->inputs[jack].isConnected())) return;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, on ? litFill() : offFill());
        nvgFill(args.vg);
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
};
}

static void ptColorButton(const widget::Widget::DrawArgs& args, Vec size, bool sel, const char* label, float fontSize) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 1.4f);
    nvgFillColor(args.vg, sel ? oled::acc() : oled::idle());
    nvgFill(args.vg);
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!label || !label[0] || !font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, fontSize);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, sel ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xbb, 0xbb, 0xbb));
    nvgText(args.vg, size.x * 0.5f, size.y * 0.5f, label, NULL);
}

struct PTTicks : TransparentWidget {
    float scale = 1.f;
    static PTTicks* create(Vec centreMm, float scale = 1.f) {
        PTTicks* t = new PTTicks;
        t->scale = scale;
        t->box.size = mm2px(Vec(13.f, 13.f).mult(scale));
        t->box.pos = mm2px(centreMm).minus(t->box.size.div(2.f));
        return t;
    }
    void draw(const DrawArgs& args) override {
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f;
        float r0 = mm2px(5.7f * scale), rLong = mm2px(6.4f * scale), rShort = mm2px(6.1f * scale);
        nvgStrokeWidth(args.vg, mm2px(0.28f));
        nvgLineCap(args.vg, NVG_ROUND);
        for (int i = 0; i <= 10; i++) {
            float a = (-135.f + 27.f * i) * (float) M_PI / 180.f;
            float s = std::sin(a), c = -std::cos(a);
            bool end = i == 0 || i == 10;
            float r1 = (end || i == 5) ? rLong : rShort;
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, cx + s * r0, cy + c * r0);
            nvgLineTo(args.vg, cx + s * r1, cy + c * r1);
            nvgStrokeColor(args.vg, end ? nvgRGB(0x8c, 0x8c, 0x8c) : nvgRGB(0x4a, 0x4a, 0x4a));
            nvgStroke(args.vg);
        }
    }
};

struct PTJack : SmallJack {};

struct PTOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);
        nvgBeginPath(a.vg);
        const float sw = mm2px(0.3f);
        nvgRoundedRect(a.vg, sw * 0.5f, sw * 0.5f, box.size.x - sw, box.size.y - sw, r);
        nvgStrokeColor(a.vg, nvgRGB(0xff, 0x7a, 0x00));
        nvgStrokeWidth(a.vg, sw);
        nvgStroke(a.vg);
    }
};
static void ptOutPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1) {
    PTOutPlate* p = createWidget<PTOutPlate>(mm2px(Vec(x0, y0)));
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
}

struct PTStageLight : GrayModuleLightWidget {
    PTStageLight() {
        bgColor = nvgRGB(0xd0, 0xd0, 0xd0);
        addBaseColor(nvgRGB(0xff, 0x7a, 0x00));
    }
    void step() override {
        MultiLightWidget::step();
        float b = 0.f;
        if (module) for (int i = 0; i < 3; i++) b = std::max(b, module->lights[firstLightId + i].getBrightness());
        setBrightnesses({b});
    }
};

struct PTJackLed : JackLed {
    static PTJackLed* make(Vec posMm, Module* m, int id, bool out) {
        PTJackLed* l = new PTJackLed;
        l->box.size = mm2px(Vec(0.9f, 0.9f));
        l->box.pos = mm2px(posMm).minus(l->box.size.div(2.f));
        l->module = m; l->id = id; l->out = out;
        return l;
    }
    void draw(const DrawArgs& args) override {
        float R = box.size.x * 0.5f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, R, R, R);
        nvgFillColor(args.vg, nztLightNow() ? nvgRGB(0xcf, 0xca, 0xc1) : nvgRGB(0x1c, 0x1c, 0x1c));
        nvgFill(args.vg);
    }
};

struct PTRandBtn : JRandBtn {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        ParamQuantity* pq = getParamQuantity();
#ifdef NZT_SOFT_KEYS
        const bool on = pq && pq->getValue() > 0.5f;
        nztsoft::plain(args.vg, this, key, oled::acc(), on, "RAND", 6.f, false, on);
#else
        ptColorButton(args, box.size, pq && pq->getValue() > 0.5f, "RAND", 6.f);
#endif
    }
};

template <class M>
struct PTLoopArrow : JLoopArrow<M> {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    void draw(const widget::Widget::DrawArgs& args) override {
        float W = this->box.size.x, H = this->box.size.y;
        bool on = this->flash > 0.f;
#ifdef NZT_SOFT_KEYS
        ParamQuantity* pq = this->getParamQuantity();
        key.run(this, on ? 1.f : 0.f, pq && pq->getValue() > 0.5f);
        key.paint(args.vg, this->box.size, oled::offFill(), oled::litFill());
        const float dy = key.dip();
#else
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.4f);
        nvgFillColor(args.vg, on ? oled::litFill() : oled::offFill());
        nvgFill(args.vg);
        const float dy = 0.f;
#endif
        float cx = W * 0.5f, cy = H * 0.5f + dy, s = std::min(W, H) * 0.22f;
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, cx, cy - this->dir * s);
        nvgLineTo(args.vg, cx + s * 1.2f, cy + this->dir * s);
        nvgLineTo(args.vg, cx - s * 1.2f, cy + this->dir * s);
        nvgClosePath(args.vg);
        nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
        nvgFill(args.vg);
        this->flash = std::max(0.f, this->flash - 0.1f);
        app::ParamWidget::draw(args);
    }
};
template <class M>
struct PTLoopDisplay : JLoopDisplay<M> {
    void draw(const widget::Widget::DrawArgs& args) override {
        NztKeepDark keepDark;
        float W = this->box.size.x, H = this->box.size.y;
        oled::box(args, W, H);
        int n = this->len();
        int step = this->module ? this->module->step : 2;
        bool run = this->module ? this->module->running : true;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        float top = 2.f;
        if (font) {
            char b[4]; snprintf(b, sizeof b, "%d", n);
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 11.f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
            nvgFillColor(args.vg, oled::amber());
            nvgText(args.vg, W * 0.5f, top, b, NULL);
            top += 12.f;
        }
        float ch = (H - top - 2.f) / 8.f;
        int off = this->half();
        for (int i = 0; i < 8; i++) {
            bool in = i + off < n, head = run && step == i + off;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 3.f, top + i * ch + 0.6f, W - 6.f, ch - 1.2f, 0.8f);
            nvgFillColor(args.vg, head ? nvgRGBA(255, 255, 255, 235) : in ? oled::acc(220) : oled::offFill());
            nvgFill(args.vg);
        }
    }
};

template <class M>
struct PTKnobRing : TransparentWidget {
    M* module = NULL;
    int param = M::KNOB_PARAM;
    PTKnobRing() { box.size = mm2px(Vec(19.f, 19.f)); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float v = 0.6f;
        if (module) { ParamQuantity* pq = module->paramQuantities[param]; v = pq ? clamp(pq->getScaledValue(), 0.f, 1.f) : module->params[param].getValue(); }
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - 2.f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, oled::grey(0xb4, 40));
        nvgStrokeWidth(args.vg, 2.f);
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, oled::acc(235));
            nvgStrokeWidth(args.vg, 2.f);
            nvgStroke(args.vg);
        }
    }
};

template <class M>
struct PTAmberBtn : JAmberBtn<M> {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    void draw(const widget::Widget::DrawArgs& args) override {
        float W = this->box.size.x, H = this->box.size.y;
        bool on = this->lit();
#ifdef NZT_SOFT_KEYS
        (void) W; (void) H;
        const int kind = nztTransportKind(this->label);
        if (kind) nztsoft::face(args.vg, this, key, kind == 1 ? nvgRGB(0x40, 0xd9, 0x66) : nvgRGB(0xff, 0x33, 0x26), on, this->label, this->fontSize, 0.3f, this->jackPatched());
        else nztsoft::plain(args.vg, this, key, oled::acc(), on, this->label, this->fontSize, this->jackPatched());
        return;
#endif
        if (nztTransportKey(args, this->box.size, this->label, on, this->fontSize, this->jackPatched())) return;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.4f);
        nvgFillColor(args.vg, on ? oled::litFill() : oled::offFill());
        nvgFill(args.vg);
        if (this->jackPatched()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, W - 2.6f, 2.6f, 1.3f);
            nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, this->fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
        nvgText(args.vg, W * 0.5f, H * 0.5f, this->label, NULL);
    }
};

struct PTTitle : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    void draw(const DrawArgs& args) override {
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PTTitle* create(const char* name, const char* desc) {
        PTTitle* t = createWidget<PTTitle>(mm2px(Vec(11.5f, 0.f)));
        t->box.size = mm2px(Vec(130.f, 7.f));
        t->name = name; t->desc = desc;
        return t;
    }
};

#ifdef POLISH_FORGE_FX
#include "FxEditScreen.hpp"

struct PTFXDisplay : FXDisplay {
    FesScreen* edit = NULL;
    void onButton(const ButtonEvent& e) override {
        if (module && edit && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && fesSelectAt(edit, e.pos.div(mm2px(1.f)))) {
            e.consume(this);
            return;
        }
        FXDisplay::onButton(e);
    }
    void txt(const DrawArgs& args, float x, float yMm, const char* s, NVGcolor c, float size, int align = NVG_ALIGN_LEFT) {
        nvgFontSize(args.vg, size);
        nvgFillColor(args.vg, c);
        nvgTextAlign(args.vg, align | NVG_ALIGN_MIDDLE);
        nvgText(args.vg, x, mm2px(yMm + oled::kCellH * 0.5f), s, NULL);
    }

    void meterD(const DrawArgs& args, float x, float y, float w, float h, float lvl, float& pk) {
        const int N = 16;
        auto pos = [](float v) { return clamp((GFStatus::toDb(v) + 48.f) / 54.f, 0.f, 1.f); };
        pk = std::max(lvl, pk * 0.9975f);
        float p = pos(lvl), pp = pos(pk), sw = w / N;
        for (int i = 0; i < N; i++) {
            float sp = (i + 1.f) / N;
            bool lit = sp <= p + 1e-4f, pkSeg = (int)std::ceil(pp * N) == i + 1 && pp > 0.02f;
            NVGcolor c = oled::acc();
            if (!lit && !pkSeg) c = nvgRGB(0x3a, 0x3a, 0x3d);
            else if (!lit) c.a = 0.5f;
            nvgBeginPath(args.vg);
            nvgRect(args.vg, x + i * sw + 0.3f, y, sw - 0.6f, h);
            nvgFillColor(args.vg, c);
            nvgFill(args.vg);
        }
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        FXG* m = module;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        nvgBeginPath(args.vg);
        for (float y : {fxRowY(1), fxRowY(2), fxRowY(3), fxRowY(4), fxRowY(5), fxRowY(6)})
            oled::divider(args, 4.f, mm2px(y - 0.45f), W - 4.f, mm2px(y - 0.45f));
        for (float x : kFxPreSeg) oled::divider(args, mm2px(x), mm2px(fxRowY(6)) + 2.f, mm2px(x), mm2px(fxRowY(6) + oled::kCellH) - 2.f);
        oled::dividerStroke(args);
        fesDrawSelRow(args.vg, edit ? edit->sel : 0);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgScissor(args.vg, 0, 0, W, H);
        NVGcolor amb = oled::amber(), dim = oled::dim();
        for (int s = 0; s < 5; s++) {
            bool on = !m || m->on(kFxStage[s].on);
            txt(args, mm2px(kFxCol + 0.5f), fxRowY(s), fxStatus(m, s).c_str(), oled::amber(on ? 255 : 90), 7.5f);
        }
        txt(args, 4.f, fxRowY(5), "THROW", dim, 6.f);
        int pr = m ? clamp(m->slot(FXG::PRESET_PARAM), 0, kPresetCount) : 0;
        txt(args, 4.f, fxRowY(6), "PRESET", dim, 6.f);
        txt(args, mm2px(kFxCol + 0.5f), fxRowY(6), GFPresetBar::nameOf(pr), amb, 7.5f);
        int dv = m ? clamp(m->slot(FXG::RND_DIV_PARAM), 0, kRndDivCount - 1) : 2;
        int gl = m ? clamp(m->slot(FXG::RND_GLIDE_PARAM), 0, kRndGlideCount - 1) : 2;
        const char* top[2] = {"CYCLE", "GLIDE"};
        const char* val[2] = {kRndDivName[dv], kRndGlideName[gl]};
        const float x0[2] = {kFxPreSeg[0], kFxPreSeg[1]}, x1[2] = {kFxPreSeg[1], kFxRndX - 1.f};
        for (int i = 0; i < 2; i++) {
            txt(args, mm2px(x0[i]) + 4.f, fxRowY(6), top[i], dim, 6.f);
            txt(args, mm2px(x1[i]) - 4.f, fxRowY(6), val[i], amb, 7.5f, NVG_ALIGN_RIGHT);
        }
        nvgResetScissor(args.vg);
    }
};

struct PTFXThrowCell : oled::Cell {
    FXG* gf = NULL;
    int idx = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        oled::Cell::drawLayer(args, layer);
        if (layer != 1 || !gf || gf->step != idx) return;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.2f);
        nvgFillColor(args.vg, nvgRGBA(255, 255, 255, 70));
        nvgFill(args.vg);
    }
};

struct PTFXThrowRoll : GFThrowRoll {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    const char* lab = "RND";
    void draw(const DrawArgs& args) override {}
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
#ifdef NZT_SOFT_KEYS
        nztsoft::plain(args.vg, this, key, oled::acc(), flash > 0.5f, lab, 5.5f);
#else
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.f);
        nvgFillColor(args.vg, flash > 0.f ? oled::acc((int)(235 * flash)) : oled::offFill());
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 5.5f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, flash > 0.5f ? oled::ink() : oled::amber());
            nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, lab, NULL);
        }
#endif
        flash = std::max(0.f, flash - 0.08f);
    }
};

static void ptFxAddPanel(ModuleWidget* mw, SynTHBloKGrainForge* fm, Module* onMod, int onParam, float FX0) {
        const float FOX = FX0 + 1.5f, FOY = 10.5f;
        PTFXDisplay* fd = createWidget<PTFXDisplay>(mm2px(Vec(FOX, FOY)));
        fd->box.size = mm2px(Vec(kFxW, kFesOledH)); fd->module = fm;
        mw->addChild(fd);
        auto cell = [&](float x, float y, float w, float h, Module* mod, int param, const char* lab) -> oled::Cell* {
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(FOX + x, FOY + y)), mod, param);
            c->box.size = mm2px(Vec(w, h)); c->module = mod; c->label = lab;
            mw->addParam(c);
            return c;
        };
        const float CH = oled::kCellH;
        for (int s = 0; s < 5; s++) {
            cell(kFxPad, fxRowY(s), kFxCol - kFxPad - 1.f, CH, fm, kFxStage[s].on, kFxStage[s].name)->latch = true;
            cell(kFxRndX, fxRowY(s), kFxRndW, CH, fm, FXG::RND_PARAM + s, "RND")->latch = true;
        }
        for (int k = 0; k < 3; k++) cell(kFxModeX + k * 6.5f, fxRowY(3), 6.f, CH, fm, FXG::PU_MODE_PARAM, kModeName[k])->setTo = k;
        const float tw = (kFxRndX - 1.f - kFxCol - 15.f * 0.4f - 3.f * 0.8f) / 16.f;
        for (int i = 0; i < FXG::kThrowSteps; i++) {
            PTFXThrowCell* c = createParam<PTFXThrowCell>(mm2px(Vec(FOX + kFxCol + i * (tw + 0.4f) + (i / 4) * 0.8f, FOY + fxRowY(5))),
                                                          fm, FXG::throwParam(i));
            c->box.size = mm2px(Vec(tw, CH)); c->module = fm; c->latch = true; c->gf = fm; c->idx = i;
            mw->addParam(c);
        }
        PTFXThrowRoll* roll = createWidget<PTFXThrowRoll>(mm2px(Vec(FOX + kFxRndX, FOY + fxRowY(5))));
        roll->box.size = mm2px(Vec(kFxRndW, CH)); roll->module = fm;
        mw->addChild(roll);
        oled::Cell* frz = cell(kFxRndX, fxRowY(6), kFxRndW, CH, fm, FXG::RND_FREEZE_PARAM, "FREEZE");
        frz->latch = true; frz->fontSize = 5.5f;
        const float EY = FOY + kFesOledH + 1.4f;
        fd->edit = fesAddScreen(mw, fm, onMod, onParam, FOX, EY, kFxW, 118.9f - EY);
}

#include "FxTypes.hpp"
#endif
