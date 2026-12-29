// CPU compositor and audio mixer. Preview and export share this code, so they always match.
#pragma once
#include "media.h"
#include <functional>
#include <map>

// Platform hook: draws the clip's text (premultiplied alpha). px = font size in pixels, maxEm = wrap width in font sizes, chars = share of text shown.
extern bool (*g_renderText)(const Clip &c, float px, float maxEm, float chars, Image &out);

struct FilterDef { const char *name; float bright, contrast, sat, temp, tint, lift, vignette; };
extern const FilterDef kFilters[];
extern const int kFilterCount;

struct Box { float cx, cy, w, h, rot; };                    // canvas pixels, degrees
float textPx(const Project &p, const Clip &c, int W, int H);
float textWrap(const Clip &c, int W, int H);
Box clipBox(const Project &p, const Clip &c, const Key &k, int W, int H, float textW, float textH);
void applyGrade(Image &im, const FilterDef &g);
FilterDef gradeOf(const Clip &c);

class Renderer {
public:
    explicit Renderer(bool preview) : preview(preview) {}
    void frame(const Project &p, double t, int W, int H, Image &out);
    void reset() { pool.clear(); texts.clear(); }
    bool scrubbing = false, proxies = true;
private:
    void layer(const Project &p, const Clip &c, double t, Image &dst);
    const Image *source(const Project &p, const Clip &c, double t, int w, int h);
    struct Text { std::string key; Image im; uint64_t used = 0; };
    bool preview;
    uint64_t tick = 0;
    std::vector<std::unique_ptr<VideoReader>> pool;
    std::vector<std::string> bad;                           // files that failed to open
    std::map<int, Text> texts;
    Image work, small, cvA, cvB;
};

class Mixer {
public:
    void mix(const Project &p, int64_t pos, int n, float *out);     // 48 kHz stereo
    void reset() { readers.clear(); }
private:
    std::map<int, std::unique_ptr<AudioReader>> readers;
    std::vector<float> tmp;
};

struct ExportOpt { std::string path; int w = 1920, h = 1080, fps = 30, crf = 21; const char *preset = "veryfast"; bool audioOnly = false; };
// progress(0..1) returns false to cancel. Returns an empty string on success.
std::string exportProject(const Project &p, const ExportOpt &o, const std::function<bool(double)> &progress);
