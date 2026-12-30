// A tiny immediate-mode widget kit drawn with GDI/GDI+. One window, software only.
#pragma once
#include "win.h"
#include <functional>
#include <string>
#include <vector>

struct Rc {
    int x = 0, y = 0, w = 0, h = 0;
    int r() const { return x + w; }
    int b() const { return y + h; }
    bool has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rc in(int d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    Rc left(int n) { Rc o{x, y, n, h}; x += n; w -= n; return o; }        // cut off a strip
    Rc right(int n) { Rc o{x + w - n, y, n, h}; w -= n; return o; }
    Rc top(int n) { Rc o{x, y, w, n}; y += n; h -= n; return o; }
    Rc bottom(int n) { Rc o{x, y + h - n, w, n}; h -= n; return o; }
};

namespace col {
enum : COLORREF {
    bg = RGB(16, 17, 20), panel = RGB(28, 30, 34), raised = RGB(42, 45, 51), hover = RGB(56, 60, 68), line = RGB(48, 51, 58),
    text = RGB(232, 233, 236), dim = RGB(146, 150, 160), faint = RGB(98, 102, 112),
    accent = RGB(255, 138, 76), accentText = RGB(30, 16, 8), good = RGB(92, 200, 140),
    video = RGB(44, 98, 122), image = RGB(98, 78, 142), audio = RGB(38, 112, 82), words = RGB(150, 92, 48),
};
}
enum Ic { IC_NONE, IC_UNDO, IC_REDO, IC_SPLIT, IC_TRIML, IC_TRIMR, IC_TRASH, IC_COPY, IC_MAGNET, IC_SNAP, IC_PLAY, IC_PAUSE, IC_START, IC_END,
          IC_FIT, IC_MINUS, IC_PLUS, IC_SOUND, IC_MUTE, IC_EYE, IC_EYEOFF, IC_FILM, IC_TEXT, IC_TRANS, IC_FILTER, IC_FX, IC_KEY, IC_CAMERA, IC_EXPORT, IC_MENU, IC_CLOSE, IC_MUSIC, IC_IMAGE, IC_MIC, IC_COUNT };
enum { DT_L = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, DT_C = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS,
       DT_R = DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS };

struct Ui {
    HWND hwnd = nullptr;
    HDC dc = nullptr;
    int W = 0, H = 0, dpi = 96;
    HFONT font = nullptr, small = nullptr, bold = nullptr, big = nullptr;
    // input for the current pass
    int mx = -1, my = -1, wheel = 0;
    bool down = false, pressed = false, released = false, dbl = false, rclick = false, ctrl = false, shift = false;
    bool fresh = false;             // the mouse moved or a button changed: drags may act
    int pressX = 0, pressY = 0;
    Rc clip;                        // widgets outside it get no input
    unsigned active = 0;            // widget holding the mouse
    HCURSOR cursor = nullptr;
    std::string tip;                // tooltip of the hovered widget
    std::vector<std::function<void()>> later;   // runs after the pass (menus, dialogs)

    int S(double v) const { return (int)(v * dpi / 96 + (v < 0 ? -0.5 : 0.5)); }
    void init(HWND h);
    void resize(int w, int h);
    void setClip(Rc r);
    bool over(Rc r) const { return clip.has(mx, my) && r.has(mx, my) && (!active); }
    static unsigned id(const char *s, int n = 0);

    void fill(Rc r, COLORREF c);
    void round(Rc r, COLORREF c, float rad = 5, int alpha = 255);
    void frame(Rc r, COLORREF c, float rad = 5, float width = 1);
    void text(Rc r, const std::string &s, COLORREF c = col::text, UINT fmt = DT_L, HFONT f = nullptr);
    int textW(const std::string &s, HFONT f = nullptr);
    void icon(int ic, Rc r, COLORREF c, double size = 18);
    void line(float x0, float y0, float x1, float y1, COLORREF c, float w = 1);

    bool click(unsigned id, Rc r);          // pressed and released inside r
    bool button(const char *id, Rc r, const std::string &label, bool primary = false, bool enabled = true);
    bool iconButton(const char *id, Rc r, int ic, const char *tip, bool on = false, bool enabled = true, int n = 0);
    bool chip(unsigned id, Rc r, const std::string &label, bool on);
    bool toggle(const char *id, Rc r, const std::string &label, bool on);
    bool combo(const char *id, Rc r, const std::string &label, const std::string &value);   // true when clicked
    // 1 = drag began, 2 = value changed, 4 = reset by double click
    int slider(unsigned id, Rc r, float &v, float lo, float hi, float def);
    int menu(const std::vector<std::string> &items, int checked = -1);  // "-" = separator, "~x" = disabled; returns index or -1
};
COLORREF mixc(COLORREF a, COLORREF b, float t);
