// Top bar, media/effects browser, preview, inspector and export dialog.
#include "app.h"
#include <cmath>
#include <commdlg.h>
#include <shellapi.h>

static int S(double v) { return a.ui.S(v); }
void drawImage(Rc r, const Image &im) {
    if (!im.px) return;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = im.stride / 4; bi.bmiHeader.biHeight = -im.h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if (r.w == im.w && r.h == im.h) SetDIBitsToDevice(a.ui.dc, r.x, r.y, im.w, im.h, 0, 0, 0, im.h, im.px, &bi, DIB_RGB_COLORS);
    else StretchDIBits(a.ui.dc, r.x, r.y, r.w, r.h, 0, 0, im.w, im.h, im.px, &bi, DIB_RGB_COLORS, SRCCOPY);
}

// ---- top bar ----
void paneTop() {
    Ui &u = a.ui;
    Rc r = a.rTop;
    u.setClip(r);
    u.fill(r, col::panel);
    u.fill({r.x, r.b() - 1, r.w, 1}, col::line);
    Rc q = r;
    q.left(S(8));
    Rc m = q.left(S(32));
    if (u.iconButton("menu", {m.x, r.y + S(4), S(32), S(32)}, IC_MENU, "Menu")) u.later.push_back([] {
        int k = a.ui.menu({"New project\tCtrl+N", "Open project...\tCtrl+O", "Save\tCtrl+S", "Save as...\tCtrl+Shift+S", "Save with all files (one package)...", "Cloud storage...", "-", "Import media...\tCtrl+I", "Import subtitles (.srt)...", "Save this frame as a picture...", "-",
                           "Smooth preview (small copies of big videos)", "-", "Keyboard shortcuts", "About " APP_NAME}, a.proxies ? 11 : -1);
        switch (k) {
        case 0: a.newProject(); break;
        case 1: a.openDialog(); break;
        case 2: a.save(false); break;
        case 3: a.save(true); break;
        case 4: a.savePackage(); break;
        case 5: a.openCloud(); break;
        case 7: a.importDialog(); break;
        case 8: { auto f = openDialogFiles(L"Subtitles\0*.srt\0", false, L"Import subtitles"); if (!f.empty()) a.importSrt(f[0]); break; }
        case 9: a.snapshot(); break;
        case 11:
            a.proxies = !a.proxies;
            a.worker.makeProxies = a.proxies;
            a.player.setProxies(a.proxies);
            if (a.proxies) for (auto &q : a.p.media) if (!q->missing && q->proxyPct < 0) a.worker.add(q, true);
            break;
        case 13:
            MessageBoxW(a.hwnd, L"Space\tPlay / pause\nS\tSplit at the playhead\nQ / W\tCut away left / right of the playhead\nDel\tDelete\nCtrl+C, X, V\tCopy, cut, paste\nCtrl+D\tDuplicate\nCtrl+Z, Y\tUndo, redo\n"
                                L"Left / Right\tOne frame back / forward (Shift: one second)\nHome / End\tGo to start / end\n+ / -\tZoom the timeline\nCtrl+wheel\tZoom at the mouse\nShift+wheel\tScroll the timeline\n"
                                L"Ctrl+E\tExport\n\nDouble-click a slider to reset it. Click its number to type a value.", L"Keyboard shortcuts", MB_OK);
            break;
        case 14:
            MessageBoxW(a.hwnd, L"" APP_NAME " " APP_VERSION "\nA light video editor for Windows 7 and later.\n\nFree software under the GNU GPL, version 2 or later.\nUses FFmpeg, x264, dav1d and the Vosk speech engine.", L"About", MB_OK);
        }
    });
    q.left(S(6));
    u.text(q.left(S(110)), APP_NAME, col::text, DT_L, u.bold);
    Rc e = q.right(S(104));
    if (u.button("export", {e.x, r.y + S(6), S(94), S(28)}, "Export", true, a.p.duration() > 0)) { a.ex.stage = 1; a.dirty |= P_ALL | P_MODAL; }
    std::string n = "Untitled";
    if (!a.file.empty()) { n = a.file.substr(a.file.find_last_of("\\/") + 1); n = n.substr(0, n.rfind('.')); }
    u.text({r.x + S(170), r.y, r.w - S(340), r.h}, n + (a.modified ? "  (not saved)" : ""), col::dim, DT_C);
}

// ---- left browser ----
Clip textStyle(int i) {
    Clip c;
    c.kind = CK_TEXT;
    switch (i) {
    case 0: c.text = "Your text"; break;
    case 1: c.text = "BIG TITLE"; c.fontSize = 0.15f; c.font = "Impact"; c.bold = 0; c.animIn = AN_POP; break;
    case 2: c.text = "Lower third"; c.fontSize = 0.06f; c.boxAlpha = 0.75f; c.boxColor = 0x111318; c.outline = 0; c.shadow = 0; c.y = 0.33f; c.x = -0.22f; c.animIn = AN_SLIDE_R; break;
    case 3: c.text = "Highlight"; c.boxAlpha = 1; c.boxColor = 0xFFD43B; c.color = 0x141414; c.outline = 0; c.shadow = 0; break;
    case 4: c.text = "Neon"; c.color = 0x7CFFEA; c.outlineColor = 0x0A6E8A; c.outline = 0.1f; c.fontSize = 0.13f; c.animIn = AN_FADE; break;
    case 5: c.text = "Typing..."; c.font = "Consolas"; c.animIn = AN_TYPE; c.animInDur = 1.5f; c.outline = 0; break;
    case 6: c.text = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85"; c.fontSize = 0.14f; c.font = "Arabic Typesetting"; c.color = 0xFFE7B0; break;     // Arabic / Urdu
    case 7: c.text = "Subtitle text"; c.fontSize = 0.055f; c.y = 0.38f; break;
    }
    return c;
}
static const Image *filterThumb(int f) {        // the selected clip's picture with filter f applied
    static std::vector<Image> cache;
    static int cachedFor = -2;
    Clip *c = a.cur();
    int mid = c && c->kind != CK_TEXT && c->kind != CK_AUDIO ? c->media : 0;
    Image base;
    if (MediaP m = a.p.findMedia(mid)) { std::lock_guard<std::mutex> l(m->mu); if (!m->thumbs.empty()) base = m->thumbs[m->thumbs.size() / 3]; }
    if (!base.px) {
        mid = 0;
        base.create(96, 54);
        for (int y = 0; y < 54; y++) for (int x = 0; x < 96; x++) {     // a small landscape
            uint8_t *p = base.row(y) + x * 4;
            float hill = 34 + 6 * sinf(x * 0.09f), t = y / 54.f, sun = std::max(0.f, 1 - hypotf(x - 68.f, y - 16.f) / 9);
            bool g = y > hill;
            p[0] = (uint8_t)(g ? 60 : 225 - 70 * t); p[1] = (uint8_t)(g ? 140 - 50 * t : 165 + 40 * t); p[2] = (uint8_t)(g ? 80 : std::min(255.f, 95 + 150 * t + 160 * sun)); p[3] = 255;
        }
    }
    if (cachedFor != mid || cache.empty()) {
        cache.assign(kFilterCount, base);
        for (int i = 0; i < kFilterCount; i++) { Clip q; q.filter = i; applyGrade(cache[i], gradeOf(q)); }
        cachedFor = mid;
    }
    return &cache[f];
}
// Applies fn to the selected visual clips, or to the main clip under the playhead.
template <class F> static void toVisual(F fn, bool withText = true) {
    std::vector<int> ids;
    for (int i : a.sel) if (Clip *c = a.p.find(i)) if (c->visual() && (withText || c->kind != CK_TEXT)) ids.push_back(i);
    if (ids.empty()) for (auto &c : a.p.tracks[0].clips) if (a.head >= c.start && a.head < c.end()) { ids.push_back(c.id); a.sel = {c.id}; }
    if (ids.empty()) { a.say("Select a clip on the timeline first."); return; }
    a.beginEdit();
    for (int i : ids) fn(*a.p.find(i));
    a.changed();
}

void paneLeft() {
    Ui &u = a.ui;
    Rc r = a.rLeft;
    u.setClip(r);
    u.fill(r, col::panel);
    u.fill({r.r() - 1, r.y, 1, r.h}, col::line);
    r.w--;
    static const struct { int ic; const char *n; } tabs[] = {{IC_FILM, "Media"}, {IC_MUSIC, "Sound"}, {IC_TEXT, "Text"}, {IC_TRANS, "Transition"}, {IC_FILTER, "Filter"}, {IC_FX, "Effect"}};
    // Which page each tab shows: Sound was added later as page 5.
    static const int pages[] = {0, 5, 1, 2, 3, 4};
    Rc t = r.top(S(52));
    int tw[6], sum = 0, tx = t.x;
    for (int i = 0; i < 6; i++) sum += tw[i] = u.textW(tabs[i].n, u.small);
    for (int i = 0; i < 6; i++) {
        int pad = (t.w - sum) / 6;
        Rc b{tx, t.y, tw[i] + pad, t.h};
        tx += b.w;
        bool on = a.tab == pages[i], hot = u.over(b);
        COLORREF c = on ? col::accent : hot ? col::text : col::dim;
        u.icon(tabs[i].ic, {b.x, b.y + S(6), b.w, S(24)}, c, 19);
        u.text({b.x, b.y + S(30), b.w, S(16)}, tabs[i].n, c, DT_C, u.small);
        if (u.click(Ui::id("tab", i), b)) { a.tab = pages[i]; a.leftScroll = 0; a.dirty |= P_LEFT; }
    }
    u.fill({t.x, t.b() - 1, t.w, 1}, col::line);
    Rc g = r.in(S(10));
    if (a.tab == 0) { Rc b = g.top(S(32)); if (u.button("import", b, "+  Import video, audio, pictures")) u.later.push_back([] { a.importDialog(); }); g.top(S(8)); }
    if (u.over(r) && u.wheel) { a.leftScroll -= u.wheel * S(60) / 120; u.wheel = 0; }
    u.setClip({r.x, g.y, r.w, r.b() - g.y});
    int cols = 2, gap = S(8), cw = (g.w - gap * (cols - 1)) / cols, y0 = g.y - a.leftScroll, y = y0;
    auto cell = [&](int i, int h) { Rc c{g.x + (i % cols) * (cw + gap), y + (i / cols) * (h + gap), cw, h}; return c; };
    if (a.tab == 0) {
        int h = cw * 9 / 16 + S(18), i = 0;
        for (auto &m : a.p.media) {
            Rc c = cell(i++, h);
            Rc pic{c.x, c.y, c.w, c.h - S(18)};
            if (c.b() < g.y || c.y > r.b()) continue;
            bool hot = u.over(c);
            u.fill(pic, RGB(12, 13, 15));
            {
                std::lock_guard<std::mutex> l(m->mu);
                if (!m->thumbs.empty()) {
                    auto &im = m->thumbs[0];
                    int w = std::min(pic.w, pic.h * im.w / im.h), hh = w * im.h / im.w;
                    drawImage({pic.x + (pic.w - w) / 2, pic.y + (pic.h - hh) / 2, w, hh}, im);
                } else u.icon(m->kind == CK_AUDIO ? IC_MUSIC : m->kind == CK_IMAGE ? IC_IMAGE : IC_FILM, pic, m->missing ? RGB(220, 90, 80) : col::faint, 30);
            }
            if (m->missing) u.text(pic, "File missing", RGB(240, 120, 110), DT_CENTER | DT_BOTTOM | DT_SINGLELINE, u.small);
            else if (m->kind != CK_IMAGE) {
                std::string s = fmtTime(m->dur, false);
                int w = u.textW(s, u.small) + S(8);
                u.round({pic.r() - w - S(4), pic.b() - S(20), w, S(16)}, RGB(0, 0, 0), 3, 170);
                u.text({pic.r() - w - S(4), pic.b() - S(20), w, S(16)}, s, col::text, DT_C, u.small);
            }
            int pct = m->proxyPct;
            if (pct >= 0 && pct < 100) { u.fill({pic.x, pic.b() - S(3), pic.w, S(3)}, RGB(60, 60, 60)); u.fill({pic.x, pic.b() - S(3), pic.w * pct / 100, S(3)}, col::good); if (u.over(pic)) u.tip = "Preparing a small copy for smooth preview"; }
            u.text({c.x, pic.b(), c.w, S(18)}, m->name, col::dim, DT_L, u.small);
            if (hot || a.binSel == m->id) u.frame(pic, a.binSel == m->id ? col::accent : col::faint, 2);
            Rc plus{pic.r() - S(28), pic.y + S(4), S(24), S(24)};
            unsigned id = Ui::id("bin", m->id);
            if (hot && !m->missing) {
                u.round(plus, col::accent, 12);
                u.icon(IC_PLUS, plus, col::accentText, 15);
                if (u.over(plus)) u.tip = "Add to the timeline";
            }
            auto add = [&] { a.addMedia(m->id, m->kind == CK_AUDIO ? a.player.time() : a.p.magnet || a.p.tracks[0].clips.empty() ? 1e9 : a.p.tracks[0].clips.back().end(), -1); };
            if (u.dbl && hot && !m->missing) { add(); break; }
            if (u.pressed && hot && !u.active) {
                a.binSel = m->id;
                u.active = id;
                if (!plus.has(u.mx, u.my) && !m->missing) a.binDrag = m->id;
            }
            if (u.released && u.active == id && plus.has(u.mx, u.my) && plus.has(u.pressX, u.pressY) && !m->missing) { add(); break; }
            if (u.rclick && hot) {
                int mid = m->id;
                u.later.push_back([mid] { int k = a.ui.menu({"Locate file...", "Show in folder", "Remove"}); MediaP q = a.p.findMedia(mid);
                    if (k == 0) a.locateMedia(mid); else if (k == 2) a.removeMedia(mid);
                    else if (k == 1 && q) ShellExecuteW(nullptr, L"open", L"explorer.exe", wide("/select,\"" + q->path + "\"").c_str(), nullptr, SW_SHOW); });
            }
        }
        y += ((i + 1) / cols) * (h + gap);
        if (a.p.media.empty()) u.text({g.x, g.y + S(20), g.w, S(80)}, "Drop files here, or press Import.\n\nEverything stays on this computer.", col::dim, DT_CENTER | DT_WORDBREAK);
    } else if (a.tab == 5) {
        y = paneSound(g, y);
    } else if (a.tab == 1) {
        if (u.button("autocap", {g.x, y, g.w, S(32)}, "Auto captions from speech")) u.later.push_back([] { a.openCaptions(); });
        y += S(40);
        static const char *n[] = {"Simple", "Big title", "Lower third", "Highlight", "Neon", "Typing", "\xD8\xB9\xD8\xB1\xD8\xA8\xDB\x8C  Arabic/Urdu", "Subtitle"};
        static Image prev[8];
        int h = S(64);
        for (int i = 0; i < 8; i++) {
            Rc c = cell(i, h);
            bool hot = u.over(c);
            u.round(c, hot ? col::hover : col::raised);
            if (!prev[i].px) {      // drawn on the card colour, since GDI can't blend it for us cheaply
                Clip s = textStyle(i);
                Image im;
                if (renderTextGdi(s, (float)S(i == 7 ? 15 : i == 2 ? 17 : 20), 0, 1, im)) {
                    for (int yy = 0; yy < im.h; yy++) for (int x = 0; x < im.w; x++) {
                        uint8_t *p = im.row(yy) + x * 4;
                        int k = 255 - p[3];
                        p[0] = (uint8_t)std::min(255, p[0] + 51 * k / 255); p[1] = (uint8_t)std::min(255, p[1] + 45 * k / 255); p[2] = (uint8_t)std::min(255, p[2] + 42 * k / 255);
                    }
                    prev[i] = im;
                }
            }
            if (prev[i].px) { Rc q{c.x + (c.w - prev[i].w) / 2, c.y + (c.h - S(16) - prev[i].h) / 2, prev[i].w, prev[i].h}; if (!hot) drawImage(q, prev[i]); else u.text({c.x, c.y, c.w, c.h - S(16)}, "+ Add", col::accent, DT_C, u.bold); }
            u.text({c.x, c.b() - S(20), c.w, S(16)}, n[i], col::dim, DT_C, u.small);
            if (u.click(Ui::id("style", i), c)) a.addText(textStyle(i));
        }
        y += 4 * (h + gap);
        if (u.button("srt", {g.x, y, g.w, S(30)}, "Import subtitles (.srt)")) u.later.push_back([] { auto f = openDialogFiles(L"Subtitles\0*.srt\0", false, L"Import subtitles"); if (!f.empty()) a.importSrt(f[0]); });
        y += S(38);
    } else if (a.tab == 2) {
        // The clip whose start gets the transition: the selected one, or the cut nearest the playhead.
        int target = 0;
        auto &v = a.p.tracks[0].clips;
        for (size_t i = 1; i < v.size(); i++) if (a.selected(v[i].id) && a.p.transitionFrom((int)i)) target = v[i].id;
        if (!target) { double best = 1e18; for (size_t i = 1; i < v.size(); i++) if (a.p.transitionFrom((int)i) && fabs(v[i].start - a.head) < best) { best = fabs(v[i].start - a.head); target = v[i].id; } }
        Clip *tc = target ? a.p.find(target) : nullptr;
        u.text({g.x, y, g.w, S(34)}, tc ? "Applies to the cut at " + fmtTime(tc->start) + "." : "Put two clips next to each other on the main track to add a transition.", col::dim, DT_WORDBREAK, u.small);
        y += S(tc ? 24 : 40);
        for (int i = 0; i < TR_COUNT; i++) if (u.chip(Ui::id("tr", i), cell(i, S(34)), kTransitionNames[i], tc && tc->trans == i) && tc) {
            a.beginEdit(); tc->trans = i; a.changed();
            if (i) { a.player.seek(std::max(0.0, tc->start - 0.4)); a.player.play(); a.worker.hold = true; }
            break;
        }
        y += (TR_COUNT + 1) / 2 * (S(34) + gap);
        tc = target ? a.p.find(target) : nullptr;
        if (tc && tc->trans) {
            u.text({g.x, y, S(60), S(28)}, "Length");
            float d = tc->transDur;
            int e = u.slider(Ui::id("trdur"), {g.x + S(66), y, g.w - S(116), S(28)}, d, 0.1f, 3, 0.6f);
            char b[16]; snprintf(b, sizeof b, "%.1f s", d);
            u.text({g.r() - S(44), y, S(44), S(28)}, b, col::dim, DT_R);
            if (e & 5) a.beginEdit();
            if (e & 6) { tc->transDur = d; a.changed(false); }
            y += S(34);
            if (u.button("trall", {g.x, y, g.w, S(30)}, "Use on every cut")) { a.beginEdit(); int k = tc->trans; for (size_t i = 1; i < v.size(); i++) { v[i].trans = k; v[i].transDur = d; } a.changed(); }
            y += S(38);
        }
    } else if (a.tab == 3) {
        Clip *c = a.cur();
        int h = cw * 9 / 16 + S(18);
        for (int i = 0; i < kFilterCount; i++) {
            Rc q = cell(i, h), pic{q.x, q.y, q.w, q.h - S(18)};
            if (q.b() < g.y || q.y > r.b()) continue;
            const Image *im = filterThumb(i);
            u.fill(pic, RGB(12, 13, 15));
            int w = std::min(pic.w, pic.h * im->w / im->h), hh = w * im->h / im->w;
            drawImage({pic.x + (pic.w - w) / 2, pic.y + (pic.h - hh) / 2, w, hh}, *im);
            bool on = c && c->visual() && c->kind != CK_TEXT && c->filter == i;
            if (on || u.over(q)) u.frame(pic, on ? col::accent : col::faint, 2);
            u.text({q.x, pic.b(), q.w, S(18)}, kFilters[i].name, on ? col::accent : col::dim, DT_C, u.small);
            if (u.click(Ui::id("filt", i), q)) { toVisual([&](Clip &x) { x.filter = i; }, false); break; }
        }
        y += (kFilterCount + 1) / 2 * (h + gap);
    } else {
        Clip *c = a.cur();
        u.text({g.x, y, g.w, S(20)}, "Click to apply to the selected clip.", col::dim, DT_L, u.small);
        y += S(26);
        for (int i = 0; i < FX_COUNT; i++) if (u.chip(Ui::id("fx", i), cell(i, S(34)), kEffectNames[i], c && c->effect == i)) { toVisual([&](Clip &x) { x.effect = i; }); break; }
        y += (FX_COUNT + 1) / 2 * (S(34) + gap);
        c = a.cur();
        if (c && c->effect && c->effect != FX_MIRROR && c->effect != FX_INVERT) {
            u.text({g.x, y, S(60), S(28)}, "Strength");
            float d = c->effectAmt;
            int e = u.slider(Ui::id("fxamt"), {g.x + S(66), y, g.w - S(116), S(28)}, d, 0, 1, 0.5f);
            u.text({g.r() - S(44), y, S(44), S(28)}, std::to_string((int)lroundf(d * 100)) + "%", col::dim, DT_R);
            if (e & 5) a.beginEdit();
            if (e & 6) { c->effectAmt = d; a.changed(false); }
            y += S(34);
        }
    }
    int over = std::max(0, y - y0 + S(6) - (r.b() - g.y));
    if (a.leftScroll > over || a.leftScroll < 0) { a.leftScroll = std::min(std::max(a.leftScroll, 0), over); a.dirty |= P_LEFT; }
}

// ---- preview ----
static struct { int mode = 0, id = 0; Key k0; double t = 0; float ang = 0, dist = 1; Box b; bool snapX = false, snapY = false; } pv;
static Box boxOf(const Clip &c, double t, int W, int H) {
    float tw = 0, th = 0;
    if (c.kind == CK_TEXT) {
        static std::map<std::string, std::pair<int, int>> cache;
        std::string key = c.text + "|" + c.font + "|" + std::to_string(c.bold * 2 + c.italic) + "|" + std::to_string(c.outline) + "|" + std::to_string(textWrap(c, W, H)) + (c.boxAlpha > 0 ? "b" : "");
        auto it = cache.find(key);
        if (it == cache.end()) {
            Image im;
            Clip q = c;
            std::pair<int, int> s{0, 0};
            if (renderTextGdi(q, 48, textWrap(c, W, H), 1, im)) s = {im.w, im.h};
            if (cache.size() > 200) cache.clear();
            it = cache.emplace(key, s).first;
        }
        float f = textPx(a.p, c, W, H) / 48;
        tw = it->second.first * f; th = it->second.second * f;
    }
    return clipBox(a.p, c, c.at(t), W, H, tw, th);
}
static void setXf(Clip &c, double t, const Key &k) {
    if (c.keys.empty()) { c.x = k.x; c.y = k.y; c.scale = k.scale; c.rot = k.rot; c.opacity = k.opacity; }
    else c.setKey(t, k);
}
void paneView() {
    Ui &u = a.ui;
    Rc r = a.rView;
    u.setClip(r);
    u.fill(r, col::bg);
    Rc bar = r.bottom(S(40));
    u.fill(bar, col::panel);
    Rc area = r.in(S(10));
    double k = std::min((double)area.w / a.p.w, (double)area.h / a.p.h);
    int W = std::max(16, (int)(a.p.w * k)), H = std::max(16, (int)(a.p.h * k));
    Rc cv{area.x + (area.w - W) / 2, area.y + (area.h - H) / 2, W, H};
    double q = a.quality == 0 ? 1 : a.quality == 1 ? 0.6 : 0.35;
    a.player.setSize(std::max(16, (int)(W * q)), std::max(16, (int)(H * q)));
    {
        std::lock_guard<std::mutex> l(a.player.frameMu);
        if (a.player.front.px && a.p.duration() > 0) drawImage(cv, a.player.front); else u.fill(cv, RGB(0, 0, 0));
    }
    bool playing = a.player.playing();
    if (a.p.duration() <= 0) {
        u.icon(IC_FILM, {cv.x, cv.y + cv.h / 2 - S(44), cv.w, S(48)}, col::faint, 40);
        u.text({cv.x, cv.y + cv.h / 2 + S(6), cv.w, S(24)}, "Add a video to the timeline to begin", col::dim, DT_C);
    }

    // selection box with handles
    unsigned me = Ui::id("canvas");
    double t = a.head;
    Clip *c = a.cur();
    auto shown = [&](const Clip &x) { return x.visual() && t >= x.start - 1e-6 && t < x.end() + 1e-6; };
    bool act = !playing && c && a.sel.size() == 1 && shown(*c);
    POINT cr[4], rh{};
    if (act) {
        Box b = boxOf(*c, t, W, H);
        float g = b.rot * 3.14159265f / 180, cs = cosf(g), sn = sinf(g);
        auto pt = [&](float x, float y) { return POINT{(LONG)(cv.x + b.cx + x * cs - y * sn), (LONG)(cv.y + b.cy + x * sn + y * cs)}; };
        float w = b.w / 2, h = b.h / 2;
        cr[0] = pt(-w, -h); cr[1] = pt(w, -h); cr[2] = pt(w, h); cr[3] = pt(-w, h);
        rh = pt(0, h + S(20));
        u.setClip({r.x, r.y, r.w, r.h});
        for (int i = 0; i < 4; i++) u.line((float)cr[i].x, (float)cr[i].y, (float)cr[(i + 1) % 4].x, (float)cr[(i + 1) % 4].y, col::accent, 1.5f);
        for (auto &p : cr) u.round({p.x - S(5), p.y - S(5), S(10), S(10)}, RGB(255, 255, 255), 5);
        u.round({rh.x - S(6), rh.y - S(6), S(12), S(12)}, col::accent, 6);
        if (u.mx >= rh.x - S(8) && abs(u.my - rh.y) < S(8) && u.mx <= rh.x + S(8)) u.tip = "Drag to rotate";
        if (pv.mode == 1 && pv.snapX) u.fill({cv.x + W / 2, cv.y, 1, H}, col::accent);
        if (pv.mode == 1 && pv.snapY) u.fill({cv.x, cv.y + H / 2, W, 1}, col::accent);
    }
    auto near_ = [&](POINT p) { return abs(u.mx - p.x) < S(9) && abs(u.my - p.y) < S(9); };
    if (u.pressed && u.over(r) && a.p.duration() > 0) {
        if (playing) a.togglePlay();
        else {
            pv.mode = 0;
            if (act) { for (auto &p : cr) if (near_(p)) pv.mode = 2; if (near_(rh)) pv.mode = 3; }
            if (!pv.mode) {         // topmost clip under the mouse; a selected one wins
                int hit = 0;
                auto inside = [&](const Clip &x) {
                    Box b = boxOf(x, t, W, H);
                    float g = -b.rot * 3.14159265f / 180, dx = u.mx - cv.x - b.cx, dy = u.my - cv.y - b.cy;
                    return fabsf(dx * cosf(g) - dy * sinf(g)) <= b.w / 2 && fabsf(dx * sinf(g) + dy * cosf(g)) <= b.h / 2;
                };
                for (int i = 0; i < a.p.visualTracks(); i++) if (!a.p.tracks[i].hidden) for (auto &x : a.p.tracks[i].clips) if (shown(x) && t < x.end() && inside(x)) hit = x.id;
                if (act && inside(*c) && a.p.find(hit) && a.p.find(hit)->kind != CK_TEXT) hit = c->id;
                if (hit && !(c && c->id == hit && a.sel.size() == 1)) a.select(hit); else if (!hit) a.select(0);
                if (hit) pv.mode = 1;
                if (u.dbl && hit && a.p.find(hit)->kind == CK_TEXT) { a.inspTab = 0; u.later.push_back([] { SetFocus(a.hText); }); }
            }
            if (pv.mode) {
                u.active = me;
                Clip *x = a.cur();
                pv.id = x->id; pv.t = t; pv.k0 = x->at(t); pv.b = boxOf(*x, t, W, H);
                float dx = u.mx - cv.x - pv.b.cx, dy = u.my - cv.y - pv.b.cy;
                pv.ang = atan2f(dy, dx); pv.dist = std::max(hypotf(dx, dy), 1.f);
                a.beginEdit();
            }
        }
    } else if (u.active == me && pv.mode) {
        Clip *x = a.p.find(pv.id);
        if (x && !u.released && u.fresh) {
            Key n = pv.k0;
            float dx = u.mx - cv.x - pv.b.cx, dy = u.my - cv.y - pv.b.cy;
            if (pv.mode == 1) {
                n.x += (u.mx - u.pressX) / (float)W; n.y += (u.my - u.pressY) / (float)H;
                pv.snapX = fabsf(n.x) * W < S(6) && !u.ctrl; pv.snapY = fabsf(n.y) * H < S(6) && !u.ctrl;
                if (pv.snapX) n.x = 0;
                if (pv.snapY) n.y = 0;
                if (abs(u.mx - u.pressX) < 3 && abs(u.my - u.pressY) < 3 && !a.pre) n = x->at(t);
                else if (a.pre && abs(u.mx - u.pressX) < 3 && abs(u.my - u.pressY) < 3) x = nullptr;     // still just a click
            } else if (pv.mode == 2) n.scale = std::min(10.f, std::max(0.02f, n.scale * hypotf(dx, dy) / pv.dist));
            else {
                n.rot = remainderf(n.rot + (atan2f(dy, dx) - pv.ang) * 57.29578f, 360);
                float s = roundf(n.rot / 90) * 90;
                if (fabsf(n.rot - s) < 3 && !u.ctrl) n.rot = s;
            }
            if (x) { setXf(*x, pv.t, n); a.changed(false); }
        }
        if (u.released) { pv.mode = 0; a.pre.reset(); a.dirty |= P_VIEW; }
    }

    // transport
    u.setClip(bar);
    int s = S(32), y = bar.y + (bar.h - s) / 2, cx = bar.x + bar.w / 2;
    u.text({bar.x + S(10), bar.y, S(190), bar.h}, fmtTime(a.head) + "  /  " + fmtTime(a.p.duration()), col::dim, DT_L);
    if (u.iconButton("start", {cx - s * 3 / 2 - S(4), y, s, s}, IC_START, "Go to start  (Home)")) a.seek(0);
    if (u.iconButton("play", {cx - s / 2, y, s, s}, playing ? IC_PAUSE : IC_PLAY, "Play / pause  (Space)")) a.togglePlay();
    if (u.iconButton("end", {cx + s / 2 + S(4), y, s, s}, IC_END, "Go to end  (End)")) a.seek(a.p.duration());
    Rc e = bar;
    e.right(S(6));
    Rc qb = e.right(S(78));
    static const char *qn[] = {"Sharp", "Normal", "Fast"};
    if (u.over(qb)) u.tip = "Preview quality. Exports are always full quality.";
    if (u.combo("quality", {qb.x, bar.y + S(8), qb.w, S(24)}, "", qn[a.quality])) u.later.push_back([] { int n = a.ui.menu({"Sharp", "Normal", "Fast (slow computers)"}, a.quality); if (n >= 0) { a.quality = n; a.dirty |= P_VIEW; } });
    e.right(S(6));
    Rc rb = e.right(S(68));
    static const struct { const char *n; int w, h; } rt[] = {{"16:9", 1920, 1080}, {"9:16", 1080, 1920}, {"1:1", 1080, 1080}, {"4:5", 1080, 1350}, {"4:3", 1440, 1080}, {"21:9", 2520, 1080}};
    int cur = -1;
    for (int i = 0; i < 6; i++) if (rt[i].w == a.p.w && rt[i].h == a.p.h) cur = i;
    if (u.over(rb)) u.tip = "Shape of the video";
    if (bar.w > S(430) && u.combo("ratio", {rb.x, bar.y + S(8), rb.w, S(24)}, "", cur < 0 ? "Other" : rt[cur].n)) u.later.push_back([cur] {
        int n = a.ui.menu({"16:9  YouTube", "9:16  TikTok, Reels, Shorts", "1:1  Square", "4:5  Instagram", "4:3  Classic", "21:9  Cinema"}, cur);
        if (n >= 0) a.setCanvas(rt[n].w, rt[n].h);
    });
    if (nowSec() < a.toastEnd) {
        u.setClip(r);
        int w = std::min(u.textW(a.toast) + S(32), r.w - S(20));
        Rc q2{r.x + (r.w - w) / 2, r.b() - S(46), w, S(32)};
        u.round(q2, RGB(58, 62, 70), 8);
        u.text(q2.in(S(6)), a.toast, col::text, DT_C);
    }
}

// ---- inspector ----
static int iy, ix, iw;      // running layout position
static void head(const char *s) { iy += S(6); a.ui.text({ix, iy, iw, S(22)}, s, col::dim, DT_L, a.ui.bold); iy += S(26); }
static bool sliderRow(const char *label, float v0, float &v, float lo, float hi, float def, float mul, const char *unit, int dec, int &ev) {
    Ui &u = a.ui;
    Rc r{ix, iy, iw, S(28)};
    iy += S(29);
    v = v0;
    u.text(r.left(S(84)), label, RGB(205, 208, 214));
    Rc num = r.right(S(52));
    char b[32];
    snprintf(b, sizeof b, "%.*f%s", dec, v * mul, unit);
    unsigned nid = Ui::id(label, 77);
    if (u.over(num)) u.round({num.x, num.y + S(4), num.w, num.h - S(8)}, col::hover, 3);
    ev = u.slider(Ui::id(label), {r.x + S(2), r.y, r.w - S(10), r.h}, v, lo, hi, def);
    if (ev & 2) snprintf(b, sizeof b, "%.*f%s", dec, v * mul, unit);
    u.text({num.x, num.y, num.w - S(3), num.h}, b, col::text, DT_R);
    return u.click(nid, num);
}
template <class F> static void eachSel(F f) { for (int i : a.sel) if (Clip *c = a.p.find(i)) f(*c); }
static void prop(const char *label, float Clip::*m, float lo, float hi, float def, float mul = 100, const char *unit = "%", int dec = 0) {
    Clip *c = a.cur();
    if (!c) return;
    float v;
    int ev;
    Rc at{ix + iw - S(56), iy + S(3), S(56), S(22)};
    bool typed = sliderRow(label, c->*m, v, lo, hi, def, mul, unit, dec, ev);
    if (ev & 5) a.beginEdit();
    if (ev & 6) { eachSel([&](Clip &x) { x.*m = v; }); a.changed(false); }
    if (typed) {
        char b[24]; snprintf(b, sizeof b, "%.*f", dec, c->*m * mul);
        askNumber(at, b, [=](double n) { a.beginEdit(); eachSel([&](Clip &x) { x.*m = std::min(std::max((float)(n / mul), lo), hi); }); a.changed(); });
    }
}
static void xfProp(const char *label, float Key::*m, float lo, float hi, float def, float mul, const char *unit) {
    Clip *c = a.cur();
    if (!c) return;
    double t = a.head;
    float v;
    int ev;
    Rc at{ix + iw - S(56), iy + S(3), S(56), S(22)};
    float now = c->at(t).*m;
    bool typed = sliderRow(label, now, v, lo, hi, def, mul, unit, 0, ev);
    if (ev & 5) a.beginEdit();
    auto put = [m, t](float n) { eachSel([&](Clip &x) { Key k = x.at(t); k.*m = n; setXf(x, t, k); }); };
    if (ev & 6) { put(v); a.changed(false); }
    if (typed) { char b[24]; snprintf(b, sizeof b, "%.0f", now * mul); askNumber(at, b, [=](double n) { a.beginEdit(); put(std::min(std::max((float)(n / mul), lo), hi)); a.changed(); }); }
}
static void flag(const char *label, int Clip::*m) {
    Clip *c = a.cur();
    if (c && a.ui.toggle(label, {ix, iy, iw, S(28)}, label, c->*m)) { int n = !(c->*m); a.beginEdit(); eachSel([&](Clip &x) { x.*m = n; }); a.changed(); }
    iy += S(29);
}
static void choice(const char *label, int Clip::*m, const std::vector<std::string> &names) {
    Clip *c = a.cur();
    if (!c) return;
    int v = c->*m;
    if (a.ui.combo(label, {ix, iy, iw, S(26)}, label, v >= 0 && v < (int)names.size() ? names[v] : "?"))
        a.ui.later.push_back([=] { int n = a.ui.menu(names, v); if (n >= 0) { a.beginEdit(); eachSel([&](Clip &x) { x.*m = n; }); a.changed(); } });
    iy += S(31);
}
static void colour(const char *label, int Clip::*m) {
    static const int sw[] = {0xFFFFFF, 0x111111, 0xFF3B4E, 0xFFD43B, 0x35D07F, 0x3BA7FF, 0xB565F2};
    Ui &u = a.ui;
    Clip *c = a.cur();
    if (!c) return;
    u.text({ix, iy, S(84), S(26)}, label, RGB(205, 208, 214));
    int z = S(18), x = ix + S(84);
    auto set = [m](int v) { a.beginEdit(); eachSel([&](Clip &q) { q.*m = v; }); a.changed(); };
    auto cr = [](int v) { return RGB(v >> 16 & 255, v >> 8 & 255, v & 255); };
    for (int i = -1; i < 7; i++, x += z + S(3)) {
        if (x + z > ix + iw) break;
        int v = i < 0 ? c->*m : sw[i];
        Rc q{x, iy + S(4), z, z};
        u.round(q, cr(v), 4);
        u.frame(q, i < 0 ? col::accent : u.over(q) ? col::text : col::line, 4);
        if (i < 0 && u.over(q)) u.tip = "More colours";
        if (u.click(Ui::id(label, i + 10), q)) {
            if (i >= 0) set(v);
            else u.later.push_back([=] {
                static COLORREF cust[16];
                CHOOSECOLORW cc = {};
                cc.lStructSize = sizeof cc; cc.hwndOwner = a.hwnd; cc.rgbResult = cr(v); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT;
                if (ChooseColorW(&cc)) set(GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult));
            });
        }
    }
    iy += S(30);
}
static void placeText(const Clip *c) {
    bool show = c != nullptr && a.ex.stage == 0;
    static int shownFor = 0;
    if (!show) { if (IsWindowVisible(a.hText)) { if (GetFocus() == a.hText) SetFocus(a.hwnd); ShowWindow(a.hText, SW_HIDE); } shownFor = 0; return; }
    Rc q{ix, iy, iw, S(76)};
    if (q.y < a.rInsp.y + S(40)) { ShowWindow(a.hText, SW_HIDE); return; }      // scrolled away
    MoveWindow(a.hText, q.x, q.y, q.w, q.h, TRUE);
    std::wstring w;
    for (char32_t ch : wide(c->text)) { if (ch == '\n') w += L'\r'; w += (wchar_t)ch; }
    int n = GetWindowTextLengthW(a.hText);
    std::wstring cur(n + 1, 0);
    GetWindowTextW(a.hText, &cur[0], n + 1);
    cur.resize(n);
    if (cur != w) { SetPropW(a.hText, L"sync", (HANDLE)1); SetWindowTextW(a.hText, w.c_str()); RemovePropW(a.hText, L"sync"); }
    if (!IsWindowVisible(a.hText)) ShowWindow(a.hText, SW_SHOWNA);
    if (shownFor != c->id) { shownFor = c->id; SendMessageW(a.hText, EM_SETSEL, 0, -1); }
}

void paneInsp() {
    Ui &u = a.ui;
    Rc r = a.rInsp;
    u.setClip(r);
    u.fill(r, col::panel);
    u.fill({r.x, r.y, 1, r.h}, col::line);
    r.left(1);
    Clip *c = a.cur();
    ix = r.x + S(14); iw = r.w - S(26);
    if (!c) {
        placeText(nullptr);
        iy = r.y + S(12);
        head("Project");
        auto row = [&](const char *l, const std::string &v) { u.text({ix, iy, S(90), S(24)}, l, col::dim); u.text({ix + S(90), iy, iw - S(90), S(24)}, v); iy += S(25); };
        row("Size", std::to_string(a.p.w) + " x " + std::to_string(a.p.h));
        row("Length", fmtTime(a.p.duration()));
        if (u.combo("fps", {ix, iy, iw, S(26)}, "Frame rate", std::to_string(a.p.fps) + " fps")) u.later.push_back([] {
            static const int f[] = {24, 25, 30, 50, 60};
            int at = -1;
            for (int i = 0; i < 5; i++) if (f[i] == a.p.fps) at = i;
            int n = a.ui.menu({"24 fps  Film", "25 fps", "30 fps", "50 fps", "60 fps"}, at);
            if (n >= 0) { a.beginEdit(); a.p.fps = f[n]; a.changed(); }
        });
        iy += S(44);
        u.text({ix, iy, iw, S(90)}, "Select a clip to change how it looks and sounds.", col::faint, DT_WORDBREAK);
        return;
    }
    bool text = c->kind == CK_TEXT, audio = c->kind == CK_AUDIO, video = c->kind == CK_VIDEO;
    std::vector<std::pair<const char *, int>> tabs;     // label, page
    if (text) tabs = {{"Text", 0}, {"Place", 1}, {"Motion", 4}};
    else if (audio) tabs = {{"Sound", 3}};
    else if (video) tabs = {{"Place", 1}, {"Colour", 2}, {"Sound", 3}, {"Motion", 4}};
    else tabs = {{"Place", 1}, {"Colour", 2}, {"Motion", 4}};
    int page = tabs[0].second;
    for (auto &t : tabs) if (t.second == a.inspTab) page = t.second;
    Rc top = r.top(S(36));
    if (u.over(r) && u.wheel) { a.inspScroll -= u.wheel * S(58) / 120; u.wheel = 0; }
    u.setClip(r);
    int y0 = iy = r.y + S(8) - a.inspScroll;
    placeText(text && page == 0 ? c : nullptr);

    if (page == 0) {
        iy += S(84);
        std::string fnt = c->font;
        if (u.combo("font", {ix, iy, iw, S(26)}, "Font", fnt)) u.later.push_back([fnt] {
            int at = -1;
            for (size_t i = 0; i < a.fonts.size(); i++) if (a.fonts[i] == fnt) at = (int)i;
            int n = a.ui.menu(a.fonts, at);
            if (n >= 0) { a.beginEdit(); eachSel([&](Clip &x) { x.font = a.fonts[n]; }); a.changed(); }
        });
        iy += S(31);
        prop("Size", &Clip::fontSize, 0.02f, 0.5f, 0.09f, 1000, "", 0);
        flag("Bold", &Clip::bold);
        flag("Italic", &Clip::italic);
        choice("Align", &Clip::align, {"Left", "Centre", "Right"});
        colour("Colour", &Clip::color);
        head("Outline and shadow");
        prop("Outline", &Clip::outline, 0, 0.25f, 0.06f, 400, "%");
        colour("Outline col.", &Clip::outlineColor);
        flag("Shadow", &Clip::shadow);
        head("Background");
        prop("Background", &Clip::boxAlpha, 0, 1, 0);
        colour("Back colour", &Clip::boxColor);
    } else if (page == 1) {
        xfProp("Size", &Key::scale, 0.05f, 4, 1, 100, "%");
        xfProp("Left / right", &Key::x, -1, 1, 0, 100, "");
        xfProp("Up / down", &Key::y, -1, 1, 0, 100, "");
        xfProp("Rotate", &Key::rot, -180, 180, 0, 1, "\xC2\xB0");
        xfProp("Opacity", &Key::opacity, 0, 1, 1, 100, "%");
        // keyframes
        double t = a.head, rel = t - c->start;
        bool inside = rel >= -1e-6 && rel <= c->dur + 1e-6;
        int at = -1;
        for (size_t i = 0; i < c->keys.size(); i++) if (fabs(c->keys[i].t - rel) < 0.02) at = (int)i;
        if (u.button("key", {ix, iy + S(2), iw, S(28)}, at >= 0 ? "Remove keyframe" : "Add keyframe here", false, inside)) {
            a.beginEdit();
            if (at >= 0) {
                Key k = c->keys[at];
                c->keys.erase(c->keys.begin() + at);
                if (c->keys.empty()) { c->x = k.x; c->y = k.y; c->scale = k.scale; c->rot = k.rot; c->opacity = k.opacity; }
            } else c->setKey(t, c->at(t));
            a.changed();
        }
        iy += S(34);
        if (u.over({ix, iy - S(34), iw, S(28)})) u.tip = "Add two keyframes with different size or position to make the clip move";
        if (!text) {
            head("Frame");
            choice("Fill", &Clip::fit, {"Fit inside", "Fill the frame", "Stretch"});
            flag("Blurred background", &Clip::blurBg);
        }
        flag("Flip left / right", &Clip::flipH);
        flag("Flip up / down", &Clip::flipV);
        if (!text) {
            head("Crop");
            prop("Left", &Clip::cropL, 0, 0.45f, 0);
            prop("Right", &Clip::cropR, 0, 0.45f, 0);
            prop("Top", &Clip::cropT, 0, 0.45f, 0);
            prop("Bottom", &Clip::cropB, 0, 0.45f, 0);
        }
    } else if (page == 2) {
        std::vector<std::string> fn;
        for (int i = 0; i < kFilterCount; i++) fn.push_back(kFilters[i].name);
        choice("Filter", &Clip::filter, fn);
        if (c->filter) prop("Strength", &Clip::filterAmt, 0, 1, 1);
        head("Adjust");
        prop("Brightness", &Clip::bright, -1, 1, 0, 100, "");
        prop("Contrast", &Clip::contrast, -1, 1, 0, 100, "");
        prop("Saturation", &Clip::sat, -1, 1, 0, 100, "");
        prop("Warmth", &Clip::temp, -1, 1, 0, 100, "");
        prop("Vignette", &Clip::vignette, 0, 1, 0, 100, "");
        head("Green screen");
        flag("Remove a colour", &Clip::chroma);
        if (c->chroma) { colour("Key colour", &Clip::chromaColor); prop("Amount", &Clip::chromaTol, 0.02f, 1, 0.35f); prop("Softness", &Clip::chromaSoft, 0, 1, 0.12f); }
        iy += S(6);
        if (u.button("resetcol", {ix, iy, iw, S(28)}, "Reset colour")) { a.beginEdit(); eachSel([](Clip &x) { x.filter = x.chroma = 0; x.bright = x.contrast = x.sat = x.temp = x.vignette = 0; }); a.changed(); }
        iy += S(34);
    } else if (page == 3) {
        prop("Volume", &Clip::volume, 0, 2, 1);
        prop("Fade in", &Clip::fadeIn, 0, 10, 0, 1, " s", 1);
        prop("Fade out", &Clip::fadeOut, 0, 10, 0, 1, " s", 1);
    } else {
        choice("Entrance", &Clip::animIn, {kAnimNames, kAnimNames + (text ? AN_COUNT : AN_TYPE)});
        if (c->animIn) prop("Length in", &Clip::animInDur, 0.1f, 5, 0.5f, 1, " s", 1);
        choice("Exit", &Clip::animOut, {kAnimNames, kAnimNames + (text ? AN_COUNT : AN_TYPE)});
        if (c->animOut) prop("Length out", &Clip::animOutDur, 0.1f, 5, 0.5f, 1, " s", 1);
    }
    if ((page == 3 || page == 1) && (video || audio)) {
        head("Speed");
        // Logarithmic slider: 1x sits in the middle.
        float v; int ev;
        Rc at{ix + iw - S(56), iy + S(3), S(56), S(22)};
        float lg = log2f(c->speed);
        bool typed = sliderRow("Speed", lg, v, -3, 3, 0, 1, "", 1, ev);
        Rc num{ix + iw - S(52), iy - S(29), S(52), S(28)};
        char b[16]; snprintf(b, sizeof b, "%.2fx", powf(2, (ev & 6) ? v : lg));
        u.fill(num, u.over(num) ? col::hover : col::panel);
        u.text({num.x, num.y, num.w - S(3), num.h}, b, col::text, DT_R);
        auto put = [](double n) { std::vector<int> ids = a.sel; for (int i : ids) if (Clip *q = a.p.find(i)) if (q->kind == CK_VIDEO || q->kind == CK_AUDIO) a.p.setSpeed(i, (float)n); };
        if (ev & 5) a.beginEdit();
        if (ev & 6) { put(powf(2, v)); a.changed(); }
        if (typed) { snprintf(b, sizeof b, "%.2f", c->speed); askNumber(at, b, [=](double n) { a.beginEdit(); put(n); a.changed(); }); }
        flag("Play backwards", &Clip::reverse);
    }
    int over = std::max(0, iy - y0 + S(16) - r.h);
    if (a.inspScroll > over || a.inspScroll < 0) { a.inspScroll = std::min(std::max(a.inspScroll, 0), over); a.dirty |= P_INSP; }

    u.setClip(top);
    u.fill(top, col::panel);
    for (size_t i = 0; i < tabs.size(); i++) {
        Rc b{top.x + top.w * (int)i / (int)tabs.size(), top.y, top.w / (int)tabs.size(), top.h};
        bool on = tabs[i].second == page;
        u.text(b, tabs[i].first, on ? col::accent : u.over(b) ? col::text : col::dim, DT_C, on ? u.bold : u.font);
        if (on) u.fill({b.x + b.w / 4, b.b() - S(3), b.w / 2, S(2)}, col::accent);
        if (u.click(Ui::id("itab", (int)i), b)) { a.inspTab = tabs[i].second; a.inspScroll = 0; a.dirty |= P_INSP; }
    }
    u.fill({top.x, top.b() - 1, top.w, 1}, col::line);
}

// ---- export dialog ----
void paneModal() {
    if (a.ex.stage >= MD_CAPTIONS) { modalExtra(); return; }
    Ui &u = a.ui;
    ExportState &x = a.ex;
    int w = S(420), h = S(x.stage == 1 ? 372 : 210);
    Rc r{(u.W - w) / 2, std::max(0, (u.H - h) / 2), w, h};
    u.setClip(r);
    u.fill(r, col::panel);
    u.frame(r, col::hover, 1);
    Rc q = r.in(S(20));
    if (x.stage == 1) {
        u.text(q.top(S(30)), "Export", col::text, DT_L, u.big);
        q.top(S(8));
        static const struct { const char *n; int v; } rs[] = {{"480p", 480}, {"720p", 720}, {"1080p", 1080}, {"1440p", 1440}};
        auto row = [&](const char *label, int n, std::function<const char *(int)> name, std::function<bool(int)> on, std::function<void(int)> set) {
            Rc l = q.top(S(30));
            q.top(S(8));
            u.text(l.left(S(84)), label, col::dim);
            int g = S(6), cw = (l.w - g * (n - 1)) / n;
            for (int i = 0; i < n; i++) if (u.chip(Ui::id(label, i), {l.x + i * (cw + g), l.y, cw, l.h}, name(i), on(i))) { set(i); a.dirty |= P_MODAL; }
        };
        static const int fr[] = {24, 30, 60};
        static const char *frn[] = {"24", "30", "60"}, *qn[] = {"Small file", "Good", "Best"}, *sn[] = {"Fastest", "Balanced", "Smallest"};
        row("Type", 2, [](int i) { return i ? "Sound only (M4A)" : "Video (MP4)"; }, [&](int i) { return x.audioOnly == (i == 1); }, [&](int i) { x.audioOnly = i; });
        if (!x.audioOnly) {
            row("Resolution", 4, [](int i) { return rs[i].n; }, [&](int i) { return x.res == rs[i].v; }, [&](int i) { x.res = rs[i].v; });
            row("Frame rate", 3, [](int i) { return frn[i]; }, [&](int i) { return x.fps == fr[i]; }, [&](int i) { x.fps = fr[i]; });
            row("Quality", 3, [](int i) { return qn[i]; }, [&](int i) { return x.quality == i; }, [&](int i) { x.quality = i; });
            row("Encoding", 3, [](int i) { return sn[i]; }, [&](int i) { return x.speed == i; }, [&](int i) { x.speed = i; });
            double k = (double)x.res / std::min(a.p.w, a.p.h);
            u.text(q.top(S(24)), std::to_string((int)lround(a.p.w * k / 2) * 2) + " x " + std::to_string((int)lround(a.p.h * k / 2) * 2) + ",  " + fmtTime(a.p.duration(), false) + " long.  720p is the quickest choice on a slow computer.", col::dim, DT_L, u.small);
        }
        Rc b = q.bottom(S(32));
        if (u.button("exgo", b.right(S(130)), "Choose file...", true)) u.later.push_back([] { a.startExport(); a.dirty |= P_ALL | P_MODAL; });
        b.right(S(8));
        if (u.button("exno", b.right(S(90)), "Cancel")) { x.stage = 0; a.dirty |= P_ALL; }
    } else if (x.stage == 2) {
        double f = x.progress, el = nowSec() - x.began;
        u.text(q.top(S(30)), "Exporting  " + std::to_string((int)(f * 100)) + "%", col::text, DT_L, u.big);
        q.top(S(14));
        Rc b = q.top(S(8));
        u.round(b, col::raised, 4);
        u.round({b.x, b.y, std::max(S(8), (int)(b.w * f)), b.h}, col::accent, 4);
        q.top(S(10));
        std::string eta = f > 0.02 && el > 2 ? "About " + fmtTime(el / f * (1 - f), false) + " left" : "Working out the time left...";
        u.text(q.top(S(24)), x.cancel ? "Stopping..." : eta, col::dim);
        Rc c = q.bottom(S(32));
        if (u.button("exstop", c.right(S(100)), "Stop", false, !x.cancel)) { x.cancel = true; a.dirty |= P_MODAL; }
    } else {
        bool ok = x.result.empty();
        u.text(q.top(S(30)), ok ? "Your file is ready" : "The export did not finish", ok ? col::good : RGB(240, 120, 110), DT_L, u.big);
        q.top(S(10));
        u.text(q.top(S(56)), ok ? x.path : x.result, col::dim, DT_WORDBREAK | DT_NOPREFIX);
        Rc c = q.bottom(S(32));
        if (u.button("exclose", c.right(S(100)), "Close", !ok)) { x.stage = 0; a.dirty |= P_ALL; }
        c.right(S(8));
        if (ok && u.button("exdir", c.right(S(120)), "Open folder", true)) ShellExecuteW(nullptr, L"open", L"explorer.exe", wide("/select,\"" + x.path + "\"").c_str(), nullptr, SW_SHOW);
        c.right(S(8));
        if (ok && u.button("explay", c.right(S(80)), "Play")) ShellExecuteW(a.hwnd, L"open", wide(x.path).c_str(), nullptr, nullptr, SW_SHOW);
    }
}
