// Window, input and message loop. Also: FeatherCut.exe --render project.fcut out.mp4 [height]
#include "app.h"
#include "captions.h"
#include <cmath>
#include <commctrl.h>
#include <ctime>
#include <shellapi.h>

static HBITMAP tlCache;         // the timeline without its playhead, so playback only moves a line
static HDC tlDc;
static HBRUSH editBrush;
static HWND hTip;
static std::function<void(double)> numDone;
static bool inPass = false, textEditing = false;
static int hoverPane = 0;

static std::string autosavePath() { return dataDir() + "\\autosave.fcut"; }
static std::string settingsPath() { return dataDir() + "\\settings.txt"; }

static void layoutPanes() {
    Ui &u = a.ui;
    Rc r{0, 0, u.W, u.H};
    a.rTop = r.top(u.S(40));
    a.rTime = r.bottom(std::max(u.S(200), (int)(u.H * 0.36)));
    int side = std::min(u.S(270), u.W * 26 / 100);
    a.rLeft = r.left(side);
    a.rInsp = r.right(side);
    a.rView = r;
}
static int paneAt(int x, int y) {
    if (a.rTop.has(x, y)) return P_TOP;
    if (a.rLeft.has(x, y)) return P_LEFT;
    if (a.rView.has(x, y)) return P_VIEW;
    if (a.rInsp.has(x, y)) return P_INSP;
    if (a.rTime.has(x, y)) return P_TIME;
    return 0;
}
static void blit(Rc r) {
    HDC d = GetDC(a.hwnd);
    SelectClipRgn(a.ui.dc, nullptr);
    BitBlt(d, r.x, r.y, r.w, r.h, a.ui.dc, r.x, r.y, SRCCOPY);
    ReleaseDC(a.hwnd, d);
}
static void moveHead() {        // redraw just the playhead
    SelectClipRgn(a.ui.dc, nullptr);
    BitBlt(a.ui.dc, a.rTime.x, a.rTime.y, a.rTime.w, a.rTime.h, tlDc, 0, 0, SRCCOPY);
    drawHead();
    blit(a.rTime);
}
static void setTip() {
    static std::string shown;
    if (a.ui.tip == shown) return;
    shown = a.ui.tip;
    static std::wstring w;
    w = wide(shown);
    TOOLINFOW ti = {};
    ti.cbSize = TTTOOLINFOW_V1_SIZE; ti.hwnd = a.hwnd; ti.uId = 1; ti.lpszText = &w[0];
    GetClientRect(a.hwnd, &ti.rect);
    SendMessageW(hTip, TTM_NEWTOOLRECTW, 0, (LPARAM)&ti);
    SendMessageW(hTip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    if (shown.empty()) SendMessageW(hTip, TTM_POP, 0, 0);
}
static void drawPane(int p) {
    switch (p) {
    case P_TOP: paneTop(); break;
    case P_LEFT: paneLeft(); break;
    case P_VIEW: paneView(); break;
    case P_INSP: paneInsp(); break;
    case P_TIME: paneTime(); break;
    }
}
// Runs widgets with the current input, redraws whatever changed, then runs queued dialogs.
static void pass(unsigned mask, bool input = false) {
    if (inPass || !a.ui.dc) { a.dirty |= mask; return; }
    inPass = true;
    Ui &u = a.ui;
    u.tip.clear();
    u.cursor = nullptr;
    mask |= a.dirty;
    a.dirty = 0;
    unsigned drawn = 0;
    bool modal = a.ex.stage != 0, full = false;
    u.fresh = input;
    if (u.active && input) mask |= paneAt(u.pressX, u.pressY);
    if (a.binDrag && u.active) {
        if (!a.binMoving && (abs(u.mx - u.pressX) > u.S(5) || abs(u.my - u.pressY) > u.S(5))) a.binMoving = true;
        if (a.binMoving) { mask |= P_TIME; u.cursor = LoadCursor(nullptr, IDC_HAND); }
    }
    for (int round = 0; round < 4 && mask; round++) {
        if (modal) {
            if (mask & P_ALL) {             // repaint what is behind the dialog, without input
                int mx = u.mx, my = u.my;
                bool pr = u.pressed, re = u.released;
                u.mx = u.my = -9999; u.pressed = u.released = false;
                for (int p = 1; p < P_MODAL; p <<= 1) drawPane(p);
                drawHead();
                u.mx = mx; u.my = my; u.pressed = pr; u.released = re;
                u.tip.clear();
                u.setClip({0, 0, u.W, u.H});
                u.round({0, 0, u.W, u.H}, RGB(0, 0, 0), 0.1f, 150);
                full = true;
            }
            paneModal();
            drawn |= P_MODAL;
        } else for (int p = 1; p < P_MODAL; p <<= 1) if (mask & p) { drawPane(p); drawn |= p; }
        if (u.released) { u.active = 0; if (a.binMoving) {
            double t; int track;
            if (timeDropPos(u.mx, u.my, t, track)) a.addMedia(a.binDrag, t, track);
            a.binMoving = false; a.dirty |= P_TIME;
        } a.binDrag = 0; }
        bool wasModal = modal;
        u.pressed = u.released = u.dbl = u.rclick = false;
        u.wheel = 0;
        u.fresh = false;
        modal = a.ex.stage != 0;
        mask = a.dirty;
        a.dirty = 0;
        if (modal != wasModal) mask = P_ALL;
    }
    a.dirty |= mask;
    if (!modal && (drawn & P_TIME)) {
        SelectClipRgn(u.dc, nullptr);
        BitBlt(tlDc, 0, 0, a.rTime.w, a.rTime.h, u.dc, a.rTime.x, a.rTime.y, SRCCOPY);
        drawHead();
    }
    if (full || drawn == P_ALL || (drawn & P_MODAL)) blit({0, 0, u.W, u.H});
    else {
        if (drawn & P_TOP) blit(a.rTop);
        if (drawn & P_LEFT) blit(a.rLeft);
        if (drawn & P_VIEW) blit(a.rView);
        if (drawn & P_INSP) blit(a.rInsp);
        if (drawn & P_TIME) blit(a.rTime);
    }
    setTip();
    SetCursor(u.cursor ? u.cursor : LoadCursor(nullptr, IDC_ARROW));
    inPass = false;
    if (!u.later.empty()) {
        auto l = std::move(u.later);
        u.later.clear();
        if (GetCapture() == a.hwnd) ReleaseCapture();
        u.down = false; u.active = 0;
        for (auto &f : l) f();
        POINT q;
        GetCursorPos(&q); ScreenToClient(a.hwnd, &q);
        u.mx = q.x; u.my = q.y;
        a.dirty |= P_ALL;
    }
    if (a.dirty) { RECT one{0, 0, 1, 1}; InvalidateRect(a.hwnd, &one, FALSE); }
}
static void flush() { placeCloudFields(); if (a.dirty && !inPass) pass(0); }

static void endNumber(bool ok) {
    if (!IsWindowVisible(a.hNum)) return;
    wchar_t b[64];
    GetWindowTextW(a.hNum, b, 64);
    auto f = std::move(numDone);
    numDone = nullptr;
    ShowWindow(a.hNum, SW_HIDE);
    SetFocus(a.hwnd);
    wchar_t *e;
    for (wchar_t *q = b; *q; q++) if (*q == ',') *q = '.';
    double v = wcstod(b, &e);
    if (ok && f && e != b && std::isfinite(v)) f(v);
    a.dirty |= P_ALL;
}
void askNumber(Rc r, const std::string &val, std::function<void(double)> f) {
    a.ui.later.push_back([=] {
        numDone = f;
        MoveWindow(a.hNum, r.x, r.y, r.w, r.h, TRUE);
        SetWindowTextW(a.hNum, wide(val).c_str());
        ShowWindow(a.hNum, SW_SHOW);
        SetFocus(a.hNum);
        SendMessageW(a.hNum, EM_SETSEL, 0, -1);
    });
}
static WNDPROC oldEdit;
static LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h == a.hNum) {
        if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) { endNumber(w == VK_RETURN); return 0; }
        if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE)) return 0;
        if (m == WM_KILLFOCUS) { LRESULT r = CallWindowProcW(oldEdit, h, m, w, l); endNumber(true); return r; }
    } else if (h != a.hText) {          // cloud sign-in fields
        int i = h == a.hCloud[0] ? 0 : h == a.hCloud[1] ? 1 : 2;
        if (m == WM_KEYDOWN && w == VK_TAB) { HWND n = a.hCloud[(i + (GetKeyState(VK_SHIFT) < 0 ? 2 : 1)) % 3]; SetFocus(n); SendMessageW(n, EM_SETSEL, 0, -1); return 0; }
        if (m == WM_KEYDOWN && w == VK_RETURN) { cloudConnect(); a.dirty |= P_ALL; PostMessageW(a.hwnd, WM_MEDIA, 0, 0); return 0; }
        if (m == WM_KEYDOWN && w == VK_ESCAPE) { a.ex.stage = MD_NONE; a.dirty |= P_ALL; PostMessageW(a.hwnd, WM_MEDIA, 0, 0); return 0; }
        if (m == WM_KEYDOWN && w == 'A' && GetKeyState(VK_CONTROL) < 0) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (m == WM_CHAR && (w == VK_TAB || w == VK_RETURN || w == VK_ESCAPE || w == 1)) return 0;
    } else {
        if (m == WM_KEYDOWN && w == VK_ESCAPE) { SetFocus(a.hwnd); return 0; }
        if (m == WM_KEYDOWN && w == 'A' && GetKeyState(VK_CONTROL) < 0) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (m == WM_CHAR && w == 1) return 0;
        if (m == WM_KILLFOCUS) textEditing = false;
    }
    return CallWindowProcW(oldEdit, h, m, w, l);
}

static bool key(WPARAM k) {
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (a.ex.stage) { if (k == VK_ESCAPE && a.ex.stage != MD_EXPORTING && a.ex.stage != MD_TASK) { a.ex.stage = 0; a.dirty |= P_ALL; } return true; }
    if (a.recording()) { if (k == VK_SPACE || k == VK_ESCAPE) a.stopRecording(); return true; }
    if (a.ui.active) return false;
    double f = 1.0 / a.p.fps;
    if (ctrl) switch (k) {
        case 'Z': a.doUndo(shift); return true;
        case 'Y': a.doUndo(true); return true;
        case 'C': a.copySel(); return true;
        case 'X': a.copySel(); a.deleteSel(); return true;
        case 'V': a.paste(); return true;
        case 'D': a.duplicate(); return true;
        case 'B': a.splitAt(); return true;
        case 'A': a.sel.clear(); for (auto &t : a.p.tracks) for (auto &c : t.clips) a.sel.push_back(c.id); a.dirty |= P_ALL; return true;
        case 'S': a.save(shift); return true;
        case 'O': a.openDialog(); return true;
        case 'N': a.newProject(); return true;
        case 'I': a.importDialog(); return true;
        case 'E': if (a.p.duration() > 0) { a.ex.stage = 1; a.dirty |= P_ALL; } return true;
        default: return false;
    }
    switch (k) {
    case VK_SPACE: a.togglePlay(); return true;
    case 'S': a.splitAt(); return true;
    case 'Q': a.trimToHead(true); return true;
    case 'W': a.trimToHead(false); return true;
    case VK_DELETE: case VK_BACK: a.deleteSel(); return true;
    case VK_LEFT: a.seek(a.head - (shift ? 1 : f)); return true;
    case VK_RIGHT: a.seek(std::min(a.head + (shift ? 1 : f), a.p.duration())); return true;
    case VK_HOME: a.seek(0); return true;
    case VK_END: a.seek(a.p.duration()); return true;
    case VK_ADD: case VK_OEM_PLUS: zoomTimeline(1.4, -1); return true;
    case VK_SUBTRACT: case VK_OEM_MINUS: zoomTimeline(1 / 1.4, -1); return true;
    case VK_ESCAPE: a.select(0); return true;
    }
    return false;
}

static void onFrame() {        // a new preview frame is ready
    Ui &u = a.ui;
    if (a.ex.stage) return;
    if (a.player.playing()) {
        a.head = std::min(a.player.time(), a.p.duration());
        int right = a.rTime.r(), left = a.rTime.x + u.S(66);
        double x = left + a.head * a.pps - a.scrollX;
        if (!u.active && (x > right - u.S(20) || x < left)) { a.scrollX = std::max(0.0, a.head * a.pps - u.S(40)); a.dirty |= P_TIME; }
        if (!(a.dirty & P_TIME)) moveHead();
    }
    pass(P_VIEW);
}

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Ui &u = a.ui;
    switch (m) {
    case WM_SIZE:
        if (w == SIZE_MINIMIZED) return 0;
        u.resize(LOWORD(l), HIWORD(l));
        layoutPanes();
        {
            HDC d = GetDC(h);
            if (!tlDc) tlDc = CreateCompatibleDC(d);
            HBITMAP b = CreateCompatibleBitmap(d, std::max(1, a.rTime.w), std::max(1, a.rTime.h));
            SelectObject(tlDc, b);
            if (tlCache) DeleteObject(tlCache);
            tlCache = b;
            ReleaseDC(h, d);
        }
        pass(P_ALL);
        return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = {std::max(800, u.S(900)), std::max(520, u.S(540))}; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps);
        if (!u.dc) return 0;
        const RECT &q = ps.rcPaint;
        blit({q.left, q.top, q.right - q.left, q.bottom - q.top});
        if (a.player.frameReady.exchange(false)) onFrame();
        flush();
        return 0;
    }
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: case WM_RBUTTONUP: {
        u.mx = GET_X_LPARAM(l); u.my = GET_Y_LPARAM(l);
        u.ctrl = w & MK_CONTROL; u.shift = w & MK_SHIFT;
        { MSG t{h, m, w, l, 0, {}}; SendMessageW(hTip, TTM_RELAYEVENT, 0, (LPARAM)&t); }
        if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
            if (GetFocus() != h) SetFocus(h);
            u.down = u.pressed = true; u.dbl = m == WM_LBUTTONDBLCLK; u.pressX = u.mx; u.pressY = u.my; u.active = 0;
            SetCapture(h);
        } else if (m == WM_LBUTTONUP) {
            if (!u.down) return 0;
            u.down = false; u.released = true;
            ReleaseCapture();
        } else if (m == WM_RBUTTONUP) { if (u.active) return 0; u.rclick = true; }
        else if (m == WM_MOUSEMOVE) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); }
        int at = a.ex.stage ? P_MODAL : paneAt(u.mx, u.my);
        unsigned mask = at | (a.ex.stage ? 0 : hoverPane);
        hoverPane = at == P_MODAL ? 0 : at;
        pass(mask, true);
        return 0;
    }
    case WM_MOUSELEAVE: u.mx = u.my = -1; if (!u.active) pass(a.ex.stage ? P_MODAL : hoverPane); hoverPane = 0; return 0;
    case WM_CAPTURECHANGED:
        if (u.down && (HWND)l != h) { u.down = false; u.released = true; a.binMoving = false; pass(P_ALL, true); }   // drag interrupted
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &p);
        if (a.ex.stage || u.active) return 0;
        u.mx = p.x; u.my = p.y; u.wheel = GET_WHEEL_DELTA_WPARAM(w);
        u.ctrl = GET_KEYSTATE_WPARAM(w) & MK_CONTROL; u.shift = GET_KEYSTATE_WPARAM(w) & MK_SHIFT;
        pass(paneAt(p.x, p.y));
        return 0;
    }
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && (HWND)w == h) return TRUE; break;
    case WM_KEYDOWN: if (key(w)) flush(); return 0;
    case WM_COMMAND:
        if ((HWND)l == a.hText && HIWORD(w) == EN_CHANGE && !GetPropW(a.hText, L"sync")) {
            Clip *c = a.cur();
            if (!c || c->kind != CK_TEXT) return 0;
            int n = GetWindowTextLengthW(a.hText);
            std::wstring s(n + 1, 0), o;
            GetWindowTextW(a.hText, &s[0], n + 1);
            s.resize(n);
            for (wchar_t ch : s) if (ch != '\r') o += ch;
            if (!textEditing) { a.beginEdit(); textEditing = true; }    // one undo step per visit
            c->text = utf8(o);
            a.changed(false);
            flush();
        }
        return 0;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, col::text); SetBkColor((HDC)w, col::raised); return (LRESULT)editBrush;
    case WM_DROPFILES: {
        HDROP d = (HDROP)w;
        std::vector<std::string> f;
        POINT p;
        DragQueryPoint(d, &p);
        for (UINT i = 0, n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0); i < n; i++) {
            std::wstring s(DragQueryFileW(d, i, nullptr, 0) + 1, 0);
            DragQueryFileW(d, i, &s[0], (UINT)s.size());
            s.resize(wcslen(s.c_str()));
            f.push_back(utf8(s));
        }
        DragFinish(d);
        if (a.ex.stage) return 0;
        double t = 0; int track;
        bool tl = timeDropPos(p.x, p.y, t, track);
        a.importFiles(f, tl, t);
        flush();
        return 0;
    }
    case WM_STOPPED: a.head = a.player.time(); a.worker.hold = false; a.dirty |= P_VIEW | P_TIME | P_INSP; flush(); return 0;
    case WM_MEDIA: a.player.refresh(); if (!a.ex.stage) a.dirty |= P_LEFT | P_TIME; flush(); return 0;
    case WM_EXPORT: if (a.ex.stage == 2) { if (a.ex.done) a.endExport(); a.dirty |= P_MODAL; flush(); } return 0;
    case WM_TASK: a.taskMessage(); flush(); return 0;
    case WM_TIMER:
        if (w == 2) { a.pumpRecording(); flush(); return 0; }
        soundTick();
        if (a.toastEnd && nowSec() > a.toastEnd) { a.toastEnd = 0; a.dirty |= P_VIEW; }
        if (a.autosaveDue && a.ownsAutosave && !u.active && w == 1) {
            static int n = 0;
            if (++n % 10 == 0) { a.autosaveDue = false; writeFile(autosavePath(), a.p.save()); }
        }
        flush();
        return 0;
    case WM_CLOSE:
        if (a.ex.stage == 2) { if (MessageBoxW(h, L"Stop the export and close?", L"" APP_NAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 0; a.ex.cancel = true; if (a.ex.th.joinable()) a.ex.th.join(); a.ex.stage = 0; }
        if (a.ex.stage == MD_TASK) { if (MessageBoxW(h, L"Stop the work in progress and close?", L"" APP_NAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 0; a.stopTask(); }
        a.stopRecording();
        if (!a.confirmDiscard()) return 0;
        if (a.ownsAutosave) DeleteFileW(wide(autosavePath()).c_str());
        writeFile(settingsPath(), "proxies=" + std::to_string(a.proxies) + "\nquality=" + std::to_string(a.quality) + "\n");
        DestroyWindow(h);
        return 0;
    case WM_ENDSESSION: if (w && a.modified && a.ownsAutosave) writeFile(autosavePath(), a.p.save()); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static int CALLBACK addFont(const LOGFONTW *f, const TEXTMETRICW *, DWORD type, LPARAM) {
    if (type == TRUETYPE_FONTTYPE && f->lfFaceName[0] != '@') a.fonts.push_back(utf8(f->lfFaceName));
    return 1;
}

// Command line export, used for automation and testing.
static int renderCli(int n, wchar_t **v) {
    std::string s, err;
    Project p;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) { FILE *f; (void)freopen_s(&f, "CONOUT$", "w", stderr); }
    if (n < 4 || !readFile(utf8(v[2]), s) || !p.load(s)) { fprintf(stderr, "cannot read the project\n"); return 2; }
    for (auto &m : p.media) if (!probeMedia(*m)) { fprintf(stderr, "missing: %s\n", m->path.c_str()); return 3; }
    if (!wcscmp(v[1], L"--bench")) {                // preview speed at the size used on a 1366x768 screen
        Renderer r(true);
        Image im;
        double k = std::min(656.0 / p.w, 369.0 / p.h), sum = 0, worst = 0, d = p.duration();
        int c = 0;
        for (double q = 0; q < d; q += 1.0 / p.fps, c++) { double b = nowSec(); r.frame(p, q, (int)(p.w * k), (int)(p.h * k), im); b = nowSec() - b; sum += b; worst = std::max(worst, b); }
        fprintf(stderr, "preview: %.1f ms per frame, slowest %.1f ms\n", sum / c * 1000, worst * 1000);
        return 0;
    }
    ExportOpt o;
    o.path = utf8(v[3]);
    double k = (n > 4 ? _wtoi(v[4]) : std::min(p.w, p.h)) / (double)std::min(p.w, p.h);
    o.w = (int)lround(p.w * k / 2) * 2; o.h = (int)lround(p.h * k / 2) * 2; o.fps = p.fps;
    o.audioOnly = o.path.size() > 4 && o.path.compare(o.path.size() - 4, 4, ".m4a") == 0;
    double t = nowSec();
    err = exportProject(p, o, [](double) { return true; });
    fprintf(stderr, "%s (%.1f s for %.1f s of video)\n", err.empty() ? "ok" : err.c_str(), nowSec() - t, p.duration());
    return err.empty() ? 0 : 1;
}
extern "C" void av_log_set_level(int);

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int show) {
    SetProcessDPIAware();
    SetErrorMode(SEM_FAILCRITICALERRORS);
    av_log_set_level(-8);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    g_renderText = renderTextGdi;
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc > 1 && (!wcscmp(argv[1], L"--render") || !wcscmp(argv[1], L"--bench"))) { int r = renderCli(argc, argv); fflush(stderr); ExitProcess(r); }

    if (argc > 1 && !wcscmp(argv[1], L"--captions")) ExitProcess(captionsCli(argc, argv));

    HANDLE one = CreateMutexW(nullptr, FALSE, L"FeatherCut.Autosave");
    a.ownsAutosave = one && GetLastError() != ERROR_ALREADY_EXISTS;
    INITCOMMONCONTROLSEX ic{sizeof ic, ICC_BAR_CLASSES};
    InitCommonControlsEx(&ic);
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof wc; wc.style = CS_DBLCLKS; wc.lpfnWndProc = wndProc; wc.hInstance = hi; wc.lpszClassName = L"FeatherCut";
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.hIconSm = wc.hIcon; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    std::string s;
    a.quality = std::thread::hardware_concurrency() >= 4 ? 0 : 1;
    if (readFile(settingsPath(), s)) {
        size_t i = s.find("proxies="), q = s.find("quality=");
        if (i != s.npos) a.proxies = s[i + 8] != '0';
        if (q != s.npos) a.quality = std::min(2, std::max(0, atoi(s.c_str() + q + 8)));
    }
    a.worker.makeProxies = a.proxies;
    HDC sd = GetDC(nullptr);
    a.ui.dpi = GetDeviceCaps(sd, LOGPIXELSY);
    LOGFONTW lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExW(sd, &lf, addFont, 0, 0);
    ReleaseDC(nullptr, sd);
    std::sort(a.fonts.begin(), a.fonts.end());
    a.fonts.erase(std::unique(a.fonts.begin(), a.fonts.end()), a.fonts.end());
    if (a.fonts.empty()) a.fonts = {"Segoe UI"};

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int W = std::min<int>(wa.right - wa.left, a.ui.S(1366)), H = std::min<int>(wa.bottom - wa.top, a.ui.S(768));
    a.hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, L"FeatherCut", L"" APP_NAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, wa.left + (wa.right - wa.left - W) / 2, wa.top + (wa.bottom - wa.top - H) / 2, W, H, nullptr, nullptr, hi, nullptr);
    if (!a.hwnd) return 1;
    a.ui.init(a.hwnd);
    editBrush = CreateSolidBrush(col::raised);
    a.hText = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL, 0, 0, 10, 10, a.hwnd, nullptr, hi, nullptr);
    a.hNum = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL | ES_RIGHT, 0, 0, 10, 10, a.hwnd, nullptr, hi, nullptr);
    for (int i = 0; i < 3; i++) a.hCloud[i] = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL | (i == 2 ? ES_PASSWORD : 0), 0, 0, 10, 10, a.hwnd, nullptr, hi, nullptr);
    for (HWND e : {a.hText, a.hNum, a.hCloud[0], a.hCloud[1], a.hCloud[2]}) { SendMessageW(e, WM_SETFONT, (WPARAM)a.ui.font, 0); oldEdit = (WNDPROC)SetWindowLongPtrW(e, GWLP_WNDPROC, (LONG_PTR)editProc); }
    hTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, a.hwnd, nullptr, hi, nullptr);
    TOOLINFOW ti = {};
    ti.cbSize = TTTOOLINFOW_V1_SIZE; ti.hwnd = a.hwnd; ti.uId = 1; ti.lpszText = (LPWSTR)L"";
    SendMessageW(hTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);

    a.player.start(a.hwnd);
    a.player.setProxies(a.proxies);
    a.worker.start(a.hwnd);
    a.publish();
    RECT cr;
    GetClientRect(a.hwnd, &cr);
    SendMessageW(a.hwnd, WM_SIZE, 0, MAKELPARAM(cr.right, cr.bottom));
    ShowWindow(a.hwnd, wa.right - wa.left <= a.ui.S(1366) ? SW_SHOWMAXIMIZED : show);
    SetTimer(a.hwnd, 1, 500, nullptr);

    if (a.ownsAutosave && readFile(autosavePath(), s) && s.size() > 80) {
        if (MessageBoxW(a.hwnd, L"" APP_NAME " was not closed properly. Restore the unsaved project?", L"" APP_NAME, MB_YESNO | MB_ICONQUESTION) == IDYES) {
            a.open(autosavePath());
            a.file.clear();
            a.modified = true;
        }
        DeleteFileW(wide(autosavePath()).c_str());
        if (a.modified) a.autosaveDue = true;
    }
    if (argc > 1) { std::vector<std::string> f; for (int i = 1; i < argc; i++) f.push_back(utf8(argv[i])); a.importFiles(f); }
    LocalFree(argv);
    flush();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    a.worker.stop();
    a.player.stop();
    ExitProcess(0);
}
