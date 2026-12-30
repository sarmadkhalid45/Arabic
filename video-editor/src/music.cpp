#include "music.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

const StockItem kStock[] = {
    {"Sunny Day", "Happy, bright", true}, {"Night Drive", "Synthwave", true}, {"Calm Morning", "Soft, peaceful", true}, {"Study Room", "Lo-fi beat", true},
    {"Big Moment", "Cinematic", true}, {"Bright Ideas", "Business, tech", true}, {"Street Beat", "Trap", true}, {"Club Lights", "House, dance", true},
    {"Desert Road", "Oriental", true}, {"Sad Story", "Slow, emotional", true}, {"Pixel Quest", "Retro game", true}, {"Chase", "Action, tense", true},
    {"Whoosh", "", false}, {"Swipe", "", false}, {"Pop", "", false}, {"Click", "", false}, {"Ding", "", false}, {"Notification", "", false}, {"Boom", "", false},
    {"Riser", "", false}, {"Camera", "", false}, {"Typing", "", false}, {"Wrong", "", false}, {"Success", "", false}, {"Heartbeat", "", false}, {"Laser", "", false}, {"Coin", "", false}, {"Drum roll", "", false},
};
const int kStockCount = sizeof kStock / sizeof *kStock;
int stockIndex(const std::string &f) { for (int i = 0; i < kStockCount; i++) if (f == std::string(kStock[i].name) + ".wav") return i; return -1; }

namespace {
const float SR = 48000, TAU = 6.2831853f;
struct Rng { uint32_t s; explicit Rng(uint32_t x) : s(x * 2654435761u | 1) {} uint32_t u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } float f() { return (u() >> 8) / 16777216.f; } float n() { return f() * 2 - 1; } int i(int k) { return (int)(u() % (unsigned)k); } };
float hz(float note) { return 440 * powf(2, (note - 69) / 12); }
struct Lp { float a = 0, b = 0; float go(float x, float cut, float res = 0.2f) { float f = std::min(0.9f, 2 * sinf(3.14159f * std::min(cut, 11000.f) / SR)); b += f * a; float h = x - b - (1.6f - res * 1.4f) * a; a += f * h; return b; } };
struct Mix {
    std::vector<float> d, r;                    // dry, reverb send
    explicit Mix(double sec) : d((size_t)(sec * SR) * 2, 0.f), r(d.size(), 0.f) {}
    size_t n() const { return d.size() / 2; }
    void add(size_t i, float x, float pan, float send) {
        if (i >= n()) return;
        float l = x * (1 - std::max(pan, 0.f)), q = x * (1 + std::min(pan, 0.f));
        d[i * 2] += l; d[i * 2 + 1] += q; r[i * 2] += l * send; r[i * 2 + 1] += q * send;
    }
};
enum { PLUCK, EPIANO, BELL, PAD, SAWLEAD, SQUARE, BASS, SUB, OUD, STRINGS };
void note(Mix &m, int ins, double t, float len, float pitch, float vel, float pan, float send) {
    if (t < 0) return;
    size_t at = (size_t)(t * SR);
    float f = hz(pitch);
    float tail = ins == PAD || ins == STRINGS ? 1.2f : ins == BELL ? 1.8f : ins == EPIANO ? 0.9f : ins == PLUCK || ins == OUD ? 1.0f : 0.12f;
    size_t N = (size_t)((len + tail) * SR);
    if (ins == PLUCK || ins == OUD) {           // Karplus-Strong string
        size_t P = std::max<size_t>(2, (size_t)(SR / f));
        float frac = SR / f - P;
        std::vector<float> s(P + 1);
        Rng r((uint32_t)(at + pitch * 977));
        float y = 0;
        for (auto &x : s) { y += (r.n() - y) * (ins == OUD ? 0.75f : 0.45f); x = y; }
        float prev = 0, damp = ins == OUD ? 0.992f : 0.9965f;
        size_t k = 0;
        for (size_t i = 0; i < N; i++) {
            float a = s[k], b = s[(k + 1) % P], v = a + (b - a) * frac * 0.5f;
            s[k] = (v * 0.5f + prev * 0.5f) * damp; prev = v; k = (k + 1) % P;
            float e = i / SR < len ? 1 : std::max(0.f, 1 - (i / SR - len) / tail);
            m.add(at + i, v * vel * e * 1.1f, pan, send);
        }
        return;
    }
    float p1 = 0, p2 = 0.3f, p3 = 0.6f, d1 = f / SR;
    Lp lp;
    for (size_t i = 0; i < N; i++) {
        float x = 0, s = i / SR, rel = s < len ? 1 : std::max(0.f, 1 - (s - len) / tail);
        auto saw = [](float p) { return 2 * p - 1; };
        auto blep = [&](float p, float d) { return p < d ? (p / d * 2 - p / d * p / d - 1) : p > 1 - d ? ((p - 1) / d * ((p - 1) / d) + 2 * (p - 1) / d + 1) : 0.f; };
        float vib = 1 + 0.003f * sinf(TAU * 5 * s) * std::min(1.f, s * 2);
        switch (ins) {
        case EPIANO: x = sinf(TAU * p1 + 1.6f * expf(-s * 5) * sinf(TAU * p1 * 1)) * expf(-s * 1.6f) + 0.12f * sinf(TAU * p1 * 14) * expf(-s * 22); break;
        case BELL: x = sinf(TAU * p1 + 2.2f * expf(-s * 2.5f) * sinf(TAU * p1 * 3.51f)) * expf(-s * 2.2f) * 0.7f; break;
        case PAD: case STRINGS: {
            float at_ = ins == PAD ? 0.5f : 0.16f;
            x = (saw(p1) - blep(p1, d1) + saw(p2) - blep(p2, d1) + saw(p3) - blep(p3, d1)) * 0.3f;
            x = lp.go(x, (ins == PAD ? 900 : 2600) + 500 * sinf(s * 0.9f)) * std::min(1.f, s / at_);
            break;
        }
        case SAWLEAD: x = lp.go((saw(p1) - blep(p1, d1) + saw(p2) - blep(p2, d1)) * 0.5f, 1200 + 3500 * expf(-s * 4), 0.5f) * std::min(1.f, s * 200); break;
        case SQUARE: x = (p1 < 0.25f ? 0.5f : -0.5f) * expf(-s * 1.5f); break;
        case BASS: x = lp.go(saw(p1) - blep(p1, d1) + 0.5f * sinf(TAU * p1), 250 + 1400 * expf(-s * 9), 0.45f) * std::min(1.f, s * 300); break;
        case SUB: x = tanhf(1.6f * sinf(TAU * p1)) * std::min(1.f, s * 200) * expf(-s * 0.9f); break;
        }
        m.add(at + i, x * vel * rel, pan, send);
        p1 += d1 * (ins == SAWLEAD ? vib : 1); p2 += d1 * 1.006f; p3 += d1 * 0.9945f;
        p1 -= floorf(p1); p2 -= floorf(p2); p3 -= floorf(p3);
    }
}
enum { KICK, SNARE, CLAP, HAT, OPENHAT, TOM, DUM, TEK, BIGDRUM };
void drum(Mix &m, int k, double t, float vel, float pan = 0, float send = 0.05f) {
    if (t < 0) return;
    size_t at = (size_t)(t * SR);
    Rng r((uint32_t)at + k * 7919);
    float len = k == HAT ? 0.06f : k == OPENHAT ? 0.28f : k == BIGDRUM ? 1.4f : k == KICK ? 0.35f : k == TEK ? 0.09f : 0.3f, ph = 0, hp = 0, last = 0;
    Lp lp;
    for (size_t i = 0; i < (size_t)(len * SR); i++) {
        float s = i / SR, x = 0, n = r.n(), end = std::min(1.f, (len - s) * 60);
        auto tone = [&](float f0, float f1, float drop) { ph += (f1 + (f0 - f1) * expf(-s * drop)) / SR; return sinf(TAU * ph); };
        hp = 0.86f * (hp + n - last); last = n;
        switch (k) {
        case KICK: x = tone(170, 46, 34) * expf(-s * 9) * 1.1f + hp * expf(-s * 400) * 0.3f; break;
        case BIGDRUM: x = tone(110, 42, 14) * expf(-s * 3.2f) * 1.2f + lp.go(n, 500) * expf(-s * 9) * 0.6f; break;
        case SNARE: x = tone(230, 170, 30) * expf(-s * 20) * 0.5f + hp * expf(-s * 17) * 0.55f; break;
        case CLAP: { float e = s < 0.03f ? fabsf(sinf(TAU * s * 50)) : expf(-(s - 0.03f) * 20); x = (lp.go(n, 3200, 0.7f) - lp.a * 0.1f) * e * 0.8f; break; }
        case HAT: x = hp * expf(-s * 70) * 0.35f; break;
        case OPENHAT: x = hp * expf(-s * 13) * 0.3f; break;
        case TOM: case DUM: x = tone(k == DUM ? 120 : 190, k == DUM ? 82 : 110, 22) * expf(-s * 11); break;
        case TEK: x = (hp * 0.4f + tone(620, 480, 30) * 0.5f) * expf(-s * 48); break;
        }
        m.add(at + i, x * vel * end, pan, send);
    }
}
void reverb(Mix &m, float size, float amount) {
    static const int cl[] = {1557, 1617, 1491, 1422, 1277, 1356}, al[] = {556, 441, 341};
    for (int ch = 0; ch < 2; ch++) {
        std::vector<std::vector<float>> c, a;
        for (int l : cl) c.emplace_back(l + ch * 23, 0.f);
        for (int l : al) a.emplace_back(l + ch * 23, 0.f);
        size_t ci[6] = {}, ai[3] = {};
        float st[6] = {};
        for (size_t i = 0; i < m.n(); i++) {
            float in = m.r[i * 2 + ch] * 0.18f + 1e-18f, o = 0;
            for (int k = 0; k < 6; k++) { float y = c[k][ci[k]]; st[k] = y * 0.75f + st[k] * 0.25f; c[k][ci[k]] = in + st[k] * size; if (++ci[k] >= c[k].size()) ci[k] = 0; o += y; }
            for (int k = 0; k < 3; k++) { float y = a[k][ai[k]]; a[k][ai[k]] = o + y * 0.5f; o = y - o * 0.5f; if (++ai[k] >= a[k].size()) ai[k] = 0; }
            m.d[i * 2 + ch] += o * amount;
        }
    }
}
void finish(Mix &m, float peakTo, float fadeOut) {
    float dc[2] = {}, pk = 0;
    double e = 0;
    for (size_t i = 0; i < m.n(); i++) for (int c = 0; c < 2; c++) { float &x = m.d[i * 2 + c]; dc[c] += (x - dc[c]) * 0.0008f; x -= dc[c]; e += x * x; }
    float g = 0.2f / std::max(1e-5f, (float)sqrt(e / std::max<size_t>(1, m.d.size())));    // same loudness for every track
    for (auto &x : m.d) { x = tanhf(x * g); pk = std::max(pk, fabsf(x)); }
    size_t f = (size_t)(fadeOut * SR);
    for (size_t i = 0; i < m.n(); i++) { size_t left = m.n() - 1 - i; float k = peakTo / std::max(pk, 1e-5f) * (left < f ? left / (float)f : 1); m.d[i * 2] *= k; m.d[i * 2 + 1] *= k; }
}

struct Song { float bpm; int root; const int *scale; int chords[4], chordsB[4]; int lead, comp, bass, beat; float swing, verb; int arp; };
const int MAJ[] = {0, 2, 4, 5, 7, 9, 11}, MINR[] = {0, 2, 3, 5, 7, 8, 10}, HIJ[] = {0, 1, 4, 5, 7, 8, 10};
enum { B_NONE, B_POP, B_SYNTH, B_LOFI, B_EPIC, B_TRAP, B_HOUSE, B_DESERT, B_CHIP, B_ACTION, B_SOFT };
const Song kSongs[] = {     // chords are scale degrees
    {116, 60, MAJ, {0, 4, 5, 3}, {3, 4, 0, 5}, PLUCK, PLUCK, BASS, B_POP, 0, 0.7f, 1},
    {100, 57, MINR, {0, 5, 2, 6}, {3, 5, 6, 0}, SAWLEAD, PAD, BASS, B_SYNTH, 0, 0.8f, 2},
    {72, 60, MAJ, {0, 3, 5, 4}, {5, 3, 0, 4}, EPIANO, PAD, SUB, B_NONE, 0, 1.1f, 1},
    {80, 58, MAJ, {1, 4, 0, 5}, {3, 2, 1, 4}, BELL, EPIANO, SUB, B_LOFI, 0.16f, 0.7f, 0},
    {84, 50, MINR, {0, 5, 2, 6}, {5, 6, 0, 0}, STRINGS, STRINGS, BASS, B_EPIC, 0, 1.2f, 2},
    {118, 62, MAJ, {0, 5, 3, 4}, {5, 3, 0, 4}, BELL, PLUCK, BASS, B_SOFT, 0, 0.7f, 1},
    {140, 53, MINR, {0, 0, 5, 6}, {0, 3, 5, 4}, BELL, PAD, SUB, B_TRAP, 0, 0.7f, 0},
    {124, 57, MINR, {0, 5, 3, 6}, {5, 6, 0, 2}, SAWLEAD, EPIANO, BASS, B_HOUSE, 0, 0.6f, 2},
    {96, 62, HIJ, {0, 1, 0, 6}, {3, 1, 0, 0}, OUD, PAD, SUB, B_DESERT, 0, 0.9f, 0},
    {66, 57, MINR, {0, 5, 3, 4}, {5, 2, 3, 4}, EPIANO, STRINGS, SUB, B_NONE, 0, 1.2f, 1},
    {132, 60, MAJ, {0, 4, 5, 3}, {5, 3, 4, 4}, SQUARE, SQUARE, BASS, B_CHIP, 0, 0.15f, 2},
    {136, 52, MINR, {0, 0, 5, 6}, {3, 3, 4, 4}, STRINGS, SAWLEAD, BASS, B_ACTION, 0, 0.8f, 2},
};

std::vector<float> song(int idx) {
    const Song &s = kSongs[idx];
    double beat = 60.0 / s.bpm, bar = beat * 4;
    int bars = std::max(16, (int)lround(60 / bar / 8) * 8);     // about a minute, in whole phrases
    Mix m(bars * bar + 2.5);
    Rng r(idx * 101 + 7);
    auto deg = [&](int d) { int o = d >= 0 ? d / 7 : -((6 - d) / 7); return (float)(s.root + o * 12 + s.scale[d - o * 7]); };
    // Two 2-bar melodic ideas in eighth notes; -99 = rest. Strong beats land on chord tones.
    int motif[2][16];
    for (auto &q : motif) { int d = 2 * r.i(3); for (int i = 0; i < 16; i++) { bool strong = i % 4 == 0; if (!strong && r.f() < 0.42f) { q[i] = -99; continue; } if (strong) d = 2 * r.i(4); else d += r.i(3) - 1; d = std::max(-2, std::min(8, d)); q[i] = d; } q[15] = -99; }
    auto time = [&](int b, double st) { double e = st * 0.25; if (s.swing > 0 && (int)st % 2) e += s.swing * 0.25; return b * bar + e * beat; };    // st = sixteenth
    for (int b = 0; b < bars; b++) {
        int part = b * 8 / bars;                // eight sections: intro, A, A, B, break, A, B, outro
        bool B = part == 3 || part == 6, full = part >= 1 && part != 4 && part != 7, drums = part >= 1 && part != 4 && part != 7, melody = part >= 1 && part != 7;
        int ch = (B ? s.chordsB : s.chords)[b % 4];
        // chords
        int tri[] = {0, 2, 4, 6};
        int voices = s.beat == B_LOFI ? 4 : 3;
        for (int v = 0; v < voices; v++) {
            float p = deg(ch + tri[v]);
            while (p > s.root + 14) p -= 12;
            float pan = (v - 1) * 0.35f;
            if (s.comp == PAD || s.comp == STRINGS) note(m, s.comp, b * bar, (float)bar * 0.96f, p, 0.17f, pan, 0.7f);
            else if (s.beat == B_LOFI) { note(m, s.comp, time(b, 0) + v * 0.012, (float)beat * 1.6f, p, 0.17f, pan, 0.4f); note(m, s.comp, time(b, 10) + v * 0.012, (float)beat, p, 0.13f, pan, 0.4f); }
            else if (s.beat == B_HOUSE) for (int st : {2, 6, 10, 14}) note(m, s.comp, time(b, st), (float)beat * 0.3f, p, 0.16f, pan, 0.4f);
            else if (s.beat == B_CHIP) for (int st = 0; st < 16; st++) { if (st % 3 == v) note(m, s.comp, time(b, st), (float)beat * 0.2f, p, 0.09f, pan, 0.1f); }
            else if (s.beat == B_ACTION) for (int st = 0; st < 16; st += 2) note(m, s.comp, time(b, st), (float)beat * 0.2f, p, st % 6 == 0 ? 0.13f : 0.07f, pan, 0.2f);
            else for (int st : {0, 3, 6, 10, 12}) note(m, s.comp, time(b, st), (float)beat * 0.6f, p, 0.15f + (st == 0) * 0.05f, pan, 0.35f);
        }
        if (s.arp && part != 0) for (int st = 0; st < 16; st += s.arp == 1 ? 2 : 1) {
            static const int pat[] = {0, 2, 4, 7, 4, 2, 7, 4};
            note(m, s.arp == 1 ? (s.lead == EPIANO ? EPIANO : BELL) : PLUCK, time(b, st), (float)beat * 0.4f, deg(ch + pat[(st / (s.arp == 1 ? 2 : 1)) % 8]) + (s.root < 56 ? 12 : 0), full ? 0.075f : 0.095f, (st % 4 < 2 ? -0.5f : 0.5f), 0.6f);
        }
        // bass
        if (part) {
            float p = deg(ch) - 24;
            while (p < 28) p += 12;
            if (s.beat == B_SYNTH || s.beat == B_ACTION || s.beat == B_CHIP) for (int st = 0; st < 16; st += 2) note(m, s.bass, time(b, st), (float)beat * 0.38f, p + (st % 4 == 2 && s.beat != B_ACTION ? 12 : 0), 0.3f, 0, 0.02f);
            else if (s.beat == B_HOUSE) for (int st : {2, 6, 10, 13, 14}) note(m, s.bass, time(b, st), (float)beat * 0.35f, p, 0.34f, 0, 0.02f);
            else if (s.beat == B_POP || s.beat == B_SOFT) for (int st : {0, 6, 8, 14}) note(m, s.bass, time(b, st), (float)beat * 0.8f, p, 0.3f, 0, 0.02f);
            else if (s.beat == B_TRAP) for (int st : {0, 7, 10}) note(m, s.bass, time(b, st), (float)beat * 1.2f, p, 0.42f, 0, 0);
            else { note(m, s.bass, time(b, 0), (float)beat * 1.9f, p, 0.32f, 0, 0.02f); note(m, s.bass, time(b, 8), (float)beat * 1.8f, p, 0.26f, 0, 0.02f); }
        }
        // melody
        if (melody) for (int i = 0; i < 8; i++) {
            const int *q = motif[B] + (b % 2) * 8;
            if (q[i] == -99 || (b % 8 == 7 && i > 3)) continue;
            int len = 1;
            while (i + len < 8 && q[i + len] == -99) len++;
            bool strong = i % 4 == 0;
            float p = deg(strong ? ch + q[i] : ch + q[i]) + (s.root < 56 ? 12 : 0) + (s.lead == BELL || s.lead == SQUARE ? 12 : 0);
            while (p > 88) p -= 12;
            note(m, s.lead, time(b, i * 2), (float)(beat * 0.5 * len * 0.92), p, (strong ? 0.24f : 0.19f) * (part == 4 ? 0.8f : 1), 0.1f, 0.6f);
            if (s.lead == OUD && len > 1) note(m, OUD, time(b, i * 2 + 1), (float)beat * 0.2f, p, 0.12f, 0.1f, 0.6f);    // oud players double long notes
        }
        // drums
        if (!drums) { if (s.beat == B_EPIC && b % 2 == 0) drum(m, BIGDRUM, time(b, 0), 0.5f, 0, 0.6f); continue; }
        auto hits = [&](int k, std::initializer_list<int> st, float v, float pan = 0, float send = 0.06f) { for (int q : st) drum(m, k, time(b, q), v * (0.9f + 0.1f * r.f()), pan, send); };
        bool fill = b % 8 == 7;
        switch (s.beat) {
        case B_POP: hits(KICK, {0, 8, 10}, 0.6f); hits(CLAP, {4, 12}, 0.4f, 0, 0.3f); for (int q = 0; q < 16; q += 2) hits(HAT, {q}, q % 4 ? 0.5f : 0.35f, 0.3f); break;
        case B_SOFT: hits(KICK, {0, 8}, 0.5f); hits(CLAP, {4, 12}, 0.28f, 0, 0.3f); for (int q = 2; q < 16; q += 4) hits(HAT, {q}, 0.4f, 0.3f); break;
        case B_SYNTH: hits(KICK, {0, 4, 8, 12}, 0.6f); hits(SNARE, {4, 12}, 0.5f, 0, 0.5f); for (int q = 0; q < 16; q += 2) hits(HAT, {q}, 0.35f, 0.3f); break;
        case B_LOFI: hits(KICK, {0, 7, 10}, 0.55f); hits(SNARE, {4, 12}, 0.36f, 0, 0.2f); for (int q = 0; q < 16; q += 2) hits(HAT, {q}, 0.3f, 0.3f); break;
        case B_EPIC: hits(BIGDRUM, {0, 6, 8}, 0.55f, 0, 0.6f); hits(TOM, {10, 12, 13, 14}, 0.4f, -0.3f, 0.5f); break;
        case B_TRAP: hits(KICK, {0, 7, 10}, 0.65f); hits(CLAP, {8}, 0.5f, 0, 0.3f); for (int q = 0; q < 16; q++) if (q % 2 == 0 || b % 4 == 3) hits(HAT, {q}, 0.42f, 0.25f); break;
        case B_HOUSE: hits(KICK, {0, 4, 8, 12}, 0.7f); hits(CLAP, {4, 12}, 0.38f, 0, 0.3f); hits(OPENHAT, {2, 6, 10, 14}, 0.5f, 0.2f); break;
        case B_DESERT: hits(DUM, {0, 6, 8}, 0.7f, -0.1f, 0.2f); hits(TEK, {2, 4, 10, 12, 14}, 0.42f, 0.25f, 0.25f); if (b % 2) hits(TEK, {13, 15}, 0.25f, 0.35f, 0.25f); break;
        case B_CHIP: hits(KICK, {0, 8}, 0.5f); hits(SNARE, {4, 12}, 0.32f); for (int q = 0; q < 16; q += 2) hits(HAT, {q}, 0.3f); break;
        case B_ACTION: hits(KICK, {0, 3, 8, 11}, 0.6f); hits(SNARE, {4, 12}, 0.45f, 0, 0.3f); hits(BIGDRUM, {0}, 0.5f, 0, 0.5f); for (int q = 0; q < 16; q++) hits(HAT, {q}, q % 4 ? 0.2f : 0.4f, 0.3f); break;
        }
        if (fill && s.beat != B_NONE && s.beat != B_LOFI && s.beat != B_DESERT) for (int q = 12; q < 16; q++) drum(m, TOM, time(b, q), 0.35f + (q - 12) * 0.06f, 0.5f - (q - 12) * 0.3f, 0.3f);
    }
    note(m, s.lead == SAWLEAD || s.lead == STRINGS ? PAD : s.lead, bars * bar, 1.5f, deg(0), 0.2f, 0, 0.8f);     // closing note
    reverb(m, 0.84f, s.verb);
    finish(m, 0.8f, 1.2f);
    return m.d;
}

std::vector<float> effect(const std::string &n) {
    Rng r(99);
    auto noiseSweep = [&](double len, float f0, float fPeak, float f1, float peakAt, float res) {
        Mix m(len);
        Lp a, b;
        for (size_t i = 0; i < m.n(); i++) {
            float p = i / (float)m.n(), k = p < peakAt ? p / peakAt : 1 - (p - peakAt) / (1 - peakAt), f = p < peakAt ? f0 * powf(fPeak / f0, k) : f1 * powf(fPeak / f1, k);
            m.add(i, a.go(r.n(), f, res) * k * k, (p - 0.5f) * 1.2f, 0.2f);
            (void)b;
        }
        return m;
    };
    auto tone = [&](Mix &m, double at, double len, float f0, float f1, float decay, float v, int shape = 0) {
        float ph = 0;
        for (size_t i = 0; i < (size_t)(len * SR); i++) {
            float s = i / SR, q = s / (float)len;
            ph += f0 * powf(f1 / f0, q) / SR;
            float x = shape == 0 ? sinf(TAU * ph) : shape == 1 ? (fmodf(ph, 1) < 0.5f ? 0.6f : -0.6f) : 2 * fmodf(ph, 1) - 1;
            m.add((size_t)(at * SR) + i, x * v * expf(-s * decay) * std::min(1.f, std::min(s * 800, ((float)len - s) * 200)), 0, 0.3f);
        }
    };
    if (n == "Whoosh") { Mix m = noiseSweep(1.0, 200, 3200, 300, 0.55f, 0.6f); reverb(m, 0.7f, 0.5f); finish(m, 0.85f, 0.05f); return m.d; }
    if (n == "Swipe") { Mix m = noiseSweep(0.32, 900, 6500, 2500, 0.45f, 0.5f); finish(m, 0.7f, 0.03f); return m.d; }
    if (n == "Riser") {
        Mix m(4.0);
        Lp a, b;
        float ph = 0;
        for (size_t i = 0; i < m.n(); i++) { float p = i / (float)m.n(); ph += 110 * powf(2, p * 3) / SR; float x = a.go(r.n(), 300 * powf(24, p), 0.6f) * 0.7f + b.go(2 * fmodf(ph, 1) - 1, 400 + 5000 * p) * 0.4f; m.add(i, x * p * p * (0.75f + 0.25f * sinf(TAU * p * p * 40)), 0, 0.4f); }
        reverb(m, 0.8f, 0.6f); finish(m, 0.85f, 0.02f); return m.d;
    }
    Mix m(n == "Boom" ? 3 : n == "Drum roll" ? 3.4 : n == "Typing" ? 2.2 : n == "Heartbeat" ? 2.4 : n == "Success" || n == "Ding" ? 1.8 : n == "Notification" || n == "Wrong" ? 0.9 : n == "Coin" || n == "Laser" ? 0.6 : n == "Camera" ? 0.45 : 0.2);
    if (n == "Pop") tone(m, 0, 0.09, 320, 1150, 22, 0.9f);
    else if (n == "Click") { tone(m, 0, 0.02, 2600, 1500, 160, 0.8f); for (int i = 0; i < 300; i++) m.add(i, r.n() * expf(-i / 60.f) * 0.5f, 0, 0); }
    else if (n == "Ding") note(m, BELL, 0, 0.6f, 88, 0.8f, 0, 0.5f);
    else if (n == "Notification") { note(m, BELL, 0, 0.1f, 81, 0.6f, 0, 0.3f); note(m, BELL, 0.13, 0.2f, 86, 0.7f, 0, 0.3f); }
    else if (n == "Boom") { drum(m, BIGDRUM, 0, 1.2f, 0, 0.8f); tone(m, 0, 2.2, 75, 28, 1.6f, 0.9f); }
    else if (n == "Camera") for (double at : {0.0, 0.13}) { Lp l; for (int i = 0; i < 3600; i++) m.add((size_t)(at * SR) + i, (r.n() - l.go(r.n(), 900)) * expf(-i / (at ? 700.f : 420.f)) * 0.6f, 0, 0.1f); tone(m, at, 0.03, 1800, 700, 90, 0.4f); }
    else if (n == "Typing") for (double at = 0.02; at < 2.0; at += 0.09 + r.f() * 0.11) { float v = 0.5f + r.f() * 0.4f, c = 2600 + r.f() * 1800; Lp l; for (int i = 0; i < 1500; i++) m.add((size_t)(at * SR) + i, l.go(r.n(), c, 0.7f) * expf(-i / 170.f) * v, (r.f() - 0.5f) * 0.05f, 0.05f); tone(m, at, 0.03, 420, 260, 110, v * 0.5f); }
    else if (n == "Wrong") { tone(m, 0, 0.22, 196, 190, 1, 0.6f, 1); tone(m, 0.26, 0.45, 147, 139, 1.5f, 0.6f, 1); }
    else if (n == "Success") { int k = 0; for (float p : {72.f, 76.f, 79.f, 84.f}) note(m, BELL, 0.09 * k++, 0.4f, p, 0.5f, 0, 0.4f); }
    else if (n == "Heartbeat") for (double at : {0.0, 1.0}) { tone(m, at, 0.16, 72, 45, 14, 1); tone(m, at + 0.27, 0.16, 62, 40, 16, 0.75f); }
    else if (n == "Laser") tone(m, 0, 0.35, 2400, 160, 6, 0.7f, 2);
    else if (n == "Coin") { tone(m, 0, 0.08, 988, 988, 1, 0.6f, 1); tone(m, 0.08, 0.45, 1319, 1319, 7, 0.6f, 1); }
    else if (n == "Drum roll") { double at = 0; int k = 0; while (at < 2.3) { drum(m, SNARE, at, 0.2f + 0.35f * (float)(at / 2.3), k++ % 2 ? 0.15f : -0.15f, 0.2f); at += 0.045; } drum(m, BIGDRUM, 2.4, 0.9f, 0, 0.5f); drum(m, OPENHAT, 2.4, 1.4f, 0, 0.5f); }
    reverb(m, 0.75f, 0.35f);
    finish(m, 0.85f, 0.02f);
    return m.d;
}
}
std::vector<float> makeStock(int i) {
    if (i < 0 || i >= kStockCount) return {};
    return kStock[i].music ? song(i) : effect(kStock[i].name);
}
std::string wavBytes(const std::vector<float> &s) {
    std::string o(44 + s.size() * 2, 0);
    auto p32 = [&](size_t at, uint32_t v) { memcpy(&o[at], &v, 4); };
    auto p16 = [&](size_t at, uint16_t v) { memcpy(&o[at], &v, 2); };
    memcpy(&o[0], "RIFF", 4); p32(4, (uint32_t)o.size() - 8); memcpy(&o[8], "WAVEfmt ", 8); p32(16, 16); p16(20, 1); p16(22, 2); p32(24, 48000); p32(28, 192000); p16(32, 4); p16(34, 16);
    memcpy(&o[36], "data", 4); p32(40, (uint32_t)s.size() * 2);
    for (size_t i = 0; i < s.size(); i++) p16(44 + i * 2, (uint16_t)(int16_t)lroundf(std::max(-1.f, std::min(1.f, s[i])) * 32767));
    return o;
}
