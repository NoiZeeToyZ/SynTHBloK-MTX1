#pragma once

namespace fes {
inline void fill(NVGcontext* vg, NVGcolor c) { nvgFillColorRaw(vg, c); }
inline void stroke(NVGcontext* vg, NVGcolor c) { nvgStrokeColorRaw(vg, c); }
inline NVGcolor bg() { return nvgRGB(0x0f, 0x0f, 0x10); }
inline NVGcolor track() { return nvgRGB(0x2c, 0x2c, 0x2e); }
inline NVGcolor tabOff() { return nvgRGB(0x2a, 0x2a, 0x2d); }
inline NVGcolor label() { return nvgRGB(0xd6, 0xd6, 0xd6); }
inline NVGcolor grey() { return nvgRGB(0x9a, 0x9a, 0x9a); }
inline NVGcolor trim() { return nvgRGB(0x8c, 0x8c, 0x8c); }
inline void text(NVGcontext* vg, int face, float x, float y, const std::string& s, NVGcolor c, float size, int align) {
    if (face < 0) return;
    nvgFontFaceId(vg, face);
    nvgFontSize(vg, size);
    nvgTextAlign(vg, align | NVG_ALIGN_MIDDLE);
    fill(vg, c);
    nvgText(vg, x, y, s.c_str(), NULL);
}
inline int uiFace() { std::shared_ptr<window::Font> f = APP->window->uiFont; return f ? f->handle : -1; }
inline int boldFace() {
    std::shared_ptr<window::Font> b = boldFont();
    return b && b->handle >= 0 ? b->handle : uiFace();
}

static const int kP[5][6] = {
    {FXG::SH_PATTERN_PARAM, FXG::SH_AMOUNT_PARAM, FXG::SH_REV_PARAM, FXG::SH_PITCH_PARAM, FXG::SH_LEN_PARAM, FXG::SH_MIX_PARAM},
    {FXG::GL_CHANCE_PARAM, FXG::GL_ROLL_PARAM, FXG::GL_REV_PARAM, FXG::GL_STOP_PARAM, FXG::GL_CRUSH_PARAM, FXG::GL_MIX_PARAM},
    {FXG::RB_ROOT_PARAM, FXG::RB_CHORD_PARAM, FXG::RB_VOWEL_PARAM, FXG::RB_RING_PARAM, FXG::RB_Q_PARAM, FXG::RB_MIX_PARAM},
    {FXG::PU_CUTOFF_PARAM, FXG::PU_RES_PARAM, FXG::PU_DEPTH_PARAM, FXG::PU_PATTERN_PARAM, FXG::PU_DECAY_PARAM, FXG::PU_MIX_PARAM},
    {FXG::DL_TIME_PARAM, FXG::DL_FDBK_PARAM, FXG::DL_WARP_PARAM, FXG::DL_ROUTE_PARAM, FXG::DL_TONE_PARAM, FXG::DL_MIX_PARAM}};
static const char* const kN[5][6] = {
    {"PATTERN", "AMOUNT", "REVERSE", "OCTAVE", "LENGTH", "MIX"}, {"CHANCE", "ROLL", "REVERSE", "STOP", "CRUSH", "MIX"},
    {"ROOT", "CHORD", "VOWEL", "RING", "RES", "MIX"}, {"CUTOFF", "RES", "DEPTH", "PATTERN", "DECAY", "MIX"},
    {"TIME", "FDBK", "WARP", "ROUTE", "TONE", "ECHO"}};
static const char* const kTab[5] = {"SHUF", "GLIT", "ROBO", "PULS", "WARP"};
static const char* const kName[5] = {"SHUFFLE", "GLITCH", "ROBOT", "PULSE", "WARP DLY"};

static const float kMockH = 67.5f, kHeadY = 3.7f, kDiv1 = 7.4f, kRow0 = 11.5f, kRowP = 6.43f, kDiv2 = 48.7f, kWetY = 53.6f,
                   kDiv3 = 58.5f, kTrimY = 62.4f;
static const float kLabX = 3.2f, kBarX0 = 22.2f, kBarX1 = 83.5f, kValR = 96.5f, kTabX = 44.5f, kTabP = 10.5f, kTabW = 9.6f,
                   kTabH = 3.7f;
}

struct FesBar : app::ParamWidget {
    enum Style { ROW, WET, TRIM };
    int style = ROW;
    int stage = -1;
    std::string label;
    float bx0 = 0.f, bx1 = 0.f;
    float vx = 0.f;
    float pvFrac = 0.5f;
    std::string pvText;
    float dragV = 0.f, oldV = 0.f;

    float frac() {
        ParamQuantity* pq = getParamQuantity();
        return pq ? clamp(pq->getScaledValue(), 0.f, 1.f) : pvFrac;
    }
    std::string valueText() {
        ParamQuantity* pq = getParamQuantity();
        if (!pq) return pvText;
        std::string u = pq->getUnit();
        if (u == "%") u = " %";
        return pq->getDisplayValueString() + u;
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float H = box.size.y, cy = H * 0.5f;
        float bh = style == WET ? mm2px(3.4f) : style == TRIM ? mm2px(1.4f) : mm2px(2.7f);
        float r = style == TRIM ? bh * 0.5f : 1.4f;

        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx0, cy - bh * 0.5f, bx1 - bx0, bh, r);
        fes::fill(vg, fes::track());
        nvgFill(vg);
        ParamQuantity* pq = getParamQuantity();
        bool bip = pq && pq->getMinValue() < 0.f && pq->getMaxValue() > 0.f;
        float f = frac(), w = bx1 - bx0;
        float a = bip ? std::min(f, 0.5f) : 0.f, b = bip ? std::max(f, 0.5f) : f;
        if ((b - a) * w > 0.5f) {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, bx0 + a * w, cy - bh * 0.5f, (b - a) * w, bh, r);
            fes::fill(vg, style == TRIM ? fes::trim() : oled::acc());
            nvgFill(vg);
        }
        int ui = fes::uiFace();
        if (style == TRIM) {
            fes::text(vg, ui, 0.f, cy, label, fes::grey(), 5.5f, NVG_ALIGN_LEFT);
            fes::text(vg, ui, vx, cy, valueText(), fes::label(), 5.5f, NVG_ALIGN_LEFT);
        } else {
            fes::text(vg, style == WET ? fes::boldFace() : ui, 0.f, cy, label, style == WET ? nvgRGB(0xff, 0xff, 0xff) : fes::label(),
                      6.5f, NVG_ALIGN_LEFT);
            fes::text(vg, ui, vx, cy, valueText(), nvgRGB(0xff, 0xff, 0xff), 6.5f, NVG_ALIGN_RIGHT);
        }
    }
    void onDragStart(const DragStartEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (ParamQuantity* pq = getParamQuantity()) oldV = dragV = pq->getValue();
    }
    void onDragMove(const DragMoveEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        ParamQuantity* pq = getParamQuantity();
        float w = bx1 - bx0;
        if (!pq || w < 1.f) return;
        float dx = e.mouseDelta.x / getAbsoluteZoom();
        if ((APP->window->getMods() & RACK_MOD_MASK) == RACK_MOD_CTRL) dx /= 16.f;
        float lo = pq->getMinValue(), hi = pq->getMaxValue();
        dragV = clamp(dragV + dx / w * (hi - lo), lo, hi);
        pq->setValue(pq->snapEnabled ? std::round(dragV) : dragV);
    }
    void onDragEnd(const DragEndEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        ParamQuantity* pq = getParamQuantity();
        if (!pq || !module) return;
        float nv = pq->getValue();
        if (nv == oldV) return;
        history::ParamChange* h = new history::ParamChange;
        h->name = "move " + label;
        h->moduleId = module->id;
        h->paramId = paramId;
        h->oldValue = oldV;
        h->newValue = nv;
        APP->history->push(h);
    }
};

struct FesScreen : OpaqueWidget {
    int sel = 0;
    std::vector<FesBar*> bars;
    float k() { return box.size.y / mm2px(fes::kMockH); }
    float yAt(float mmY) { return mm2px(mmY) * k(); }
    Rect tabRect(int i) {
        float h = mm2px(fes::kTabH);
        return Rect(Vec(mm2px(fes::kTabX + i * fes::kTabP), yAt(fes::kHeadY) - h * 0.5f), Vec(mm2px(fes::kTabW), h));
    }
    void step() override {
        for (FesBar* b : bars) b->visible = b->stage < 0 || b->stage == sel;
        OpaqueWidget::step();
    }
    void draw(const DrawArgs& args) override {}
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        OpaqueWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0.f, 0.f, W, H, 2.f);
        fes::fill(vg, fes::bg());
        nvgFill(vg);
        nvgBeginPath(vg);
        for (float y : {fes::kDiv1, fes::kDiv2, fes::kDiv3}) {
            nvgMoveTo(vg, mm2px(2.f), yAt(y));
            nvgLineTo(vg, W - mm2px(2.f), yAt(y));
        }
        fes::stroke(vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40));
        nvgStrokeWidth(vg, 0.6f);
        nvgStroke(vg);
        int s = clamp(sel, 0, 4), ui = fes::uiFace();
        float hy = yAt(fes::kHeadY);
        fes::text(vg, fes::boldFace(), mm2px(2.9f), hy, fes::kName[s], nvgRGB(0xff, 0xff, 0xff), 8.5f, NVG_ALIGN_LEFT);
        fes::text(vg, ui, mm2px(18.8f), hy, "STAGE " + std::to_string(s + 1) + " / 5", fes::grey(), 5.5f, NVG_ALIGN_LEFT);
        for (int i = 0; i < 5; i++) {
            Rect r = tabRect(i);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 1.4f);
            fes::fill(vg, i == s ? oled::acc() : fes::tabOff());
            nvgFill(vg);
            fes::text(vg, ui, r.pos.x + r.size.x * 0.5f, r.pos.y + r.size.y * 0.5f, fes::kTab[i],
                      i == s ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xbb, 0xbb, 0xbb), 5.5f, NVG_ALIGN_CENTER);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT)
            for (int i = 0; i < 5; i++)
                if (tabRect(i).contains(e.pos)) { sel = i; e.consume(this); return; }
        OpaqueWidget::onButton(e);
    }
};

static const float kFesOledH = fxRowY(6) + oled::kCellH + kFxTop;
inline void fesDrawSelRow(NVGcontext* vg, int sel) {
    if (sel < 0 || sel > 4) return;
    float y = mm2px(fxRowY(sel)), x = mm2px(kFxCol), w = mm2px(kFxRndX - 1.f - kFxCol), h = mm2px(oled::kCellH);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, 1.f);
    fes::fill(vg, nvgRGBA(0xff, 0xff, 0xff, 14));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgRect(vg, x, y + 0.5f, 1.5f, h - 1.f);
    fes::fill(vg, oled::acc());
    nvgFill(vg);
}
inline bool fesSelectAt(FesScreen* scr, Vec pMm) {
    if (!scr) return false;
    for (int s = 0; s < 5; s++) {
        float y = fxRowY(s), xe = s == 3 ? kFxModeX : kFxRndX;
        if (pMm.y >= y && pMm.y < y + oled::kCellH && pMm.x >= kFxCol && pMm.x < xe) { scr->sel = s; return true; }
    }
    return false;
}

static FesScreen* fesAddScreen(ModuleWidget* mw, SynTHBloKGrainForge* fm, Module* onMod, int onParam, float x, float y, float w, float h) {
    FesScreen* scr = createWidget<FesScreen>(mm2px(Vec(x, y)));
    scr->box.size = mm2px(Vec(w, h));
    mw->addChild(scr);
    const float k = h / fes::kMockH;
    auto pct = [](float f) { return std::to_string((int)std::round(f * 100.f)) + " %"; };
    auto bar = [&](int param, int style, int stage, const char* label, float rowY, float rowH, float lx0, float lx1, float b0, float b1,
                   float v, float pvFrac, std::string pvText) {
        FesBar* b = createParam<FesBar>(mm2px(Vec(x + lx0, y + rowY * k - rowH * 0.5f)), fm, param);
        b->box.size = mm2px(Vec(lx1 - lx0, rowH));
        b->style = style; b->stage = stage; b->label = label;
        b->bx0 = mm2px(b0 - lx0); b->bx1 = mm2px(b1 - lx0); b->vx = mm2px(v - lx0);
        b->pvFrac = pvFrac; b->pvText = pvText.empty() ? pct(pvFrac) : pvText;
        mw->addParam(b);
        if (stage >= 0) scr->bars.push_back(b);
        return b;
    };

    auto sw = [](float i, int n) { return n > 1 ? i / (n - 1.f) : 0.f; };
    const float pvF[5][6] = {{sw(6, kShufCount), 0.35f, 0.15f, 0.f, 1.f, 1.f},
                             {0.2f, sw(3, kRollCount), 0.2f, 0.1f, 0.f, 1.f},
                             {0.5f, 3.f / 7.f, 0.5f, 0.05f, 0.55f, 0.25f},
                             {0.55f, 0.35f, 0.5f, 0.f, 0.35f, 0.6f},
                             {sw(8, kDelayCount), 0.4f, 0.5f, 0.3f, 0.6f, 0.6f}};
    std::string pvT[5][6];
    pvT[0][0] = kShufName[6];
    pvT[1][1] = kRollName[3];
    pvT[2][0] = "A2"; pvT[2][1] = "Minor"; pvT[2][2] = "0.5";
    pvT[3][0] = "1014 Hz"; pvT[3][3] = kPulseName[0];
    pvT[4][0] = kDelayName[8]; pvT[4][2] = "0 st";
    const float rowH = fes::kRowP * k - 0.4f;
    for (int s = 0; s < 5; s++)
        for (int i = 0; i < 6; i++)
            bar(fes::kP[s][i], FesBar::ROW, s, fes::kN[s][i], fes::kRow0 + i * fes::kRowP, rowH, fes::kLabX, fes::kValR + 0.5f,
                fes::kBarX0, fes::kBarX1, fes::kValR, pvF[s][i], pvT[s][i]);
    bar(FXG::DRYWET_PARAM, FesBar::WET, -1, "DRY / WET", fes::kWetY, rowH, fes::kLabX, fes::kValR + 0.5f, fes::kBarX0, fes::kBarX1,
        fes::kValR, 0.45f, "");

    bool fxOn = onParam >= 0;
    const float tH = 4.2f;
    const float i0 = 13.7f, i1 = fxOn ? 31.5f : 37.2f, oL = fxOn ? 45.5f : 52.2f, o0 = oL + 10.5f, o1 = o0 + (i1 - i0);
    bar(FXG::IN_GAIN_PARAM, FesBar::TRIM, -1, "INPUT", fes::kTrimY, tH, fes::kLabX, i1 + 11.f, i0, i1, i1 + 1.2f, 0.5f, "100 %");
    bar(FXG::OUT_GAIN_PARAM, FesBar::TRIM, -1, "OUTPUT", fes::kTrimY, tH, oL, o1 + 11.f, o0, o1, o1 + 1.2f, 1.f / 1.5f, "100 %");
    if (fxOn) {
        oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(x + kFxRndX, y + fes::kTrimY * k - oled::kCellH * 0.5f)), onMod, onParam);
        c->box.size = mm2px(Vec(kFxRndW, oled::kCellH)); c->module = onMod; c->label = "FX";
        c->latch = true; c->green = true;
        mw->addParam(c);
    }
    return scr;
}
