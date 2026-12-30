// Timeline rules.  g++ -std=c++17 -fsanitize=address,undefined tests/model_test.cpp src/model.cpp && ./a.out
#include "../src/model.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static bool eq(double a, double b) { return fabs(a - b) < 1e-6; }
static MediaP media(Project &p, double dur, int kind = CK_VIDEO) { auto m = std::make_shared<Media>(); m->id = p.nextId++; m->dur = dur; m->kind = kind; m->hasV = kind != CK_AUDIO; m->hasA = true; m->path = "C:\\a\\\xD8\xA7 b.mp4"; p.media.push_back(m); return m; }
static Clip clip(Project &p, int m, double s, double d, int kind = CK_VIDEO) { Clip c; c.id = p.nextId++; c.media = m; c.start = s; c.dur = d; c.kind = kind; return c; }
static void sane(const Project &p) {
    CHECK(!p.tracks.empty() && !p.tracks[0].audio);
    bool au = false;
    for (size_t t = 0; t < p.tracks.size(); t++) {
        if (au) CHECK(p.tracks[t].audio);
        au = p.tracks[t].audio;
        double e = 0;
        for (auto &c : p.tracks[t].clips) {
            CHECK(c.start >= e - 1e-5); CHECK(c.dur > 0); CHECK(c.in >= -1e-9);
            CHECK((c.kind == CK_AUDIO) == p.tracks[t].audio); CHECK(!(t == 0 && c.kind == CK_TEXT));
            if (t == 0 && p.magnet) CHECK(fabs(c.start - e) < 1e-5);
            if (c.kind == CK_VIDEO || c.kind == CK_AUDIO) { auto m = p.findMedia(c.media); CHECK(m && c.in + c.dur * c.speed <= m->dur + c.speed / p.fps + 1e-3); }   // one frame is the minimum length
            for (auto &k : c.keys) CHECK(k.t >= 0);
            e = c.end();
        }
    }
}
int main() {
    {   // split keeps the source continuous, also with speed
        Project p; auto m = media(p, 100);
        Clip c = clip(p, m->id, 0, 10); c.speed = 2; c.in = 5; c.fadeIn = 1; c.fadeOut = 1; c.trans = 1;
        p.place(c, 0);
        CHECK(p.split(c.id, 4)); CHECK(p.tracks[0].clips.size() == 2);
        auto &a = p.tracks[0].clips[0], &b = p.tracks[0].clips[1];
        CHECK(eq(a.dur, 4) && eq(b.start, 4) && eq(b.in, 13) && eq(b.dur, 6)); CHECK(a.fadeOut == 0 && b.fadeIn == 0 && b.fadeOut == 1 && b.trans == 0);
        CHECK(!p.split(a.id, 0) && !p.split(a.id, 4) && !p.split(999, 1));
        p.remove(a.id); p.tidy(); CHECK(eq(p.tracks[0].clips[0].start, 0));    // gap closes
    }
    {   // split with keyframes keeps the motion
        Project p; auto m = media(p, 100);
        Clip c = clip(p, m->id, 0, 10); c.keys = {{0, 0, 0, 1, 0, 1}, {10, 1, 0, 2, 0, 1}}; p.place(c, 0);
        float x = c.at(5).x; p.split(c.id, 5);
        CHECK(fabsf(p.tracks[0].clips[1].at(5).x - x) < 1e-4f && fabsf(p.tracks[0].clips[0].at(5).x - x) < 1e-4f && fabsf(p.tracks[0].clips[1].at(10).x - 1) < 1e-4f);
    }
    {   // reversed: every edit keeps the same source moment at the same place
        Project p; auto m = media(p, 20);
        Clip c = clip(p, m->id, 0, 6); c.in = 4; c.speed = 2; c.reverse = 1; p.place(c, 0); p.magnet = false;
        auto src = [&](double t) { for (auto &q : p.tracks[0].clips) if (t >= q.start - 1e-9 && t < q.end() - 1e-9) return q.srcTime(t); return -1.0; };
        CHECK(eq(src(0), 16) && eq(src(5), 6));
        p.split(c.id, 2); CHECK(eq(src(0), 16) && eq(src(1), 14) && eq(src(2), 12) && eq(src(5), 6));
        int a = p.tracks[0].clips[0].id, b = p.tracks[0].clips[1].id;
        p.trimLeft(a, 1); CHECK(eq(src(1), 14)); p.trimLeft(a, -9); CHECK(eq(p.find(a)->start, 0) && eq(src(1), 14));
        p.trimRight(b, 5); CHECK(eq(src(4), 8)); p.trimRight(b, 99); CHECK(eq(p.find(b)->end(), 8) && eq(src(4), 8) && eq(p.find(b)->in, 0));
        p.setSpeed(b, 1); CHECK(eq(src(2), 12));
    }
    {   // trims
        Project p; auto m = media(p, 10);
        Clip a = clip(p, m->id, 0, 4), b = clip(p, m->id, 4, 4); a.in = 2; p.tracks[0].clips = {a, b};
        p.trimLeft(b.id, -5); p.tidy(); CHECK(p.tracks[0].clips[1].id == b.id && eq(p.tracks[0].clips[1].dur, 4));   // no more source on the left
        p.trimLeft(a.id, 1); p.tidy(); CHECK(eq(p.tracks[0].clips[0].in, 3) && eq(p.tracks[0].clips[0].dur, 3) && eq(p.tracks[0].clips[1].start, 3));
        p.trimRight(a.id, 100); p.tidy(); CHECK(eq(p.tracks[0].clips[0].dur, 7));
        p.setSpeed(a.id, 2); p.tidy(); CHECK(eq(p.tracks[0].clips[0].dur, 3.5) && eq(p.tracks[0].clips[1].start, 3.5));
    }
    {   // save and load round trip, including awkward text
        Project p; auto m = media(p, 10); p.place(clip(p, m->id, 0, 3), 0);
        Clip t = clip(p, 0, 1, 2, CK_TEXT); t.text = "a=b\\n\n[clip]\n\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 \\"; t.keys = {{0.5, .1f, .2f, 1, 30, .5f}}; p.place(t, 1);
        std::string s = p.save(); Project q; CHECK(q.load(s)); CHECK(q.save() == s); CHECK(q.tracks[1].clips[0].text == t.text && q.media[0]->path == m->path);
        CHECK(!q.load("junk")); CHECK(!q.load("")); CHECK(q.load("FEATHERCUT 1\n[track]\n[clip]\nid=3\nspeed=0\ndur=-4\nkind=99\nstart=nan\n"));
        std::mt19937 r(5);
        for (int i = 0; i < 3000; i++) { std::string z = s; for (int k = 0; k < 4; k++) z[11 + r() % (z.size() - 11)] = (char)(r() % 256); Project w; w.load(z); }
    }
    {
        auto v = parseSrt("1\r\n00:00:01,500 --> 00:00:03,000\r\n<i>Hello</i>\r\nthere\r\n\r\n2\n00:01:00.000 --> 00:01:02.000\nBye");
        CHECK(v.size() == 2 && v[0].text == "Hello\nthere" && eq(v[0].start, 1.5) && eq(v[0].dur, 1.5) && eq(v[1].start, 60));
    }
    std::mt19937 r(1);      // random editing never breaks the rules
    for (int run = 0; run < 300; run++) {
        Project p; p.magnet = run % 2; auto v = media(p, 20), au = media(p, 30, CK_AUDIO);
        for (int i = 0; i < 80; i++) {
            std::vector<int> ids; for (auto &t : p.tracks) for (auto &c : t.clips) ids.push_back(c.id);
            int id = ids.empty() ? 0 : ids[r() % ids.size()]; double t = (r() % 4000) / 100.0;
            switch (r() % 8) {
            case 0: p.place(clip(p, v->id, p.snapFrame(t), 5), r() % 4); break;
            case 1: p.place(clip(p, au->id, p.snapFrame(t), 7, CK_AUDIO), r() % 5); break;
            case 2: p.place(clip(p, 0, p.snapFrame(t), 3, CK_TEXT), r() % 4); break;
            case 3: if (id) p.split(id, t); break;
            case 4: if (id) p.trimLeft(id, t); break;
            case 5: if (id) p.trimRight(id, t); break;
            case 6: if (id && r() % 4 == 0) p.find(id)->reverse ^= p.find(id)->kind != CK_TEXT;
                    if (id && r() % 2) p.setSpeed(id, 0.25f + (r() % 300) / 100.f); break;
            case 7: if (id) { Clip c = *p.find(id); p.remove(id); p.tidy(true); c.start = p.snapFrame(t); p.place(c, r() % (p.tracks.size() + 1)); } break;
            }
            p.tidy(); sane(p);
        }
    }
    puts("model tests passed");
}
