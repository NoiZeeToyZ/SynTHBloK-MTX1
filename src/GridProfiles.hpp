#pragma once
// User controller profiles: a JSON file describes an 8x8 grid controller (which numbers its pads and buttons send,
// what each button does, how its lights take colours) and becomes a gridctl::Def, exactly like the built-in
// profiles in GridController.hpp. JAM PROBE's LEARN writes these files; users can also write or edit them by hand.
// Format and examples: docs/CONTROLLER_PROFILES.md.
//
// A profile is data only: MIDI numbers, colours and names. It can never run anything. The small JSON reader below
// (no library needed) caps the file size, nesting and list lengths, and every number is range-checked, so a broken
// or hostile file is just refused with a message. Pure C++ (no Rack headers) so tools/gridctl_test/ can test and
// fuzz it offline. GPL-3.0-or-later like the free singles.
#include "GridController.hpp"
#include <utility>

namespace gridctl {

// ---------------------------------------------------------------------------------------------- tiny JSON reader
namespace json {
struct Value {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double num = 0;
    std::string str;
    std::vector<Value> arr;
    std::vector<std::pair<std::string, Value>> obj;
    const Value* get(const char* k) const {
        if (type != OBJ) return nullptr;
        for (const auto& p : obj) if (p.first == k) return &p.second;
        return nullptr;
    }
};
static const size_t kMaxText = 64 * 1024, kMaxItems = 1024;
static const int kMaxDepth = 12;

struct Reader {
    const char* p;
    const char* e;
    std::string err;
    bool fail(const char* m) { if (err.empty()) err = m; return false; }
    void ws() { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    bool lit(const char* s) { size_t n = strlen(s); if ((size_t)(e - p) < n || strncmp(p, s, n)) return false; p += n; return true; }
    static void utf8(std::string& o, unsigned c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
    }
    bool hex4(unsigned* out) {
        if (e - p < 4) return fail("bad \\u escape");
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
            char c = *p++;
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
            else return fail("bad \\u escape");
        }
        *out = v;
        return true;
    }
    bool string(std::string* o) {
        if (p >= e || *p != '"') return fail("expected a string");
        p++;
        while (p < e && *p != '"') {
            unsigned char c = (unsigned char)*p++;
            if (c < 0x20) return fail("control character in a string");
            if (c != '\\') { *o += (char)c; continue; }
            if (p >= e) return fail("unfinished string");
            char x = *p++;
            switch (x) {
                case '"': *o += '"'; break; case '\\': *o += '\\'; break; case '/': *o += '/'; break;
                case 'b': *o += '\b'; break; case 'f': *o += '\f'; break; case 'n': *o += '\n'; break;
                case 'r': *o += '\r'; break; case 't': *o += '\t'; break;
                case 'u': {
                    unsigned u;
                    if (!hex4(&u)) return false;
                    if (u >= 0xD800 && u < 0xDC00) {   // surrogate pair
                        unsigned lo;
                        if (e - p < 2 || p[0] != '\\' || p[1] != 'u') return fail("bad surrogate pair");
                        p += 2;
                        if (!hex4(&lo) || lo < 0xDC00 || lo > 0xDFFF) return fail("bad surrogate pair");
                        u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (u >= 0xDC00 && u <= 0xDFFF) return fail("bad surrogate pair");
                    utf8(*o, u);
                } break;
                default: return fail("bad escape in a string");
            }
            if (o->size() > 4096) return fail("string too long");
        }
        if (p >= e) return fail("unfinished string");
        p++;
        return true;
    }
    bool number(double* out) {
        const char* s = p;
        if (p < e && *p == '-') p++;
        if (p >= e || !(*p >= '0' && *p <= '9')) return fail("bad number");
        while (p < e && ((*p >= '0' && *p <= '9') || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-')) p++;
        if (p - s > 32) return fail("number too long");
        char buf[40];
        memcpy(buf, s, (size_t)(p - s)); buf[p - s] = 0;
        char* end = nullptr;
        *out = strtod(buf, &end);
        if (!end || *end) return fail("bad number");
        if (!std::isfinite(*out)) return fail("bad number");
        return true;
    }
    bool value(Value* v, int depth) {
        if (depth > kMaxDepth) return fail("nested too deep");
        ws();
        if (p >= e) return fail("unexpected end of file");
        char c = *p;
        if (c == '{') {
            p++; v->type = Value::OBJ; ws();
            if (p < e && *p == '}') { p++; return true; }
            while (true) {
                ws();
                std::string k;
                if (!string(&k)) return false;
                ws();
                if (p >= e || *p != ':') return fail("expected ':'");
                p++;
                Value x;
                if (!value(&x, depth + 1)) return false;
                if (v->obj.size() >= kMaxItems) return fail("too many entries");
                v->obj.emplace_back(std::move(k), std::move(x));
                ws();
                if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == '}') { p++; return true; }
                return fail("expected ',' or '}'");
            }
        }
        if (c == '[') {
            p++; v->type = Value::ARR; ws();
            if (p < e && *p == ']') { p++; return true; }
            while (true) {
                Value x;
                if (!value(&x, depth + 1)) return false;
                if (v->arr.size() >= kMaxItems) return fail("too many entries");
                v->arr.push_back(std::move(x));
                ws();
                if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == ']') { p++; return true; }
                return fail("expected ',' or ']'");
            }
        }
        if (c == '"') { v->type = Value::STR; return string(&v->str); }
        if (lit("true")) { v->type = Value::BOOL; v->b = true; return true; }
        if (lit("false")) { v->type = Value::BOOL; v->b = false; return true; }
        if (lit("null")) { v->type = Value::NUL; return true; }
        v->type = Value::NUM;
        return number(&v->num);
    }
};
// the whole text must be one JSON value (a UTF-8 byte-order mark at the start is allowed)
inline bool parse(const std::string& text, Value* out, std::string* err) {
    if (text.size() > kMaxText) { if (err) *err = "file too big (64 KB max)"; return false; }
    Reader r;
    r.p = text.data(); r.e = text.data() + text.size();
    if (r.e - r.p >= 3 && (unsigned char)r.p[0] == 0xEF && (unsigned char)r.p[1] == 0xBB && (unsigned char)r.p[2] == 0xBF) r.p += 3;
    bool ok = r.value(out, 0);
    if (ok) { r.ws(); if (r.p != r.e) { ok = false; r.fail("extra text after the profile"); } }
    if (!ok && err) {
        int line = 1;
        for (const char* q = text.data(); q < r.p && q < r.e; q++) if (*q == '\n') line++;
        *err = r.err + " (line " + std::to_string(line) + ")";
    }
    return ok;
}
inline std::string quote(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
}  // namespace json

// ---------------------------------------------------------------------------------------------- JSON -> Def
static const int kProfileFormat = 1;
static const int kMaxConnect = 8;

namespace detail {
inline bool err(std::string* e, const std::string& m) { if (e) *e = m; return false; }
inline std::string lower(const std::string& s) { std::string o; for (char c : s) o += (char)std::tolower((unsigned char)c); return o; }
// an integer in [lo, hi]
inline bool intIn(const json::Value* v, int lo, int hi, int* out) {
    if (!v || v->type != json::Value::NUM) return false;
    double d = v->num;
    if (d != std::floor(d) || d < lo || d > hi) return false;
    *out = (int)d;
    return true;
}
// "#RRGGBB" or "RRGGBB"
inline bool rgb(const json::Value* v, uint32_t* out) {
    if (!v || v->type != json::Value::STR) return false;
    std::string s = v->str;
    if (!s.empty() && s[0] == '#') s = s.substr(1);
    if (s.size() != 6) return false;
    uint32_t x = 0;
    for (char c : s) {
        x <<= 4;
        if (c >= '0' && c <= '9') x |= (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') x |= (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') x |= (uint32_t)(c - 'A' + 10);
        else return false;
    }
    *out = x;
    return true;
}
// "F0 00 20 29 02 18 22 00 F7" -> Msg: a SysEx (F0 ... F7, 16 bytes max) or one 2-3 byte channel message
inline bool hexMsg(const std::string& s, Msg* m, std::string* why) {
    m->n = 0;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == ',')) i++;
        if (i >= s.size()) break;
        if (i + 1 >= s.size() || !isxdigit((unsigned char)s[i]) || !isxdigit((unsigned char)s[i + 1]) ||
            (i + 2 < s.size() && s[i + 2] != ' ' && s[i + 2] != ','))
            return err(why, "connect: write each byte as two hex digits, e.g. \"B0 00 00\"");
        if (m->n >= 16) return err(why, "connect: a message can have 16 bytes at most");
        m->b[m->n++] = (uint8_t)strtol(s.substr(i, 2).c_str(), nullptr, 16);
        i += 2;
    }
    if (m->n == 0) return err(why, "connect: empty message");
    uint8_t st = m->b[0];
    if (st == 0xF0) {
        if (m->n < 3 || m->b[m->n - 1] != 0xF7) return err(why, "connect: a SysEx must start with F0 and end with F7");
        for (int k = 1; k < m->n - 1; k++) if (m->b[k] > 0x7F) return err(why, "connect: SysEx data bytes must be 00-7F");
        return true;
    }
    if (st < 0x80 || st > 0xEF) return err(why, "connect: a message must start with a status byte 80-EF, or be a SysEx");
    int want = (st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 ? 2 : 3;
    if (m->n != want) return err(why, "connect: wrong length for that kind of message");
    for (int k = 1; k < m->n; k++) if (m->b[k] > 0x7F) return err(why, "connect: data bytes must be 00-7F");
    return true;
}
inline bool ctlType(const json::Value* v, uint8_t* out) {
    if (!v || v->type != json::Value::STR) return false;
    std::string t = lower(v->str);
    if (t == "note") { *out = C_NOTE; return true; }
    if (t == "cc") { *out = C_CC; return true; }
    return false;
}
}  // namespace detail

// Fill *d from a parsed profile. false + *e = what is wrong, in words a user can fix.
inline bool defFromJson(const json::Value& root, Def* d, std::string* e) {
    using json::Value;
    using namespace detail;
    if (root.type != Value::OBJ) return err(e, "the file must be one { ... } object");
    int fmt = kProfileFormat;
    if (const Value* f = root.get("format")) if (!intIn(f, 1, 1, &fmt)) return err(e, "\"format\" must be 1");
    // id, label, hints
    const Value* id = root.get("id");
    if (!id || id->type != Value::STR || id->str.empty() || id->str.size() > 48) return err(e, "\"id\" is missing (a short name, e.g. \"my-launchpad\")");
    std::string sid;
    for (char c : lower(id->str)) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') sid += c;
        else if (c == ' ') sid += '-';
        else return err(e, "\"id\" can only use letters, numbers, - and _");
    }
    d->id = "user:" + sid;
    const Value* label = root.get("label");
    if (!label || label->type != Value::STR || label->str.empty()) return err(e, "\"label\" is missing (the name shown in the Controller menu)");
    if (label->str.size() > 64) return err(e, "\"label\" is too long (64 characters max)");
    d->label = label->str + " (your file)";
    if (const Value* v = root.get("port")) { if (v->type != Value::STR || v->str.size() > 120) return err(e, "\"port\" must be text"); d->portHint = v->str; }
    else d->portHint = "the controller's MIDI port";
    if (const Value* v = root.get("play")) { if (v->type != Value::STR || v->str.size() > 120) return err(e, "\"play\" must be text"); d->playHint = v->str; }
    else d->playHint = "see the profile file";
    d->match.clear();
    if (const Value* m = root.get("match")) {
        auto add = [&](const Value& x) -> bool {
            if (x.type != Value::STR || x.str.size() < 3 || x.str.size() > 60) return false;
            d->match.push_back(lower(x.str));
            return true;
        };
        if (m->type == Value::STR) { if (!add(*m)) return err(e, "\"match\" pieces need 3-60 characters"); }
        else if (m->type == Value::ARR && m->arr.size() <= 8) { for (const Value& x : m->arr) if (!add(x)) return err(e, "\"match\" pieces need 3-60 characters"); }
        else return err(e, "\"match\" must be text or a list of up to 8 texts");
    }
    // the grid
    const Value* g = root.get("grid");
    if (!g || g->type != Value::OBJ) return err(e, "\"grid\" is missing");
    d->padType = C_NOTE;
    if (const Value* t = g->get("type")) if (!ctlType(t, &d->padType)) return err(e, "grid \"type\" must be \"note\" or \"cc\"");
    d->padChannel = -1;
    if (const Value* c = g->get("channel")) {
        int ch;
        if (c->type == Value::STR && lower(c->str) == "any") ch = 0;
        else if (!intIn(c, 0, 16, &ch)) return err(e, "grid \"channel\" must be 1-16, or 0 / \"any\"");
        d->padChannel = ch - 1;
    }
    for (auto& r : d->pad) for (auto& x : r) x = -1;
    if (const Value* rows = g->get("rows")) {
        if (rows->type != Value::ARR || rows->arr.size() != 8) return err(e, "grid \"rows\" must be 8 rows, top row first");
        for (int r = 0; r < 8; r++) {
            const Value& row = rows->arr[r];
            if (row.type != Value::ARR || row.arr.size() != 8) return err(e, "every grid row needs 8 numbers, left to right");
            for (int c = 0; c < 8; c++) {
                int n;
                if (row.arr[c].type == Value::NUL) continue;   // null = no pad there
                if (!intIn(&row.arr[c], 0, 127, &n)) return err(e, "grid numbers must be 0-127");
                d->pad[r][c] = (int16_t)n;
            }
        }
    } else {
        int tl, rs, dn;
        if (!intIn(g->get("topLeft"), 0, 127, &tl) || !intIn(g->get("right"), -127, 127, &rs) || !intIn(g->get("down"), -127, 127, &dn))
            return err(e, "grid needs \"rows\", or \"topLeft\" + \"right\" + \"down\" (the number of the top-left pad, then how it changes one pad to the right and one row down)");
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
            int n = tl + c * rs + r * dn;
            if (n < 0 || n > 127) return err(e, "grid: topLeft / right / down go outside 0-127");
            d->pad[r][c] = (int16_t)n;
        }
    }
    if (!d->index()) return err(e, "grid: two pads have the same number");
    // lights
    d->ledChannel = 0; d->padLed = PL_PALETTE; d->btnLed = BL_PALETTE; d->colors.clear(); d->offVel = 0; d->btnOn = 1; d->btnOff = 0;
    if (const Value* l = root.get("lights")) {
        if (l->type != Value::OBJ) return err(e, "\"lights\" must be an object");
        int ch;
        if (const Value* c = l->get("channel")) { if (!intIn(c, 1, 16, &ch)) return err(e, "lights \"channel\" must be 1-16"); d->ledChannel = (uint8_t)(ch - 1); }
        if (const Value* p = l->get("pads")) {
            std::string s = p->type == Value::STR ? lower(p->str) : "";
            if (s == "palette") d->padLed = PL_PALETTE;
            else if (s == "list") d->padLed = PL_LIST;
            else if (s == "apc-mk2") d->padLed = PL_APC_MK2;
            else return err(e, "lights \"pads\" must be \"palette\", \"list\" or \"apc-mk2\"");
        }
        if (const Value* b = l->get("buttons")) {
            std::string s = b->type == Value::STR ? lower(b->str) : "";
            if (s == "palette") d->btnLed = BL_PALETTE;
            else if (s == "list") d->btnLed = BL_LIST;
            else if (s == "onoff" || s == "on-off") d->btnLed = BL_ONOFF;
            else return err(e, "lights \"buttons\" must be \"palette\", \"list\" or \"onoff\"");
        }
        int x;
        if (const Value* v = l->get("off")) { if (!intIn(v, 0, 127, &x)) return err(e, "lights \"off\" must be 0-127"); d->offVel = (uint8_t)x; }
        if (const Value* v = l->get("buttonOn")) { if (!intIn(v, 0, 127, &x)) return err(e, "lights \"buttonOn\" must be 0-127"); d->btnOn = (uint8_t)x; }
        if (const Value* v = l->get("buttonOff")) { if (!intIn(v, 0, 127, &x)) return err(e, "lights \"buttonOff\" must be 0-127"); d->btnOff = (uint8_t)x; }
        if (const Value* cl = l->get("colors")) {
            if (cl->type != Value::ARR || cl->arr.size() > 128) return err(e, "lights \"colors\" must be a list of [velocity, \"#RRGGBB\"]");
            for (const Value& pr : cl->arr) {
                int vel; uint32_t c;
                if (pr.type != Value::ARR || pr.arr.size() != 2 || !intIn(&pr.arr[0], 0, 127, &vel) || !rgb(&pr.arr[1], &c))
                    return err(e, "each lights colour is [velocity 0-127, \"#RRGGBB\"]");
                d->colors.push_back({(uint8_t)vel, c});
            }
        }
    }
    if ((d->padLed == PL_LIST || d->btnLed == BL_LIST) && d->colors.empty()) return err(e, "lights \"list\" needs a \"colors\" list");
    // buttons
    d->binds.clear();
    if (const Value* bs = root.get("buttons")) {
        if (bs->type != Value::ARR || bs->arr.size() > 128) return err(e, "\"buttons\" must be a list (128 max)");
        for (size_t i = 0; i < bs->arr.size(); i++) {
            const Value& b = bs->arr[i];
            std::string at = "button " + std::to_string(i + 1) + ": ";
            if (b.type != Value::OBJ) return err(e, at + "must be { \"type\", \"number\", \"does\" }");
            Bind bd;
            int n;
            if (!ctlType(b.get("type"), &bd.type)) return err(e, at + "\"type\" must be \"note\" or \"cc\"");
            if (!intIn(b.get("number"), 0, 127, &n)) return err(e, at + "\"number\" must be 0-127");
            bd.num = (uint8_t)n;
            const Value* does = b.get("does");
            int t = does && does->type == Value::STR ? targetFromName(does->str) : -1;
            if (t < 0 || t == T_NONE) return err(e, at + "\"does\" must be PLAY, REC, SCENE 1-8, GROUP A-H, STRIP 1-8, KNOB, SHIFT ... (see the docs)");
            bd.normal = (int16_t)t;
            bd.shifted = (int16_t)t;
            if (const Value* s = b.get("shift")) {
                int ts = s->type == Value::STR ? targetFromName(s->str) : -1;
                if (ts < 0) return err(e, at + "\"shift\" must be a name like \"does\", or \"NONE\"");
                bd.shifted = (int16_t)ts;
            }
            if (t == T_SHIFT) bd.shifted = T_SHIFT;
            if (Translator::isFaderTarget(t) && bd.type != C_CC) return err(e, at + "STRIP / KNOB need a fader or knob that sends a CC");
            if (bd.type == d->padType && d->padAt[bd.num] >= 0) return err(e, at + "that number is already a grid pad");
            for (const Bind& o : d->binds) if (o.type == bd.type && o.num == bd.num) return err(e, at + "that number is used twice");
            d->binds.push_back(bd);
        }
    }
    // connect messages
    d->connect.clear();
    if (const Value* cs = root.get("connect")) {
        if (cs->type != Value::ARR || (int)cs->arr.size() > kMaxConnect) return err(e, "\"connect\" must be a list of up to 8 messages");
        for (const Value& c : cs->arr) {
            if (c.type != Value::STR) return err(e, "\"connect\" messages are text, e.g. \"F0 00 20 29 02 18 22 00 F7\"");
            Msg m;
            if (!hexMsg(c.str, &m, e)) return false;
            d->connect.push_back(m);
        }
    }
    (void)fmt;
    return true;
}
// text -> Def (file name and text kept on it, so a reload can skip a file that did not change)
inline bool defFromText(const std::string& text, Def* d, std::string* e, const std::string& file = "") {
    json::Value v;
    if (!json::parse(text, &v, e)) return false;
    if (!defFromJson(v, d, e)) return false;
    d->file = file;
    d->source = text;
    return true;
}

// ---------------------------------------------------------------------------------------------- Def -> JSON
inline std::string hexOf(const Msg& m) {
    std::string s;
    char b[4];
    for (int i = 0; i < m.n; i++) { snprintf(b, sizeof b, i ? " %02X" : "%02X", m.b[i]); s += b; }
    return s;
}
// A profile file for d (what LEARN saves). `bareId` = the id without "user:", `bareLabel` = without " (your file)".
inline std::string profileText(const Def& d, const std::string& bareId, const std::string& bareLabel) {
    using json::quote;
    std::string o = "{\n  \"format\": 1,\n";
    o += "  \"id\": " + quote(bareId) + ",\n";
    o += "  \"label\": " + quote(bareLabel) + ",\n";
    o += "  \"match\": [";
    for (size_t i = 0; i < d.match.size(); i++) o += (i ? ", " : "") + quote(d.match[i]);
    o += "],\n";
    o += "  \"port\": " + quote(d.portHint) + ",\n";
    o += "  \"play\": " + quote(d.playHint) + ",\n";
    o += "  \"connect\": [";
    for (size_t i = 0; i < d.connect.size(); i++) o += (i ? ", " : "") + quote(hexOf(d.connect[i]));
    o += "],\n";
    o += "  \"grid\": {\n    \"type\": " + std::string(d.padType == C_CC ? "\"cc\"" : "\"note\"") + ",\n";
    o += "    \"channel\": " + std::to_string(d.padChannel + 1) + ",\n";
    // a straight-line grid is written as topLeft / right / down, anything else as 8 rows
    int tl = d.pad[0][0], rs = d.pad[0][1] - tl, dn = d.pad[1][0] - tl;
    bool linear = tl >= 0;
    for (int r = 0; r < 8 && linear; r++) for (int c = 0; c < 8; c++) if (d.pad[r][c] != tl + c * rs + r * dn) { linear = false; break; }
    if (linear) o += "    \"topLeft\": " + std::to_string(tl) + ", \"right\": " + std::to_string(rs) + ", \"down\": " + std::to_string(dn) + "\n";
    else {
        o += "    \"rows\": [\n";
        for (int r = 0; r < 8; r++) {
            o += "      [";
            for (int c = 0; c < 8; c++) o += (c ? ", " : "") + (d.pad[r][c] < 0 ? std::string("null") : std::to_string(d.pad[r][c]));
            o += r < 7 ? "],\n" : "]\n";
        }
        o += "    ]\n";
    }
    o += "  },\n";
    o += "  \"lights\": {\n    \"channel\": " + std::to_string(d.ledChannel + 1) + ",\n";
    o += "    \"pads\": " + std::string(d.padLed == PL_LIST ? "\"list\"" : d.padLed == PL_APC_MK2 ? "\"apc-mk2\"" : "\"palette\"") + ",\n";
    o += "    \"buttons\": " + std::string(d.btnLed == BL_LIST ? "\"list\"" : d.btnLed == BL_ONOFF ? "\"onoff\"" : "\"palette\"") + ",\n";
    o += "    \"off\": " + std::to_string(d.offVel) + ", \"buttonOn\": " + std::to_string(d.btnOn) + ", \"buttonOff\": " + std::to_string(d.btnOff);
    if (!d.colors.empty()) {
        o += ",\n    \"colors\": [";
        char b[24];
        for (size_t i = 0; i < d.colors.size(); i++) { snprintf(b, sizeof b, "%s[%d, \"#%06X\"]", i ? ", " : "", d.colors[i].vel, (unsigned)d.colors[i].rgb); o += b; }
        o += "]";
    }
    o += "\n  },\n";
    o += "  \"buttons\": [";
    for (size_t i = 0; i < d.binds.size(); i++) {
        const Bind& b = d.binds[i];
        o += i ? ",\n" : "\n";
        o += "    {\"type\": " + std::string(b.type == C_CC ? "\"cc\"" : "\"note\"") + ", \"number\": " + std::to_string(b.num) +
             ", \"does\": " + quote(targetName(b.normal));
        if (b.shifted != b.normal) o += ", \"shift\": " + quote(b.shifted == T_NONE ? std::string("NONE") : targetName(b.shifted));
        o += "}";
    }
    o += d.binds.empty() ? "]\n" : "\n  ]\n";
    o += "}\n";
    return o;
}

}  // namespace gridctl
