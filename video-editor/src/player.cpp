#include "player.h"
#include <cmath>

// ---- Player ----
void Player::start(HWND h) {
    hwnd = h;
    rt = std::thread([this] { renderLoop(); });
    at = std::thread([this] { audioLoop(); });
}
void Player::stop() {
    { std::lock_guard<std::mutex> l(m); quit = true; on = false; }
    cv.notify_all();
    if (rt.joinable()) rt.join();
    if (at.joinable()) at.join();
}
void Player::setProject(std::shared_ptr<const Project> p) { { std::lock_guard<std::mutex> l(m); proj = std::move(p); dirty = true; } cv.notify_all(); }
void Player::setSize(int w, int h) { { std::lock_guard<std::mutex> l(m); if (w == W && h == H) return; W = w; H = h; dirty = true; } cv.notify_all(); }
void Player::refresh() { { std::lock_guard<std::mutex> l(m); dirty = true; } cv.notify_all(); }
double Player::clock() {            // m held
    if (!on) return pos;
    if (waveLive) {
        MMTIME mt;
        mt.wType = TIME_SAMPLES;
        if (waveOutGetPosition(wave, &mt, sizeof mt) == MMSYSERR_NOERROR && mt.wType == TIME_SAMPLES) return (audioStart + (int64_t)mt.u.sample) / 48000.0;
    }
    return pos + nowSec() - t0;
}
double Player::time() { std::lock_guard<std::mutex> l(m); return clock(); }
void Player::play() {
    { std::lock_guard<std::mutex> l(m); if (on || !proj) return; if (pos >= proj->duration() - 0.02) pos = 0; t0 = nowSec(); scrub = false; on = true; gen++; }
    cv.notify_all();
}
void Player::pause() {
    { std::lock_guard<std::mutex> l(m); if (!on) return; pos = clock(); on = false; gen++; dirty = true; if (proj) pos = proj->snapFrame(pos); }
    cv.notify_all();
}
void Player::seek(double t, bool s) {
    { std::lock_guard<std::mutex> l(m); pos = std::max(t, 0.0); t0 = nowSec(); scrub = s; dirty = true; waveLive = false; gen++; }
    cv.notify_all();
}
void Player::renderLoop() {
    Renderer r(true);
    Image back;
    std::unique_lock<std::mutex> l(m);
    while (!quit) {
        cv.wait(l, [&] { return quit || ((dirty || on) && proj && W > 0); });
        if (quit) break;
        bool live = on;
        double t = clock();
        auto p = proj;
        double dur = p->duration();
        if (live && t >= dur) {
            pos = dur; on = false; gen++; live = false; t = dur;
            PostMessageW(hwnd, WM_STOPPED, 0, 0);
            cv.notify_all();
        }
        if (dur > 0) t = std::min(t, dur - 0.5 / p->fps);   // the end shows the last frame, not black
        int w = W, h = H;
        dirty = false;
        r.scrubbing = scrub && !live;
        r.proxies = proxies;
        l.unlock();
        double a = nowSec();
        r.frame(*p, std::max(t, 0.0), w, h, back);
        double b = nowSec();
        { std::lock_guard<std::mutex> f(frameMu); std::swap(front, back); lastMs = (b - a) * 1000; }
        // Paint messages rank below mouse and keyboard, so a slow PC stays responsive during playback.
        frameReady = true;
        RECT one{0, 0, 1, 1};
        InvalidateRect(hwnd, &one, FALSE);
        l.lock();
        if (live && on) cv.wait_for(l, std::chrono::microseconds((int64_t)std::max(1000.0, (1.0 / p->fps - (b - a)) * 1e6)), [&] { return quit || dirty || !on; });
    }
}
void Player::audioLoop() {
    const int N = 2048, NB = 6;
    std::vector<std::vector<float>> mixb(NB, std::vector<float>(N * 2));
    std::vector<std::vector<short>> pcm(NB, std::vector<short>(N * 2));
    WAVEHDR hd[NB];
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    Mixer mx;
    std::unique_lock<std::mutex> l(m);
    while (!quit) {
        cv.wait(l, [&] { return quit || on; });
        if (quit) break;
        unsigned g = gen;
        int64_t start = llround(pos * 48000), at = start;
        l.unlock();
        WAVEFORMATEX wf = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
        HWAVEOUT wo = nullptr;
        bool ok = waveOutOpen(&wo, WAVE_MAPPER, &wf, (DWORD_PTR)ev, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
        if (!ok) {                                  // no sound card: run on the system clock
            l.lock();
            cv.wait(l, [&] { return quit || gen != g || !on; });
            continue;
        }
        waveOutPause(wo);
        memset(hd, 0, sizeof hd);
        auto put = [&](int i) {
            std::shared_ptr<const Project> p;
            { std::lock_guard<std::mutex> k(m); p = proj; }
            mx.mix(*p, at, N, mixb[i].data());
            if (mute) std::fill(mixb[i].begin(), mixb[i].end(), 0.f);
            at += N;
            for (int k = 0; k < N * 2; k++) pcm[i][k] = (short)lroundf(std::max(-1.f, std::min(1.f, mixb[i][k])) * 32767);
            hd[i].lpData = (LPSTR)pcm[i].data(); hd[i].dwBufferLength = N * 4; hd[i].dwFlags &= WHDR_PREPARED;
            if (!(hd[i].dwFlags & WHDR_PREPARED)) waveOutPrepareHeader(wo, &hd[i], sizeof(WAVEHDR));
            waveOutWrite(wo, &hd[i], sizeof(WAVEHDR));
        };
        for (int i = 0; i < NB; i++) put(i);
        l.lock();
        if (gen == g && on) { wave = wo; audioStart = start; waveLive = true; waveOutRestart(wo); }
        while (!quit && gen == g && on) {
            l.unlock();
            WaitForSingleObject(ev, 40);
            for (int i = 0; i < NB; i++) if (hd[i].dwFlags & WHDR_DONE) put(i);
            l.lock();
        }
        waveLive = false; wave = nullptr;
        l.unlock();
        waveOutReset(wo);
        for (auto &h : hd) if (h.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(wo, &h, sizeof h);
        waveOutClose(wo);
        l.lock();
    }
    CloseHandle(ev);
}

// ---- Worker ----
bool needsProxy(const Media &m) { return m.kind == CK_VIDEO && (int64_t)m.w * m.h > 1000 * 600; }
std::string proxyPath(const Media &m) {
    WIN32_FILE_ATTRIBUTE_DATA d = {};
    GetFileAttributesExW(wide(m.path).c_str(), GetFileExInfoStandard, &d);
    uint64_t h = 1469598103934665603ull;
    auto add = [&](const void *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 1099511628211ull; };
    add(m.path.data(), m.path.size()); add(&d.nFileSizeLow, 4); add(&d.nFileSizeHigh, 4); add(&d.ftLastWriteTime, 8);
    char b[32];
    snprintf(b, sizeof b, "%08x%08x", (unsigned)(h >> 32), (unsigned)h);
    return dataDir() + "\\proxy\\" + b + ".mp4";
}
void Worker::start(HWND h) { hwnd = h; th = std::thread([this] { loop(); }); }
void Worker::stop() {
    { std::lock_guard<std::mutex> l(m); quit = true; }
    cv.notify_all();
    if (th.joinable()) th.join();
}
void Worker::add(MediaP md, bool prox) {
    {
        std::lock_guard<std::mutex> l(m);
        size_t light = 0;               // quick jobs go ahead of proxies
        while (light < jobs.size() && jobs[light].first == 0) light++;
        jobs.insert(jobs.begin() + light, {0, md});
        if (prox && needsProxy(*md)) jobs.push_back({1, md});
    }
    cv.notify_all();
}
// Proxies are only a cache: drop those not used for 30 days, and leftovers from a crash.
static void cleanProxies() {
    std::wstring dir = wide(dataDir()) + L"\\proxy\\";
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((dir + L"*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    auto days = [&](const FILETIME &t) { return (double)((((int64_t)now.dwHighDateTime << 32) | now.dwLowDateTime) - (((int64_t)t.dwHighDateTime << 32) | t.dwLowDateTime)) / 864e9; };
    do {
        std::wstring n = f.cFileName;
        bool part = n.size() > 5 && n.compare(n.size() - 5, 5, L".part") == 0, mp4 = n.size() == 20 && n.compare(16, 4, L".mp4") == 0;
        if ((part && days(f.ftLastWriteTime) > 1) || (mp4 && days(f.ftLastWriteTime) > 30)) DeleteFileW((dir + n).c_str());
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void touch(const std::string &path) {
    HANDLE h = CreateFileW(wide(path).c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    SetFileTime(h, nullptr, nullptr, &now);
    CloseHandle(h);
}
bool Worker::wait() { while (hold && !quit) Sleep(50); return !quit; }
void Worker::loop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    cleanProxies();
    std::unique_lock<std::mutex> l(m);
    while (!quit) {
        cv.wait(l, [&] { return quit || !jobs.empty(); });
        if (quit) break;
        auto j = jobs.front();
        jobs.pop_front();
        l.unlock();
        if (j.second->missing) {}
        else if (j.first == 0) { thumbs(*j.second); peaks(*j.second); }
        else if (makeProxies) proxy(*j.second);
        PostMessageW(hwnd, WM_MEDIA, 0, 0);
        l.lock();
    }
}
void Worker::thumbs(Media &md) {
    if (!md.hasV) return;
    VideoReader r;
    if (!r.open(md.path, true)) return;
    int h = 54, w = std::max(8, std::min(192, h * md.w / std::max(md.h, 1)));
    int n = md.kind == CK_IMAGE ? 1 : std::max(1, std::min(60, (int)ceil(md.dur / 2)));
    double step = n > 1 ? md.dur / n : std::max(md.dur, 1.0);
    { std::lock_guard<std::mutex> l(md.mu); md.thumbStep = step; md.thumbs.clear(); }
    for (int i = 0; i < n && wait(); i++) {
        const Image *im = r.get(i * step + (n > 1 ? 0.1 : 0), w, h, true);
        Image c;
        if (im) c = *im; else { c.create(w, h); memset(c.px, 40, (size_t)c.stride * h); }
        { std::lock_guard<std::mutex> l(md.mu); md.thumbs.push_back(std::move(c)); }
        if (i == 0 || i % 8 == 7) PostMessageW(hwnd, WM_MEDIA, 0, 0);
    }
}
void Worker::peaks(Media &md) {
    if (!md.hasA) return;
    AudioReader r;
    if (!r.open(md.path, 1)) return;
    std::vector<uint8_t> v;
    float b[960 * 2];
    int n;
    while (wait() && (n = r.read(b, 960)) > 0 && v.size() < 50 * 3600 * 12) {
        float k = 0;
        for (int i = 0; i < n * 2; i++) k = std::max(k, fabsf(b[i]));
        v.push_back((uint8_t)std::min(255.f, k * 255));
    }
    std::lock_guard<std::mutex> l(md.mu);
    md.peaks.swap(v);
}
void Worker::proxy(Media &md) {
    std::string path = proxyPath(md), part = path + ".part";
    auto ready = [&] { std::lock_guard<std::mutex> l(md.mu); md.proxy = path; md.proxyPct = 100; };
    if (GetFileAttributesW(wide(path).c_str()) != INVALID_FILE_ATTRIBUTES) { touch(path); ready(); return; }
    float s = std::min(1.f, 360.f / std::min(md.w, md.h));
    Writer::Opt o;
    o.w = std::max(16, (int)lroundf(md.w * s)) & ~1; o.h = std::max(16, (int)lroundf(md.h * s)) & ~1;
    o.fps = md.fps > 1 ? std::max(1, std::min(30, (int)lround(md.fps))) : 30;
    o.crf = 25; o.gop = 10; o.threads = 2; o.preset = "ultrafast"; o.tune = "fastdecode"; o.audio = false;
    VideoReader r;
    std::string err;
    bool ok = false;
    {
        Writer w;
        if (r.open(md.path, true) && w.open(part, o, err)) {
            int64_t n = std::max<int64_t>(1, (int64_t)(md.dur * o.fps));
            ok = true;
            for (int64_t i = 0; i < n && ok; i++) {
                if (!wait() || !makeProxies) { ok = false; break; }
                const Image *im = r.get((double)i / o.fps, o.w, o.h);
                ok = im && w.video(*im);
                int pct = (int)(i * 100 / n);
                if (pct != md.proxyPct) { md.proxyPct = std::min(pct, 99); PostMessageW(hwnd, WM_MEDIA, 0, 0); }
            }
            ok = ok && w.finish();
        }
    }
    if (ok) ok = MoveFileExW(wide(part).c_str(), wide(path).c_str(), MOVEFILE_REPLACE_EXISTING);
    if (ok) ready(); else { DeleteFileW(wide(part).c_str()); md.proxyPct = -1; }
}
