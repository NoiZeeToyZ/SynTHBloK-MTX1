#include "NztLook.hpp"
#include "NztKnobLook.hpp"

struct MlTap : app::ParamWidget {
    FsKey cap;
    LM* mod = NULL;
    void onButton(const ButtonEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
        if (mod && getParamQuantity() && !taken(e)) {
            APP->scene->rack->setTouchedParam(this);
            getParamQuantity()->setValue(1.f);
        }
        e.consume(this);
    }
    virtual bool taken(const ButtonEvent& e) { return false; }
    bool held() { return getParamQuantity() && getParamQuantity()->getValue() > 0.5f; }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};
struct MlPad : MlTap {
    int r = 0, c = 0;
    bool taken(const ButtonEvent& e) override { return (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL && mlAccent(mod, c, true); }
    void draw(const DrawArgs& args) override {
        NztAccentOff none;
        const int p = mod ? clamp(mod->curPat(), 0, 7) : 0;
        const bool on = mod ? mod->pat[p][r][c] : (r == 0 && c % 4 == 0) || (r == 1 && c == 4) || (r == 3 && c % 2 == 1);
        const bool playing = mod && mod->step >= 0 && mod->step == c, accent = mlAccent(mod, c, false);
        const NVGcolor bank = nztBankCol(p), white = nvgRGB(0xff, 0xff, 0xff);
        NVGcolor idle = nvgLerpRGBA(accent ? nvgRGB(0x3a, 0x3a, 0x3e) : oled::idle(), bank, 0.16f), col = bank, lit = nvgLerpRGBA(bank, white, 0.15f);
        if (mod && !mod->trackOn(r)) {
            col = nvgLerpRGBA(idle, col, 0.35f);
            lit = nvgLerpRGBA(idle, lit, 0.35f);
        }
        cap.run(this, on ? 1.f : 0.f, held());
        cap.paint(args.vg, box.size, playing ? nvgLerpRGBA(idle, col, 0.45f) : idle, playing ? nvgLerpRGBA(lit, white, 0.55f) : lit);
        if (on && accent) {
            const float m = box.size.x * 0.3f;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, m, m + cap.dip(), box.size.x - 2.f * m, box.size.y - 2.f * m, 0.8f);
            nvgFillColor(args.vg, nvgLerpRGBA(lit, nvgRGB(0xff, 0xf4, 0xd0), 0.75f));
            nvgFill(args.vg);
        }
        ParamWidget::draw(args);
    }
};
struct MlKey : MlTap {
    int n = 0;
    bool letters = false;
    void draw(const DrawArgs& args) override {
        const char lab[2] = {(char) ((letters ? 'A' : '1') + n), 0};
        fsBankKey(args.vg, this, cap, n, mod ? (letters ? mod->bank() : mod->curPat()) == n : n == 0, lab, 10.f, held());
        ParamWidget::draw(args);
    }
};
struct MlStrip : app::ParamWidget {
    LM* mod = NULL;
    int idx = 0;
    ui::Tooltip* tip = NULL;
    std::string tipText() {
        const bool bip = mod && mod->params[LM::RANGE_PARAM].getValue() > 0.5f;
        return string::f("Strip %d, bank %c: %.2f V at the jack above it (%s)", idx + 1, 'A' + (mod ? mod->bank() : 0), get() * 10.f - (bip ? 5.f : 0.f), bip ? "-5..+5 V" : "0..10 V");
    }
    void hide() { if (tip) { APP->scene->removeChild(tip); delete tip; tip = NULL; } }
    void onEnter(const EnterEvent& e) override {
        if (tip || !settings::tooltips) return;
        tip = new ui::Tooltip;
        tip->text = tipText();
        APP->scene->addChild(tip);
    }
    void onLeave(const LeaveEvent& e) override { hide(); }
    ~MlStrip() { hide(); }
    void step() override { if (tip) tip->text = tipText(); ParamWidget::step(); }
    float get() { return mod && getParamQuantity() ? getParamQuantity()->getValue() : 0.25f + 0.08f * idx; }
    void set(float v) { if (mod && getParamQuantity()) getParamQuantity()->setValue(clamp(v, 0.f, 1.f)); }
    void draw(const DrawArgs& args) override {
        fsStrip(args, box.size, get());
        ParamWidget::draw(args);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
        if (mod && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
        set(1.f - clamp((e.pos.y - 1.5f) / (box.size.y - 3.f), 0.f, 1.f));
        e.consume(this);
    }
    void onDragMove(const DragMoveEvent& e) override { set(get() - e.mouseDelta.y / APP->scene->rackScroll->getZoom() / (box.size.y - 3.f)); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};
struct MlMeter : TransparentWidget {
    const float* level = NULL;
    int cells = 14;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        NztAccentOff none;
        const float W = box.size.x, H = box.size.y, x0 = 13.f, pitch = (W - x0 - 4.f) / cells, rh = H / 2.f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillColorRaw(args.vg, nvgRGB(0x08, 0x08, 0x08));
        nvgFill(args.vg);
        nvgFontFaceId(args.vg, font->handle);
        for (int k = 0; k < 2; k++) {
            const float y = rh * (k + 0.5f) + (k ? -0.8f : 0.8f), v = level ? level[k] : k ? 0.4f : 0.5f;
            const float n = v > 1e-4f ? (20.f * std::log10(v) + 42.f) / 48.f * cells : 0.f;
            nvgFontSize(args.vg, 6.f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, nvgRGB(0xe6, 0xe6, 0xe6));
            nvgText(args.vg, 7.f, y, k ? "R" : "L", NULL);
            for (int i = 0; i < cells; i++) {
                nvgBeginPath(args.vg);
                nvgRect(args.vg, x0 + i * pitch, y - 2.4f, pitch - 0.8f, 4.8f);
                nvgFillColorRaw(args.vg, i + 0.5f > n ? nvgRGB(0x2a, 0x2a, 0x2c) : i == cells - 1 ? nvgRGB(0xe0, 0x3a, 0x2e) : nvgRGB(0xff, 0x7a, 0x00));
                nvgFill(args.vg);
            }
        }
    }
};
struct MlInfo : OpaqueWidget {
    LM* module = NULL;
    int row(float y) const { return clamp((int) (y / mm2px(kFsRow)), 0, 3); }
    std::string clockText() const {
        if (!module) return "120 BPM";
        if (!module->inputs[LM::CLOCK_INPUT].isConnected()) return string::f("%.0f BPM", module->params[LM::BPM_PARAM].getValue());
        return module->clockPeriod > 0.f && module->sinceClock < 2.f ? string::f("%.1f BPM", 60.f / (module->clockPeriod * 4.f)) : "--- BPM";
    }
    std::string stepText() const { return module ? string::f("%d/%d", module->step + 1, clamp((int) module->params[LM::LEN_PARAM].getValue(), 1, 8)) : "1/8"; }
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        std::string r2, l3, r3;
        mlLines(module, r2, l3, r3);
        fsInfo(args, box.size, module ? &module->midiIn : NULL, module ? &module->midiOut : NULL, clockText(), !module || module->running, stepText(), r2, l3, "", r3);
    }
    bool stepAt(Vec p, int d) {
        if (row(p.y) == 2 && p.x < box.size.x * 0.34f) {
            if (!module->inputs[LM::CLOCK_INPUT].isConnected())
                module->params[LM::BPM_PARAM].setValue(clamp(std::round(module->params[LM::BPM_PARAM].getValue()) + d, 40.f, 240.f));
            return true;
        }
        return mlStep(module, row(p.y), p.x / box.size.x, d);
    }
    void onButton(const ButtonEvent& e) override {
        if (!module || e.action != GLFW_PRESS || (e.button != GLFW_MOUSE_BUTTON_LEFT && e.button != GLFW_MOUSE_BUTTON_RIGHT)) return;
        const bool left = e.button == GLFW_MOUSE_BUTTON_LEFT;
        const int r = row(e.pos.y);
        if (r < 2) {
            if (!left) return;
            if (r == 0) oled::midiMenu(&module->midiIn, "MIDI IN port");
            else oled::midiMenu(&module->midiOut, "MIDI OUT port");
        } else if (!stepAt(e.pos, left ? 1 : -1)) return;
        e.consume(this);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (module && e.scrollDelta.y != 0.f && stepAt(e.pos, e.scrollDelta.y > 0.f ? 1 : -1)) e.consume(this);
        else OpaqueWidget::onHoverScroll(e);
    }
};
struct MlName : TransparentWidget {
    std::string text;
    float gap = 0.6f;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        NztAccentOff none;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 7.f);
        nvgTextLetterSpacing(args.vg, gap);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nztFillColorMapped(args.vg, nvgRGB(0xe2, 0xe2, 0xe2));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, text.c_str(), NULL);
        nvgTextLetterSpacing(args.vg, 0.f);
    }
};
struct MlWidget : ModuleWidget {
    static constexpr float S = -476.8f, CW = 34.f, CH = 13.5f;
    void draw(const DrawArgs& args) override { NztFireMode fire; ModuleWidget::draw(args); }
    void drawLayer(const DrawArgs& args, int layer) override { NztFireMode fire; ModuleWidget::drawLayer(args, layer); }
    void onButton(const ButtonEvent& e) override {
        LM* m = getModule<LM>();
        if (m && e.action == GLFW_PRESS && m->jam.wasEnabled) jamown::claim(m->id);
        ModuleWidget::onButton(e);
    }
    void face(LM* m, const char* svg, const char* name, const char* desc) {
        setModule(m);
        addLightSwap(this, svg);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, svg)));
        addStdScrews(this);
        addNztFooter(this);
        addChild(PTTitle::create(name, desc));
    }
    void text(float x, float y, const char* t, float size) {
        FsText* l = createWidget<FsText>(mp(x - 30.f, y - 9.3f));
        l->box.size = mp(60.f, 14.f); l->text = t; l->size = size;
        addChild(l);
    }
    void name(float x, float y, const char* t, float gap = 0.6f) {
        MlName* l = createWidget<MlName>(mp(x - 30.f, y - 9.3f));
        l->box.size = mp(60.f, 14.f); l->text = t; l->gap = gap;
        addChild(l);
    }
    void title(float x, float y, const char* t) {
        FsTitle* w = createWidget<FsTitle>(mp(x + S, y - 10.4f));
        w->box.size = mp(100.f, 15.f); w->text = t;
        addChild(w);
    }
    FsCap* cap(int col, int row, int param, const char* t, NVGcolor c, bool latch, bool fresh = false) {
        const float x = 747.f + S + 40.3f * col, y = row ? 117.5f : 91.5f;
        FsCap* k = createParam<FsCap>(mp(x, y), module, param);
        k->box.size = mp(CW, CH); k->module = module; k->label = t; k->keyCol = c; k->latch = latch; k->green = fresh;
        addParam(k);
        text(x + CW * 0.5f, y + CH + 8.4f, t, 6.2f);
        return k;
    }
    void knob(float x, float y, int param, const char* t, float ly, bool large, float shown, float gap = 0.6f) {
        dlTurn(this, module, mp(x + S, y), param, large, 1.f, shown);
        name(x + S, ly, t, gap);
    }
    void in(float x, float y, int id, const char* t) {
        name(x + S, y - 13.5f, t);
        addInput(createInputCentered<FsJack>(mp(x + S, y), module, id));
    }
    void out(float x, float y, int id, const char* t) {
        name(x + S, y - 13.5f, t);
        addOutput(createOutputCentered<FsJack>(mp(x + S, y), module, id));
    }
    void left(LM* m) {
        auto mmy = [](float y) { return mp(0.f, y).y / mm2px(1.f); };
        auto colX = [](int c) { return 4.1f + 7.4f * c; };
        const float PY = 7.4f, TX = 68.8f;
        auto key = [&](int i, float y, float h, int param, bool letters) {
            MlKey* k = createWidget<MlKey>(mm2px(Vec(colX(i), y)));
            k->box.size = mm2px(Vec(6.6f, h)); k->mod = m; k->n = i; k->letters = letters;
            k->module = m; k->paramId = param + i; k->initParamQuantity();
            addParam(k);
        };
        for (int i = 0; i < 8; i++) key(i, 10.5f, 6.6f, L_PAT, false);
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
            MlPad* p = createWidget<MlPad>(mm2px(Vec(colX(c), 19.5f + PY * r)));
            p->box.size = mm2px(Vec(6.6f, 6.6f)); p->mod = m; p->r = r; p->c = c;
            p->module = m; p->paramId = L_PAD + r * 8 + c; p->initParamQuantity();
            addParam(p);
        }
        FsRand* rb = createParam<FsRand>(mm2px(Vec(TX - 3.3f, 10.5f)), m, LM::RAND_PARAM);
        rb->box.size = mm2px(Vec(6.6f, 6.6f));
        addParam(rb);
        for (int r = 0; r < 8; r++) addOutput(createOutputCentered<FsJack>(mm2px(Vec(TX, 22.8f + PY * r)), m, LM::TRIG_OUTPUT + r));
        for (int i = 0; i < 8; i++) {
            addOutput(createOutputCentered<FsJack>(mm2px(Vec(colX(i) + 3.3f, 81.7f)), m, LM::STRIP_OUTPUT + i));
            key(i, 85.5f, 6.6f, L_BANK, true);
            MlStrip* s = createWidget<MlStrip>(mm2px(Vec(colX(i), 93.5f)));
            s->box.size = mm2px(Vec(6.6f, 27.6f)); s->mod = m; s->idx = i;
            s->module = m; s->paramId = L_STRIP + i; s->initParamQuantity();
            addParam(s);
        }
        FsText* lt = createWidget<FsText>(mm2px(Vec(TX - 12.f, 81.7f - 2.f)));
        lt->box.size = mm2px(Vec(24.f, 4.f)); lt->text = "LOOP"; lt->size = 6.4f;
        addChild(lt);
        for (int i = 0; i < 2; i++) {
            FsArrow<LM>* a = createWidget<FsArrow<LM>>(mm2px(Vec(TX - 3.3f, i ? 114.6f : 85.5f)));
            a->box.size = mm2px(Vec(6.6f, 6.6f)); a->mod = m; a->dir = i ? -1 : 1;
            a->module = m; a->paramId = LM::MM_LEN_PARAM + i; a->initParamQuantity();
            addParam(a);
        }
        PTLoopDisplay<LM>* ld = createWidget<PTLoopDisplay<LM>>(mm2px(Vec(TX - 3.3f, 93.5f)));
        ld->box.size = mm2px(Vec(6.6f, 19.7f)); ld->module = m;
        fsAddScreen(this, ld);
        MlInfo* md = createWidget<MlInfo>(mp(745.f + S, 36.f));
        md->box.size = Vec(mp(159.f, 0.f).x, mm2px(4.f * kFsRow)); md->module = m;
        fsAddScreen(this, md);
        cap(0, 0, LM::RUN_PARAM, "RUN", nvgRGB(0x4f, 0xdd, 0x74), true, true)->jack = LM::RUN_INPUT;
        FsCap* rs = cap(1, 0, LM::RESET_PARAM, "RESET", nvgRGB(0xd6, 0x36, 0x2c), false);
        rs->jack = LM::RESET_INPUT;
        if (m) rs->flash = &m->resetFlash;
        cap(2, 0, LM::CLEAR_PARAM, "CLEAR", kFsGrey, false);
    }
};
