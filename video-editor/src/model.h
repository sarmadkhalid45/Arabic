// Project data model and timeline editing rules. Portable, no Windows code.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

enum ClipKind { CK_VIDEO, CK_IMAGE, CK_AUDIO, CK_TEXT };
enum FitMode { FIT_FIT, FIT_FILL, FIT_STRETCH };
enum Transition { TR_NONE, TR_DISSOLVE, TR_BLACK, TR_WHITE, TR_SLIDE_L, TR_SLIDE_R, TR_SLIDE_U, TR_WIPE, TR_CIRCLE, TR_ZOOM, TR_COUNT };
enum Anim { AN_NONE, AN_FADE, AN_ZOOM, AN_SLIDE_L, AN_SLIDE_R, AN_SLIDE_U, AN_SLIDE_D, AN_POP, AN_SPIN, AN_TYPE, AN_COUNT };
enum Effect { FX_NONE, FX_BLUR, FX_PIXEL, FX_RGB, FX_SHAKE, FX_GRAIN, FX_VHS, FX_MIRROR, FX_PULSE, FX_INVERT, FX_COUNT };
extern const char *const kTransitionNames[TR_COUNT];
extern const char *const kAnimNames[AN_COUNT];
extern const char *const kEffectNames[FX_COUNT];

struct Image {                      // BGRA, 8 bit
    int w = 0, h = 0, stride = 0;
    bool alpha = false;             // has meaningful alpha
    std::vector<uint8_t> buf;
    uint8_t *px = nullptr;
    Image() = default;
    Image(const Image &o) { *this = o; }
    Image &operator=(const Image &o);
    Image(Image &&o) noexcept { swap(o); }
    Image &operator=(Image &&o) noexcept { swap(o); return *this; }
    void swap(Image &o) noexcept;
    void create(int w, int h);      // keeps the buffer when the size is unchanged
    uint8_t *row(int y) { return px + (size_t)y * stride; }
    const uint8_t *row(int y) const { return px + (size_t)y * stride; }
};

struct Media {
    int id = 0, kind = CK_VIDEO;
    std::string path, name;
    double dur = 0, fps = 0;
    int w = 0, h = 0;
    bool hasV = false, hasA = false, missing = false;
    // Filled in by the background worker; guarded by mu.
    std::mutex mu;
    std::vector<Image> thumbs;
    double thumbStep = 1;
    std::vector<uint8_t> peaks;     // 50 per second
    std::string proxy;              // empty until ready
    std::atomic<int> proxyPct{-1};  // -1 none, 0..99 working, 100 ready
};
using MediaP = std::shared_ptr<Media>;

struct Key { double t; float x, y, scale, rot, opacity; };

struct Clip {
    int id = 0, kind = CK_VIDEO, media = 0;
    double start = 0, dur = 0, in = 0;          // seconds; in = offset into the source
    float speed = 1, volume = 1, fadeIn = 0, fadeOut = 0;
    int reverse = 0;                            // plays the same source range backwards
    float x = 0, y = 0, scale = 1, rot = 0, opacity = 1;   // x,y: offset from centre, 1 = canvas size
    int flipH = 0, flipV = 0, fit = FIT_FIT, blurBg = 0;
    float cropL = 0, cropT = 0, cropR = 0, cropB = 0;
    float bright = 0, contrast = 0, sat = 0, temp = 0, vignette = 0;
    int filter = 0; float filterAmt = 1;
    int effect = 0; float effectAmt = 0.5f;
    int chroma = 0, chromaColor = 0x00FF00; float chromaTol = 0.35f, chromaSoft = 0.12f;
    int animIn = 0, animOut = 0; float animInDur = 0.5f, animOutDur = 0.5f;
    int trans = 0; float transDur = 0.6f;       // transition from the previous clip into this one
    std::string text, font = "Segoe UI";
    float fontSize = 0.09f;                     // fraction of the canvas's short side
    int color = 0xFFFFFF, bold = 1, italic = 0, align = 1;
    int outlineColor = 0; float outline = 0.06f;
    int shadow = 1, boxColor = 0; float boxAlpha = 0;
    std::vector<Key> keys;
    double end() const { return start + dur; }
    double srcTime(double t) const { return reverse ? in + (end() - t) * speed : in + (t - start) * speed; }
    bool visual() const { return kind != CK_AUDIO; }
    Key at(double t) const;                     // transform at timeline time t
    void setKey(double t, const Key &k);        // add or replace the keyframe near t
};

struct Track {
    bool audio = false, muted = false, hidden = false;
    std::vector<Clip> clips;                    // sorted by start
};

struct Project {
    int w = 1920, h = 1080, fps = 30, nextId = 1;
    bool magnet = true;                         // main track has no gaps
    std::vector<MediaP> media;
    std::vector<Track> tracks{1};               // [0] = main; visual tracks bottom to top, then audio

    MediaP findMedia(int id) const;
    Clip *find(int id, int *track = nullptr, int *idx = nullptr);
    const Clip *find(int id, int *track = nullptr, int *idx = nullptr) const { return const_cast<Project *>(this)->find(id, track, idx); }
    double duration() const;
    double snapFrame(double t) const;
    int visualTracks() const;
    int addTrack(bool audio);                   // returns its index
    bool isFree(int track, double s, double e, int ignoreId = 0) const;
    int place(Clip c, int track);               // puts c on track, or the nearest one with room
    void insertMain(Clip c, double at);         // insert between clips by time
    bool split(int id, double t);
    void remove(int id);
    void tidy(bool keepEmpty = false);           // sort, close main gaps, drop empty tracks
    void trimLeft(int id, double newStart);
    void trimRight(int id, double newEnd);
    void setSpeed(int id, float speed);
    // Previous clip when a transition into tracks[0].clips[i] is possible.
    const Clip *transitionFrom(int i) const;
    std::string save() const;
    bool load(const std::string &s);
};

std::vector<Clip> parseSrt(const std::string &s);
