static void dlShade(NVGcontext* vg, float x, float y, float in, float out, float a) {
    nvgBeginPath(vg);
    nvgCircle(vg, x, y, out);
    nvgFillPaint(vg, nvgRadialGradient(vg, x, y, in, out, nvgRGBAf(0.f, 0.f, 0.f, a), nvgRGBAf(0.f, 0.f, 0.f, 0.f)));
    nvgFill(vg);
}
struct DLRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float shown = 0.5f, k = 1.f;
    bool large = false;
    float knobR() const { return (large ? 15.6f : 8.93f) * k; }
    float ringR() const { return (large ? 20.f : 11.2f) * k; }
    float ringW() const { return (large ? 1.8f : 1.35f) * k; }
    static DLRing* create(Vec c, Module* m, int param, bool large, float k, float shown) {
        DLRing* r = new DLRing;
        const float s = (large ? 58.f : 36.f) * k;
        r->box.size = Vec(s, s);
        r->box.pos = c.minus(r->box.size.div(2.f));
        r->module = m; r->param = param; r->large = large; r->k = k; r->shown = shown;
        return r;
    }
    void arc(NVGcontext* vg, float v, float w, NVGcolor c) {
        const float a0 = M_PI * 0.75f;
        nvgBeginPath(vg);
        nvgArc(vg, box.size.x * 0.5f, box.size.y * 0.5f, ringR(), a0, a0 + float(M_PI) * 1.5f * v, NVG_CW);
        nvgLineCap(vg, NVG_ROUND);
        nvgStrokeWidth(vg, w);
        nvgStrokeColorRaw(vg, c);
        nvgStroke(vg);
    }
    void draw(const DrawArgs& args) override {
        NztAccentOff none;
        const float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, R = ringR(), W = ringW(), D = knobR() * 2.f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, cx, cy, R);
        nvgFillColorRaw(args.vg, nztLightNow() ? nvgRGB(0xcf, 0xca, 0xc1) : nvgRGBAf(0.04f, 0.04f, 0.04f, 0.75f));
        nvgFill(args.vg);
        dlShade(args.vg, cx + 0.8f * k, cy + D * 0.12f + 0.8f * k, D * 0.36f, D * 0.51f + (large ? 5.f : 2.6f) * k, nztLightNow() ? 0.4f : 0.8f);
        const int n = large ? 11 : 7;
        nvgLineCap(args.vg, NVG_BUTT);
        for (int i = 0; i < n; i++) {
            const float an = float(M_PI) * (0.75f + 1.5f * i / (n - 1)), r0 = R + W * 0.5f + 0.95f * k, r1 = r0 + (large ? 2.2f : 1.5f) * k;
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, cx + r0 * std::cos(an), cy + r0 * std::sin(an));
            nvgLineTo(args.vg, cx + r1 * std::cos(an), cy + r1 * std::sin(an));
            nvgStrokeWidth(args.vg, 0.65f);
            nvgStrokeColorRaw(args.vg, nztLightNow() ? nvgRGBAf(0.25f, 0.24f, 0.22f, i == 0 || i == n - 1 || i == n / 2 ? 0.9f : 0.55f) : nvgRGBAf(0.84f, 0.84f, 0.84f, i == 0 || i == n - 1 || i == n / 2 ? 0.9f : 0.45f));
            nvgStroke(args.vg);
        }
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        const NVGcolor org = oled::acc();
        NztAccentOff none;
        const float v = module ? module->paramQuantities[param]->getScaledValue() : shown, W = ringW();
        arc(args.vg, 1.f, W, nztLightNow() ? nvgRGB(0xbd, 0xb7, 0xad) : nvgRGB(0x3a, 0x24, 0x10));
        if (v <= 0.004f) return;
        arc(args.vg, v, W, org);
    }
};
static std::shared_ptr<window::Svg> dlKnobSvg(bool bg, bool large, float px) {
    static std::map<int, std::shared_ptr<window::Svg>> made;
    std::shared_ptr<window::Svg>& c = made[(int) std::round(px * 100.f) * 4 + (large ? 2 : 0) + (bg ? 1 : 0)];
    if (c) return c;
    std::ifstream in(asset::system(std::string("res/ComponentLibrary/") + (large ? "RoundLargeBlackKnob" : "RoundSmallBlackKnob") + (bg ? "_bg.svg" : ".svg")), std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string t = nztgk::recolor(ss.str());
    const std::string size = string::f("%.4fpx", px);
    t = std::regex_replace(t, std::regex("width=\"[0-9.]+px\""), "width=\"" + size + "\"", std::regex_constants::format_first_only);
    t = std::regex_replace(t, std::regex("height=\"[0-9.]+px\""), "height=\"" + size + "\"", std::regex_constants::format_first_only);
    c = std::make_shared<window::Svg>();
    if (!t.empty()) c->loadString(t);
    return c;
}
struct DLDome : TransparentWidget {
    void draw(const DrawArgs& args) override {
        NztAccentOff none;
        const float d = box.size.x, r = d * 0.5f - 0.3f, x = d * 0.38f, y = d * 0.28f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, d * 0.5f, d * 0.5f, r);
        nvgFillPaint(args.vg, nvgRadialGradient(args.vg, x, y, 0.f, d * 0.4f, nvgRGBAf(1.f, 1.f, 1.f, 0.05f), nvgRGBAf(1.f, 1.f, 1.f, 0.f)));
        nvgFill(args.vg);
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, d * 0.5f, d * 0.5f, r);
        nvgFillPaint(args.vg, nvgRadialGradient(args.vg, x, y, d * 0.4f, d * 0.8f, nvgRGBAf(0.f, 0.f, 0.f, 0.f), nvgRGBAf(0.f, 0.f, 0.f, 0.2f)));
        nvgFill(args.vg);
    }
};
struct DLKnob : NztGK_T {
    void dress(bool large, float px, float shown) {
        const float a = 0.75f * float(M_PI);
        minAngle = -a; maxAngle = a;
        setSvg(dlKnobSvg(false, large, px));
        bg->setSvg(dlKnobSvg(true, large, px));
        shadow->visible = false;
        DLDome* d = new DLDome;
        d->box.size = box.size;
        fb->addChild(d);
        if (!module) {
            const float th = minAngle + (maxAngle - minAngle) * shown;
            const Vec c = sw->box.getCenter();
            tw->identity();
            tw->translate(c);
            tw->rotate(th);
            tw->translate(c.neg());
            fb->setDirty();
        }
    }
};
struct DLPlate : NztOutPlate {
    void draw(const DrawArgs& args) override {
        NztAccentOff none;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 3.4f);
        nvgFillColorRaw(args.vg, nvgRGB(0x24, 0x24, 0x24));
        nvgFill(args.vg);
        nvgStrokeWidth(args.vg, 1.1f);
        nvgStrokeColorRaw(args.vg, nvgRGB(0xd2, 0x6e, 0x11));
        nvgStroke(args.vg);
    }
};
static void dlTurn(app::ModuleWidget* mw, Module* module, Vec at, int param, bool large, float k, float shown) {
    mw->addChild(DLRing::create(at, module, param, large, k, shown));
    DLKnob* n = createParamCentered<DLKnob>(at, module, param);
    n->dress(large, (large ? 31.2f : 17.86f) * k, shown);
    n->box.pos = at.minus(n->box.size.div(2.f));
    mw->addParam(n);
}
static void dlPlate(app::ModuleWidget* mw, Vec a, Vec b) {
    DLPlate* p = createWidget<DLPlate>(a);
    p->box.size = b.minus(a);
    mw->addChild(p);
}
