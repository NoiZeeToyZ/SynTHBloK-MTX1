#pragma once

namespace ftx {
static const float kW = 30.48f;
static const int kPer = 4;
static const float kBarH = 3.6f, kKeyH = 3.5f, kKeyG = 0.6f, kGap = 0.9f;
static const char* const kTypes[5][16] = {
    {"SWAP", "BACK", "DBL", "HALF", "LOOP", "3RDS", "SCAT", "RND"},
    {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64", "1/32T"},
    {"HARM", "5TH", "MAJ", "MIN", "SUS4", "MAJ7", "MIN7", "CLST"},
    {"16TH", "8TH", "OFF", "TRNC", "DOT", "SYNC", "BUILD", "RND"},
    {"1/64", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1BAR", "1/2T", "1/2D", "2BAR"}};
static const int kCount[5] = {8, 8, 8, 8, 16};

static const uint32_t kDefault[5] = {0xffu, (1u << 0) | (1u << 1) | (1u << 3) | (1u << 5), 0xffu, 0xffu,
                                     (1u << 3) | (1u << 6) | (1u << 9) | (1u << 11) | (1u << 5) | (1u << 8) | (1u << 10)};
inline uint32_t mask(FXG* m, int s) { return (m && m->pool[s]) ? m->pool[s] : kDefault[s]; }
inline float rows(int s) { return (float)((kCount[s] + kPer - 1) / kPer); }
inline float blockH(int s) { return kBarH + 0.6f + rows(s) * (kKeyH + kKeyG) + kGap; }
inline void label(NVGcontext* vg, float x, float y, const char* s, NVGcolor c, float size, int align = NVG_ALIGN_CENTER) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextAlign(vg, align | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, s, NULL);
}
}

struct FtBar : app::ParamWidget {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    FXG* fm = NULL;
    int s = 0;
    void draw(const DrawArgs& args) override {}
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        bool on = fm ? fm->on(kFxStage[s].on) : (s == 0 || s == 2 || s == 3);
        float W = box.size.x, H = box.size.y;
        NztAccentOff accOff;
        NVGcolor col = nztBankCol(s);
#ifdef NZT_SOFT_KEYS
        key.run(this, 0.f);
        key.paint(args.vg, box.size, nztsoft::soft(col, on ? 0.30f : 0.08f), col, 1.6f);
        nvgSave(args.vg);
        nvgTranslate(args.vg, 0.f, key.dip());
        DEFER({ nvgRestore(args.vg); });
#else
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, nvgLerpRGBA(nvgRGB(0x2e, 0x2e, 0x30), col, on ? 0.30f : 0.08f));
        nvgFill(args.vg);
#endif
        NVGcolor ink = on ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.2f) : nvgRGB(0x6e, 0x6e, 0x70);
        ftx::label(args.vg, mm2px(1.f), H * 0.5f, fes::kName[s], ink, 6.5f, NVG_ALIGN_LEFT);
        ftx::label(args.vg, W - mm2px(1.f), H * 0.5f, on ? "ON" : "OFF", on ? ink : nvgRGB(0x5a, 0x5a, 0x5c), 5.5f, NVG_ALIGN_RIGHT);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS) return;
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (ParamQuantity* pq = getParamQuantity()) {
                APP->scene->rack->setTouchedParam(this);
                float v = pq->getValue() > 0.5f ? 0.f : 1.f;
                pq->setValue(v);
                if (fm) fm->params[FXG::RND_PARAM + s].setValue(v);
            }
            e.consume(this);
        } else if (e.button == GLFW_MOUSE_BUTTON_RIGHT && fm) {
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel(std::string(fes::kName[s]) + " settings"));
            for (int i = 0; i < 6; i++) {
                ui::Slider* sl = new ui::Slider;
                sl->quantity = fm->paramQuantities[fes::kP[s][i]];
                sl->box.size.x = 220.f;
                menu->addChild(sl);
            }
            FXG* m = fm;
            int st = s;
            menu->addChild(new MenuSeparator);
            menu->addChild(createCheckMenuItem("Re-roll every CYCLE", "", [=]() { return m->on(FXG::RND_PARAM + st); },
                                               [=]() { m->params[FXG::RND_PARAM + st].setValue(m->on(FXG::RND_PARAM + st) ? 0.f : 1.f); }));
            menu->addChild(createMenuItem("Light every type", "", [=]() { m->pool[st] = (1u << ftx::kCount[st]) - 1u; }));
            menu->addChild(createMenuItem("Back to the built-in picks", "", [=]() { m->pool[st] = 0u; }));
            if (st == 3) {
                menu->addChild(new MenuSeparator);
                for (int k = 0; k < 3; k++)
                    menu->addChild(createCheckMenuItem(kModeName[k], "", [=]() { return m->slot(FXG::PU_MODE_PARAM) == k; },
                                                       [=]() { m->params[FXG::PU_MODE_PARAM].setValue((float)k); }));
            }
            e.consume(this);
        }
    }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct FtKey : OpaqueWidget {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    FXG* fm = NULL;
    int s = 0, k = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        bool on = fm ? fm->on(kFxStage[s].on) : (s == 0 || s == 2 || s == 3);
        bool lit = (ftx::mask(fm, s) >> k) & 1u;
        bool play = fm ? fm->slot(kFxStage[s].sel) == k : (k == 0 && s == 0);
        float W = box.size.x, H = box.size.y;

        NztAccentOff accOff;
        NVGcolor col = nztBankCol(s), grey = nvgRGB(0x2e, 0x2e, 0x30);
        bool hot = play && on;
        NVGcolor fill = hot ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.18f) : nvgLerpRGBA(grey, col, on ? (lit ? 0.30f : 0.07f) : 0.06f);
#ifdef NZT_SOFT_KEYS
        key.run(this, hot ? 1.f : 0.f);
        key.paint(args.vg, box.size, hot ? nztsoft::soft(col, 0.30f) : fill, nztsoft::hot(col, 0.18f), 1.6f);
        nvgSave(args.vg);
        nvgTranslate(args.vg, 0.f, key.dip());
        DEFER({ nvgRestore(args.vg); });
#else
        if (hot) nztPadGlow(args.vg, box.size, col);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.f);
        nvgFillColor(args.vg, fill);
        nvgFill(args.vg);
#endif
        NVGcolor ink = hot ? (s < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8))
                           : (on && lit) ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.2f) : nvgRGB(0x58, 0x58, 0x5a);
        ftx::label(args.vg, W * 0.5f, H * 0.5f, ftx::kTypes[s][k], ink, 5.f);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT || !fm) return;
        uint32_t m = ftx::mask(fm, s) ^ (1u << k);
        if (m) fm->pool[s] = m;
        e.consume(this);
    }
};

struct FtThrow : app::ParamWidget {
    FXG* gf = NULL;
    int idx = 0;
    void draw(const DrawArgs& args) override {}
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NztAccentOff accOff;
        ParamQuantity* pq = getParamQuantity();
        bool on = pq ? pq->getValue() > 0.5f : (idx % 3 == 0);
        bool play = gf ? gf->step == idx : idx == 6;
        NVGcolor col = nztBankCol(4), grey = nvgRGB(0x2e, 0x2e, 0x30);
        NVGcolor fill = (play && on) ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.18f)
                        : nvgLerpRGBA(grey, col, on ? 0.38f : (play ? 0.14f : 0.06f));
        if (play && on) nztPadGlow(args.vg, box.size, col);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 0.8f);
        nvgFillColor(args.vg, fill);
        nvgFill(args.vg);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (ParamQuantity* pq = getParamQuantity()) {
                APP->scene->rack->setTouchedParam(this);
                pq->setValue(pq->getValue() > 0.5f ? 0.f : 1.f);
            }
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct FtFace : TransparentWidget {
    FXG* fm = NULL;
    float throwY = 0.f;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        ftx::label(args.vg, mm2px(1.6f), mm2px(2.1f), "FX", oled::acc(), 11.f, NVG_ALIGN_LEFT);
        float W = box.size.x, y = mm2px(throwY);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, mm2px(1.f), y, W - mm2px(2.f), mm2px(7.6f), 2.f);
        nvgFillColor(args.vg, nvgRGB(0x0f, 0x0f, 0x10));
        nvgFill(args.vg);
        ftx::label(args.vg, mm2px(2.f), y + mm2px(1.5f), "THROW", oled::dim(), 5.f, NVG_ALIGN_LEFT);
        int st = fm ? fm->step : 6;
        if (st >= 0) {
            char b[8];
            snprintf(b, sizeof b, "%d/16", st + 1);
            ftx::label(args.vg, W - mm2px(2.f), y + mm2px(1.5f), b, oled::amber(), 5.5f, NVG_ALIGN_RIGHT);
        }
    }
};

struct FtClear : OpaqueWidget {
#ifdef NZT_SOFT_KEYS
    nztsoft::Key key;
#endif
    FXG* fm = NULL;
    float flash = 0.f;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
#ifdef NZT_SOFT_KEYS
        nztsoft::plain(args.vg, this, key, oled::acc(), flash > 0.5f, "CLR", 5.5f);
#else
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.f);
        nvgFillColor(args.vg, flash > 0.f ? oled::acc((int)(235 * flash)) : oled::offFill());
        nvgFill(args.vg);
        ftx::label(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, "CLR", flash > 0.5f ? oled::ink() : oled::amber(), 5.5f);
#endif
        flash = std::max(0.f, flash - 0.08f);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT || !fm) return;
        for (int i = 0; i < FXG::kThrowSteps; i++) fm->params[FXG::throwParam(i)].setValue(0.f);
        flash = 1.f;
        e.consume(this);
    }
};

template <class ThrowCellT, class ThrowRollT, class KnobFn>
static void ftxAddPanel(ModuleWidget* mw, FXG* fm, Module* onMod, int onParam, float X0, KnobFn knob) {
    if (fm) fm->rndFollowsOn = true;
    const float W = ftx::kW;
    FtFace* face = createWidget<FtFace>(mm2px(Vec(X0, 10.2f)));
    face->box.size = mm2px(Vec(W, 112.f)); face->fm = fm;
    mw->addChild(face);
    if (onParam >= 0) {
        oled::Cell* onc = createParam<oled::Cell>(mm2px(Vec(X0 + W - 11.4f, 10.7f)), onMod, onParam);
        onc->box.size = mm2px(Vec(9.2f, 3.6f)); onc->module = onMod; onc->label = "ON"; onc->latch = true; onc->green = true; onc->fontSize = 6.f;
#ifdef NZT_SOFT_KEYS
    onc->raised = true;
#endif
        mw->addParam(onc);
    }
    float y = 15.8f;
    const float kw = (W - 4.f - (ftx::kPer - 1) * ftx::kKeyG) / ftx::kPer;
    for (int s = 0; s < 5; s++) {
        FtBar* bar = createParam<FtBar>(mm2px(Vec(X0 + 2.f, y)), fm, kFxStage[s].on);
        bar->box.size = mm2px(Vec(W - 4.f, ftx::kBarH)); bar->fm = fm; bar->s = s;
        mw->addParam(bar);
        y += ftx::kBarH + 0.6f;
        for (int k = 0; k < ftx::kCount[s]; k++) {
            FtKey* key = createWidget<FtKey>(mm2px(Vec(X0 + 2.f + (k % ftx::kPer) * (kw + ftx::kKeyG), y + (k / ftx::kPer) * (ftx::kKeyH + ftx::kKeyG))));
            key->box.size = mm2px(Vec(kw, ftx::kKeyH)); key->fm = fm; key->s = s; key->k = k;
            mw->addChild(key);
        }
        y += ftx::rows(s) * (ftx::kKeyH + ftx::kKeyG) + ftx::kGap;
    }

    const float ty = y + 0.6f;
    face->throwY = ty - 10.2f;
    const float gx = 0.25f, gg = 0.7f, bw = (W - 4.f - 1.6f - 12.f * gx - 3.f * gg) / 16.f;
    for (int i = 0; i < FXG::kThrowSteps; i++) {
        FtThrow* c = createParam<FtThrow>(mm2px(Vec(X0 + 2.8f + i * (bw + gx) + (i / 4) * (gg - gx), ty + 3.f)), fm, FXG::throwParam(i));
        c->box.size = mm2px(Vec(bw, 3.8f)); c->gf = fm; c->idx = i;
        mw->addParam(c);
    }
    const float by = ty + 8.4f, cw = (W - 4.f - 2.f) / 3.f;
    oled::Cell* frz = createParam<oled::Cell>(mm2px(Vec(X0 + 2.f, by)), fm, FXG::RND_FREEZE_PARAM);
    frz->box.size = mm2px(Vec(cw, 3.4f)); frz->module = fm; frz->label = "FREEZE"; frz->latch = true; frz->fontSize = 5.f;
#ifdef NZT_SOFT_KEYS
    frz->raised = true;
#endif
    mw->addParam(frz);
    ThrowRollT* roll = createWidget<ThrowRollT>(mm2px(Vec(X0 + 2.f + (cw + 1.f), by)));
    roll->box.size = mm2px(Vec(cw, 3.4f)); roll->module = fm; roll->lab = "ROLL";
    mw->addChild(roll);
    FtClear* clr = createWidget<FtClear>(mm2px(Vec(X0 + 2.f + 2.f * (cw + 1.f), by)));
    clr->box.size = mm2px(Vec(cw, 3.4f)); clr->fm = fm;
    mw->addChild(clr);
    const float ky = by + 3.4f + 7.f;
    knob(X0 + W * 0.29f, ky, (int)FXG::RND_DIV_PARAM, "CYCLE");
    knob(X0 + W * 0.71f, ky, (int)FXG::DRYWET_PARAM, "WET");
}
