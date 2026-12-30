#include "ui.h"
#include <cmath>
#include <cstring>
using namespace Gdiplus;

// 24x24 icons: M/L absolute points, Z closes, F = fill the shape, O cx cy r = circle
static const char *const kIcons[IC_COUNT] = {
    "", "M9 6L4 11L9 16M4 11L14 11L18 13L19 16L18 19", "M15 6L20 11L15 16M20 11L10 11L6 13L5 16L6 19",
    "M12 3L12 21M8 7L4 7L4 17L8 17M16 7L20 7L20 17L16 17", "M9 4L9 20M13 7L20 7L20 17L13 17M5 9L2 12L5 15", "M15 4L15 20M11 7L4 7L4 17L11 17M19 9L22 12L19 15",
    "M5 7L19 7M10 7L10 4L14 4L14 7M7 7L8 20L16 20L17 7M10.5 11L10.5 16M13.5 11L13.5 16", "M8 8L20 8L20 20L8 20ZM16 8L16 4L4 4L4 16L8 16",
    "M6 4L6 13L8 17L12 19L16 17L18 13L18 4M6 8L9.5 8M14.5 8L18 8M9.5 4L9.5 13L12 15.5L14.5 13L14.5 4M6 4L9.5 4M14.5 4L18 4",
    "M12 3L12 21M3 8L9 8L9 16L3 16M21 8L15 8L15 16L21 16", "FM7 4L20 12L7 20Z", "FM6 4L10 4L10 20L6 20ZM14 4L18 4L18 20L14 20Z",
    "M6 5L6 19M19 5L9 12L19 19Z", "M18 5L18 19M5 5L15 12L5 19Z", "M3 12L21 12M7 8L3 12L7 16M17 8L21 12L17 16", "M5 12L19 12", "M5 12L19 12M12 5L12 19",
    "M4 9L8 9L13 5L13 19L8 15L4 15ZM16 9L17.5 12L16 15M19 6.5L21 12L19 17.5", "M4 9L8 9L13 5L13 19L8 15L4 15ZM16 9L21 15M21 9L16 15",
    "M2 12L7 7L12 5.5L17 7L22 12L17 17L12 18.5L7 17ZO12 12 3", "M2 12L7 7L12 5.5L17 7L22 12L17 17L12 18.5L7 17ZM4 20L20 4",
    "M3 5L21 5L21 19L3 19ZM7 5L7 19M17 5L17 19M3 9.7L7 9.7M3 14.3L7 14.3M17 9.7L21 9.7M17 14.3L21 14.3", "M5 8L5 5L19 5L19 8M12 5L12 19M9 19L15 19",
    "M3 6L3 18L11 12ZM21 6L21 18L13 12Z", "O9 9 5.5O15 9 5.5O12 14.5 5.5", "M12 3L14 10L21 12L14 14L12 21L10 14L3 12L10 10Z", "M12 4L20 12L12 20L4 12Z",
    "M3 7L8 7L9.5 5L14.5 5L16 7L21 7L21 19L3 19ZO12 13 3.5", "M12 15L12 4M8 8L12 4L16 8M5 14L5 20L19 20L19 14", "M4 7L20 7M4 12L20 12M4 17L20 17", "M6 6L18 18M18 6L6 18",
    "M9 17L9 6L19 4L19 15O6.8 17 2.3O16.8 15 2.3", "M3 5L21 5L21 19L3 19ZM3 16L9 11L13 15L16 12L21 16O15.5 8.7 1.4",
    "M9 5L9 12L10.5 14.5L13.5 14.5L15 12L15 5L13.5 2.5L10.5 2.5ZM5.5 11L7 16L12 18.5L17 16L18.5 11M12 18.5L12 22M9 22L15 22",
};

COLORREF mixc(COLORREF a, COLORREF b, float t) {
    auto m = [&](int x, int y) { return (int)(x + (y - x) * t); };
    return RGB(m(GetRValue(a), GetRValue(b)), m(GetGValue(a), GetGValue(b)), m(GetBValue(a), GetBValue(b)));
}
static Color gc(COLORREF c, int a = 255) { return Color((BYTE)a, GetRValue(c), GetGValue(c), GetBValue(c)); }

void Ui::init(HWND h) {
    hwnd = h;
    HDC s = GetDC(h);
    dpi = GetDeviceCaps(s, LOGPIXELSY);
    ReleaseDC(h, s);
    auto mk = [&](double pt, int weight) { return CreateFontW(-S(pt), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); };
    font = mk(12.5, FW_NORMAL); small = mk(11, FW_NORMAL); bold = mk(12.5, FW_SEMIBOLD); big = mk(18, FW_SEMIBOLD);
}
void Ui::resize(int w, int h) {
    static HBITMAP bm = nullptr;
    W = std::max(w, 1); H = std::max(h, 1);
    HDC s = GetDC(hwnd);
    if (!dc) dc = CreateCompatibleDC(s);
    HBITMAP n = CreateCompatibleBitmap(s, W, H);
    SelectObject(dc, n);
    if (bm) DeleteObject(bm);
    bm = n;
    ReleaseDC(hwnd, s);
    SetBkMode(dc, TRANSPARENT);
    SetStretchBltMode(dc, COLORONCOLOR);
}
void Ui::setClip(Rc r) {
    clip = r;
    HRGN g = CreateRectRgn(r.x, r.y, r.r(), r.b());
    SelectClipRgn(dc, g);
    DeleteObject(g);
}
unsigned Ui::id(const char *s, int n) { unsigned h = 2166136261u; for (; *s; s++) h = (h ^ (BYTE)*s) * 16777619u; return (h ^ (unsigned)n * 2654435761u) | 1; }

void Ui::fill(Rc r, COLORREF c) { RECT q{r.x, r.y, r.r(), r.b()}; SetDCBrushColor(dc, c); FillRect(dc, &q, (HBRUSH)GetStockObject(DC_BRUSH)); }
static void roundPath(GraphicsPath &p, float x, float y, float w, float h, float d) {
    d = std::max(1.f, std::min(d, std::min(w, h)));
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}
void Ui::round(Rc r, COLORREF c, float rad, int alpha) {
    if (r.w < 1 || r.h < 1) return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    GraphicsPath p;
    roundPath(p, (float)r.x, (float)r.y, (float)r.w, (float)r.h, rad * 2 * dpi / 96);
    SolidBrush b(gc(c, alpha));
    g.FillPath(&b, &p);
}
void Ui::frame(Rc r, COLORREF c, float rad, float width) {
    if (r.w < 3 || r.h < 3) return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    GraphicsPath p;
    float w = width * dpi / 96;
    roundPath(p, r.x + w / 2, r.y + w / 2, r.w - w, r.h - w, rad * 2 * dpi / 96);
    Pen n(gc(c), w);
    g.DrawPath(&n, &p);
}
void Ui::text(Rc r, const std::string &s, COLORREF c, UINT fmt, HFONT f) {
    if (s.empty() || r.w <= 0) return;
    std::wstring w = wide(s);
    SelectObject(dc, f ? f : font);
    SetTextColor(dc, c);
    RECT q{r.x, r.y, r.r(), r.b()};
    DrawTextW(dc, w.c_str(), (int)w.size(), &q, fmt);
}
int Ui::textW(const std::string &s, HFONT f) {
    std::wstring w = wide(s);
    SIZE z{};
    SelectObject(dc, f ? f : font);
    GetTextExtentPoint32W(dc, w.c_str(), (int)w.size(), &z);
    return z.cx;
}
void Ui::line(float x0, float y0, float x1, float y1, COLORREF c, float w) {
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen p(gc(c), w * dpi / 96);
    g.DrawLine(&p, x0, y0, x1, y1);
}
void Ui::icon(int ic, Rc r, COLORREF c, double size) {
    if (ic <= 0 || ic >= IC_COUNT) return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    float s = (float)S(size) / 24, ox = r.x + (r.w - 24 * s) / 2, oy = r.y + (r.h - 24 * s) / 2;
    GraphicsPath p;
    p.SetFillMode(FillModeWinding);
    const char *q = kIcons[ic];
    bool solid = *q == 'F';
    if (solid) q++;
    float px = 0, py = 0;
    while (*q) {
        char op = *q++, *e;
        if (op == 'Z') { p.CloseFigure(); continue; }
        float x = strtof(q, &e); q = e;
        float y = strtof(q, &e); q = e;
        x = ox + x * s; y = oy + y * s;
        if (op == 'O') { float k = strtof(q, &e) * s; q = e; p.StartFigure(); p.AddEllipse(x - k, y - k, 2 * k, 2 * k); }
        else if (op == 'M') p.StartFigure();
        else p.AddLine(px, py, x, y);
        px = x; py = y;
    }
    if (solid) { SolidBrush b(gc(c)); g.FillPath(&b, &p); return; }
    Pen n(gc(c), std::max(1.2f, 1.7f * s));
    n.SetLineJoin(LineJoinRound); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound);
    g.DrawPath(&n, &p);
}

bool Ui::click(unsigned i, Rc r) {
    if (pressed && over(r)) { active = i; return false; }
    if (released && active == i) return clip.has(mx, my) && r.has(mx, my);
    return false;
}
bool Ui::button(const char *s, Rc r, const std::string &label, bool primary, bool enabled) {
    unsigned i = id(s);
    bool hot = enabled && (over(r) || active == i);
    COLORREF c = primary ? (hot ? mixc(col::accent, RGB(255, 255, 255), 0.15f) : col::accent) : hot ? col::hover : col::raised;
    if (!enabled) c = col::raised;
    round(r, c);
    text(r, label, !enabled ? col::faint : primary ? col::accentText : col::text, DT_C, primary ? bold : font);
    return enabled && click(i, r);
}
bool Ui::iconButton(const char *s, Rc r, int ic, const char *t, bool on, bool enabled, int n) {
    unsigned i = id(s, n);
    bool hot = enabled && (over(r) || active == i);
    if (hot) round(r, col::hover);
    if (over(r) && t) tip = t;
    icon(ic, r, !enabled ? RGB(74, 78, 86) : on ? col::accent : hot ? col::text : RGB(196, 199, 206));
    return enabled && click(i, r);
}
bool Ui::chip(unsigned i, Rc r, const std::string &label, bool on) {
    bool hot = over(r) || active == i;
    round(r, on ? mixc(col::raised, col::accent, 0.22f) : hot ? col::hover : col::raised);
    if (on) frame(r, col::accent);
    text(r.in(S(3)), label, on ? col::accent : col::text, DT_C, small);
    return click(i, r);
}
bool Ui::toggle(const char *s, Rc r, const std::string &label, bool on) {
    unsigned i = id(s);
    bool hot = over(r) || active == i;
    text({r.x, r.y, r.w - S(40), r.h}, label, hot ? col::text : RGB(205, 208, 214));
    Rc t{r.r() - S(32), r.y + (r.h - S(16)) / 2, S(32), S(16)};
    round(t, on ? col::accent : hot ? RGB(84, 88, 98) : RGB(66, 70, 79), 8);
    round({on ? t.r() - S(14) : t.x + S(2), t.y + S(2), S(12), S(12)}, on ? col::accentText : col::text, 6);
    return click(i, r);
}
bool Ui::combo(const char *s, Rc r, const std::string &label, const std::string &value) {
    unsigned i = id(s);
    if (!label.empty()) { Rc l = r.left(S(84)); text(l, label, RGB(205, 208, 214)); }
    bool hot = over(r) || active == i;
    round(r, hot ? col::hover : col::raised);
    text({r.x + S(8), r.y, r.w - S(26), r.h}, value);
    float cx = (float)r.r() - S(12), cy = r.y + r.h / 2.f;
    line(cx - S(3.5), cy - S(1.5), cx, cy + S(2), col::dim, 1.4f);
    line(cx, cy + S(2), cx + S(3.5), cy - S(1.5), col::dim, 1.4f);
    return click(i, r);
}
int Ui::slider(unsigned i, Rc r, float &v, float lo, float hi, float def) {
    int ev = 0;
    Rc hit{r.x - S(4), r.y, r.w + S(8), r.h};
    bool hot = over(hit) || active == i;
    if (dbl && over(hit)) { if (v != def) { v = def; ev = 4; } }
    else if (pressed && over(hit)) { active = i; ev = 1; }
    if (active == i && !released && (down || pressed)) {
        float f = std::min(1.f, std::max(0.f, (mx - r.x) / (float)std::max(r.w, 1)));
        float n = lo + (hi - lo) * f;
        if (fabsf(n - def) < (hi - lo) * 0.018f) n = def;       // sticky default
        if (n != v) { v = n; ev |= 2; }
    }
    float f = std::min(1.f, std::max(0.f, (v - lo) / (hi - lo))), z = std::min(1.f, std::max(0.f, (def - lo) / (hi - lo)));
    int cy = r.y + r.h / 2, h = S(3), x0 = r.x + (int)(r.w * std::min(f, z)), x1 = r.x + (int)(r.w * std::max(f, z));
    fill({r.x, cy - h / 2, r.w, h}, RGB(66, 70, 79));
    fill({x0, cy - h / 2, x1 - x0, h}, col::accent);
    int k = S(hot ? 6 : 5), x = r.x + (int)(r.w * f);
    round({x - k, cy - k, k * 2, k * 2}, hot ? RGB(255, 255, 255) : col::text, 9);
    return ev;
}
int Ui::menu(const std::vector<std::string> &items, int checked) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < items.size(); i++) {
        std::string s = items[i];
        UINT f = MF_STRING;
        if (s == "-") { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); continue; }
        if (s[0] == '~') { f |= MF_GRAYED; s.erase(0, 1); }
        if ((int)i == checked) f |= MF_CHECKED;
        std::string e;
        for (char c : s) { e += c; if (c == '&') e += c; }
        if (i && i % 24 == 0) f |= MF_MENUBARBREAK;
        AppendMenuW(m, f, i + 1, wide(e).c_str());
    }
    POINT p;
    GetCursorPos(&p);
    int r = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, hwnd, nullptr);
    DestroyMenu(m);
    return r - 1;
}
