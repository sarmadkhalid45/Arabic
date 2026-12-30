// The timeline pane: ruler, tracks, dragging, trimming, snapping.
#include "app.h"
#include <cmath>

enum { D_NONE, D_SCRUB, D_MOVE, D_TRIML, D_TRIMR, D_HBAR };
static struct {
    int mode = D_NONE, id = 0, x0 = 0, y0 = 0;
    bool moved = false;
    Project snap;
    double grab = 0, snapLine = -1, origScroll = 0;
} d;
bool timelineBusy() { return d.mode != D_NONE && d.mode != D_SCRUB; }

struct Row { int track, y, h; };
static Rc area, ruler, heads, hbar;
static int S(double v) { return a.ui.S(v); }
static std::vector<Row> layout(const Project &p) {
    std::vector<Row> v;
    int y = area.y + S(4) - a.scrollY, n = p.visualTracks();
    auto add = [&](int t, int h) { v.push_back({t, y, S(h)}); y += S(h) + S(4); };
    for (int t = n - 1; t >= 0; t--) {
        bool textOnly = t > 0;
        for (auto &c : p.tracks[t].clips) if (c.kind != CK_TEXT) textOnly = false;
        add(t, t == 0 ? 56 : textOnly ? 28 : 42);
    }
    for (int t = n; t < (int)p.tracks.size(); t++) add(t, 42);
    return v;
}
static double xToT(int x) { return (x - area.x + a.scrollX) / a.pps; }
static int tToX(double t) { return area.x + (int)lround(t * a.pps - a.scrollX); }
static void clampScroll() {
    double w = std::max(0.0, a.p.duration() * a.pps + area.w * 0.5 - area.w);
    a.scrollX = std::min(std::max(a.scrollX, 0.0), std::max(w, 0.0));
    auto v = layout(a.p);
    int total = v.empty() ? 0 : v.back().y + v.back().h + a.scrollY - area.y + S(40);
    a.scrollY = std::min(std::max(a.scrollY, 0), std::max(0, total - area.h));
}
void zoomTimeline(double f, int ax) {
    if (ax < 0) { ax = tToX(a.head); if (ax < area.x || ax > area.r()) ax = area.x + area.w / 2; }
    double t = xToT(ax);
    a.pps = std::min(std::max(a.pps * f, 0.5), 1200.0);
    a.scrollX = t * a.pps - (ax - area.x);
    clampScroll();
    a.dirty |= P_TIME;
}
void fitTimeline() {
    double t = a.p.duration();
    if (area.w > 0 && t > 0) a.pps = std::min(std::max((area.w - S(60)) / t, 0.5), 120.0);
    a.scrollX = 0;
    a.dirty |= P_TIME;
}
void timelineWheel(int delta, bool ctrl, bool shift) {
    if (ctrl) { zoomTimeline(delta > 0 ? 1.25 : 0.8, a.ui.mx); return; }
    int y = a.scrollY;
    if (!shift) { a.scrollY -= delta * S(40) / 120; clampScroll(); }
    if (shift || y == a.scrollY) { a.scrollX -= delta * S(80) / 120; clampScroll(); }
    a.dirty |= P_TIME;
}
// Closest snap point to any of the given times, as an offset to add.
static double snapOffset(const std::vector<double> &ts, const std::vector<int> &ignore) {
    d.snapLine = -1;
    if (!a.snap || a.ui.ctrl) return 0;
    double best = S(8) / a.pps, off = 0;
    auto test = [&](double c) { for (double t : ts) if (fabs(c - t) < best) { best = fabs(c - t); off = c - t; d.snapLine = c; } };
    test(0); test(a.head);
    for (auto &t : d.snap.tracks) for (auto &c : t.clips) {
        if (std::find(ignore.begin(), ignore.end(), c.id) != ignore.end()) continue;
        test(c.start); test(c.end());
    }
    return off;
}
bool timeDropPos(int mx, int my, double &t, int &track) {
    if (!a.rTime.has(mx, my)) return false;
    t = std::max(0.0, xToT(std::max(mx, area.x)));
    track = -1;
    auto v = layout(a.p);
    for (auto &r : v) if (my >= r.y && my < r.y + r.h + S(4)) track = r.track;
    if (!v.empty() && my < v[0].y) track = a.p.visualTracks();
    if (a.p.tracks[0].clips.empty()) track = -1;
    return true;
}

static void dragMove() {
    Ui &u = a.ui;
    if (!d.moved && abs(u.mx - d.x0) < S(4) && abs(u.my - d.y0) < S(4)) return;
    if (!d.moved) a.pre = std::make_shared<Project>(d.snap);
    d.moved = true;
    std::vector<Clip> cs;
    std::vector<int> from;
    double lo = 1e18;
    std::vector<double> edges;
    for (int id : a.sel) {
        int t;
        if (const Clip *c = d.snap.find(id, &t)) { cs.push_back(*c); from.push_back(t); lo = std::min(lo, c->start); edges.push_back(c->start); edges.push_back(c->end()); }
    }
    double dt = std::max(xToT(u.mx) - d.grab, -lo);
    for (double &e : edges) e += dt;
    dt = std::max(dt + snapOffset(edges, a.sel), -lo);
    a.p = d.snap;
    for (auto &c : cs) a.p.remove(c.id);
    a.p.tidy(true);
    int target = from.empty() ? 0 : from[0];
    if (cs.size() == 1) {       // choose the row using the layout from before the drag, so it can't jump about
        auto v = layout(d.snap);
        int vis = d.snap.visualTracks();
        bool audio = cs[0].kind == CK_AUDIO;
        if (!v.empty() && u.my < v[0].y && !audio) target = vis;
        else for (auto &r : v) if (u.my >= r.y && u.my < r.y + r.h + S(4) && d.snap.tracks[r.track].audio == audio) target = r.track;
        if (!v.empty() && audio && u.my > v.back().y + v.back().h) target = (int)d.snap.tracks.size();
        if (target >= (int)a.p.tracks.size() || (!audio && target >= vis)) target = a.p.addTrack(audio);
    }
    for (size_t i = 0; i < cs.size(); i++) {
        Clip &c = cs[i];
        c.start = a.p.snapFrame(c.start + dt);
        int t = cs.size() == 1 ? target : from[i];
        if (t == 0 && a.p.magnet) { a.p.insertMain(c, cs.size() == 1 ? xToT(u.mx) : c.start + c.dur / 2); d.snapLine = -1; }
        else {
            // Adding a visual track shifts the audio tracks down by one.
            if (cs.size() > 1 && c.kind == CK_AUDIO) t += a.p.visualTracks() - d.snap.visualTracks();
            a.p.place(c, t);
        }
    }
    a.p.tidy(true);
    a.publish();
}

static void drawClip(const Clip &c, Rc r, bool on, bool dim) {
    Ui &u = a.ui;
    Rc vis = r;
    int x0 = std::max(r.x, area.x), x1 = std::min(r.r(), area.r());
    if (x1 <= x0) return;
    vis.x = x0; vis.w = x1 - x0;
    COLORREF base = c.kind == CK_VIDEO ? col::video : c.kind == CK_IMAGE ? col::image : c.kind == CK_AUDIO ? col::audio : col::words;
    if (dim) base = mixc(base, col::bg, 0.55f);
    u.setClip({vis.x, std::max(vis.y, area.y), vis.w, std::min(vis.b(), area.b()) - std::max(vis.y, area.y)});
    u.fill(vis, base);
    MediaP m = a.p.findMedia(c.media);
    int hd = c.kind == CK_TEXT ? 0 : S(15);
    if (m && c.kind != CK_TEXT) {
        std::lock_guard<std::mutex> l(m->mu);
        Rc body{r.x, r.y + hd, r.w, r.h - hd};
        int wave = m->hasA && c.kind == CK_VIDEO ? S(14) : c.kind == CK_AUDIO ? body.h : 0;
        if (body.h - wave < S(12) && c.kind == CK_VIDEO) wave = 0;
        if (!m->thumbs.empty() && c.kind != CK_AUDIO) {
            int th = body.h - wave, tw = std::max(S(8), th * m->thumbs[0].w / m->thumbs[0].h);
            int first = (x0 - r.x) / tw;
            for (int x = r.x + first * tw; x < x1; x += tw) {
                double st = c.kind == CK_IMAGE ? 0 : c.srcTime(c.start + (x + tw / 2 - r.x) / a.pps);
                int i = std::min((int)m->thumbs.size() - 1, std::max(0, (int)(st / m->thumbStep)));
                drawImage({x, body.y, tw, th}, m->thumbs[i]);
            }
        }
        if (wave && !m->peaks.empty()) {
            int yb = body.b(), step = std::max(1, S(2));
            COLORREF w = mixc(base, RGB(255, 255, 255), 0.45f);
            if (c.kind == CK_VIDEO) u.fill({x0, yb - wave, x1 - x0, wave}, mixc(base, col::bg, 0.35f));
            for (int x = x0 - (x0 - r.x) % step; x < x1; x += step) {
                double s0 = c.srcTime(c.start + (x - r.x) / a.pps), s1 = c.srcTime(c.start + (x + step - r.x) / a.pps);
                if (s0 > s1) std::swap(s0, s1);
                size_t i0 = (size_t)std::max(0.0, s0 * 50), i1 = std::max(i0 + 1, (size_t)std::max(0.0, s1 * 50));
                int k = 0;
                for (size_t i = i0; i < i1 && i < m->peaks.size(); i++) k = std::max(k, (int)m->peaks[i]);
                int h = std::min(wave, std::max(1, (int)(k * std::min(c.volume, 2.f) * wave / 255)));
                u.fill({x, c.kind == CK_AUDIO ? yb - wave / 2 - h / 2 : yb - h, std::max(1, step - 1), h}, w);
            }
        }
    }
    std::string label = c.kind == CK_TEXT ? c.text : m ? m->name : "?";
    for (char &ch : label) if (ch == '\n') ch = ' ';
    if (m && m->missing && c.kind != CK_TEXT) label = "Missing: " + label;
    char b[24];
    if (c.reverse) label = "\xC2\xAB  " + label;
    if (c.speed != 1) { snprintf(b, sizeof b, "%gx  ", round(c.speed * 100) / 100); label = b + label; }
    if (c.filter || c.effect) label = "* " + label;
    u.text({std::max(r.x, x0) + S(5), r.y, x1 - std::max(r.x, x0) - S(8), c.kind == CK_TEXT ? r.h : S(15)}, label, col::text, DT_L, u.small);
    for (auto &k : c.keys) { int x = r.x + (int)(k.t * a.pps); if (x > x0 - S(6) && x < x1 + S(6)) u.icon(IC_KEY, {x - S(6), r.b() - S(13), S(12), S(12)}, col::accent, 11); }
    if (on) { u.frame(r, col::accent, 2, 2); u.fill({r.x, r.y + r.h / 2 - S(8), S(3), S(16)}, col::accent); u.fill({r.r() - S(3), r.y + r.h / 2 - S(8), S(3), S(16)}, col::accent); }
    else u.fill({r.r() - 1, r.y, 1, r.h}, col::bg);
    u.setClip(area);
}

static void toolbar(Rc r) {
    Ui &u = a.ui;
    Rc q = r;
    q.left(S(8));
    int s = S(30), y = r.y + (r.h - s) / 2;
    auto btn = [&](const char *id, int ic, const char *tip, bool on, bool en) { Rc b = q.left(s); q.left(S(2)); return u.iconButton(id, {b.x, y, s, s}, ic, tip, on, en); };
    bool any = !a.sel.empty(), has = a.p.duration() > 0;
    if (btn("undo", IC_UNDO, "Undo  (Ctrl+Z)", false, !a.undo.empty())) a.doUndo(false);
    if (btn("redo", IC_REDO, "Redo  (Ctrl+Y)", false, !a.redo.empty())) a.doUndo(true);
    q.left(S(12));
    if (btn("split", IC_SPLIT, "Split at playhead  (S)", false, has)) a.splitAt();
    if (btn("triml", IC_TRIML, "Remove everything left of the playhead  (Q)", false, has)) a.trimToHead(true);
    if (btn("trimr", IC_TRIMR, "Remove everything right of the playhead  (W)", false, has)) a.trimToHead(false);
    if (btn("del", IC_TRASH, "Delete  (Del)", false, any)) a.deleteSel();
    if (btn("dup", IC_COPY, "Duplicate  (Ctrl+D)", false, any)) a.duplicate();
    q.left(S(12));
    if (btn("mag", IC_MAGNET, "Main track closes gaps automatically", a.p.magnet, true)) { a.beginEdit(); a.p.magnet = !a.p.magnet; a.changed(); }
    if (btn("snap", IC_SNAP, "Snap to edges  (hold Ctrl to ignore)", a.snap, true)) { a.snap = !a.snap; a.dirty |= P_TIME; }
    Rc z = r;
    z.right(S(8));
    auto rb = [&](const char *id, int ic, const char *tip) { Rc b = z.right(s); return u.iconButton(id, {b.x, y, s, s}, ic, tip); };
    if (rb("fit", IC_FIT, "Fit the whole project")) fitTimeline();
    if (rb("zin", IC_PLUS, "Zoom in  (+)")) zoomTimeline(1.4, -1);
    Rc sl = z.right(S(100));
    float v = (float)log2(a.pps), def = v;
    static float held = 0;
    if (u.slider(Ui::id("zoom"), {sl.x + S(6), r.y, sl.w - S(12), r.h}, v, -1, 10.2f, held) & 2) zoomTimeline(pow(2, v) / a.pps, -1);
    held = def;
    if (rb("zout", IC_MINUS, "Zoom out  (-)")) zoomTimeline(1 / 1.4, -1);
}

void paneTime() {
    Ui &u = a.ui;
    Rc r = a.rTime;
    u.setClip(r);
    u.fill(r, col::panel);
    u.fill({r.x, r.y, r.w, 1}, col::line);
    toolbar(r.top(S(38)));
    if (u.over(r) && u.wheel) { timelineWheel(u.wheel, u.ctrl, u.shift); u.wheel = 0; }
    Rc body = r;
    hbar = body.bottom(S(10));
    heads = body.left(S(66));
    ruler = body.top(S(22));
    heads.top(S(22));
    area = body;
    clampScroll();
    u.fill({r.x, ruler.y, r.w, ruler.h}, col::panel);
    u.fill(area, col::bg);

    // ruler
    static const double steps[] = {0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600};
    double st = steps[14];
    for (double s : steps) if (s * a.pps >= S(72)) { st = s; break; }
    u.setClip({ruler.x, r.y, ruler.w, r.h});
    for (int64_t i = (int64_t)(a.scrollX / a.pps / st); ; i++) {
        int x = tToX(i * st);
        if (x > ruler.r()) break;
        u.fill({x, ruler.b() - S(7), 1, S(7)}, col::faint);
        for (int k = 1; k < 5; k++) u.fill({tToX((i + k / 5.0) * st), ruler.b() - S(3), 1, S(3)}, col::line);
        u.text({x + S(4), ruler.y, S(80), ruler.h - S(2)}, fmtTime(i * st, st < 1), col::dim, DT_L, u.small);
    }

    auto rows = layout(a.p);
    // clips
    u.setClip(area);
    Rc in = area;
    int hitId = 0, hitEdge = 0, transHit = 0;
    for (auto &w : rows) {
        const Track &t = a.p.tracks[w.track];
        u.fill({area.x, w.y, area.w, w.h}, w.track == 0 ? RGB(30, 32, 37) : RGB(23, 25, 29));
        if (w.track == 0 && t.clips.empty()) u.text({area.x + S(16), w.y, area.w, w.h}, a.p.media.empty() ? "Import a video, then drag it here" : "Drag a video here to start", col::dim);
        for (auto &c : t.clips) {
            Rc q{tToX(c.start), w.y, 0, w.h};
            q.w = std::max(S(2), tToX(c.end()) - q.x);
            if (q.r() < area.x || q.x > area.r()) continue;
            drawClip(c, q, a.selected(c.id), t.hidden || t.muted);
            if (in.has(u.mx, u.my) && q.has(u.mx, u.my)) {
                hitId = c.id;
                int e = std::min(S(8), q.w / 4);
                hitEdge = u.mx < q.x + e ? 1 : u.mx >= q.r() - e ? 2 : 0;
            }
        }
        if (w.track == 0 && d.mode != D_MOVE) for (size_t i = 1; i < t.clips.size(); i++) if (a.p.transitionFrom((int)i)) {
            const Clip &c = t.clips[i];
            if (c.dur * a.pps < S(18) || t.clips[i - 1].dur * a.pps < S(18)) continue;
            int x = tToX(c.start), z = S(18);
            Rc q{x - z / 2, w.y + (w.h - z) / 2 + S(4), z, z};
            bool hot = u.over(q);
            u.round(q, c.trans ? col::accent : hot ? RGB(255, 255, 255) : RGB(214, 217, 224), 4);
            u.icon(c.trans ? IC_TRANS : IC_PLUS, q, RGB(26, 27, 30), 13);
            if (hot) { transHit = c.id; u.tip = c.trans ? kTransitionNames[c.trans] : "Add a transition"; }
        }
    }
    // ghost of a clip dragged from the media tab
    if (a.binMoving) {
        double t; int track;
        MediaP m = a.p.findMedia(a.binDrag);
        if (m && timeDropPos(u.mx, u.my, t, track)) {
            int x = tToX(t), w = std::max(S(20), (int)((m->kind == CK_IMAGE ? 4 : m->dur) * a.pps)), y = area.y + S(4), h = S(42);
            for (auto &q : rows) if (q.track == (track < 0 ? 0 : track) && (m->kind == CK_AUDIO) == a.p.tracks[q.track].audio) { y = q.y; h = q.h; }
            if (m->kind == CK_AUDIO && (track < 0 || !(track < (int)a.p.tracks.size() && a.p.tracks[track].audio)) && !rows.empty()) { y = rows.back().y + (a.p.tracks[rows.back().track].audio ? 0 : rows.back().h + S(4)); }
            u.round({x, y, w, h}, col::accent, 3, 110);
        }
    }
    if (d.snapLine >= 0 && timelineBusy()) u.fill({tToX(d.snapLine), area.y, 1, area.h}, col::accent);

    // track headers
    u.setClip(heads);
    u.fill(heads, col::panel);
    for (auto &w : rows) {
        Track &t = a.p.tracks[w.track];
        int s = S(24), y = w.y + (w.h - s) / 2, x = heads.x + S(6);
        if (!t.audio) { if (u.iconButton("eye", {x, y, s, s}, t.hidden ? IC_EYEOFF : IC_EYE, t.hidden ? "Show track" : "Hide track", t.hidden, true, w.track)) { a.beginEdit(); t.hidden = !t.hidden; a.changed(); } }
        else u.icon(IC_MUSIC, {x, y, s, s}, col::faint, 15);
        if (u.iconButton("mute", {x + s + S(4), y, s, s}, t.muted ? IC_MUTE : IC_SOUND, t.muted ? "Unmute track" : "Mute track", t.muted, true, w.track)) { a.beginEdit(); t.muted = !t.muted; a.changed(); }
    }

    // horizontal scroll bar
    u.setClip(r);
    double total = std::max(a.p.duration() * a.pps + area.w * 0.5, (double)area.w);
    Rc th{area.x + (int)(a.scrollX / total * area.w), hbar.y + S(3), std::max(S(24), (int)(area.w / total * area.w)), S(5)};
    if (total > area.w + 1) u.round(th, d.mode == D_HBAR || u.over(hbar) ? RGB(104, 109, 121) : RGB(66, 70, 79), 2.5f);

    // mouse
    unsigned me = Ui::id("timeline");
    bool inArea = in.has(u.mx, u.my) && (!u.active || u.active == me);
    if (inArea && !transHit && hitId && hitEdge && d.mode == D_NONE) u.cursor = LoadCursor(nullptr, IDC_SIZEWE);
    if (d.mode == D_TRIML || d.mode == D_TRIMR) u.cursor = LoadCursor(nullptr, IDC_SIZEWE);
    if (u.pressed && !u.active) {
        d.x0 = u.mx; d.y0 = u.my; d.moved = false;
        if (hbar.has(u.mx, u.my)) { d.mode = D_HBAR; d.origScroll = a.scrollX; u.active = me; }
        else if (ruler.has(u.mx, u.my) || (inArea && !hitId)) { d.mode = D_SCRUB; u.active = me; if (inArea && !u.ctrl) a.select(0); }
        else if (inArea && transHit) { a.select(transHit); a.tab = 2; }
        else if (inArea) {
            if (u.ctrl || u.shift) a.select(hitId, true);
            else if (!a.selected(hitId)) a.select(hitId);
            if (a.selected(hitId)) {
                d.id = hitId; d.snap = a.p; d.grab = xToT(u.mx);
                d.mode = hitEdge == 1 ? D_TRIML : hitEdge == 2 ? D_TRIMR : D_MOVE;
                u.active = me;
            }
        }
    }
    if (u.dbl && inArea && hitId) if (Clip *c = a.p.find(hitId)) if (c->kind == CK_TEXT) { a.inspTab = 0; SetFocus(a.hText); }
    if (d.mode != D_NONE && u.active == me) {
        if (!u.released && u.fresh) switch (d.mode) {
        case D_SCRUB: a.seek(std::min(xToT(std::max(u.mx, area.x)), std::max(a.p.duration(), 0.0)), true); break;
        case D_HBAR: a.scrollX = d.origScroll + (u.mx - d.x0) * total / std::max(area.w, 1); clampScroll(); break;
        case D_MOVE: dragMove(); break;
        case D_TRIML: case D_TRIMR: {
            if (!d.moved && abs(u.mx - d.x0) < S(3)) break;
            if (!d.moved) a.pre = std::make_shared<Project>(d.snap);
            d.moved = true;
            const Clip *c = d.snap.find(d.id);
            double t = (d.mode == D_TRIML ? c->start : c->end()) + xToT(u.mx) - d.grab;
            t += snapOffset({t}, {d.id});
            a.p = d.snap;
            if (d.mode == D_TRIML) a.p.trimLeft(d.id, t); else a.p.trimRight(d.id, t);
            a.p.tidy(true);
            a.publish();
            break;
        }
        }
        if (u.released) {
            int m = d.mode;
            d.mode = D_NONE; d.snapLine = -1;
            if (m == D_SCRUB) a.seek(a.head);           // exact frame once the mouse is let go
            else if (m != D_HBAR && d.moved) a.changed();
            a.dirty |= P_TIME;
        }
    }
    if (u.rclick && inArea) {
        if (hitId && !a.selected(hitId)) a.select(hitId);
        int id = hitId;
        u.later.push_back([id] {
            Clip *c = id ? a.p.find(id) : nullptr;
            if (!c) { int k = a.ui.menu({a.clipboard.empty() ? "~Paste" : "Paste\tCtrl+V"}); if (k == 0) a.paste(); return; }
            MediaP m = a.p.findMedia(c->media);
            bool det = c->kind == CK_VIDEO && m && m->hasA;
            int k = a.ui.menu({"Split\tS", "Copy\tCtrl+C", "Duplicate\tCtrl+D", "Delete\tDel", "-", det ? "Separate audio" : "~Separate audio", c->kind == CK_TEXT || c->kind == CK_AUDIO ? "~Move to overlay track" : "Move to overlay track", "-", "Copy look to all clips", c->kind == CK_VIDEO || c->kind == CK_AUDIO ? "Play backwards" : "~Play backwards"}, c->reverse ? 9 : -1);
            if (k == 0) a.splitAt(); else if (k == 1) a.copySel(); else if (k == 2) a.duplicate(); else if (k == 3) a.deleteSel();
            else if (k == 5) {
                a.beginEdit();
                Clip n = *c;
                c->volume = 0;
                n.kind = CK_AUDIO; n.id = a.p.nextId++; n.keys.clear(); n.trans = n.animIn = n.animOut = n.filter = n.effect = 0;
                a.p.place(n, a.p.visualTracks());
                a.sel = {n.id};
                a.changed();
            } else if (k == 6) {
                a.beginEdit();
                Clip n = *c;
                n.trans = 0;
                a.p.remove(id);
                a.p.place(n, 1);
                a.changed();
            } else if (k == 9) {
                a.beginEdit(); int n = !c->reverse; c->reverse = n; a.changed();
            } else if (k == 8) {
                a.beginEdit();
                Clip s = *c;
                for (auto &t : a.p.tracks) for (auto &q : t.clips) if (q.kind == CK_VIDEO || q.kind == CK_IMAGE) {
                    q.filter = s.filter; q.filterAmt = s.filterAmt; q.bright = s.bright; q.contrast = s.contrast; q.sat = s.sat; q.temp = s.temp; q.vignette = s.vignette;
                }
                a.changed();
            }
        });
    }
}

void drawHead() {
    Ui &u = a.ui;
    int x = tToX(a.head);
    if (x < area.x - 1 || x > area.r()) return;
    u.setClip({area.x - S(6), ruler.y, area.w + S(6), ruler.h + area.h});
    u.fill({x - S(1) / 2, ruler.y + S(8), std::max(1, S(1.5)), area.b() - ruler.y - S(8)}, col::text);
    u.round({x - S(5), ruler.y + S(3), S(11), S(11)}, col::text, 3);
}
