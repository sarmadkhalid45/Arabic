#include "app.h"
#include <cmath>
#include <commdlg.h>
#include <shellapi.h>
App a;

std::string fmtTime(double t, bool frames) {
    t = std::max(t, 0.0);
    int64_t f = llround(t * a.p.fps);
    int s = (int)(f / a.p.fps), r = (int)(f % a.p.fps);
    char b[48];
    if (s >= 3600) snprintf(b, sizeof b, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); else snprintf(b, sizeof b, "%02d:%02d", s / 60, s % 60);
    std::string o = b;
    if (frames) { snprintf(b, sizeof b, ":%02d", r); o += b; }
    return o;
}
void App::say(const std::string &s) { toast = s; toastEnd = nowSec() + 4; dirty |= P_VIEW; }
void App::publish() { player.setProject(std::make_shared<Project>(p)); dirty |= P_ALL; }
void App::changed(bool tidy) {
    if (pre) {
        undo.push_back(pre);
        if (undo.size() > 100) undo.erase(undo.begin());
        pre.reset();
        redo.clear();
    }
    if (tidy) p.tidy();
    modified = autosaveDue = true;
    publish();
}
void App::doUndo(bool redoing) {
    auto &from = redoing ? redo : undo, &to = redoing ? undo : redo;
    if (from.empty() || timelineBusy()) return;
    pre.reset();
    to.push_back(std::make_shared<Project>(p));
    p = *from.back();
    from.pop_back();
    sel.erase(std::remove_if(sel.begin(), sel.end(), [&](int i) { return !p.find(i); }), sel.end());
    modified = autosaveDue = true;
    publish();
}
Clip *App::cur() { return sel.empty() ? nullptr : p.find(sel[0]); }
void App::select(int id, bool add) {
    if (!add) sel.clear();
    auto it = std::find(sel.begin(), sel.end(), id);
    if (it != sel.end()) sel.erase(it); else if (id) sel.push_back(id);
    inspScroll = 0;
    dirty |= P_ALL;
}
void App::seek(double t, bool scrub) {
    t = std::max(0.0, t);
    if (!player.playing()) t = p.snapFrame(t);
    head = t;
    player.seek(t, scrub);
    dirty |= P_VIEW | P_TIME | P_INSP;
}
void App::togglePlay() {
    if (recording()) { stopRecording(); return; }
    if (player.playing()) player.pause(); else if (p.duration() > 0) player.play();
    worker.hold = player.playing();
    dirty |= P_VIEW | P_INSP;
}

// ---- editing commands ----
void App::splitAt() {
    double t = p.snapFrame(player.time());
    std::vector<int> ids = sel;
    ids.erase(std::remove_if(ids.begin(), ids.end(), [&](int i) { Clip *c = p.find(i); return !c || t <= c->start || t >= c->end(); }), ids.end());
    if (ids.empty()) for (auto &c : p.tracks[0].clips) if (t > c.start && t < c.end()) ids.push_back(c.id);
    if (ids.empty()) { say("Move the playhead over a clip to split it."); return; }
    beginEdit();
    int n = 0, last = 0;
    for (int i : ids) if (p.split(i, t)) { n++; last = p.nextId - 1; }
    if (!n) { pre.reset(); return; }
    sel = {last};
    changed();
}
void App::deleteSel() {
    if (sel.empty()) return;
    beginEdit();
    for (int i : sel) p.remove(i);
    sel.clear();
    changed();
}
void App::copySel() {
    clipboard.clear();
    int t;
    for (int i : sel) if (Clip *c = p.find(i, &t)) clipboard.push_back({t == 0, *c});
    std::sort(clipboard.begin(), clipboard.end(), [](auto &x, auto &y) { return x.second.start < y.second.start; });
}
void App::paste() {
    if (clipboard.empty()) return;
    beginEdit();
    double t = p.snapFrame(player.time()), base = clipboard[0].second.start;
    sel.clear();
    for (auto &e : clipboard) {
        Clip c = e.second;
        if (c.kind != CK_TEXT && !p.findMedia(c.media)) continue;
        c.id = p.nextId++; c.trans = 0;
        c.start = t + c.start - base;
        p.place(c, e.first ? 0 : 1);
        sel.push_back(c.id);
    }
    changed();
}
void App::duplicate() {
    if (sel.empty()) return;
    beginEdit();
    std::vector<int> ids = sel, out;
    for (int i : ids) {
        int t, k;
        Clip *q = p.find(i, &t, &k);
        if (!q) continue;
        Clip c = *q;
        c.id = p.nextId++; c.trans = 0;
        c.start = c.end();
        if (t == 0 && p.magnet) p.tracks[0].clips.insert(p.tracks[0].clips.begin() + k + 1, c), p.tidy(true);
        else p.place(c, t);
        out.push_back(c.id);
    }
    sel = out;
    changed();
}
void App::trimToHead(bool left) {
    double t = p.snapFrame(player.time());
    Clip *c = cur();
    if (!c) for (auto &q : p.tracks[0].clips) if (t > q.start && t < q.end()) c = &q;
    if (!c || t <= c->start || t >= c->end()) { say("Move the playhead inside the clip first."); return; }
    int id = c->id;
    beginEdit();
    if (left) p.trimLeft(id, t); else p.trimRight(id, t);
    changed();
    if (left) if (Clip *q = p.find(id)) seek(q->start);
}
void App::addMedia(int mediaId, double t, int track) {
    MediaP m = p.findMedia(mediaId);
    if (!m || m->missing) return;
    beginEdit();
    if (!p.duration() && m->hasV && m->h > m->w && p.w > p.h) std::swap(p.w, p.h);  // a phone video starts a vertical project
    Clip c;
    c.id = p.nextId++; c.kind = m->kind; c.media = m->id;
    c.dur = m->kind == CK_IMAGE ? 4 : std::max(1.0 / p.fps, std::floor(m->dur * p.fps + 0.01) / p.fps);
    c.start = p.snapFrame(t);
    if (c.kind == CK_AUDIO) { int k = track > 0 ? track : p.visualTracks(); p.place(c, k); }
    else if (track > 0) p.place(c, track);
    else if (p.magnet) p.insertMain(c, t);
    else p.place(c, 0);
    sel = {c.id};
    changed();
}
void App::addText(const Clip &style) {
    beginEdit();
    Clip c = style;
    c.kind = CK_TEXT; c.id = p.nextId++; c.start = p.snapFrame(player.time());
    if (c.dur <= 0) c.dur = 3;
    p.place(c, p.visualTracks());
    sel = {c.id};
    inspTab = 0;
    changed();
}
static bool ends(std::string s, const char *e) {
    std::string x = e;
    for (char &c : s) c = (char)tolower((unsigned char)c);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}
MediaP App::importOne(const std::string &f) {
    for (auto &q : p.media) if (q->path == f && !q->missing) return q;
    auto m = std::make_shared<Media>();
    m->path = f;
    if (!probeMedia(*m)) return nullptr;
    m->id = p.nextId++;
    p.media.push_back(m);
    // Undo must not lose imported media.
    for (auto &u : undo) { u->media.push_back(m); u->nextId = p.nextId; }
    for (auto &u : redo) { u->media.push_back(m); u->nextId = std::max(u->nextId, p.nextId); }
    worker.add(m, proxies);
    modified = autosaveDue = true;
    return m;
}
void App::importFiles(const std::vector<std::string> &files, bool toTimeline, double t) {
    std::vector<int> ids;
    std::string failed;
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    for (auto &f : files) {
        if (ends(f, ".fcut")) { open(f); return; }
        if (ends(f, ".fcutz")) { openPackage(f); return; }
        if (ends(f, ".srt")) { importSrt(f); continue; }
        MediaP m = importOne(f);
        if (!m) { failed += "\n" + f.substr(f.find_last_of("\\/") + 1); continue; }
        ids.push_back(m->id);
    }
    SetCursor(old);
    tab = 0;
    if (toTimeline) for (int i : ids) { addMedia(i, t, -1); if (Clip *c = cur()) t = c->end(); }
    publish();
    if (!failed.empty()) MessageBoxW(hwnd, wide("These files could not be opened as video, audio or pictures:\n" + failed).c_str(), L"" APP_NAME, MB_ICONWARNING);
}
void App::importSrt(const std::string &path) {
    std::string s;
    if (!readFile(path, s)) return;
    if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3);
    else if (s.size() > 1 && (BYTE)s[0] == 0xFF && (BYTE)s[1] == 0xFE) s = utf8(std::wstring((const wchar_t *)(s.data() + 2), (s.size() - 2) / 2));
    auto v = parseSrt(s);
    if (v.empty()) { MessageBoxW(hwnd, L"No subtitles were found in this file.", L"" APP_NAME, MB_ICONWARNING); return; }
    beginEdit();
    int track = p.addTrack(false);
    for (auto &c : v) { c.id = p.nextId++; c.start = p.snapFrame(c.start); c.dur = std::max(p.snapFrame(c.dur), 1.0 / p.fps); track = p.place(c, track); }
    changed();
    say(std::to_string(v.size()) + " subtitles added.");
}
void App::locateMedia(int id) {
    MediaP m = p.findMedia(id);
    auto f = openDialogFiles(L"All files\0*.*\0", false, L"Locate file");
    if (!m || f.empty()) return;
    auto n = std::make_shared<Media>();
    n->path = f[0]; n->id = id;
    if (!probeMedia(*n)) { MessageBoxW(hwnd, L"This file could not be opened.", L"" APP_NAME, MB_ICONWARNING); return; }
    auto swapIn = [&](Project &q) { for (auto &x : q.media) if (x->id == id) x = n; };
    swapIn(p);
    for (auto &u : undo) swapIn(*u);
    for (auto &u : redo) swapIn(*u);
    worker.add(n, proxies);
    modified = autosaveDue = true;
    publish();
}
void App::removeMedia(int id) {
    beginEdit();
    std::vector<int> ids;
    for (auto &t : p.tracks) for (auto &c : t.clips) if (c.kind != CK_TEXT && c.media == id) ids.push_back(c.id);
    if (!ids.empty() && MessageBoxW(hwnd, L"This file is used on the timeline. Remove it together with its clips?", L"" APP_NAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) { pre.reset(); return; }
    for (int i : ids) p.remove(i);
    p.media.erase(std::remove_if(p.media.begin(), p.media.end(), [&](MediaP &m) { return m->id == id; }), p.media.end());
    sel.clear();
    changed();
}
void App::setCanvas(int w, int h) { beginEdit(); p.w = w; p.h = h; changed(); }
void App::snapshot() {
    if (p.duration() <= 0) return;
    std::string f = saveDialogFile(L"PNG picture\0*.png\0", L"png", "frame.png");
    if (f.empty()) return;
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    Renderer r(false);
    Image im;
    r.frame(p, std::min(head, std::max(0.0, p.duration() - 0.5 / p.fps)), p.w, p.h, im);
    bool ok = savePng(im, f);
    SetCursor(old);
    say(ok ? "Frame saved." : "The picture could not be saved.");
}

// ---- files ----
std::vector<std::string> openDialogFiles(const wchar_t *filter, bool multi, const wchar_t *title) {
    std::vector<wchar_t> b(65536, 0);
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o; o.hwndOwner = a.hwnd; o.lpstrFilter = filter; o.lpstrFile = b.data(); o.nMaxFile = (DWORD)b.size(); o.lpstrTitle = title;
    o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (multi ? OFN_ALLOWMULTISELECT : 0);
    std::vector<std::string> out;
    if (!GetOpenFileNameW(&o)) {
        if (CommDlgExtendedError() == FNERR_BUFFERTOOSMALL) MessageBoxW(a.hwnd, L"Too many files were selected at once. Please add them in smaller groups.", L"" APP_NAME, MB_ICONWARNING);
        return out;
    }
    std::wstring first = b.data();
    const wchar_t *q = b.data() + first.size() + 1;
    if (!multi || !*q) { out.push_back(utf8(first)); return out; }
    for (; *q; q += wcslen(q) + 1) out.push_back(utf8(first + (first.back() == '\\' ? L"" : L"\\") + q));
    return out;
}
std::string saveDialogFile(const wchar_t *filter, const wchar_t *ext, const std::string &name) {
    wchar_t b[2048] = {};
    lstrcpynW(b, wide(name).c_str(), 2048);
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o; o.hwndOwner = a.hwnd; o.lpstrFilter = filter; o.lpstrFile = b; o.nMaxFile = 2048; o.lpstrDefExt = ext;
    o.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    return GetSaveFileNameW(&o) ? utf8(b) : "";
}
void App::importDialog() {
    auto f = openDialogFiles(L"Video, audio and pictures\0*.mp4;*.mov;*.mkv;*.avi;*.webm;*.wmv;*.flv;*.3gp;*.m4v;*.mpg;*.mpeg;*.ts;*.mts;*.vob;*.gif;*.mp3;*.wav;*.m4a;*.aac;*.ogg;*.opus;*.flac;*.wma;*.amr;*.jpg;*.jpeg;*.png;*.bmp;*.webp;*.tif;*.tiff\0Subtitles\0*.srt\0All files\0*.*\0", true, L"Import media");
    if (!f.empty()) importFiles(f);
}
bool App::confirmDiscard() {
    if (!modified || (p.media.empty() && p.duration() <= 0)) return true;
    int r = MessageBoxW(hwnd, L"Save changes to this project?", L"" APP_NAME, MB_YESNOCANCEL | MB_ICONQUESTION);
    return r == IDNO || (r == IDYES && save(false));
}
void App::loaded() {
    player.pause();
    worker.hold = false;
    undo.clear(); redo.clear(); pre.reset(); sel.clear();
    modified = autosaveDue = false;
    scrollX = 0; scrollY = 0;
    head = 0;
    publish();
    player.seek(0);
    fitTimeline();
}
void App::newProject() { stopRecording(); if (!confirmDiscard()) return; p = Project(); file.clear(); loaded(); }
void App::open(const std::string &path) {
    stopRecording();
    if (!confirmDiscard()) return;
    std::string s;
    Project n;
    if (!readFile(path, s) || !n.load(s)) { MessageBoxW(hwnd, L"This project file could not be opened.", L"" APP_NAME, MB_ICONWARNING); return; }
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    std::string miss, dir = path.substr(0, path.find_last_of("\\/") + 1);
    for (auto &m : n.media) {
        if (m->path.find(':') == std::string::npos && m->path.compare(0, 2, "\\\\")) { for (char &ch : m->path) if (ch == '/') ch = '\\'; m->path = dir + m->path; }   // files that travel with the project
        restoreStock(*m);
        if (!probeMedia(*m)) miss += "\n" + m->path; else worker.add(m, proxies); }
    SetCursor(old);
    p = n;
    file = path;
    loaded();
    if (!miss.empty()) MessageBoxW(hwnd, wide("Some files were moved or deleted. Right-click them in the Media tab and choose \"Locate file\":\n" + miss).c_str(), L"" APP_NAME, MB_ICONWARNING);
}
void App::openDialog() {
    auto f = openDialogFiles(L"FeatherCut projects\0*.fcut;*.fcutz\0", false, L"Open project");
    if (f.empty()) return;
    if (ends(f[0], ".fcutz")) openPackage(f[0]); else open(f[0]);
}
bool App::save(bool as) {
    std::string f = file;
    if (as || f.empty()) f = saveDialogFile(L"FeatherCut project\0*.fcut\0", L"fcut", f.empty() ? "My video.fcut" : f);
    if (f.empty()) return false;
    if (!writeFile(f, p.save())) { MessageBoxW(hwnd, L"The project could not be saved here.", L"" APP_NAME, MB_ICONERROR); return false; }
    file = f;
    modified = false;
    say("Project saved.");
    dirty |= P_ALL;
    return true;
}

// ---- export ----
void App::startExport() {
    stopRecording();
    std::string base = "My video";
    if (!file.empty()) { size_t s = file.find_last_of("\\/"); base = file.substr(s + 1); base = base.substr(0, base.rfind('.')); }
    ex.path = saveDialogFile(ex.audioOnly ? L"M4A audio\0*.m4a\0" : L"MP4 video\0*.mp4\0", ex.audioOnly ? L"m4a" : L"mp4", base + (ex.audioOnly ? ".m4a" : ".mp4"));
    if (ex.path.empty()) return;
    for (auto &m : p.media) if (_wcsicmp(wide(m->path).c_str(), wide(ex.path).c_str()) == 0) {
        MessageBoxW(hwnd, L"This file is used in the project. Choose another name.", L"" APP_NAME, MB_ICONWARNING);
        return;
    }
    player.pause();
    worker.hold = true;
    ExportOpt o;
    double k = (double)ex.res / std::min(p.w, p.h);
    o.path = ex.path; o.w = (int)lround(p.w * k / 2) * 2; o.h = (int)lround(p.h * k / 2) * 2;
    o.fps = ex.fps; o.audioOnly = ex.audioOnly;
    o.crf = ex.quality == 0 ? 27 : ex.quality == 1 ? 22 : 18;
    o.preset = ex.speed == 0 ? "ultrafast" : ex.speed == 1 ? "veryfast" : "medium";
    ex.stage = 2; ex.progress = 0; ex.cancel = false; ex.done = false; ex.began = nowSec();
    auto snap = std::make_shared<Project>(p);
    ex.th = std::thread([this, o, snap] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        ExportOpt q = o;
        q.path = o.path + ".part";                  // an unfinished export never replaces a good file
        double last = 0;
        std::string r;
        try {
            r = exportProject(*snap, q, [&](double f) {
                ex.progress = f;
                double n = nowSec();
                if (n - last > 0.2) { last = n; PostMessageW(hwnd, WM_EXPORT, 0, 0); }
                return !ex.cancel;
            });
        } catch (std::bad_alloc &) { r = "There is not enough free memory. Close other programs or export at a lower resolution."; }
        if (r.empty() && !MoveFileExW(wide(q.path).c_str(), wide(o.path).c_str(), MOVEFILE_REPLACE_EXISTING)) r = "The file could not be replaced. Is it open in another program?";
        if (!r.empty()) DeleteFileW(wide(q.path).c_str());
        { std::lock_guard<std::mutex> l(ex.mu); ex.result = r; }
        ex.done = true;
        PostMessageW(hwnd, WM_EXPORT, 1, 0);
    });
}
void App::endExport() {
    if (ex.th.joinable()) ex.th.join();
    worker.hold = false;
    ex.stage = ex.result == "Cancelled" ? 0 : 3;
    dirty |= P_ALL;
}
