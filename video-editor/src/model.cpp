#include "model.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

const char *const kTransitionNames[TR_COUNT] = {"None", "Dissolve", "Fade black", "Fade white", "Slide left", "Slide right", "Slide up", "Wipe", "Circle", "Zoom"};
const char *const kAnimNames[AN_COUNT] = {"None", "Fade", "Zoom", "Slide left", "Slide right", "Slide up", "Slide down", "Pop", "Spin", "Typewriter"};
const char *const kEffectNames[FX_COUNT] = {"None", "Blur", "Pixelate", "RGB split", "Shake", "Film grain", "VHS", "Mirror", "Zoom pulse", "Invert"};
static const double EPS = 1e-6;

void Image::create(int W, int H) {
    alpha = false;
    if (W == w && H == h && px) return;
    w = W; h = H; stride = (W * 4 + 63) & ~63;
    size_t need = (size_t)stride * H + 128;
    if (buf.size() < need) buf.resize(need);
    px = (uint8_t *)(((uintptr_t)buf.data() + 63) & ~(uintptr_t)63);
}
Image &Image::operator=(const Image &o) {
    if (this == &o) return *this;
    if (!o.px) { w = h = stride = 0; px = nullptr; buf.clear(); return *this; }
    create(o.w, o.h);
    alpha = o.alpha;
    memcpy(px, o.px, (size_t)stride * h);
    return *this;
}
void Image::swap(Image &o) noexcept {
    std::swap(w, o.w); std::swap(h, o.h); std::swap(stride, o.stride);
    std::swap(alpha, o.alpha); buf.swap(o.buf); std::swap(px, o.px);
}

Key Clip::at(double t) const {
    double r = t - start;
    if (keys.empty()) return {r, x, y, scale, rot, opacity};
    if (r <= keys.front().t) return keys.front();
    if (r >= keys.back().t) return keys.back();
    size_t i = 1;
    while (keys[i].t < r) i++;
    const Key &a = keys[i - 1], &b = keys[i];
    float f = (float)((r - a.t) / std::max(b.t - a.t, EPS));
    f = f * f * (3 - 2 * f);
    auto m = [&](float p, float q) { return p + (q - p) * f; };
    return {r, m(a.x, b.x), m(a.y, b.y), m(a.scale, b.scale), m(a.rot, b.rot), m(a.opacity, b.opacity)};
}
void Clip::setKey(double t, const Key &k0) {
    Key k = k0;
    k.t = std::min(std::max(t - start, 0.0), dur);
    for (auto &e : keys) if (fabs(e.t - k.t) < 0.02) { k.t = e.t; e = k; return; }
    keys.push_back(k);
    std::sort(keys.begin(), keys.end(), [](const Key &a, const Key &b) { return a.t < b.t; });
}

MediaP Project::findMedia(int id) const {
    for (auto &m : media) if (m->id == id) return m;
    return nullptr;
}
Clip *Project::find(int id, int *track, int *idx) {
    for (size_t t = 0; t < tracks.size(); t++)
        for (size_t i = 0; i < tracks[t].clips.size(); i++)
            if (tracks[t].clips[i].id == id) {
                if (track) *track = (int)t;
                if (idx) *idx = (int)i;
                return &tracks[t].clips[i];
            }
    return nullptr;
}
double Project::duration() const {
    double d = 0;
    for (auto &t : tracks) for (auto &c : t.clips) d = std::max(d, c.end());
    return d;
}
double Project::snapFrame(double t) const { return std::max(0.0, std::floor(t * fps + 0.5) / fps); }
int Project::visualTracks() const {
    int n = 0;
    for (auto &t : tracks) n += !t.audio;
    return n;
}
int Project::addTrack(bool audio) {
    int at = audio ? (int)tracks.size() : visualTracks();
    Track t;
    t.audio = audio;
    tracks.insert(tracks.begin() + at, t);
    return at;
}
bool Project::isFree(int track, double s, double e, int ignoreId) const {
    for (auto &c : tracks[track].clips)
        if (c.id != ignoreId && c.start < e - EPS && c.end() > s + EPS) return false;
    return true;
}
int Project::place(Clip c, int track) {
    bool audio = c.kind == CK_AUDIO;
    int n = (int)tracks.size();
    // Text never goes on the main track; audio and visual tracks don't mix.
    auto ok = [&](int t) { return t >= 0 && t < n && tracks[t].audio == audio && !(t == 0 && c.kind == CK_TEXT); };
    if (ok(track) && track == 0 && magnet) { insertMain(c, c.start); return 0; }
    int dst = -1;
    if (ok(track) && isFree(track, c.start, c.end(), c.id)) dst = track;
    // Look upwards first so the clip stays visible, then downwards.
    for (int t = std::max(track + 1, 1); dst < 0 && t < n; t++) if (ok(t) && isFree(t, c.start, c.end(), c.id)) dst = t;
    for (int t = std::min(track, n) - 1; dst < 0 && t > 0; t--) if (ok(t) && isFree(t, c.start, c.end(), c.id)) dst = t;
    if (dst < 0) dst = addTrack(audio);
    auto &v = tracks[dst].clips;
    v.insert(std::upper_bound(v.begin(), v.end(), c, [](const Clip &a, const Clip &b) { return a.start < b.start; }), c);
    return dst;
}
void Project::insertMain(Clip c, double at) {
    auto &v = tracks[0].clips;
    size_t i = 0;
    while (i < v.size() && v[i].start + v[i].dur / 2 <= at) i++;
    c.start = i < v.size() ? v[i].start : (v.empty() ? 0 : v.back().end());
    for (size_t j = i; j < v.size(); j++) v[j].start += c.dur;
    v.insert(v.begin() + i, c);
}
bool Project::split(int id, double t) {
    int ti, i;
    Clip *c = find(id, &ti, &i);
    if (!c) return false;
    t = snapFrame(t);
    if (t < c->start + 0.5 / fps || t > c->end() - 0.5 / fps) return false;
    Clip b = *c;
    double cut = t - c->start;
    if (!c->keys.empty()) {
        Key k = c->at(t);
        c->setKey(t, k);
        b.setKey(t, k);
        c->keys.erase(std::remove_if(c->keys.begin(), c->keys.end(), [&](const Key &q) { return q.t > cut + 0.02; }), c->keys.end());
        b.keys.erase(std::remove_if(b.keys.begin(), b.keys.end(), [&](const Key &q) { return q.t < cut - 0.02; }), b.keys.end());
        for (auto &q : b.keys) q.t = std::max(0.0, q.t - cut);
    }
    b.id = nextId++;
    if (c->reverse) c->in = c->srcTime(t); else b.in = c->srcTime(t);   // reversed: the first half plays the later source
    b.start = t;
    b.dur = c->end() - t;
    b.trans = 0; b.fadeIn = 0; b.animIn = 0;
    c->dur = cut;
    c->fadeOut = 0; c->animOut = 0;
    tracks[ti].clips.insert(tracks[ti].clips.begin() + i + 1, b);
    return true;
}
void Project::remove(int id) {
    int t, i;
    if (find(id, &t, &i)) tracks[t].clips.erase(tracks[t].clips.begin() + i);
}
void Project::tidy(bool keepEmpty) {
    for (size_t t = tracks.size(); t-- > 1 && !keepEmpty;) if (tracks[t].clips.empty()) tracks.erase(tracks.begin() + t);
    for (auto &t : tracks) std::stable_sort(t.clips.begin(), t.clips.end(), [](const Clip &a, const Clip &b) { return a.start < b.start; });
    if (magnet) {
        double p = 0;
        for (auto &c : tracks[0].clips) { c.start = p; p += c.dur; }
    }
}
void Project::trimLeft(int id, double s) {
    int t, i;
    Clip *c = find(id, &t, &i);
    if (!c) return;
    double lo = 0;
    bool pack = t == 0 && magnet;
    if (i > 0 && !pack) lo = tracks[t].clips[i - 1].end();
    if (pack) lo = -1e9;
    bool timed = c->kind == CK_VIDEO || c->kind == CK_AUDIO;
    MediaP m = timed ? findMedia(c->media) : nullptr;
    // Unused source on this side. A reversed clip starts with the end of its range.
    double spare = !c->reverse ? c->in : m && m->dur > 0 ? std::max(0.0, m->dur - c->in - c->dur * c->speed) : 0;
    if (timed) lo = std::max(lo, c->start - spare / c->speed);
    s = std::floor(s * fps + 0.5) / fps;
    s = std::min(std::max(s, lo), c->end() - 1.0 / fps);
    double d = s - c->start;
    if (timed && !c->reverse) c->in = std::max(0.0, c->in + d * c->speed);
    for (auto &k : c->keys) k.t = std::max(0.0, k.t - d);
    if (!pack) c->start = s;    // tidy() closes the gap; keeping start keeps the clip order
    c->dur -= d;
}
void Project::trimRight(int id, double e) {
    int t, i;
    Clip *c = find(id, &t, &i);
    if (!c) return;
    double hi = 1e9;
    if (i + 1 < (int)tracks[t].clips.size() && !(t == 0 && magnet)) hi = tracks[t].clips[i + 1].start;
    if (c->kind == CK_VIDEO || c->kind == CK_AUDIO) {
        MediaP m = findMedia(c->media);
        if (c->reverse) hi = std::min(hi, c->end() + c->in / c->speed);
        else if (m && m->dur > 0) hi = std::min(hi, c->start + (m->dur - c->in) / c->speed);
    }
    e = std::max(std::min(snapFrame(e), hi), c->start + 1.0 / fps);
    double d = e - c->start;
    if (c->reverse) c->in = std::max(0.0, c->in - (d - c->dur) * c->speed);
    c->dur = d;
}
void Project::setSpeed(int id, float sp) {
    int t, i;
    Clip *c = find(id, &t, &i);
    if (!c) return;
    sp = std::min(std::max(sp, 0.1f), 10.0f);
    double k = c->speed / sp, d = std::max(c->dur * k, 1.0 / fps);
    if (i + 1 < (int)tracks[t].clips.size() && !(t == 0 && magnet)) d = std::min(d, tracks[t].clips[i + 1].start - c->start);
    for (auto &q : c->keys) q.t = std::min(q.t * k, d);
    if (c->reverse) c->in = std::max(0.0, c->in + c->dur * c->speed - d * sp);     // keep the first frame when shortened
    c->speed = sp;
    c->dur = d;
}
const Clip *Project::transitionFrom(int i) const {
    auto &v = tracks[0].clips;
    if (i < 1 || i >= (int)v.size()) return nullptr;
    return fabs(v[i - 1].end() - v[i].start) < 1e-3 ? &v[i - 1] : nullptr;
}

// ---- file format: one "name=value" per line ----
template <class C, class F> static void fields(C &c, F &&f) {
    f("id", c.id); f("kind", c.kind); f("media", c.media); f("start", c.start); f("dur", c.dur); f("in", c.in);
    f("speed", c.speed); f("reverse", c.reverse); f("volume", c.volume); f("fadeIn", c.fadeIn); f("fadeOut", c.fadeOut);
    f("x", c.x); f("y", c.y); f("scale", c.scale); f("rot", c.rot); f("opacity", c.opacity);
    f("flipH", c.flipH); f("flipV", c.flipV); f("fit", c.fit); f("blurBg", c.blurBg);
    f("cropL", c.cropL); f("cropT", c.cropT); f("cropR", c.cropR); f("cropB", c.cropB);
    f("bright", c.bright); f("contrast", c.contrast); f("sat", c.sat); f("temp", c.temp); f("vignette", c.vignette);
    f("filter", c.filter); f("filterAmt", c.filterAmt); f("effect", c.effect); f("effectAmt", c.effectAmt);
    f("chroma", c.chroma); f("chromaColor", c.chromaColor); f("chromaTol", c.chromaTol); f("chromaSoft", c.chromaSoft);
    f("animIn", c.animIn); f("animOut", c.animOut); f("animInDur", c.animInDur); f("animOutDur", c.animOutDur);
    f("trans", c.trans); f("transDur", c.transDur);
    f("text", c.text); f("font", c.font); f("fontSize", c.fontSize); f("color", c.color); f("bold", c.bold);
    f("italic", c.italic); f("align", c.align); f("outlineColor", c.outlineColor); f("outline", c.outline);
    f("shadow", c.shadow); f("boxColor", c.boxColor); f("boxAlpha", c.boxAlpha);
}
static std::string str(int v) { return std::to_string(v); }
static std::string str(double v) { char b[40]; snprintf(b, sizeof b, "%.12g", v); return b; }
static std::string str(float v) { char b[40]; snprintf(b, sizeof b, "%.7g", v); return b; }
static std::string str(const std::string &s) {
    std::string o;
    for (char c : s) { if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c != '\r') o += c; }
    return o;
}
static void parse(const std::string &s, int &v) { v = atoi(s.c_str()); }
static void parse(const std::string &s, double &v) { double d = atof(s.c_str()); v = std::isfinite(d) ? d : 0; }
static void parse(const std::string &s, float &v) { double d; parse(s, d); v = (float)d; }
static void parse(const std::string &s, std::string &v) {
    v.clear();
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) { i++; v += s[i] == 'n' ? '\n' : s[i]; } else v += s[i];
    }
}
std::string Project::save() const {
    std::string o = "FEATHERCUT 1\n";
    auto kv = [&](const char *k, const std::string &v) { o += k; o += '='; o += v; o += '\n'; };
    kv("w", str(w)); kv("h", str(h)); kv("fps", str(fps)); kv("nextId", str(nextId)); kv("magnet", str((int)magnet));
    for (auto &m : media) { o += "[media]\n"; kv("id", str(m->id)); kv("path", str(m->path)); }
    const Clip def;
    for (auto &t : tracks) {
        o += "[track]\n";
        kv("audio", str((int)t.audio)); kv("muted", str((int)t.muted)); kv("hidden", str((int)t.hidden));
        for (auto &c : t.clips) {
            o += "[clip]\n";
            std::vector<std::string> d;
            fields(def, [&](const char *, auto &v) { d.push_back(str(v)); });
            size_t i = 0;
            fields(c, [&](const char *k, auto &v) { std::string s = str(v); if (s != d[i++]) kv(k, s); });
            for (auto &k : c.keys)
                kv("key", str(k.t) + "," + str(k.x) + "," + str(k.y) + "," + str(k.scale) + "," + str(k.rot) + "," + str(k.opacity));
        }
    }
    return o;
}
bool Project::load(const std::string &s) {
    std::istringstream in(s);
    std::string line;
    if (!std::getline(in, line) || line.compare(0, 10, "FEATHERCUT")) return false;
    Project p;
    p.tracks.clear();
    int sect = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "[media]") { p.media.push_back(std::make_shared<Media>()); sect = 1; continue; }
        if (line == "[track]") { p.tracks.emplace_back(); sect = 2; continue; }
        if (line == "[clip]") { if (p.tracks.empty()) return false; p.tracks.back().clips.emplace_back(); sect = 3; continue; }
        size_t q = line.find('=');
        if (q == std::string::npos) continue;
        std::string k = line.substr(0, q), v = line.substr(q + 1);
        int n = atoi(v.c_str());
        if (sect == 0) {
            if (k == "w") p.w = n; else if (k == "h") p.h = n; else if (k == "fps") p.fps = n;
            else if (k == "nextId") p.nextId = n; else if (k == "magnet") p.magnet = n;
        } else if (sect == 1) {
            if (k == "id") p.media.back()->id = n; else if (k == "path") parse(v, p.media.back()->path);
        } else if (sect == 2) {
            auto &t = p.tracks.back();
            if (k == "audio") t.audio = n; else if (k == "muted") t.muted = n; else if (k == "hidden") t.hidden = n;
        } else {
            Clip &c = p.tracks.back().clips.back();
            if (k == "key") {
                Key e{};
                if (sscanf(v.c_str(), "%lf,%f,%f,%f,%f,%f", &e.t, &e.x, &e.y, &e.scale, &e.rot, &e.opacity) == 6) c.keys.push_back(e);
            } else fields(c, [&](const char *name, auto &f) { if (k == name) parse(v, f); });
        }
    }
    auto lim = [](int v, int a, int b) { return std::min(std::max(v, a), b); };
    p.w = lim(p.w, 16, 4096) & ~1; p.h = lim(p.h, 16, 4096) & ~1; p.fps = lim(p.fps, 1, 120);
    // The file may be damaged or hand-edited: repair anything later code relies on.
    std::stable_partition(p.tracks.begin(), p.tracks.end(), [](const Track &t) { return !t.audio; });
    if (p.tracks.empty() || p.tracks[0].audio) p.tracks.insert(p.tracks.begin(), Track());
    for (auto &m : p.media) p.nextId = std::max(p.nextId, m->id + 1);
    for (auto &t : p.tracks) for (auto &c : t.clips) {
        p.nextId = std::max(p.nextId, c.id + 1);
        c.kind = lim(c.kind, 0, CK_TEXT);
        if (!(c.speed >= 0.1f && c.speed <= 10)) c.speed = 1;
        c.start = std::max(c.start, 0.0); c.in = std::max(c.in, 0.0); c.dur = std::max(c.dur, 1.0 / p.fps);
        c.trans = lim(c.trans, 0, TR_COUNT - 1); c.effect = lim(c.effect, 0, FX_COUNT - 1);
        c.animIn = lim(c.animIn, 0, AN_COUNT - 1); c.animOut = lim(c.animOut, 0, AN_COUNT - 1);
        c.fit = lim(c.fit, 0, 2); c.align = lim(c.align, 0, 2);
    }
    *this = std::move(p);
    tidy();
    return true;
}

std::vector<Clip> parseSrt(const std::string &s) {
    std::vector<Clip> out;
    std::istringstream in(s);
    std::string line;
    Clip c;
    bool open = false;
    auto flush = [&] {
        while (!c.text.empty() && c.text.back() == '\n') c.text.pop_back();
        if (open && !c.text.empty() && c.dur > 0) out.push_back(c);
        open = false; c = Clip();
    };
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        int h1, m1, s1, f1, h2, m2, s2, f2;
        if (sscanf(line.c_str(), "%d:%d:%d%*[,.]%d --> %d:%d:%d%*[,.]%d", &h1, &m1, &s1, &f1, &h2, &m2, &s2, &f2) == 8) {
            flush();
            open = true;
            c.kind = CK_TEXT;
            c.start = h1 * 3600 + m1 * 60 + s1 + f1 / 1000.0;
            c.dur = h2 * 3600 + m2 * 60 + s2 + f2 / 1000.0 - c.start;
            c.fontSize = 0.055f; c.y = 0.38f;
        } else if (line.empty()) flush();
        else if (open) {
            std::string t;            // strip <i>, <b>, <font ...>
            bool tag = false;
            for (char ch : line) { if (ch == '<') tag = true; else if (ch == '>' && tag) tag = false; else if (!tag) t += ch; }
            c.text += t + "\n";
        }
    }
    flush();
    return out;
}
