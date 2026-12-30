#include "win.h"
#include "model.h"
#include <cmath>
#include <shlobj.h>
using namespace Gdiplus;

std::wstring wide(const std::string &s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string utf8(const std::wstring &s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string o(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], n, nullptr, nullptr);
    return o;
}
std::string dataDir() {
    static std::string dir;
    if (dir.empty()) {
        wchar_t p[MAX_PATH] = L".";
        SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, p);
        std::wstring d = std::wstring(p) + L"\\FeatherCut";
        CreateDirectoryW(d.c_str(), nullptr);
        CreateDirectoryW((d + L"\\proxy").c_str(), nullptr);
        dir = utf8(d);
    }
    return dir;
}
std::string docsDir() {
    wchar_t p[MAX_PATH] = L"";
    if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, nullptr, 0, p) != S_OK || !*p) return dataDir();
    std::wstring d = std::wstring(p) + L"\\FeatherCut";
    CreateDirectoryW(d.c_str(), nullptr);
    return utf8(d);
}
void removeTree(const std::string &dir) {
    std::wstring d = wide(dir);
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = f.cFileName, q = d + L"\\" + n;
        if (n == L"." || n == L"..") continue;
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) removeTree(utf8(q)); else DeleteFileW(q.c_str());
    } while (FindNextFileW(h, &f));
    FindClose(h);
    RemoveDirectoryW(d.c_str());
}
bool readFile(const std::string &path, std::string &out) {
    HANDLE h = CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = GetFileSize(h, nullptr), got = 0;
    bool ok = n < 64u << 20;
    if (ok) { out.resize(n); ok = !n || (ReadFile(h, &out[0], n, &got, nullptr) && got == n); }
    CloseHandle(h);
    return ok;
}
bool writeFile(const std::string &path, const std::string &data) {
    std::wstring w = wide(path), t = w + L".tmp";
    HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok) ok = MoveFileExW(t.c_str(), w.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileW(t.c_str());
    return ok;
}
double nowSec() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / f.QuadPart;
}

static bool isRtl(const std::wstring &s) {      // direction of the first strong character
    for (wchar_t c : s) {
        if ((c >= 0x590 && c <= 0x8FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFC)) return true;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c < 0x590) || (c >= 0x900 && c < 0x2000)) return false;
    }
    return false;
}
// Lays the text out with GDI, which handles Arabic/Urdu joining, right-to-left order and font fallback,
// and returns the glyph outlines. Works at a large fixed size, so preview and export break lines identically.
static const int EM = 1024;
struct TextLayout { std::vector<std::wstring> lines; int lineH = 0, ascent = 0; bool rtl = false; };
static void outline(HDC dc, const std::wstring &s, int x, int y, bool rtl, GraphicsPath &out) {
    if (s.empty()) return;
    BeginPath(dc);
    ExtTextOutW(dc, x, y, rtl ? ETO_RTLREADING : 0, nullptr, s.c_str(), (UINT)s.size(), nullptr);
    EndPath(dc);
    int n = GetPath(dc, nullptr, nullptr, 0);
    if (n <= 0) return;
    std::vector<POINT> p(n);
    std::vector<BYTE> t(n), g(n);
    std::vector<PointF> f(n);
    GetPath(dc, p.data(), t.data(), n);
    for (int i = 0; i < n; i++) {
        f[i] = PointF((float)p[i].x, (float)p[i].y);
        int k = t[i] & ~PT_CLOSEFIGURE;
        g[i] = (BYTE)((k == PT_MOVETO ? PathPointTypeStart : k == PT_BEZIERTO ? PathPointTypeBezier : PathPointTypeLine) | (t[i] & PT_CLOSEFIGURE ? PathPointTypeCloseSubpath : 0));
    }
    GraphicsPath one(f.data(), g.data(), n);
    out.AddPath(&one, FALSE);
}
bool renderTextGdi(const Clip &c, float px, float maxEm, float chars, ::Image &out) {
    std::wstring s = wide(c.text);
    if (s.empty()) return false;
    HDC dc = CreateCompatibleDC(nullptr);
    SetGraphicsMode(dc, GM_ADVANCED);
    HFONT font = nullptr;
    HGDIOBJ old = GetCurrentObject(dc, OBJ_FONT);
    auto use = [&](const std::wstring &name) {          // true when the font has every letter of the text
        HFONT n = CreateFontW(-EM, 0, 0, 0, c.bold ? FW_BOLD : FW_NORMAL, c.italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, name.c_str());
        SelectObject(dc, n);
        if (font) DeleteObject(font);
        font = n;
        std::vector<WORD> gi(s.size());
        if (GetGlyphIndicesW(dc, s.c_str(), (int)s.size(), gi.data(), GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR) return true;
        for (size_t i = 0; i < s.size(); i++) if (gi[i] == 0xFFFF && s[i] > 0x20 && !(s[i] >= 0x200B && s[i] <= 0x200F)) return false;
        return true;
    };
    if (!use(wide(c.font))) {
        bool ok = false;
        for (const wchar_t *f : {L"Segoe UI", L"Tahoma", L"Arial", L"Times New Roman", L"DejaVu Sans"}) if ((ok = use(f))) break;
        if (!ok) use(wide(c.font));                     // leave it to Windows' own font linking
    }
    SetBkMode(dc, TRANSPARENT);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    TextLayout L;
    L.lineH = tm.tmHeight + tm.tmExternalLeading;
    L.rtl = isRtl(s);
    auto width = [&](const std::wstring &w) { SIZE z{}; GetTextExtentPoint32W(dc, w.c_str(), (int)w.size(), &z); return z.cx; };
    int maxW = maxEm > 0 ? (int)(maxEm * EM) : 1 << 30;
    for (size_t i = 0; i <= s.size();) {            // split into lines, wrapping at spaces
        size_t e = std::min(s.find(L'\n', i), s.size());
        std::wstring line = s.substr(i, e - i);
        while (width(line) > maxW) {
            size_t cut = std::wstring::npos;
            for (size_t k = line.find(L' '); k != std::wstring::npos && width(line.substr(0, k)) <= maxW; k = line.find(L' ', k + 1)) cut = k;
            if (cut == std::wstring::npos || cut == 0) cut = line.find(L' ', 1);     // a single long word stays whole
            if (cut == std::wstring::npos) break;
            L.lines.push_back(line.substr(0, cut));
            line.erase(0, cut + 1);
        }
        L.lines.push_back(line);
        i = e + 1;
    }
    size_t total = 0;
    for (auto &l : L.lines) total += l.size();
    size_t left = chars < 1 ? (size_t)(total * std::max(chars, 0.f)) : total;
    GraphicsPath full, path;
    int align = c.align;
    for (size_t i = 0; i < L.lines.size(); i++) {
        const std::wstring &l = L.lines[i];
        auto x = [&](int w) { return align == 1 ? -w / 2 : align == 0 ? 0 : -w; };
        outline(dc, l, x(width(l)), (int)i * L.lineH, L.rtl, full);
        size_t n = std::min(left, l.size());
        if (n && n < l.size() && l[n] >= 0xDC00 && l[n] < 0xE000) n++;
        std::wstring part = l.substr(0, n);
        left -= std::min(left, l.size());
        // Typing: text grows from its reading side.
        int fx = x(width(l));
        if (chars < 1) outline(dc, part, L.rtl ? fx + width(l) - width(part) : fx, (int)i * L.lineH, L.rtl, path);
    }
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    if (full.GetPointCount() < 2) return false;
    float f = px / EM;
    Matrix sc(f, 0, 0, f, 0, 0);
    full.Transform(&sc);
    path.Transform(&sc);
    RectF b;
    full.GetBounds(&b);
    if (b.Width < 0.5f || b.Height < 0.5f) return false;
    float top = std::min(b.Y, 0.f), bot = std::max(b.GetBottom(), L.lineH * f * L.lines.size());    // full line height keeps the box steady
    float ow = c.outline * px, pad = ow + px * (c.boxAlpha > 0 ? 0.28f : 0.12f) + 2;
    int W = (int)ceilf(b.Width + pad * 2), H = (int)ceilf(bot - top + pad * 2);
    if (W > 12000 || H > 12000 || (double)W * H > 40e6) return false;
    out.create(W, H);
    memset(out.px, 0, (size_t)out.stride * H);
    out.alpha = true;
    Bitmap bm(W, H, out.stride, PixelFormat32bppPARGB, out.px);
    Graphics g(&bm);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    auto col = [](int rgb, float a) { return Color((BYTE)(a * 255), (BYTE)(rgb >> 16), (BYTE)(rgb >> 8), (BYTE)rgb); };
    if (c.boxAlpha > 0) {
        float r = std::min(px * 0.22f, H / 2.f), x1 = (float)W - 1, y1 = (float)H - 1, d = r * 2;
        GraphicsPath bp;
        bp.AddArc(0.f, 0.f, d, d, 180, 90); bp.AddArc(x1 - d, 0.f, d, d, 270, 90);
        bp.AddArc(x1 - d, y1 - d, d, d, 0, 90); bp.AddArc(0.f, y1 - d, d, d, 90, 90);
        bp.CloseFigure();
        SolidBrush br(col(c.boxColor, std::min(c.boxAlpha, 1.f)));
        g.FillPath(&br, &bp);
    }
    GraphicsPath &show = chars < 1 ? path : full;
    if (show.GetPointCount() < 2) return true;
    Matrix m(1, 0, 0, 1, pad - b.X, pad - top);
    show.Transform(&m);
    show.SetFillMode(FillModeWinding);
    if (c.shadow) {
        float o = std::max(1.f, px * 0.045f);
        Matrix t(1, 0, 0, 1, o, o);
        GraphicsPath *sh = show.Clone();
        sh->Transform(&t);
        SolidBrush br(Color(120, 0, 0, 0));
        Pen pn(Color(50, 0, 0, 0), ow * 2 + px * 0.05f);
        pn.SetLineJoin(LineJoinRound);
        g.DrawPath(&pn, sh);
        g.FillPath(&br, sh);
        delete sh;
    }
    if (ow > 0.3f) {
        Pen pn(col(c.outlineColor, 1), ow * 2);
        pn.SetLineJoin(LineJoinRound);
        g.DrawPath(&pn, &show);
    }
    SolidBrush br(col(c.color, 1));
    g.FillPath(&br, &show);
    g.Flush(FlushIntentionSync);
    return true;
}
bool savePng(const ::Image &im, const std::string &path) {
    static const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    Bitmap b(im.w, im.h, im.stride, PixelFormat32bppRGB, im.px);
    return b.Save(wide(path).c_str(), &png, nullptr) == Ok;
}
