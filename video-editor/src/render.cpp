#include "render.h"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <emmintrin.h>
#include <thread>

bool (*g_renderText)(const Clip &, float, float, float, Image &) = nullptr;

const FilterDef kFilters[] = {
    //  name        bright contrast sat   temp   tint   lift  vignette
    {"None",         0,     0,      0,    0,     0,     0,    0},
    {"Vivid",        0.04f, 0.15f,  0.40f,0,     0,     0,    0},
    {"Warm",         0.03f, 0.05f,  0.10f,0.45f, 0,     0.02f,0},
    {"Cool",         0,     0.08f,  0,   -0.45f, 0,     0,    0},
    {"Cinema",      -0.03f, 0.22f, -0.12f,-0.18f,0.10f, 0.03f,0.35f},
    {"Fade",         0.03f,-0.18f, -0.22f,0.08f, 0,     0.12f,0},
    {"Retro",        0.02f,-0.05f, -0.25f,0.50f, 0.06f, 0.10f,0.40f},
    {"Noir",         0,     0.35f, -1,    0,     0,     0,    0.45f},
    {"Mono",         0.02f, 0.05f, -1,    0,     0,     0.02f,0},
    {"Sepia",        0.02f, 0.02f, -1,    0.75f, 0.02f, 0.05f,0.25f},
    {"Dream",        0.10f,-0.12f,  0.15f,0.12f,-0.18f, 0.06f,0},
    {"Forest",      -0.02f, 0.10f,  0.12f,-0.08f,0.35f, 0.02f,0.15f},
    {"Night",       -0.14f, 0.15f, -0.20f,-0.60f,0,     0.02f,0.45f},
    {"Food",         0.06f, 0.10f,  0.35f,0.20f, 0,     0,    0},
};
const int kFilterCount = sizeof kFilters / sizeof *kFilters;

template <class T> static T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }

// ---- a small thread pool: runs fn(y0, y1) over bands of rows ----
namespace {
struct Pool {
    std::vector<std::thread> th;
    std::mutex m, use;
    std::condition_variable go, done;
    const std::function<void(int, int)> *fn = nullptr;
    int rows = 0, bands = 0, nextBand = 0, left = 0;
    Pool() {
        int n = (int)clampv(std::thread::hardware_concurrency(), 1u, 4u) - 1;
        for (int i = 0; i < n; i++) th.emplace_back([this] { loop(); });
        for (auto &t : th) t.detach();
    }
    bool step(std::unique_lock<std::mutex> &l) {
        if (nextBand >= bands) return false;
        int b = nextBand++, y0 = (int)((int64_t)rows * b / bands), y1 = (int)((int64_t)rows * (b + 1) / bands);
        auto *f = fn;
        l.unlock();
        (*f)(y0, y1);
        l.lock();
        if (--left == 0) done.notify_all();
        return true;
    }
    void loop() {
        std::unique_lock<std::mutex> l(m);
        for (;;) { go.wait(l, [this] { return nextBand < bands; }); while (step(l)) {} }
    }
    void run(int n, const std::function<void(int, int)> &f) {
        if (th.empty() || n < 48) { f(0, n); return; }
        std::lock_guard<std::mutex> u(use);
        std::unique_lock<std::mutex> l(m);
        fn = &f; rows = n; nextBand = 0; bands = left = ((int)th.size() + 1) * 2;
        go.notify_all();
        while (step(l)) {}
        done.wait(l, [this] { return left == 0; });
        bands = 0;
    }
};
}
static void rowsParallel(int n, const std::function<void(int, int)> &f) {
    static Pool *p = new Pool;      // never destroyed: its threads live until the process exits
    p->run(n, f);
}

static void clearBlack(Image &im) {
    uint32_t *p = (uint32_t *)im.px;
    std::fill(p, p + (size_t)im.stride / 4 * im.h, 0xFF000000u);
}

// Draws the source rectangle (sx,sy,sw,sh) of a premultiplied image centred at cx,cy.
static void blend(Image &dst, const Image &src, float sx, float sy, float sw, float sh, const Box &b, float op, bool fh, bool fv) {
    if (op <= 0.002f || b.w < 0.5f || b.h < 0.5f || sw < 0.5f || sh < 0.5f) return;
    int iop = (int)lroundf(clampv(op, 0.f, 1.f) * 256);
    bool turned = fabsf(remainderf(b.rot, 360.f)) > 0.01f;
    float left = b.cx - b.w / 2, top = b.cy - b.h / 2;
    if (!turned && !fh && !fv && fabsf(b.w - sw) < 0.51f && fabsf(b.h - sh) < 0.51f) {     // 1:1 copy
        int ox = (int)lroundf(left), oy = (int)lroundf(top), ix = (int)lroundf(sx), iy = (int)lroundf(sy);
        int w = std::min((int)lroundf(sw), src.w - ix), h = std::min((int)lroundf(sh), src.h - iy);
        int x0 = std::max(0, -ox), x1 = std::min(w, dst.w - ox);
        if (x1 <= x0) return;
        rowsParallel(h, [&](int a, int e) {
            for (int y = a; y < e; y++) {
                int Y = y + oy;
                if (Y < 0 || Y >= dst.h) continue;
                const uint32_t *s = (const uint32_t *)src.row(y + iy) + ix;
                uint32_t *d = (uint32_t *)dst.row(Y) + ox;
                if (!src.alpha && iop >= 256) { memcpy(d + x0, s + x0, (size_t)(x1 - x0) * 4); continue; }
                const __m128i z = _mm_setzero_si128(), o = _mm_set1_epi16((short)iop), k = _mm_set1_epi16(256), full = _mm_set1_epi32((int)0xFF000000);
                for (int x = x0; x < x1; x++) {
                    __m128i p = _mm_cvtsi32_si128((int)s[x]);
                    if (!src.alpha) p = _mm_or_si128(p, full);
                    p = _mm_srli_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(p, z), o), 8);
                    __m128i al = _mm_shufflelo_epi16(p, 0xFF);
                    al = _mm_sub_epi16(k, _mm_add_epi16(al, _mm_srli_epi16(al, 7)));
                    __m128i q = _mm_srli_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)d[x]), z), al), 8);
                    d[x] = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(_mm_add_epi16(p, q), z)) | 0xFF000000u;
                }
            }
        });
        return;
    }
    float r = b.rot * 3.14159265f / 180, cs = cosf(r), sn = sinf(r);
    float ex = (fabsf(b.w * cs) + fabsf(b.h * sn)) / 2 + 1, ey = (fabsf(b.w * sn) + fabsf(b.h * cs)) / 2 + 1;
    int X0 = (int)clampv(floorf(b.cx - ex), 0.f, (float)dst.w), X1 = (int)clampv(ceilf(b.cx + ex), 0.f, (float)dst.w);
    int Y0 = (int)clampv(floorf(b.cy - ey), 0.f, (float)dst.h), Y1 = (int)clampv(ceilf(b.cy + ey), 0.f, (float)dst.h);
    if (X1 <= X0 || Y1 <= Y0) return;
    int cx0 = clampv((int)floorf(sx + 0.01f), 0, src.w - 1), cx1 = clampv((int)ceilf(sx + sw - 0.01f) - 1, cx0, src.w - 1);
    int cy0 = clampv((int)floorf(sy + 0.01f), 0, src.h - 1), cy1 = clampv((int)ceilf(sy + sh - 0.01f) - 1, cy0, src.h - 1);
    float du = cs / b.w, dv = -sn / b.h;        // change of u,v per destination pixel
    float pad = 0.5f;                           // half a pixel for soft edges
    float pu = pad / b.w, pv = pad / b.h;
    int fxs = (int)lroundf(du * sw * (fh ? -1 : 1) * 65536), fys = (int)lroundf(dv * sh * (fv ? -1 : 1) * 65536);
    rowsParallel(Y1 - Y0, [&](int a, int e) {
        const __m128i z = _mm_setzero_si128(), k = _mm_set1_epi16(256), full = _mm_set1_epi32((int)0xFF000000);
        for (int y = Y0 + a; y < Y0 + e; y++) {
            float ry = y + 0.5f - b.cy, rx = X0 + 0.5f - b.cx;
            float u = (rx * cs + ry * sn) / b.w + 0.5f, v = (-rx * sn + ry * cs) / b.h + 0.5f;
            float lo = 0, hi = (float)(X1 - X0);
            auto cut = [&](float p, float d, float m) {     // keep -m <= p + d*x <= 1+m
                if (fabsf(d) < 1e-9f) { if (p < -m || p > 1 + m) hi = -1; return; }
                float q0 = (-m - p) / d, q1 = (1 + m - p) / d;
                if (q0 > q1) std::swap(q0, q1);
                lo = std::max(lo, q0); hi = std::min(hi, q1);
            };
            cut(u, du, pu); cut(v, dv, pv);
            if (hi < lo) continue;
            int i0 = (int)ceilf(lo), i1 = std::min((int)floorf(hi) + 1, X1 - X0);
            u += du * i0; v += dv * i0;
            float su = sx + (fh ? 1 - u : u) * sw - 0.5f, sv = sy + (fv ? 1 - v : v) * sh - 0.5f;
            int fx = (int)(clampv(su, -16000.f, 16000.f) * 65536), fy = (int)(clampv(sv, -16000.f, 16000.f) * 65536);
            uint32_t *d = (uint32_t *)dst.row(y) + X0;
            for (int i = i0; i < i1; i++, fx += fxs, fy += fys, u += du, v += dv) {
                int px = fx >> 16, py = fy >> 16, wx = (fx >> 8) & 255, wy = (fy >> 8) & 255;
                int xa = clampv(px, cx0, cx1), xb = clampv(px + 1, cx0, cx1);
                const uint32_t *r0 = (const uint32_t *)src.row(clampv(py, cy0, cy1)), *r1 = (const uint32_t *)src.row(clampv(py + 1, cy0, cy1));
                __m128i A = _mm_unpacklo_epi8(_mm_unpacklo_epi32(_mm_cvtsi32_si128((int)r0[xa]), _mm_cvtsi32_si128((int)r0[xb])), z);
                __m128i B = _mm_unpacklo_epi8(_mm_unpacklo_epi32(_mm_cvtsi32_si128((int)r1[xa]), _mm_cvtsi32_si128((int)r1[xb])), z);
                __m128i c = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(A, _mm_set1_epi16((short)(256 - wy))), _mm_mullo_epi16(B, _mm_set1_epi16((short)wy))), 8);
                __m128i W = _mm_unpacklo_epi64(_mm_set1_epi16((short)(256 - wx)), _mm_set1_epi16((short)wx));
                c = _mm_mullo_epi16(c, W);
                c = _mm_srli_epi16(_mm_add_epi16(c, _mm_srli_si128(c, 8)), 8);
                if (!src.alpha) c = _mm_unpacklo_epi8(_mm_or_si128(_mm_packus_epi16(c, z), full), z);
                int o = iop;
                if (turned) {
                    float cov = std::min(std::min(u, 1 - u) * b.w, std::min(v, 1 - v) * b.h) + 0.5f;
                    o = (int)(o * clampv(cov, 0.f, 1.f));
                }
                if (o < 256) c = _mm_srli_epi16(_mm_mullo_epi16(c, _mm_set1_epi16((short)o)), 8);
                __m128i al = _mm_shufflelo_epi16(c, 0xFF);
                al = _mm_sub_epi16(k, _mm_add_epi16(al, _mm_srli_epi16(al, 7)));
                __m128i q = _mm_srli_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)d[i]), z), al), 8);
                d[i] = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(_mm_add_epi16(c, q), z)) | 0xFF000000u;
            }
        }
    });
}

static void premultiply(Image &im) {
    if (!im.alpha) return;
    rowsParallel(im.h, [&](int a, int e) {
        for (int y = a; y < e; y++) {
            uint8_t *p = im.row(y);
            for (int x = 0; x < im.w; x++, p += 4) {
                int k = p[3] + (p[3] >> 7);
                p[0] = (uint8_t)(p[0] * k >> 8); p[1] = (uint8_t)(p[1] * k >> 8); p[2] = (uint8_t)(p[2] * k >> 8);
            }
        }
    });
}

FilterDef gradeOf(const Clip &c) {
    const FilterDef &f = kFilters[c.filter > 0 && c.filter < kFilterCount ? c.filter : 0];
    float a = c.filterAmt;
    return {"", c.bright + f.bright * a, c.contrast + f.contrast * a, std::max(-1.f, c.sat + f.sat * a), c.temp + f.temp * a, f.tint * a, f.lift * a, std::min(1.f, c.vignette + f.vignette * a)};
}
void applyGrade(Image &im, const FilterDef &g) {
    if (!g.bright && !g.contrast && !g.sat && !g.temp && !g.tint && !g.lift && !g.vignette) return;
    uint8_t lut[3][256];
    float gain[3] = {1 - g.temp * 0.25f, 1 + g.tint * 0.15f, 1 + g.temp * 0.2f};   // B, G, R
    for (int ch = 0; ch < 3; ch++) for (int i = 0; i < 256; i++) {
        float v = (i / 255.f - 0.5f) * (1 + g.contrast) + 0.5f + g.bright * 0.4f;
        v = clampv(v * gain[ch], 0.f, 1.f);
        v = g.lift + v * (1 - g.lift);
        lut[ch][i] = (uint8_t)lroundf(clampv(v, 0.f, 1.f) * 255);
    }
    int s = (int)lroundf((1 + g.sat) * 256);
    float vg = g.vignette * 0.85f;
    rowsParallel(im.h, [&](int a, int e) {
        for (int y = a; y < e; y++) {
            uint8_t *p = im.row(y);
            float dy = (y + 0.5f) / im.h * 2 - 1, dx = -1, st = 2.f / im.w;
            for (int x = 0; x < im.w; x++, p += 4, dx += st) {
                int B = p[0], G = p[1], R = p[2];
                if (s != 256) {
                    int l = (29 * B + 150 * G + 77 * R) >> 8;
                    B = clampv(l + ((B - l) * s >> 8), 0, 255); G = clampv(l + ((G - l) * s >> 8), 0, 255); R = clampv(l + ((R - l) * s >> 8), 0, 255);
                }
                B = lut[0][B]; G = lut[1][G]; R = lut[2][R];
                if (vg > 0) {
                    float d = dx * dx + dy * dy;
                    int k = (int)(256 * (1 - vg * clampv((d - 0.35f) * 0.75f, 0.f, 1.f)));
                    B = B * k >> 8; G = G * k >> 8; R = R * k >> 8;
                }
                p[0] = (uint8_t)B; p[1] = (uint8_t)G; p[2] = (uint8_t)R;
            }
        }
    });
}

static void boxBlur(Image &im, int r) {
    r = std::min(r, std::min(im.w, im.h) / 2 - 1);
    if (r < 1) return;
    int n = 2 * r + 1, mul = (1 << 16) / n + 1;
    rowsParallel(im.h, [&](int a, int e) {
        std::vector<uint8_t> t((size_t)im.w * 4);
        for (int y = a; y < e; y++) {
            uint8_t *p = im.row(y);
            memcpy(t.data(), p, t.size());
            int s[4] = {};
            for (int i = -r; i <= r; i++) for (int c = 0; c < 4; c++) s[c] += t[clampv(i, 0, im.w - 1) * 4 + c];
            for (int x = 0; x < im.w; x++) {
                int o = std::max(x - r, 0) * 4, q = std::min(x + r + 1, im.w - 1) * 4;
                for (int c = 0; c < 4; c++) { p[x * 4 + c] = (uint8_t)std::min(255, s[c] * mul >> 16); s[c] += t[q + c] - t[o + c]; }
            }
        }
    });
    Image c = im;
    rowsParallel(im.w, [&](int a, int e) {      // columns a..e
        int m = (e - a) * 4;
        std::vector<int> s(m, 0);
        for (int i = -r; i <= r; i++) { const uint8_t *q = c.row(clampv(i, 0, im.h - 1)) + a * 4; for (int k = 0; k < m; k++) s[k] += q[k]; }
        for (int y = 0; y < im.h; y++) {
            uint8_t *p = im.row(y) + a * 4;
            const uint8_t *o = c.row(std::max(y - r, 0)) + a * 4, *q = c.row(std::min(y + r + 1, im.h - 1)) + a * 4;
            for (int k = 0; k < m; k++) { p[k] = (uint8_t)std::min(255, s[k] * mul >> 16); s[k] += q[k] - o[k]; }
        }
    });
}

static void chromaKey(Image &im, int color, float tol, float soft) {
    auto uv = [](float r, float g, float b, float &u, float &v) { float y = 0.299f * r + 0.587f * g + 0.114f * b; u = (b - y) * 0.564f; v = (r - y) * 0.713f; };
    float ku, kv, kr = (float)(color >> 16 & 255), kg = (float)(color >> 8 & 255), kb = (float)(color & 255);
    uv(kr, kg, kb, ku, kv);
    float t0 = tol * 150, t1 = t0 + std::max(soft, 0.01f) * 150;
    float len = std::max(sqrtf(ku * ku + kv * kv), 1.f), nu = ku / len, nv = kv / len;
    bool green = kg >= kr && kg >= kb, blue = kb > kg && kb >= kr;
    rowsParallel(im.h, [&](int a, int e) {
        for (int y = a; y < e; y++) {
            uint8_t *p = im.row(y);
            for (int x = 0; x < im.w; x++, p += 4) {
                float u, v;
                uv(p[2], p[1], p[0], u, v);
                float d = sqrtf((u - ku) * (u - ku) + (v - kv) * (v - kv));
                float k = clampv((d - t0) / (t1 - t0), 0.f, 1.f);
                if (k < 1 || u * nu + v * nv > 0) {     // remove the colour cast on edges
                    if (green) p[1] = std::min(p[1], std::max(p[0], p[2])); else if (blue) p[0] = std::min(p[0], std::max(p[1], p[2]));
                }
                p[3] = (uint8_t)(p[3] * k);
            }
        }
    });
    im.alpha = true;
}

static uint32_t rnd(uint32_t &s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static float noise(int i) { uint32_t s = (uint32_t)i * 2654435761u + 12345; rnd(s); rnd(s); return (rnd(s) & 0xFFFF) / 32768.f - 1; }

static void applyEffect(Image &im, int fx, float amt, double t) {
    int W = im.w, H = im.h, unit = std::max(1, std::min(W, H));
    int frame = (int)(t * 24);
    switch (fx) {
    case FX_BLUR: { int r = (int)lroundf(amt * unit * 0.05f); boxBlur(im, r); boxBlur(im, r); break; }
    case FX_PIXEL: {
        int s = std::max(2, (int)lroundf(amt * unit * 0.08f));
        rowsParallel((H + s - 1) / s, [&](int a, int e) {
            for (int by = a; by < e; by++) for (int bx = 0; bx < W; bx += s) {
                int y0 = by * s, y1 = std::min(y0 + s, H), x1 = std::min(bx + s, W), sum[4] = {}, n = 0;
                for (int y = y0; y < y1; y += 2) for (int x = bx; x < x1; x += 2) { const uint8_t *p = im.row(y) + x * 4; for (int c = 0; c < 4; c++) sum[c] += p[c]; n++; }
                uint8_t q[4]; for (int c = 0; c < 4; c++) q[c] = (uint8_t)(sum[c] / n);
                uint32_t v; memcpy(&v, q, 4);
                for (int y = y0; y < y1; y++) std::fill((uint32_t *)im.row(y) + bx, (uint32_t *)im.row(y) + x1, v);
            }
        });
        break;
    }
    case FX_RGB: case FX_VHS: {
        int s = std::max(1, (int)lroundf(amt * W * 0.03f));
        if (fx == FX_RGB && (frame / 3) % 4 == 0) s *= 2;
        rowsParallel(H, [&](int a, int e) {
            std::vector<uint8_t> t2((size_t)W * 4);
            for (int y = a; y < e; y++) {
                uint8_t *p = im.row(y);
                memcpy(t2.data(), p, t2.size());
                int j = 0;
                if (fx == FX_VHS) {
                    j = (int)(noise(frame * 131 + y / 3) * amt * W * 0.004f);
                    if (abs(y - (int)((frame * 7) % (H + 40))) < H / 40) j += (int)(noise(frame * 977 + y) * amt * W * 0.04f);
                }
                for (int x = 0; x < W; x++) {
                    p[x * 4] = t2[clampv(x + j + s, 0, W - 1) * 4];
                    p[x * 4 + 1] = t2[clampv(x + j, 0, W - 1) * 4 + 1];
                    p[x * 4 + 2] = t2[clampv(x + j - s, 0, W - 1) * 4 + 2];
                }
                if (fx == FX_VHS && (y * 360 / H) % 2) for (int x = 0; x < W * 4; x++) if ((x & 3) != 3) p[x] = (uint8_t)(p[x] * 215 >> 8);
            }
        });
        break;
    }
    case FX_GRAIN: {
        int k = (int)(amt * 80);
        rowsParallel(H, [&](int a, int e) {
            for (int y = a; y < e; y++) {
                uint32_t s = (uint32_t)(y * 7919 + frame * 104729) | 1;
                uint8_t *p = im.row(y);
                for (int x = 0; x < W; x++, p += 4) { int n = ((int)(rnd(s) >> 24) - 128) * k >> 8; for (int c = 0; c < 3; c++) p[c] = (uint8_t)clampv(p[c] + n, 0, 255); }
            }
        });
        break;
    }
    case FX_MIRROR:
        rowsParallel(H, [&](int a, int e) { for (int y = a; y < e; y++) { uint32_t *p = (uint32_t *)im.row(y); for (int x = 0; x < W / 2; x++) p[W - 1 - x] = p[x]; } });
        break;
    case FX_INVERT:
        rowsParallel(H, [&](int a, int e) { for (int y = a; y < e; y++) { uint32_t *p = (uint32_t *)im.row(y); for (int x = 0; x < W; x++) p[x] ^= 0x00FFFFFF; } });
        break;
    }
}

float textPx(const Project &p, const Clip &c, int W, int H) { (void)p; return std::max(2.f, c.fontSize * std::min(W, H)); }

float textWrap(const Clip &c, int W, int H) { return 0.92f * W / std::max(c.fontSize * std::min(W, H), 0.01f); }

Box clipBox(const Project &p, const Clip &c, const Key &k, int W, int H, float textW, float textH) {
    Box b{W / 2.f + k.x * W, H / 2.f + k.y * H, 0, 0, k.rot};
    if (c.kind == CK_TEXT) { b.w = textW * k.scale; b.h = textH * k.scale; return b; }
    MediaP m = p.findMedia(c.media);
    float mw = m && m->w ? (float)m->w : 16, mh = m && m->h ? (float)m->h : 9;
    float cw = mw * std::max(0.02f, 1 - c.cropL - c.cropR), ch = mh * std::max(0.02f, 1 - c.cropT - c.cropB);
    float sx = W / cw, sy = H / ch;
    if (c.fit == FIT_FIT) sx = sy = std::min(sx, sy); else if (c.fit == FIT_FILL) sx = sy = std::max(sx, sy);
    b.w = cw * sx * k.scale; b.h = ch * sy * k.scale;
    return b;
}

// Entrance and exit animation. d runs 0 (hidden) to 1 (in place).
static void animate(int type, float d, int dirOut, Key &k, float &chars) {
    d = clampv(d, 0.f, 1.f);
    float e = 1 - powf(1 - d, 3), off = (1 - e) * (dirOut ? -1 : 1);
    switch (type) {
    case AN_FADE: k.opacity *= d; break;
    case AN_ZOOM: k.scale *= 0.4f + 0.6f * e; k.opacity *= d; break;
    case AN_SLIDE_L: k.x += off; break;
    case AN_SLIDE_R: k.x -= off; break;
    case AN_SLIDE_U: k.y += off; break;
    case AN_SLIDE_D: k.y -= off; break;
    case AN_POP: { float s = 1.9f, q = d - 1; k.scale *= std::max(0.f, 1 + (s + 1) * q * q * q + s * q * q); break; }
    case AN_SPIN: k.rot -= (1 - e) * 270; k.scale *= std::max(e, 0.01f); break;
    case AN_TYPE: chars = std::min(chars, d); break;
    }
}

const Image *Renderer::source(const Project &p, const Clip &c, double t, int w, int h) {
    MediaP m = p.findMedia(c.media);
    if (!m || !m->hasV) return nullptr;
    std::string path = m->path;
    if (preview && proxies) { std::lock_guard<std::mutex> l(m->mu); if (!m->proxy.empty()) path = m->proxy; }
    bool rev = c.reverse && m->kind != CK_IMAGE;
    // Backwards, frame n shows the source just before the mirrored instant.
    double st = m->kind == CK_IMAGE ? 0 : rev ? std::max(0.0, c.srcTime(t) - 0.5 / std::max(m->fps, 10.0)) : c.srcTime(t);
    // Reuse the reader that is closest before the wanted time, so cuts within one file don't need a seek.
    VideoReader *r = nullptr;
    double best = 1e18;
    int same = 0;
    for (auto &q : pool) if (q->path == path) {
        same++;
        if (q->used == tick) continue;
        double d = rev ? q->pos() - st : st - q->pos();
        if (d < 0) d = 1e6 - d;
        if (d < best) { best = d; r = q.get(); }
    }
    if (r && best > 3 && same < 2 && pool.size() < 6) r = nullptr;
    if (!r) {
        if (std::find(bad.begin(), bad.end(), path) != bad.end()) return nullptr;
        if (pool.size() >= 6) {
            auto old = std::min_element(pool.begin(), pool.end(), [](auto &a, auto &b) { return a->used < b->used; });
            if ((*old)->used != tick) pool.erase(old);
        }
        auto n = std::make_unique<VideoReader>();
        if (!n->open(path, preview)) { bad.push_back(path); return nullptr; }
        r = n.get();
        pool.push_back(std::move(n));
    }
    r->used = tick;
    return r->get(st, w, h, scrubbing && path == m->path, rev);
}

void Renderer::layer(const Project &p, const Clip &c, double t, Image &dst) {
    int W = dst.w, H = dst.h;
    Key k = c.at(t);
    float chars = 1;
    bool moving = !c.keys.empty();
    if (c.animIn && t < c.start + c.animInDur) { animate(c.animIn, (float)((t - c.start) / std::max(c.animInDur, 0.01f)), 0, k, chars); moving = true; }
    if (c.animOut && t > c.end() - c.animOutDur) { animate(c.animOut, (float)((c.end() - t) / std::max(c.animOutDur, 0.01f)), 1, k, chars); moving = true; }
    int frame = (int)(t * 24);
    if (c.effect == FX_SHAKE) { k.x += noise(frame * 2) * c.effectAmt * 0.03f; k.y += noise(frame * 2 + 1) * c.effectAmt * 0.03f; k.rot += noise(frame + 5000) * c.effectAmt * 2; k.scale *= 1 + c.effectAmt * 0.06f; }
    if (c.effect == FX_PULSE) { k.scale *= 1 + c.effectAmt * 0.3f * (0.5f - 0.5f * cosf((float)(t - c.start) * 6.2832f)); moving = true; }
    if (k.opacity <= 0.002f || k.scale <= 0.001f) return;

    if (c.kind == CK_TEXT) {
        if (!g_renderText) return;
        float mult = k.scale;
        if (moving) { mult = c.scale; for (auto &q : c.keys) mult = std::max(mult, q.scale); }
        float px = std::min(textPx(p, c, W, H) * mult, H * 2.f);
        Clip q = c;                 // the cache key ignores everything that doesn't change the picture
        q.keys.clear(); q.start = q.dur = 0; q.x = q.y = q.rot = 0; q.opacity = q.scale = 1; q.animIn = q.animOut = 0;
        q.animInDur = q.animOutDur = 0;
        Project one; one.tracks[0].clips = {q};
        std::string key = one.save() + std::to_string(px) + "/" + std::to_string((float)W / H) + "/" + std::to_string(chars < 1 ? (int)(chars * c.text.size()) : -1);
        Text &tx = texts[c.id];
        if (tx.key != key) { tx.im = Image(); if (!g_renderText(c, px, textWrap(c, W, H), chars, tx.im)) tx.im = Image(); tx.key = key; }
        tx.used = tick;
        if (!tx.im.px) return;
        const Image *im = &tx.im;
        if (c.effect && c.effect != FX_SHAKE && c.effect != FX_PULSE) { work = tx.im; applyEffect(work, c.effect, c.effectAmt, t); im = &work; }
        float s = textPx(p, c, W, H) * k.scale / px;
        blend(dst, *im, 0, 0, (float)im->w, (float)im->h, {W / 2.f + k.x * W, H / 2.f + k.y * H, im->w * s, im->h * s, k.rot}, k.opacity, c.flipH, c.flipV);
        return;
    }
    MediaP m = p.findMedia(c.media);
    if (!m) return;
    Box b = clipBox(p, c, k, W, H, 0, 0);
    float kw = std::max(0.02f, 1 - c.cropL - c.cropR), kh = std::max(0.02f, 1 - c.cropT - c.cropB);
    float fw = b.w / kw, fh = b.h / kh;         // size of the whole uncropped frame
    if (moving) {                               // fixed size steps, so the scaler isn't rebuilt every frame
        float f = 1;
        while (f > 0.03f && m->w * f * 0.75f >= fw && m->h * f * 0.75f >= fh) f *= 0.75f;
        fw = m->w * f; fh = m->h * f;
    }
    float cap = std::min(1.f, std::min(W * 1.6f / fw, H * 1.6f / fh));
    if (kw * kh > 0.3f && cap < 1) { fw *= cap; fh *= cap; }
    cap = std::min(1.f, std::min(4096 / fw, 4096 / fh));
    int iw = std::max(2, (int)lroundf(fw * cap)), ih = std::max(2, (int)lroundf(fh * cap));
    const Image *im = source(p, c, t, iw, ih);
    if (!im) return;
    if (c.blurBg) {
        int sw = 96, sh = std::max(2, 96 * im->h / std::max(im->w, 1));
        small.create(sw, sh);
        for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++)
            ((uint32_t *)small.row(y))[x] = ((const uint32_t *)im->row((int)((y + 0.5f) * im->h / sh)))[(int)((x + 0.5f) * im->w / sw)] | 0xFF000000u;
        boxBlur(small, 5); boxBlur(small, 5);
        applyGrade(small, {"", -0.15f, 0, 0, 0, 0, 0, 0});
        float s = std::max(W / (float)sw, H / (float)sh) * 1.1f;
        blend(dst, small, 0, 0, (float)sw, (float)sh, {W / 2.f, H / 2.f, sw * s, sh * s, 0}, k.opacity, false, false);
    }
    FilterDef g = gradeOf(c);
    bool grade = g.bright || g.contrast || g.sat || g.temp || g.tint || g.lift || g.vignette;
    if (grade || c.chroma || c.effect || im->alpha) {
        work = *im;
        if (c.chroma) chromaKey(work, c.chromaColor, c.chromaTol, c.chromaSoft);
        if (grade) applyGrade(work, g);
        if (c.effect != FX_BLUR && c.effect != FX_PIXEL) applyEffect(work, c.effect, c.effectAmt, t);
        premultiply(work);
        if (c.effect == FX_BLUR || c.effect == FX_PIXEL) applyEffect(work, c.effect, c.effectAmt, t);
        im = &work;
    }
    blend(dst, *im, c.cropL * im->w, c.cropT * im->h, kw * im->w, kh * im->h, b, k.opacity, c.flipH, c.flipV);
}

static void mixTransition(int type, float p, const Image &A, const Image &B, Image &out) {
    int W = out.w, H = out.h;
    Box full{W / 2.f, H / 2.f, (float)W, (float)H, 0};
    float e = p * p * (3 - 2 * p);
    auto put = [&](const Image &im, float dx, float dy, float s, float op) {
        blend(out, im, 0, 0, (float)W, (float)H, {full.cx + dx, full.cy + dy, W * s, H * s, 0}, op, false, false);
    };
    clearBlack(out);
    switch (type) {
    case TR_BLACK: if (p < 0.5f) put(A, 0, 0, 1, 1 - 2 * p); else put(B, 0, 0, 1, 2 * p - 1); break;
    case TR_WHITE:
        std::fill((uint32_t *)out.px, (uint32_t *)out.px + (size_t)out.stride / 4 * H, 0xFFFFFFFFu);
        if (p < 0.5f) put(A, 0, 0, 1, 1 - 2 * p); else put(B, 0, 0, 1, 2 * p - 1);
        break;
    case TR_SLIDE_L: put(A, -floorf(e * W), 0, 1, 1); put(B, W - floorf(e * W), 0, 1, 1); break;
    case TR_SLIDE_R: put(A, floorf(e * W), 0, 1, 1); put(B, floorf(e * W) - W, 0, 1, 1); break;
    case TR_SLIDE_U: put(A, 0, -floorf(e * H), 1, 1); put(B, 0, H - floorf(e * H), 1, 1); break;
    case TR_ZOOM: put(A, 0, 0, 1 + e * 0.8f, 1); put(B, 0, 0, 1.4f - 0.4f * e, e); break;
    case TR_WIPE: case TR_CIRCLE: {
        float R = sqrtf((float)W * W + (float)H * H) / 2, soft = std::max(2.f, W * 0.02f);
        rowsParallel(H, [&](int a, int z) {
            for (int y = a; y < z; y++) {
                const uint8_t *pa = A.row(y), *pb = B.row(y);
                uint8_t *o = out.row(y);
                for (int x = 0; x < W; x++, pa += 4, pb += 4, o += 4) {
                    float d = type == TR_WIPE ? e * (W + soft) - x : e * (R + soft) - sqrtf((x - W / 2.f) * (x - W / 2.f) + (y - H / 2.f) * (y - H / 2.f));
                    int k = (int)(clampv(d / soft, 0.f, 1.f) * 256);
                    for (int c = 0; c < 3; c++) o[c] = (uint8_t)((pa[c] * (256 - k) + pb[c] * k) >> 8);
                }
            }
        });
        break;
    }
    default: put(A, 0, 0, 1, 1); put(B, 0, 0, 1, p);
    }
}

void Renderer::frame(const Project &p, double t, int W, int H, Image &out) {
    tick++;
    out.create(W, H);
    clearBlack(out);
    for (size_t ti = 0; ti < p.tracks.size(); ti++) {
        const Track &tr = p.tracks[ti];
        if (tr.audio || tr.hidden) continue;
        for (size_t i = 0; i < tr.clips.size(); i++) {
            const Clip &c = tr.clips[i];
            if (t < c.start - 1e-6 || t >= c.end() - 1e-6) continue;
            const Clip *prev = ti == 0 && c.trans ? p.transitionFrom((int)i) : nullptr;
            float d = std::min(c.transDur, (float)c.dur);
            if (prev && t < c.start + d) {
                cvA.create(W, H); clearBlack(cvA);
                cvB.create(W, H); clearBlack(cvB);
                Clip a = *prev;             // the outgoing clip keeps playing (or holds its last frame)
                double grow = t - a.start + 1 - a.dur;
                a.dur += grow; a.animOut = 0;
                if (a.reverse) a.in -= grow * a.speed;
                layer(p, a, t, cvA);
                layer(p, c, t, cvB);
                mixTransition(c.trans, (float)((t - c.start) / d), cvA, cvB, out);
            } else layer(p, c, t, out);
            break;
        }
    }
    if (texts.size() > 24)
        for (auto it = texts.begin(); it != texts.end();) it = it->second.used + 200 < tick ? texts.erase(it) : std::next(it);
}

// ---- audio ----
void Mixer::mix(const Project &p, int64_t pos, int n, float *out) {
    std::fill(out, out + (size_t)n * 2, 0.f);
    tmp.resize((size_t)n * 2);
    std::map<int, std::unique_ptr<AudioReader>> keep;
    const double SR = 48000;
    for (size_t ti = 0; ti < p.tracks.size(); ti++) {
        const Track &tr = p.tracks[ti];
        for (auto &c : tr.clips) {
            if (c.kind != CK_VIDEO && c.kind != CK_AUDIO) continue;
            int64_t s0 = llround(c.start * SR), s1 = llround(c.end() * SR);
            if (s1 <= pos || s0 >= pos + n) continue;
            MediaP m = p.findMedia(c.media);
            if (tr.muted || c.volume <= 0 || !m || !m->hasA || m->missing) continue;
            int off = (int)std::max<int64_t>(0, s0 - pos), cnt = (int)(std::min(s1, pos + n) - pos) - off;
            int64_t rel = pos + off - s0;
            auto it = readers.find(c.id);
            std::unique_ptr<AudioReader> r;
            if (it != readers.end()) r = std::move(it->second);
            if (!r || r->path != m->path || fabsf(r->speed - c.speed) > 1e-4f || r->reverse != (c.reverse != 0)) {
                r = std::make_unique<AudioReader>();
                if (!r->open(m->path, c.speed, c.reverse)) { r->path = m->path; r->speed = c.speed; r->reverse = c.reverse; }  // stays silent
            }
            if (r->nextPos != rel) r->seek(c.reverse ? c.in + (c.dur - rel / SR) * c.speed : c.in + rel / SR * c.speed);
            int got = r->read(tmp.data(), cnt);
            r->nextPos = rel + cnt;
            double len = (double)(s1 - s0), fi = std::max(c.fadeIn * SR, 96.0), fo = std::max(c.fadeOut * SR, 96.0);
            for (int i = 0; i < got; i++) {
                double q = (double)(rel + i);
                float g = c.volume * (float)std::min(1.0, std::min((q + 1) / fi, (len - q) / fo));
                out[(off + i) * 2] += tmp[i * 2] * g;
                out[(off + i) * 2 + 1] += tmp[i * 2 + 1] * g;
            }
            keep[c.id] = std::move(r);
        }
    }
    readers = std::move(keep);
    for (int i = 0; i < n * 2; i++) {               // soft limit instead of hard clipping
        float a = fabsf(out[i]);
        if (a > 0.9f) out[i] = copysignf(0.9f + 0.1f * tanhf((a - 0.9f) * 5), out[i]);
    }
}

std::string exportProject(const Project &p, const ExportOpt &o, const std::function<bool(double)> &progress) {
    double dur = p.duration();
    if (dur <= 0) return "The timeline is empty.";
    Writer w;
    Writer::Opt wo;
    wo.w = o.w & ~1; wo.h = o.h & ~1; wo.fps = o.fps; wo.crf = o.crf; wo.preset = o.preset; wo.video = !o.audioOnly;
    std::string err;
    if (!w.open(o.path, wo, err)) return err;
    Renderer r(false);
    Mixer mx;
    Image im;
    std::vector<float> a;
    int64_t frames = std::max<int64_t>(1, (int64_t)ceil(dur * o.fps - 1e-6)), done = 0;
    for (int64_t i = 0; i < frames; i++) {
        if (!progress((double)i / frames)) return "Cancelled";
        if (!o.audioOnly) {
            r.frame(p, (double)i / o.fps, wo.w, wo.h, im);
            if (!w.video(im)) return "Writing the video failed. Is the disk full?";
        }
        int64_t upto = (i + 1) * 48000 / o.fps;
        a.resize((size_t)(upto - done) * 2);
        mx.mix(p, done, (int)(upto - done), a.data());
        if (!w.audio(a.data(), (int)(upto - done))) return "Writing the audio failed. Is the disk full?";
        done = upto;
    }
    if (!w.finish()) return "Finishing the file failed. Is the disk full?";
    progress(1);
    return "";
}
