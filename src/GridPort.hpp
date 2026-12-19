#pragma once

#include <rack.hpp>
#include <algorithm>
#include <fstream>
#include <sstream>
#include "GridController.hpp"
#include "GridProfiles.hpp"

namespace gridctl {

inline std::string userFolder() { return rack::asset::user("NoiZeeToyZ/controllers"); }

inline std::vector<std::string>& loadReport() { static std::vector<std::string> r; return r; }

inline void loadUserProfiles() {
    std::vector<std::string>& rep = loadReport();
    rep.clear();
    std::string dir = userFolder();
    try {
        if (!rack::system::isDirectory(dir)) rack::system::createDirectories(dir);
        std::vector<std::string> files = rack::system::getEntries(dir);
        std::sort(files.begin(), files.end());
        int n = 0;
        for (const std::string& f : files) {
            if (rack::system::getExtension(f) != ".json" || !rack::system::isFile(f)) continue;
            if (++n > MAX_USER) { rep.push_back("Too many files: the first 64 are read"); break; }
            std::string name = rack::system::getFilename(f);
            if (rack::system::getFileSize(f) > (uint64_t)json::kMaxText) { rep.push_back(name + ": too big (64 KB max)"); continue; }
            std::ifstream in(f, std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            Def d;
            std::string e;
            if (!defFromText(ss.str(), &d, &e, f)) { rep.push_back(name + ": " + e); continue; }
            if (addUser(std::move(d)) < 0) rep.push_back(name + ": no free slot, restart Rack to reload it");
        }
    } catch (std::exception& ex) {
        rep.push_back(std::string("Could not read the folder: ") + ex.what());
    }
}
inline void ensureUserProfilesLoaded() {
    static bool done = false;
    if (!done) { done = true; loadUserProfiles(); }
}

struct Port {
    int sel = AUTO;
    std::string selId;
    int kind = JAM;
    Translator tr;
    bool connected = false, wasActive = false;
    int lastSel = -99, lastIn = -99, lastOut = -99, lastInDrv = -99, lastOutDrv = -99, lastGen = -1;

    Port() { ensureUserProfilesLoaded(); }

    void resolve(rack::midi::Port* in, rack::midi::Port& out) {
        int gen = registryGen().load();
        if (gen != lastGen && !selId.empty()) {
            int k = kindFromId(selId.c_str());
            sel = k >= 0 ? k : AUTO;
        }
        int i = in ? in->getDeviceId() : lastIn, o = out.getDeviceId(), id = in ? in->getDriverId() : lastInDrv, od = out.getDriverId(), s = sel;
        if (s == lastSel && i == lastIn && o == lastOut && id == lastInDrv && od == lastOutDrv && gen == lastGen) return;
        lastSel = s; lastIn = i; lastOut = o; lastInDrv = id; lastOutDrv = od; lastGen = gen;
        int k = s;
        if (k == AUTO) {
            k = -1;
            if (o >= 0) k = kindFromDeviceName(out.getDeviceName(o));
            if (k < 0 && in && i >= 0) k = kindFromDeviceName(in->getDeviceName(i));
            if (k < 0) k = JAM;
        }
        if (!validKind(k)) k = JAM;
        kind = k;
        tr.kind = k;
        tr.reset();
        connected = false;
    }

    void sendDevice(rack::midi::Output& out, const MsgList& l) {
        if (!l.n) return;
        int ch = out.channel;
        out.channel = -1;
        for (int i = 0; i < l.n; i++) {
            rack::midi::Message m;
            m.bytes.assign(l.m[i].b, l.m[i].b + l.m[i].n);
            out.sendMessage(m);
        }
        out.channel = ch;
    }

    bool pop(rack::midi::InputQueue& in, rack::midi::Output& out, rack::midi::Message* msg, int64_t frame, int padBase, bool active) {
        resolve(&in, out);
        if (kind == JAM) return in.tryPop(msg, frame);
        if (active && !wasActive) { connected = false; tr.reset(); }
        wasActive = active;
        rack::midi::Message raw;
        while (in.tryPop(&raw, frame)) {
            Msg j;
            MsgList rep;
            bool ok = tr.toJam(raw.bytes.data(), (int)raw.bytes.size(), padBase, &j, &rep);
            if (active) sendDevice(out, rep);
            if (ok) {
                msg->bytes.assign(j.b, j.b + j.n);
                msg->frame = raw.frame;
                return true;
            }
        }
        return false;
    }

    void send(rack::midi::Output& out, const rack::midi::Message& m, int padBase) {
        resolve(NULL, out);
        if (kind == JAM) { out.sendMessage(m); return; }
        MsgList l;
        if (!connected) { connectMsgs(kind, &l); connected = true; }
        tr.ledToDevice(m.bytes.data(), (int)m.bytes.size(), padBase, &l);
        sendDevice(out, l);
    }

    void choose(int k) {
        sel = k;
        selId = validKind(k) && def(k).user ? def(k).id : "";
    }
    void toJson(json_t* root) {
        std::string id = !selId.empty() ? selId : std::string(kindId(sel));
        json_object_set_new(root, "controller", json_string(id.c_str()));
    }
    void fromJson(json_t* root) {
        json_t* j = json_object_get(root, "controller");
        const char* s = j ? json_string_value(j) : nullptr;
        if (!s) { sel = JAM; selId.clear(); return; }
        int k = kindFromId(s);
        if (k == -2) { sel = AUTO; selId = s; return; }
        choose(k);
    }

    void appendMenu(rack::ui::Menu* menu) {
        Port* p = this;
        menu->addChild(rack::createSubmenuItem("Controller", kindLabel(sel), [=](rack::ui::Menu* sub) {
            auto item = [=](int k) {
                sub->addChild(rack::createCheckMenuItem(kindLabel(k), "", [=]() { return p->sel == k; }, [=]() { p->choose(k); }));
            };
            item(AUTO);
            for (int k = 0; k < NUM_BUILTIN; k++) item(k);
            std::vector<int> users = userKindsForMenu();
            if (!users.empty()) {
                sub->addChild(new rack::ui::MenuSeparator);
                sub->addChild(rack::createMenuLabel("Your controller files"));
                for (int k : users) item(k);
            }
            if (!p->selId.empty() && kindFromId(p->selId.c_str()) < 0)
                sub->addChild(rack::createMenuLabel("Missing file for \"" + p->selId.substr(p->selId.find(':') + 1) + "\": using Auto"));
            sub->addChild(new rack::ui::MenuSeparator);
            const Def& d = def(p->kind);
            sub->addChild(rack::createMenuLabel("In use: " + d.label));
            sub->addChild(rack::createMenuLabel("MIDI port: " + d.portHint));
            sub->addChild(rack::createMenuLabel("PLAY: " + d.playHint + " (with a COMPOSER: the song)"));
            if (p->kind != JAM) sub->addChild(rack::createMenuLabel("One controller at a time: the last clicked module owns it"));
            if (d.label.find("(beta)") != std::string::npos) sub->addChild(rack::createMenuLabel("beta: not yet tried on this controller"));
            sub->addChild(new rack::ui::MenuSeparator);
            sub->addChild(rack::createMenuItem("Reload controller files", "", []() { loadUserProfiles(); }));
            sub->addChild(rack::createMenuItem("Open controller files folder", "", []() {
                std::string dir = userFolder();
                rack::system::createDirectories(dir);
                rack::system::openDirectory(dir);
            }));
            sub->addChild(rack::createMenuLabel("Make a file for any 8x8 grid: JAM PROBE > LEARN"));
            for (const std::string& r : loadReport()) sub->addChild(rack::createMenuLabel(r));
        }));
    }
};

}
