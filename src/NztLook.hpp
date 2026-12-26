static void fsHole(NVGcontext* vg, float x, float y, float w, float h, float r) {
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x - 0.85f, y - 0.85f, w + 1.7f, h + 1.7f, r + 0.7f);
    nvgFillColorRaw(vg, nvgRGB(0x04, 0x04, 0x04));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgArc(vg, x + r - 0.15f, y + h + 0.15f - r, r + 0.9f, M_PI, 0.5f * M_PI, NVG_CCW);
    nvgArc(vg, x + w + 0.15f - r, y + h + 0.15f - r, r + 0.9f, 0.5f * M_PI, 0.f, NVG_CCW);
    nvgStrokeColorRaw(vg, nvgRGBAf(1.f, 1.f, 1.f, 0.17f));
    nvgStrokeWidth(vg, 0.45f);
    nvgStroke(vg);
}
struct FsKey : nztsoft::Key {
    static NVGcolor off(NVGcolor c) { return nvgLerpRGBA(nvgRGB(0x1c, 0x1c, 0x1e), c, 0.38f); }
    void face(NVGcontext* vg, Vec s, NVGcolor base, NVGcolor lit, bool on, float r) {
        const float y = dip(), w = s.x, h = s.y - 0.25f * press, e = on ? 0.45f : 1.f, k = 1.f - 0.2f * press;
        if (on) {
            NVGcolor a = lit, b = lit;
            a.a = 0.3f;
            b.a = 0.f;
            nvgBeginPath(vg);
            nvgRect(vg, -7.f, -7.f, w + 14.f, h + 14.f);
            nvgFillPaint(vg, nvgBoxGradient(vg, 0.f, y, w, h, 3.f, 9.f, a, b));
            nvgFill(vg);
            fill(vg, 0.f, y, w, h, r, nvgBoxGradient(vg, w * 0.2f, y + h * 0.32f, w * 0.6f, h * 0.36f, h * 0.18f, h * 0.7f, lit, dim(lit, 0.84f)));
        }
        else fill(vg, 0.f, y, w, h, r, nvgLinearGradient(vg, 0.f, y, 0.f, y + h, dim(base, 1.08f * k), dim(base, 0.97f * k)));
        fill(vg, 0.f, y, w, h, r, nvgBoxGradient(vg, 0.3f, y - 0.9f, w - 0.6f, h + 0.1f, r, 1.7f, black(0.f), black(0.42f * e)));
        fill(vg, 0.f, y, w, h, r, nvgLinearGradient(vg, 0.f, y, 0.f, y + 1.7f, nvgRGBAf(1.f, 1.f, 1.f, 0.11f * e), nvgRGBAf(1.f, 1.f, 1.f, 0.f)));
    }
    void paint(NVGcontext* vg, Vec s, NVGcolor base, NVGcolor bright, float r = 2.f) {
        NztAccentOff none;
        const float y = dip(), h = s.y - 0.25f * press, z = clamp(std::min(s.x, s.y) / 11.f, 0.6f, 1.f), f = (3.6f - 1.7f * press) * z;
        fsHole(vg, 0.f, 0.f, s.x, s.y, r);
        nvgBeginPath(vg);
        nvgRect(vg, -5.f, -4.f, s.x + 10.f, s.y + 10.f);
        nvgFillPaint(vg, nvgBoxGradient(vg, 0.f, y + (0.8f - 0.4f * press) * z, s.x, h, r, f, black(0.40f - 0.1f * press), black(0.f)));
        nvgFill(vg);
        if (glow < 1.f) face(vg, s, base, bright, false, r);
        if (glow > 0.f) {
            nvgSave(vg);
            nvgGlobalAlpha(vg, glow);
            face(vg, s, base, bright, true, r);
            nvgRestore(vg);
        }
    }
};
static void fsBankKey(NVGcontext* vg, widget::Widget* w, FsKey& k, int n, bool on, const char* label, float size, bool down) {
    NztAccentOff none;
    NVGcolor col = nztBankCol(n);
    k.run(w, on ? 1.f : 0.f, down);
    k.paint(vg, w->box.size, FsKey::off(col), nztsoft::hot(col, 0.1f));
    nztsoft::text(vg, w->box.size.x * 0.5f, w->box.size.y * 0.5f + k.dip(), size, on ? (n < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : nztBankInk(n), label);
}
static const NVGcolor kFsGrey = nvgRGB(0x7c, 0x7c, 0x82);
static void fsStrip(const widget::Widget::DrawArgs& args, Vec size, float v, float from = 0.f, bool head = false) {
    const float W = size.x, H = size.y;
    {
        NztAccentOff none;
        fsHole(args.vg, 0.f, 0.f, W, H, 1.8f);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.8f);
        nvgFillColorRaw(args.vg, nvgRGB(0x15, 0x15, 0x15));
        nvgFill(args.vg);
    }
    const float h = (H - 4.f) * std::max(v, from), b = (H - 4.f) * std::min(v, from);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 2.f, H - 2.f - h, W - 4.f, from > 0.f ? std::max(h - b, 0.8f) : h - b, 0.9f);
    nvgFillColor(args.vg, head ? nvgRGB(0xff, 0xa2, 0x4d) : oled::acc());
    nvgFill(args.vg);
    {
        NztAccentOff none;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.8f);
        nvgFillPaint(args.vg, nvgBoxGradient(args.vg, 0.6f, 2.6f, W - 1.f, H + 4.f, 1.8f, 3.6f, nvgRGBAf(0.f, 0.f, 0.f, 0.f), nvgRGBAf(0.f, 0.f, 0.f, 0.85f)));
        nvgFill(args.vg);
    }
}
static const float kTitleSize = 9.3f;
static Vec mp(float x, float y) { return Vec(x * (945.f / 1108.f), y * (380.f / 456.f)); }
struct FsTitle : TransparentWidget {
    std::string text;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, kTitleSize);
        nvgTextLetterSpacing(args.vg, 0.f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        if (nztLightNow()) { NztAccentOff none; nvgFillColorRaw(args.vg, nvgRGB(0xe0, 0x6a, 0x00)); }
        else nvgFillColor(args.vg, nvgRGB(0xff, 0x7a, 0x00));
        nvgText(args.vg, 0.f, box.size.y * 0.5f, text.c_str(), NULL);
    }
};
struct FsText : TransparentWidget {
    std::string text;
    float size = 6.6f, x = 0.f, maxW = 0.f;
    NVGcolor col = nvgRGB(0xd6, 0xd6, 0xd6);
    int align = NVG_ALIGN_CENTER;
    std::function<std::string()> live;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        const std::string t = live ? live() : text;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, size);
        nvgTextLetterSpacing(args.vg, 0.25f);
        nvgTextAlign(args.vg, align | NVG_ALIGN_MIDDLE);
        nztFillColorMapped(args.vg, col);
        if (maxW > 0.f) {
            const float w = nvgTextBounds(args.vg, 0.f, 0.f, t.c_str(), NULL, NULL);
            if (w > maxW) nvgFontSize(args.vg, size * maxW / w);
        }
        nvgText(args.vg, align == NVG_ALIGN_CENTER ? box.size.x * 0.5f : align == NVG_ALIGN_RIGHT ? box.size.x : 0.f, box.size.y * 0.5f, t.c_str(), NULL);
        nvgTextLetterSpacing(args.vg, 0.f);
    }
};
struct FsCap : oled::Cell {
    FsKey cap;
    int count = 0, dir = 1;
    bool named = false;
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NztAccentOff none;
        const bool on = count == 0 && lit();
        ParamQuantity* pq = getParamQuantity();
        cap.run(this, on ? 1.f : 0.f, count == 0 && !latch && setTo < 0 && pq && pq->getValue() > 0.5f);
        cap.paint(args.vg, box.size, FsKey::off(keyCol), nztsoft::hot(keyCol, 0.1f));
        const NVGcolor ink = on ? nztsoft::inkOn(keyCol) : nvgRGB(0xd6, 0xd6, 0xd6);
        if (module && jack >= 0 && module->inputs[jack].isConnected()) nztsoft::dot(args.vg, box.size.x - 2.6f, 2.6f + cap.dip(), ink);
        if (named) nztsoft::text(args.vg, box.size.x * 0.5f, box.size.y * 0.5f + cap.dip(), fontSize, ink, label);
    }
    void onButton(const ButtonEvent& e) override {
        if (count > 0 && e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            ParamQuantity* pq = getParamQuantity();
            if (module && pq) {
                APP->scene->rack->setTouchedParam(this);
                pq->setValue((float) ((((int) std::round(pq->getValue()) + dir) % count + count) % count));
            }
            e.consume(this);
            return;
        }
        oled::Cell::onButton(e);
    }
    void onDragEnd(const DragEndEvent& e) override { if (count == 0) oled::Cell::onDragEnd(e); }
};
struct FsLight : OpaqueWidget {
    Module* mod = NULL;
    int param = 0, value = 0;
    bool side = true, preview = false;
    const char* label = "";
    float size = 5.9f;
    bool on() const { return mod ? (int) std::round(mod->params[param].getValue()) == value : preview; }
    Vec eye() const { return side ? Vec(3.4f, box.size.y * 0.5f) : Vec(box.size.x * 0.5f, 3.4f); }
    void draw(const DrawArgs& args) override {
        const Vec c = eye();
        {
            NztAccentOff none;
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, c.x, c.y + 0.2f, 2.2f);
            nvgFillColorRaw(args.vg, nvgRGB(0x08, 0x08, 0x08));
            nvgFill(args.vg);
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, c.x, c.y, 1.7f);
            nvgFillColorRaw(args.vg, nvgRGB(0x4a, 0x2f, 0x16));
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, size);
        nvgTextLetterSpacing(args.vg, 0.1f);
        nvgTextAlign(args.vg, (side ? NVG_ALIGN_LEFT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
        nztFillColorMapped(args.vg, nztLightNow() ? (on() ? nvgRGB(0xff, 0xff, 0xff) : nvgRGB(0xa0, 0xa0, 0xa0)) : on() ? nvgRGB(0xf2, 0xef, 0xe8) : nvgRGB(0xa0, 0x9d, 0x98));
        if (side) nvgText(args.vg, c.x + 4.8f, c.y + 0.1f, label, NULL);
        else nvgText(args.vg, c.x, c.y + 6.4f, label, NULL);
        nvgTextLetterSpacing(args.vg, 0.f);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1 || !on()) return;
        NztAccentOff none;
        const Vec c = eye();
        const NVGcolor o = nvgRGB(0xff, 0x7a, 0x00);
        NVGcolor a = o, b = o;
        a.a = 0.5f; b.a = 0.f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, c.x, c.y, 6.f);
        nvgFillPaint(args.vg, nvgRadialGradient(args.vg, c.x, c.y, 1.2f, 6.f, a, b));
        nvgFill(args.vg);
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, c.x, c.y, 1.7f);
        nvgFillColorRaw(args.vg, o);
        nvgFill(args.vg);
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, c.x - 0.5f, c.y - 0.5f, 0.55f);
        nvgFillColorRaw(args.vg, nvgRGBAf(1.f, 1.f, 1.f, 0.75f));
        nvgFill(args.vg);
    }
    void onButton(const ButtonEvent& e) override {
        if (!mod || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        mod->paramQuantities[param]->setValue((float) value);
        e.consume(this);
    }
};
struct FsJack : PTJack {
    int bank = -1;
    void draw(const DrawArgs& args) override {
        if (bank < 0) { PTJack::draw(args); return; }
        app::SvgPort::draw(args);
        NztAccentOff none;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, mm2px(jackrings::RING_R_MM));
        nvgStrokeWidth(args.vg, mm2px(jackrings::RING_W_MM));
        nvgStrokeColorRaw(args.vg, nztBankCol(bank));
        nvgStroke(args.vg);
    }
};
struct FsRand : PTRandBtn {
    FsKey cap;
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        ParamQuantity* pq = getParamQuantity();
        const bool on = pq && pq->getValue() > 0.5f;
        cap.run(this, on ? 1.f : 0.f, on);
        cap.paint(args.vg, box.size, FsKey::off(kFsGrey), oled::acc());
        nztsoft::text(args.vg, box.size.x * 0.5f, box.size.y * 0.5f + cap.dip(), 6.f, on ? nvgRGB(0x14, 0x0a, 0x02) : nvgRGB(0xd0, 0xd0, 0xd0), "RAND");
    }
};
template <class M>
struct FsArrow : PTLoopArrow<M> {
    FsKey cap;
    void draw(const widget::Widget::DrawArgs& args) override {
        ParamQuantity* pq = this->getParamQuantity();
        const Vec size = this->box.size;
        const int dir = this->dir;
        const bool on = this->flash > 0.f;
        cap.run(this, on ? 1.f : 0.f, pq && pq->getValue() > 0.5f);
        cap.paint(args.vg, size, FsKey::off(kFsGrey), oled::litFill());
        const float cx = size.x * 0.5f, cy = size.y * 0.5f + cap.dip(), z = std::min(size.x, size.y) * 0.22f;
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, cx, cy - dir * z);
        nvgLineTo(args.vg, cx + z * 1.2f, cy + dir * z);
        nvgLineTo(args.vg, cx - z * 1.2f, cy + dir * z);
        nvgClosePath(args.vg);
        nvgFillColor(args.vg, on ? oled::ink() : oled::amber());
        nvgFill(args.vg);
        this->flash = std::max(0.f, this->flash - 0.1f);
        app::ParamWidget::draw(args);
    }
};
struct FsBtn : OpaqueWidget {
    FsKey cap;
    NVGcolor col = nvgRGB(0xff, 0x8c, 0x00);
    std::function<bool()> lit;
    std::function<void()> press;
    std::string tip;
    ui::Tooltip* shown = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NztAccentOff none;
        cap.run(this, lit && lit() ? 1.f : 0.f);
        cap.paint(args.vg, box.size, FsKey::off(col), nztsoft::hot(col, 0.1f));
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (press) press();
        e.consume(this);
    }
    void hide() { if (shown) { APP->scene->removeChild(shown); delete shown; shown = NULL; } }
    void onEnter(const EnterEvent& e) override {
        if (shown || !settings::tooltips || tip.empty()) return;
        shown = new ui::Tooltip;
        shown->text = tip;
        APP->scene->addChild(shown);
    }
    void onLeave(const LeaveEvent& e) override { hide(); }
    ~FsBtn() { hide(); }
};
struct FsWell : TransparentWidget {
    bool over = false;
    void draw(const DrawArgs& args) override {
        if (over) return;
        NztAccentOff none;
        const float W = box.size.x, H = box.size.y;
        fsHole(args.vg, 0.f, 0.f, W, H, 2.f);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (!over || layer != 1) return;
        NztAccentOff none;
        const float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillPaint(args.vg, nvgBoxGradient(args.vg, 0.5f, 1.8f, W - 1.f, H + 2.f, 2.f, 3.f, nvgRGBAf(0.f, 0.f, 0.f, 0.f), nvgRGBAf(0.f, 0.f, 0.f, 0.8f)));
        nvgFill(args.vg);
    }
};
static void fsAddScreen(widget::Widget* parent, widget::Widget* screen) {
    for (int i = 0; i < 2; i++) {
        FsWell* w = new FsWell;
        w->box = screen->box; w->over = i == 1;
        if (i == 1) parent->addChild(screen);
        parent->addChild(w);
    }
}
static const float kFsRow = 3.4f;
static std::string fsPort(midi::Port* port) {
    if (!port) return "Maschine Jam - 1";
    return port->getDeviceId() >= 0 ? port->getDeviceName(port->getDeviceId()) : "(no device)";
}
static void fsInfo(const widget::Widget::DrawArgs& args, Vec size, midi::Port* in, midi::Port* out, const std::string& clock, bool run, const std::string& step,
                   const std::string& right, const std::string& l4, const std::string& m4, const std::string& r4) {
    const float W = size.x, x0 = 5.f, x1 = W - 5.f;
    const NVGcolor ink = nvgRGB(0xe6, 0xe6, 0xe6);
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, size.y, 2.f);
    nvgFillColorRaw(args.vg, nvgRGB(0x08, 0x08, 0x08));
    nvgFill(args.vg);
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 7.2f);
    nvgScissor(args.vg, 0.f, 0.f, W, size.y);
    auto put = [&](int row, float x, int align, const std::string& s, NVGcolor c) {
        nvgTextAlign(args.vg, align | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, c);
        nvgText(args.vg, x, mm2px((row + 0.5f) * kFsRow), s.c_str(), NULL);
    };
    put(0, x0, NVG_ALIGN_LEFT, "IN", ink);
    put(0, x0 + 17.f, NVG_ALIGN_LEFT, fsPort(in), ink);
    put(1, x0, NVG_ALIGN_LEFT, "OUT", ink);
    put(1, x0 + 17.f, NVG_ALIGN_LEFT, fsPort(out), ink);
    put(2, x0, NVG_ALIGN_LEFT, clock, ink);
    put(2, W * 0.36f, NVG_ALIGN_LEFT, run ? "RUN" : "STOP", run ? nvgRGB(0xff, 0x7a, 0x00) : ink);
    put(2, W * 0.52f, NVG_ALIGN_LEFT, step, ink);
    put(2, x1, NVG_ALIGN_RIGHT, right, ink);
    put(3, x0, NVG_ALIGN_LEFT, l4, ink);
    put(3, W * 0.445f, NVG_ALIGN_CENTER, m4, ink);
    put(3, x1, NVG_ALIGN_RIGHT, r4, ink);
    nvgResetScissor(args.vg);
}
