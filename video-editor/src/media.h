// FFmpeg wrappers: frame-accurate video reading, audio reading, MP4 writing.
#pragma once
#include "model.h"
#include <deque>
struct AVFormatContext; struct AVCodecContext; struct AVFrame; struct AVPacket; struct AVStream;
struct SwsContext; struct AVFilterGraph; struct AVFilterContext;

bool probeMedia(Media &m);          // fills kind, size, duration... from m.path

class VideoReader {
public:
    ~VideoReader() { close(); }
    bool open(const std::string &path, bool fast);   // fast = preview quality
    void close();
    // Frame shown at time t, scaled to w x h. nearest = accept the closest keyframe (for scrubbing).
    // backward = later calls will ask for earlier times: decoded frames are kept so each group is decoded once or twice, not per frame.
    const Image *get(double t, int w, int h, bool nearest = false, bool backward = false);
    double pos() const { return have ? curT : -1; }
    std::string path;
    uint64_t used = 0;              // for the pool
private:
    bool decode(AVFrame *f, double &t);
    bool seek(double t);
    bool stepBack(double t);
    const Image *convert(int w, int h);
    std::deque<std::pair<double, AVFrame *>> back;     // ascending times, for backward play
    void clearBack();
    AVFormatContext *fmt = nullptr; AVCodecContext *dec = nullptr; AVStream *st = nullptr;
    AVFrame *cur = nullptr, *next = nullptr; AVPacket *pkt = nullptr; SwsContext *sws = nullptr;
    bool fast = false, still = false, have = false, haveNext = false, draining = false, approx = false;
    double curT = 0, nextT = 0, t0 = 0;
    int rot = 0;
    Image out, tmp; double outT = -1; int outW = 0, outH = 0;
};

class AudioReader {                 // 48 kHz stereo float, with pitch-preserving speed
public:
    ~AudioReader() { close(); }
    bool open(const std::string &path, float speed, bool reverse = false);
    void close();
    bool seek(double srcT);         // reversed: sound continues from srcT towards 0
    int read(float *dst, int n);    // returns frames read; fewer than n only at the end
    std::string path; float speed = 1; bool reverse = false; int64_t nextPos = -1;
private:
    bool fill();
    bool fillReverse();
    bool push(AVFrame *f);
    std::unique_ptr<AudioReader> fwd; double revT = 0;  // plain-speed reader feeding a reversed one
    bool graph(AVFrame *f);
    void drain();
    AVFormatContext *fmt = nullptr; AVCodecContext *dec = nullptr; AVStream *st = nullptr;
    AVFrame *fr = nullptr, *of = nullptr; AVPacket *pkt = nullptr;
    AVFilterGraph *g = nullptr; AVFilterContext *src = nullptr, *sink = nullptr;
    int gRate = 0, gFmt = 0, gCh = 0;
    bool eof = false; double skipTo = -1, t0 = 0;
    std::vector<float> fifo; size_t rd = 0;
};

class Writer {
public:
    ~Writer();
    struct Opt { int w = 0, h = 0, fps = 30, crf = 20, gop = 0, threads = 0; const char *preset = "veryfast", *tune = nullptr; bool video = true, audio = true; };
    bool open(const std::string &path, const Opt &o, std::string &err);
    bool video(const Image &im);
    bool audio(const float *s, int n);
    bool finish();
private:
    bool encode(AVCodecContext *c, AVStream *s, AVFrame *f);
    bool audioFrame(int n);
    AVFormatContext *fmt = nullptr; AVCodecContext *vc = nullptr, *ac = nullptr; AVStream *vs = nullptr, *as = nullptr;
    AVFrame *vf = nullptr, *af = nullptr; AVPacket *pkt = nullptr; SwsContext *sws = nullptr;
    int64_t vn = 0, an = 0; std::vector<float> buf; bool header = false;
};
