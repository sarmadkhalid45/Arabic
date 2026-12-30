// Realtime preview playback, plus the background worker (thumbnails, waveforms, proxies).
#pragma once
#include "win.h"
#include "render.h"
#include <condition_variable>
#include <deque>
#include <thread>

enum { WM_MEDIA = WM_APP + 1, WM_STOPPED, WM_EXPORT, WM_TASK };

class Player {
public:
    void start(HWND h);
    void stop();
    void setProject(std::shared_ptr<const Project> p);
    void setSize(int w, int h);
    void play();
    void pause();
    void seek(double t, bool scrub = false);
    double time();
    bool playing() const { return on; }
    void setProxies(bool v) { proxies = v; refresh(); }
    void refresh();
    std::atomic<bool> mute{false};          // silent playback while the microphone records
    std::atomic<bool> frameReady{false};    // a new frame waits for the next WM_PAINT
    std::mutex frameMu;
    Image front;                    // latest finished frame, guarded by frameMu
    double lastMs = 0;              // render time of the last frame
private:
    void renderLoop();
    void audioLoop();
    double clock();
    HWND hwnd = nullptr;
    std::thread rt, at;
    std::mutex m;
    std::condition_variable cv;
    std::shared_ptr<const Project> proj;
    bool dirty = false, scrub = false, wantScrub = false;
    std::atomic<bool> quit{false}, on{false}, proxies{true};
    int W = 0, H = 0;
    double pos = 0, t0 = 0;
    HWAVEOUT wave = nullptr; int64_t audioStart = 0; bool waveLive = false;
    unsigned gen = 0;               // bumped by every play/pause/seek so the audio thread restarts
};

class Worker {
public:
    void start(HWND h);
    void stop();
    void add(MediaP m, bool proxy);
    std::atomic<bool> hold{false};  // true while playing or exporting: heavy work waits
    std::atomic<bool> makeProxies{true};
private:
    void loop();
    void thumbs(Media &m);
    void peaks(Media &m);
    void proxy(Media &m);
    bool wait();
    HWND hwnd = nullptr;
    std::thread th;
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::pair<int, MediaP>> jobs;
    std::atomic<bool> quit{false};
};
bool needsProxy(const Media &m);
std::string proxyPath(const Media &m);
