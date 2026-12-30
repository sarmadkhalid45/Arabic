// Sound tab, voice recording, automatic captions, project packages and cloud storage, with the dialogs they need.
#include "app.h"
#include "captions.h"
#include "cloud.h"
#include "music.h"
#include "record.h"
#include "zip.h"
#include <cmath>
#include <ctime>
#include <set>

static int S(double v) { return a.ui.S(v); }
static void warn(const std::string &s) { MessageBoxW(a.hwnd, wide(s).c_str(), L"" APP_NAME, MB_ICONWARNING); }
static bool ask(const std::string &s) { return MessageBoxW(a.hwnd, wide(s).c_str(), L"" APP_NAME, MB_OKCANCEL | MB_ICONQUESTION) == IDOK; }
static bool exists(const std::string &p) { return GetFileAttributesW(wide(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::string fileName(const std::string &p) { return p.substr(p.find_last_of("\\/") + 1); }
static std::string subDir(const std::string &base, const char *n) { std::string d = base + "\\" + n; CreateDirectoryW(wide(d).c_str(), nullptr); return d; }
static std::string stamp() { time_t t = time(nullptr); char b[40]; strftime(b, sizeof b, "%Y-%m-%d %H.%M.%S", localtime(&t)); return b; }
static std::string freeName(const std::string &dir, const std::string &name, const char *ext) {      // never overwrites
    std::string f = dir + "\\" + name + ext;
    for (int i = 2; exists(f); i++) f = dir + "\\" + name + " (" + std::to_string(i) + ")" + ext;
    return f;
}

// ---- background tasks behind a progress dialog ----
static struct { std::thread th; std::string title, result; std::atomic<double> f{0}; std::atomic<bool> cancel{false}, done{false}; std::function<void(std::string)> fin; double began = 0; } job;
void App::runTask(const std::string &title, std::function<std::string(const std::function<bool(double)> &)> work, std::function<void(std::string)> fin) {
    if (ex.stage == MD_TASK || ex.stage == MD_EXPORTING) return;
    player.pause();
    worker.hold = true;
    job.title = title; job.result.clear(); job.f = 0; job.cancel = job.done = false; job.fin = fin; job.began = nowSec();
    ex.stage = MD_TASK;
    dirty |= P_ALL | P_MODAL;
    job.th = std::thread([this, work] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        double last = 0;
        std::string r;
        try {
            r = work([&](double f) { job.f = f; double n = nowSec(); if (n - last > 0.1) { last = n; PostMessageW(hwnd, WM_TASK, 0, 0); } return !job.cancel; });
        } catch (std::bad_alloc &) { r = "There is not enough free memory. Close other programs and try again."; }
        job.result = r;
        job.done = true;
        PostMessageW(hwnd, WM_TASK, 1, 0);
    });
}
void App::taskMessage() {
    if (ex.stage != MD_TASK) return;
    dirty |= P_MODAL;
    if (!job.done) return;
    job.th.join();
    ex.stage = MD_NONE;
    worker.hold = false;
    dirty |= P_ALL;
    auto f = std::move(job.fin);
    job.fin = nullptr;
    f(job.result);
}
void App::stopTask() { job.cancel = true; if (job.th.joinable()) job.th.join(); ex.stage = MD_NONE; }

// ---- built-in music and effects ----
static std::string stockFile(int i) { return subDir(dataDir(), "music") + "\\" + kStock[i].name + ".wav"; }
static std::string makeStockFile(int i) { return exists(stockFile(i)) || writeFile(stockFile(i), wavBytes(makeStock(i))) ? "" : "The sound could not be saved. Is the disk full?"; }
static bool isStock(const std::string &path) { return stockIndex(fileName(path)) >= 0 && path.size() > 6 && path.find("FeatherCut\\music\\") != path.npos; }
void restoreStock(Media &m) {               // a project from another computer: make its built-in music here
    if (exists(m.path) || !isStock(m.path)) return;
    int i = stockIndex(fileName(m.path));
    if (makeStockFile(i).empty()) m.path = stockFile(i);
}
static int hearing = -1;
static double hearingEnd = 0;
static void hush() { if (hearing >= 0) { PlaySoundW(nullptr, nullptr, 0); hearing = -1; a.dirty |= P_LEFT; } }
static void withStock(int i, std::function<void()> then) {
    if (exists(stockFile(i))) { then(); return; }
    a.runTask(std::string("Preparing \"") + kStock[i].name + "\"", [i](const std::function<bool(double)> &) { return makeStockFile(i); }, [then](std::string e) { if (e.empty()) then(); else warn(e); });
}
static void hear(int i) {
    bool same = hearing == i;
    hush();
    if (!same) withStock(i, [i] {
        if (a.player.playing()) a.togglePlay();
        WIN32_FILE_ATTRIBUTE_DATA d{};
        GetFileAttributesExW(wide(stockFile(i)).c_str(), GetFileExInfoStandard, &d);
        if (PlaySoundW(wide(stockFile(i)).c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT)) { hearing = i; hearingEnd = nowSec() + d.nFileSizeLow / 192000.0; } else a.say("No sound device was found.");
        a.dirty |= P_LEFT;
    });
}
static void addStock(int i) {
    hush();
    withStock(i, [i] {
        MediaP m = a.importOne(stockFile(i));
        if (!m) { warn("The sound could not be opened."); return; }
        double end = a.p.duration(), t = a.p.snapFrame(a.player.time());
        if (kStock[i].music && t >= end - 0.05) t = 0;
        a.addMedia(m->id, t, -1);
        Clip *c = a.cur();
        if (c && kStock[i].music && end - c->start > 2 && c->end() > end + 0.02) {     // stop with the video; still the same undo step
            a.p.trimRight(c->id, end);
            c->fadeOut = 1.5f;
            a.publish();
        }
    });
}

// ---- voice recording ----
static Recorder rec;
static struct { double head = 0, offset = 0; int n = 0; bool synced = false, video = false; int device = -1; bool playSound = false; } rs;
bool App::recording() const { return rec.on(); }
void App::startRecording() {
    if (rec.on() || ex.stage) return;
    hush();
    if (player.playing()) player.pause();
    std::string d = subDir(docsDir(), "Recordings"), e;
    rs.head = p.snapFrame(player.time());
    if (rs.head >= p.duration() - 0.05 && p.duration() > 0) rs.head = p.duration();
    rs.offset = 0; rs.n = 0; rs.video = rs.head < p.duration();
    e = rec.start(rs.device, freeName(d, "Voice " + stamp(), ".wav"));
    if (!e.empty()) { warn(e); return; }
    if (rs.video) { player.mute = !rs.playSound; player.play(); worker.hold = true; }
    SetTimer(hwnd, 2, 50, nullptr);
    dirty |= P_ALL;
}
void App::pumpRecording() {
    if (!rec.on()) return;
    rec.pump();
    // Sound arrives in chunks, so the microphone's position lags between them: the smallest difference is the true one.
    // Compare both clocks while the video plays, so the voice lands exactly where it was spoken.
    if (rs.video && player.playing() && rec.micPos() > 0.3 && rs.n < 40) { double o = player.time() - rec.micPos(); rs.offset = rs.n++ ? std::min(rs.offset, o) : o; }
    dirty |= P_LEFT;
    if (rec.failed) { stopRecording(); warn("The recording was stopped: the disk is full or the microphone was unplugged. What was recorded so far is kept."); }
}
void App::stopRecording() {
    if (!rec.on()) return;
    KillTimer(hwnd, 2);
    bool ok = rec.stop();
    if (player.playing()) player.pause();
    player.mute = false;
    worker.hold = false;
    dirty |= P_ALL;
    if (!ok) { say("Nothing was recorded."); return; }
    MediaP m = importOne(rec.path);
    if (!m) { warn("The recording could not be opened:\n" + rec.path); return; }
    beginEdit();
    Clip c;
    c.kind = CK_AUDIO; c.id = p.nextId++; c.media = m->id; c.dur = m->dur; c.start = rs.head;
    double at = rs.n ? rs.offset : rs.head, cut = rs.head - at;     // sound from before the picture moved
    if (cut > 0 && cut < c.dur - 0.2) { c.in = cut; c.dur -= cut; } else if (cut < 0 && cut > -10) c.start = at;      // Bluetooth microphones can start seconds late
    c.dur = std::max(1.0 / p.fps, floor(c.dur * p.fps + 0.01) / p.fps);
    p.place(c, p.visualTracks());
    sel = {c.id};
    changed();
    player.seek(c.start);
    head = c.start;
    say("Recording added to the timeline.");
}

int paneSound(Rc g, int y) {
    Ui &u = a.ui;
    bool on = rec.on();
    Rc b{g.x, y, g.w, S(36)};
    if (u.button("rec", b, on ? "Stop recording   " + fmtTime(rec.seconds(), false) : "Record your voice", on)) { if (on) a.stopRecording(); else u.later.push_back([] { a.startRecording(); }); }
    if (!on) u.icon(IC_MIC, {b.x + S(6), b.y, S(28), b.h}, col::accent, 17);
    y += S(42);
    if (on) {
        u.fill({g.x, y, g.w, S(6)}, col::raised);
        float l = std::min(1.f, sqrtf(rec.level));
        u.fill({g.x, y, (int)(g.w * l), S(6)}, l > 0.97f ? RGB(230, 80, 70) : col::good);
        y += S(12);
        u.text({g.x, y, g.w, S(32)}, "Speak now. Press the button, Space or Esc to stop.", col::dim, DT_WORDBREAK, u.small);
        y += S(38);
    } else {
        static std::vector<std::string> d;         // asking Windows is slow on some computers
        static double asked = -99;
        if (nowSec() - asked > 10) { d = Recorder::devices(); asked = nowSec(); }
        if (rs.device >= (int)d.size()) rs.device = -1;
        if (d.size() > 1) {
            if (u.combo("mic", {g.x, y, g.w, S(26)}, "Microphone", rs.device < 0 ? "Automatic" : d[rs.device])) u.later.push_back([] { auto m = d; m.insert(m.begin(), "Automatic"); int k = a.ui.menu(m, rs.device + 1); if (k >= 0) rs.device = k - 1; });
            y += S(30);
        }
        if (u.toggle("recplay", {g.x, y, g.w, S(26)}, "Hear the video (use headphones)", rs.playSound)) { rs.playSound = !rs.playSound; a.dirty |= P_LEFT; }
        y += S(32);
    }
    if (hearing >= 0 && nowSec() > hearingEnd) hearing = -1;
    for (int part = 0; part < 2; part++) {
        u.text({g.x, y, g.w, S(24)}, part ? "Sound effects" : "Music", col::dim, DT_L, u.bold);
        y += S(26);
        int h = S(part ? 30 : 40);
        for (int i = 0; i < kStockCount; i++) if (kStock[i].music == !part) {
            Rc r{g.x, y, g.w, h}, all = r;
            y += h + S(4);
            if (r.b() < u.clip.y || r.y > u.clip.b()) continue;
            u.round(r, u.over(r) ? col::hover : col::raised);
            Rc pl = r.left(S(34)), add = r.right(S(34));
            if (u.iconButton("hear", pl.in(S(2)), hearing == i ? IC_PAUSE : IC_PLAY, "Listen", hearing == i, !on, i)) { int k = i; u.later.push_back([k] { hear(k); }); }
            if (u.iconButton("addsnd", add.in(S(2)), IC_PLUS, "Add at the playhead", false, !on, i)) { int k = i; u.later.push_back([k] { addStock(k); }); }
            if (part) u.text(r, kStock[i].name);
            else { u.text({r.x, r.y + S(3), r.w, S(18)}, kStock[i].name); u.text({r.x, r.y + S(20), r.w, S(15)}, kStock[i].mood, col::dim, DT_L, u.small); }
            if (u.dbl && u.over(all) && !pl.has(u.mx, u.my) && !add.has(u.mx, u.my) && !on) { int k = i; u.later.push_back([k] { addStock(k); }); }
        }
        y += S(6);
    }
    u.text({g.x, y, g.w, S(46)}, "Made for " APP_NAME ". Free to use in any video, also on YouTube and in paid work.", col::faint, DT_WORDBREAK, u.small);
    return y + S(48);
}
void soundTick() { if (hearing >= 0 && nowSec() > hearingEnd) { hearing = -1; a.dirty |= P_LEFT; } }

// ---- automatic captions ----
static struct { size_t model = 0; bool longLines = true, selected = false; } cs;
void App::openCaptions() {
    if (ex.stage || rec.on()) return;
    bool any = false, selAny = false;
    for (auto &t : p.tracks) for (auto &c : t.clips) if (MediaP m = c.kind == CK_VIDEO || c.kind == CK_AUDIO ? p.findMedia(c.media) : nullptr) if (m->hasA && !m->missing && !isStock(m->path)) { any = true; selAny |= selected(c.id); }
    if (!any) { warn("Put a video or a recording with speech on the timeline first."); return; }
    cs.longLines = p.w >= p.h;
    cs.selected = selAny && sel.size() > 1;
    player.pause();
    hush();
    ex.stage = MD_CAPTIONS;
    dirty |= P_ALL;
}
static void addLanguage() {
    auto f = openDialogFiles(L"Vosk language model\0*.zip\0", false, L"Add a caption language");
    if (f.empty()) return;
    std::string z = f[0];
    a.ex.stage = MD_NONE;
    a.runTask("Installing the language", [z](const std::function<bool(double)> &p) { return addSpeechModel(z, p); }, [](std::string e) {
        if (!e.empty() && e != "Cancelled") warn(e);
        auto m = speechModels();
        if (e.empty()) cs.model = m.empty() ? 0 : m.size() - 1;
        a.ex.stage = MD_CAPTIONS;
    });
}
static void makeCaptions(const SpeechModel &m) {
    auto q = std::make_shared<Project>(a.p);
    for (auto &t : q->tracks) t.clips.erase(std::remove_if(t.clips.begin(), t.clips.end(), [&](const Clip &c) {
        MediaP x = q->findMedia(c.media);
        return c.kind == CK_TEXT || c.kind == CK_IMAGE || !x || x->missing || isStock(x->path) || (cs.selected && !a.selected(c.id));
    }), t.clips.end());
    if (q->duration() <= 0) { warn("The selected clips have no speech to listen to."); return; }
    auto w = std::make_shared<std::vector<Word>>();
    bool en = m.name.compare(0, 2, "En") == 0 || m.name.find("-en") != std::string::npos;
    int chars = cs.longLines ? 38 : 20;
    a.ex.stage = MD_NONE;
    a.runTask("Listening and writing captions", [=](const std::function<bool(double)> &p) { return hearWords(*q, m, *w, p); }, [=](std::string e) {
        if (e == "Cancelled") return;
        if (!e.empty()) { warn(e); return; }
        auto v = captionLines(*w, chars, en);
        if (v.empty()) { warn("No speech was recognised."); return; }
        a.beginEdit();
        a.p.tidy();
        int track = a.p.addTrack(false);
        a.sel.clear();
        double lastEnd = 0;
        for (auto &c : v) {
            Clip n = textStyle(7);
            n.id = a.p.nextId++; n.text = c.text;
            n.start = std::max(a.p.snapFrame(c.start), lastEnd);
            n.dur = std::max(a.p.snapFrame(c.end()) - n.start, 1.0 / a.p.fps);
            lastEnd = n.end();
            track = a.p.place(n, track);
            a.sel.push_back(n.id);
        }
        a.inspTab = 0;
        a.changed();
        a.say(std::to_string(v.size()) + " captions added. Check the words: some will be wrong.");
    });
}

// ---- project packages: the project and all its files in one ----
static std::string packProject(const Project &src, const std::string &out, const std::function<bool(double)> &prog) {
    Project q = src;
    q.media.clear();
    std::vector<ZipItem> items;
    std::set<int> used;
    for (auto &t : src.tracks) for (auto &c : t.clips) if (c.kind != CK_TEXT) used.insert(c.media);
    for (auto &m : src.media) {
        if (!used.count(m->id)) continue;           // files that are not on the timeline stay out
        if (m->missing) return "This file is missing. Locate or remove it first:\n" + m->path;
        auto n = std::make_shared<Media>();
        n->id = m->id;
        std::string num = std::to_string(m->id) + " ", name = fileName(m->path);     // the number keeps equal names apart
        n->path = "media/" + (name.compare(0, num.size(), num) ? num + name : name);
        items.push_back({n->path, m->path, ""});
        q.media.push_back(n);
    }
    items.insert(items.begin(), ZipItem{"project.fcut", "", q.save()});
    std::string e = zipWrite(out, items, prog);
    if (!e.empty()) DeleteFileW(wide(out).c_str());
    return e;
}
static std::string projectName() { if (a.file.empty()) return "Untitled " + stamp().substr(0, 16); std::string n = fileName(a.file); return n.substr(0, n.rfind('.')); }
void App::savePackage() {
    if (p.duration() <= 0) { warn("The timeline is empty."); return; }
    std::string f = saveDialogFile(L"FeatherCut package\0*.fcutz\0", L"fcutz", projectName() + ".fcutz");
    if (f.empty()) return;
    auto q = std::make_shared<Project>(p);
    runTask("Saving the project with all its files", [=](const std::function<bool(double)> &g) {
        std::string e = packProject(*q, f + ".part", g);
        if (e.empty() && !MoveFileExW(wide(f + ".part").c_str(), wide(f).c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(wide(f + ".part").c_str()); e = "The file could not be replaced. Is it open in another program?"; }
        return e;
    }, [this](std::string e) { if (e.empty()) say("Project saved with all its files."); else if (e != "Cancelled") warn(e); });
}
static void unpack(const std::string &zip, const std::string &name, bool temp) {
    std::string dir = freeName(subDir(docsDir(), "Projects"), name, "");
    a.runTask("Opening the project", [=](const std::function<bool(double)> &g) {
        std::string e = zipExtract(zip, dir, g);
        if (e.empty() && !exists(dir + "\\project.fcut")) e = "This file is not a " APP_NAME " package.";
        if (!e.empty()) removeTree(dir);
        if (temp) DeleteFileW(wide(zip).c_str());
        return e;
    }, [=](std::string e) {
        if (!e.empty()) { if (e != "Cancelled") warn(e); return; }
        std::string f = dir + "\\" + name + ".fcut";            // so the title shows the project's name
        if (!MoveFileW(wide(dir + "\\project.fcut").c_str(), wide(f).c_str())) f = dir + "\\project.fcut";
        a.modified = false;             // already asked about unsaved changes
        a.open(f);
        a.say("Unpacked to " + dir);
    });
}
void App::openPackage(const std::string &f) {
    if (!confirmDiscard()) return;
    std::string n = fileName(f);
    unpack(f, n.substr(0, n.rfind('.')), false);
}

// ---- cloud storage ----
static CloudAcc acc;
static std::vector<CloudItem> files;
static int page = 0, picked = -1;
static std::string text(HWND h) { std::wstring s(GetWindowTextLengthW(h) + 1, 0); GetWindowTextW(h, &s[0], (int)s.size()); s.pop_back(); std::string t = utf8(s); size_t i = t.find_first_not_of(" \t"); return i == t.npos ? "" : t.substr(i, t.find_last_not_of(" \t") - i + 1); }
static void login(const std::string &err = "") {
    a.ex.stage = MD_LOGIN;
    a.dirty |= P_ALL;
    if (!err.empty()) { warn(err); a.ui.later.push_back([] { SetFocus(a.hCloud[2]); }); }
}
static void showFiles(bool firstTime) {
    CloudAcc c = acc;
    auto l = std::make_shared<std::vector<CloudItem>>();
    a.runTask("Connecting", [=](const std::function<bool(double)> &) { return cloudList(c, *l); }, [=](std::string e) {
        if (!e.empty()) { login(e); return; }
        if (firstTime) cloudSave(acc);
        SetWindowTextW(a.hCloud[2], L"");
        files = *l; page = 0; picked = -1;
        a.ex.stage = MD_CLOUD;
    });
}
void App::openCloud() {
    if (ex.stage || rec.on()) return;
    hush();
    if (acc.url.empty() && !cloudLoad(acc)) { login(); return; }
    showFiles(false);
}
void cloudConnect() {
    CloudAcc n{text(a.hCloud[0]), text(a.hCloud[1]), text(a.hCloud[2])};
    if (n.url.empty() || n.user.empty() || n.pass.empty()) { warn("Fill in all three fields."); return; }
    if (n.url.find("://") == n.url.npos) n.url = "https://" + n.url;
    if (_strnicmp(n.url.c_str(), "https://", 8)) {
        if (_strnicmp(n.url.c_str(), "http://", 7)) { warn("The address must begin with https://"); return; }
        if (!ask("This address is not encrypted. Others on the network could read your password and files.\n\nContinue only if this is a device in your own home.")) return;
    }
    acc = n;
    a.ex.stage = MD_NONE;
    showFiles(true);
}
static void upload() {
    if (a.p.duration() <= 0) { warn("The timeline is empty."); return; }
    std::string n = projectName(), tmp = dataDir() + "\\upload.fcutz";
    for (auto &f : files) if (f.name == n && !ask("Replace \"" + n + "\" in the cloud with this version?")) return;
    auto q = std::make_shared<Project>(a.p);
    CloudAcc c = acc;
    a.ex.stage = MD_NONE;
    a.runTask("Uploading \"" + n + "\"", [=](const std::function<bool(double)> &g) {
        std::string e = packProject(*q, tmp, [&](double f) { return g(f * 0.1); });
        if (e.empty()) e = cloudUpload(c, tmp, n, [&](double f) { return g(0.1 + f * 0.9); });
        DeleteFileW(wide(tmp).c_str());
        return e;
    }, [](std::string e) { if (!e.empty() && e != "Cancelled") warn(e); if (e.empty()) a.say("Uploaded to the cloud."); showFiles(false); });
}
static void download() {
    if (picked < 0 || picked >= (int)files.size() || !a.confirmDiscard()) return;
    CloudItem i = files[picked];
    CloudAcc c = acc;
    std::string tmp = dataDir() + "\\download.fcutz";
    a.ex.stage = MD_NONE;
    a.runTask("Downloading \"" + i.name + "\"", [=](const std::function<bool(double)> &g) { std::string e = cloudDownload(c, i, tmp, g); if (!e.empty()) DeleteFileW(wide(tmp).c_str()); return e; },
              [=](std::string e) { if (e.empty()) unpack(tmp, i.name, true); else { if (e != "Cancelled") warn(e); a.ex.stage = MD_CLOUD; } });
}
static void erase() {
    if (picked < 0 || picked >= (int)files.size() || !ask("Delete \"" + files[picked].name + "\" from the cloud? This cannot be undone.")) return;
    CloudItem i = files[picked];
    CloudAcc c = acc;
    a.ex.stage = MD_NONE;
    a.runTask("Deleting", [=](const std::function<bool(double)> &) { return cloudDelete(c, i); }, [](std::string e) { if (!e.empty()) warn(e); showFiles(false); });
}
void placeCloudFields() {
    bool show = a.ex.stage == MD_LOGIN;
    if (!show && a.hCloud[0] && IsWindowVisible(a.hCloud[0])) { SetFocus(a.hwnd); for (HWND h : a.hCloud) ShowWindow(h, SW_HIDE); }
}

// ---- dialogs ----
void modalExtra() {
    Ui &u = a.ui;
    int st = a.ex.stage;
    static const int heights[] = {300, 170, 336, 440};
    int w = S(st == MD_CLOUD || st == MD_LOGIN ? 480 : 420), h = std::min(S(heights[st - MD_CAPTIONS]), u.H);
    Rc r{(u.W - w) / 2, std::max(0, (u.H - h) / 2), w, h};
    u.setClip(r);
    u.fill(r, col::panel);
    u.frame(r, col::hover, 1);
    Rc q = r.in(S(20));
    auto title = [&](const std::string &s) { u.text(q.top(S(30)), s, col::text, DT_L, u.big); q.top(S(8)); };
    auto closeTo = [&](int s) { a.ex.stage = s; a.dirty |= P_ALL; };
    auto pair = [&](const char *label, const char *x, const char *y, bool second) {      // returns the new choice
        Rc l = q.top(S(30));
        q.top(S(8));
        u.text(l.left(S(84)), label, col::dim);
        int cw = (l.w - S(6)) / 2;
        if (u.chip(Ui::id(label, 0), {l.x, l.y, cw, l.h}, x, !second)) { second = false; a.dirty |= P_MODAL; }
        if (u.chip(Ui::id(label, 1), {l.x + cw + S(6), l.y, cw, l.h}, y, second)) { second = true; a.dirty |= P_MODAL; }
        return second;
    };
    if (st == MD_CAPTIONS) {
        title("Auto captions");
        static std::vector<SpeechModel> models;
        static double read = 0;
        if (nowSec() - read > 2) { models = speechModels(); read = nowSec(); }
        if (cs.model >= models.size()) cs.model = 0;
        Rc l = q.top(S(28));
        q.top(S(10));
        if (u.combo("caplang", l, "Language", models.empty() ? "None installed" : models[cs.model].name)) u.later.push_back([] {
            std::vector<std::string> n;
            for (auto &m : models) n.push_back(m.name);
            if (!n.empty()) n.push_back("-");
            int extra = (int)n.size();
            n.push_back("Add a language (ZIP file)...");
            n.push_back("Get languages: alphacephei.com/vosk/models");
            int k = a.ui.menu(n, (int)cs.model);
            if (k == extra) { addLanguage(); read = 0; }
            else if (k == extra + 1) ShellExecuteW(a.hwnd, L"open", L"https://alphacephei.com/vosk/models", nullptr, nullptr, SW_SHOW);
            else if (k >= 0 && k < (int)models.size()) cs.model = k;
        });
        cs.longLines = pair("Lines", "Short (vertical video)", "Long", cs.longLines);
        cs.selected = pair("Listen to", "Whole timeline", "Selected clips", cs.selected);
        u.text(q.top(S(50)), "Works offline. Clear speech without loud music gives the best result. You can correct every line afterwards.", col::dim, DT_WORDBREAK, u.small);
        Rc b = q.bottom(S(32));
        if (u.button("capgo", b.right(S(130)), "Make captions", true, !models.empty())) { auto m = models[cs.model]; u.later.push_back([m] { makeCaptions(m); a.dirty |= P_ALL; }); }
        b.right(S(8));
        if (u.button("capno", b.right(S(90)), "Cancel")) closeTo(MD_NONE);
    } else if (st == MD_TASK) {
        double f = job.f, el = nowSec() - job.began;
        u.text(q.top(S(28)), job.title, col::text, DT_L, u.bold);
        q.top(S(8));
        Rc b = q.top(S(8));
        u.round(b, col::raised, 4);
        if (f > 0) u.round({b.x, b.y, std::max(S(8), (int)(b.w * std::min(f, 1.0))), b.h}, col::accent, 4);
        q.top(S(8));
        u.text(q.top(S(22)), job.cancel ? "Stopping..." : f > 0.03 && el > 3 ? std::to_string((int)(f * 100)) + "%,  about " + fmtTime(el / f * (1 - f), false) + " left" : "One moment...", col::dim);
        Rc c = q.bottom(S(32));
        if (u.button("taskstop", c.right(S(100)), "Stop", false, !job.cancel)) { job.cancel = true; a.dirty |= P_MODAL; }
    } else if (st == MD_LOGIN) {
        title("Cloud storage");
        u.text(q.top(S(50)), "Connects to any service with a WebDAV address, such as Nextcloud, Koofr or a home NAS. Google Drive and OneDrive have none; use \"Save with all files\" and their website instead.", col::dim, DT_WORDBREAK, u.small);
        q.top(S(8));
        static const char *n[] = {"Address", "User name", "Password"};
        for (int i = 0; i < 3; i++) {
            Rc l = q.top(S(28));
            q.top(S(8));
            u.text(l.left(S(90)), n[i], col::dim);
            l = {l.x, l.y + S(3), l.w, S(22)};
            RECT now;
            GetWindowRect(a.hCloud[i], &now);
            MapWindowPoints(nullptr, a.hwnd, (POINT *)&now, 2);
            if (now.left != l.x || now.top != l.y || now.right - now.left != l.w) MoveWindow(a.hCloud[i], l.x, l.y, l.w, l.h, TRUE);
            if (!IsWindowVisible(a.hCloud[i])) {
                if (i == 0) { SetWindowTextW(a.hCloud[0], wide(acc.url.empty() ? "https://" : acc.url).c_str()); SetWindowTextW(a.hCloud[1], wide(acc.user).c_str()); }
                ShowWindow(a.hCloud[i], SW_SHOWNA);
                if (i == 0) { SetFocus(a.hCloud[0]); SendMessageW(a.hCloud[0], EM_SETSEL, 99, 999); }
            }
        }
        u.text(q.top(S(34)), "The password is kept on this computer, encrypted by Windows.", col::faint, DT_WORDBREAK, u.small);
        Rc b = q.bottom(S(32));
        if (u.button("clgo", b.right(S(110)), "Connect", true)) u.later.push_back([] { cloudConnect(); a.dirty |= P_ALL; });
        b.right(S(8));
        if (u.button("clno", b.right(S(90)), "Cancel")) closeTo(MD_NONE);
    } else if (st == MD_CLOUD) {
        title("Cloud storage");
        Rc b = q.bottom(S(32));
        q.bottom(S(10));
        if (u.button("clup", b.left(S(150)), "Upload this project", true, a.p.duration() > 0)) u.later.push_back([] { upload(); a.dirty |= P_ALL; });
        if (u.button("clx", b.right(S(76)), "Close")) closeTo(MD_NONE);
        b.right(S(8));
        if (u.button("clout", b.right(S(84)), "Sign out")) { cloudForget(); acc = {}; files.clear(); closeTo(MD_NONE); }
        int rh = S(32), per = std::max(1, (q.h - S(36)) / rh), pages = std::max(1, ((int)files.size() + per - 1) / per);
        page = std::min(page, pages - 1);
        if (files.empty()) u.text({q.x, q.y, q.w, S(60)}, "No projects here yet.", col::dim, DT_C);
        for (int i = page * per; i < std::min((int)files.size(), (page + 1) * per); i++) {
            Rc l{q.x, q.y + (i - page * per) * rh, q.w, rh - S(2)};
            bool on = picked == i;
            u.round(l, on ? mixc(col::raised, col::accent, 0.22f) : u.over(l) ? col::hover : col::raised);
            if (u.click(Ui::id("clf", i), l)) { picked = i; a.dirty |= P_MODAL; }
            l = {l.x + S(10), l.y, l.w - S(20), l.h};
            char z[48];
            snprintf(z, sizeof z, "%.1f MB   ", files[i].size / 1048576);
            u.text(l.right(S(170)), z + files[i].date, col::dim, DT_R, u.small);
            u.text(l, files[i].name, on ? col::accent : col::text);
        }
        Rc k = q.bottom(S(30));
        bool any = picked >= 0 && picked < (int)files.size();
        if (u.button("clopen", k.left(S(90)), "Open", false, any)) u.later.push_back([] { download(); a.dirty |= P_ALL; });
        k.left(S(8));
        if (u.button("cldel", k.left(S(90)), "Delete", false, any)) u.later.push_back([] { erase(); a.dirty |= P_ALL; });
        if (pages > 1 && u.button("clnext", k.right(S(110)), "Page " + std::to_string(page + 1) + " / " + std::to_string(pages))) { page = (page + 1) % pages; a.dirty |= P_MODAL; }
    }
}
