#include "media.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}
static int threadCount() { return (int)std::min(std::max(std::thread::hardware_concurrency(), 1u), 4u); }

static bool openStream(const std::string &path, AVMediaType type, AVFormatContext *&fmt, AVCodecContext *&dec, AVStream *&st, bool fast) {
    if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) < 0) return false;
    if (avformat_find_stream_info(fmt, nullptr) < 0) return false;
    const AVCodec *c = nullptr;
    int i = av_find_best_stream(fmt, type, -1, -1, &c, 0);
    if (i < 0 || !c) return false;
    st = fmt->streams[i];
    for (unsigned k = 0; k < fmt->nb_streams; k++) if ((int)k != i) fmt->streams[k]->discard = AVDISCARD_ALL;
    dec = avcodec_alloc_context3(c);
    if (!dec || avcodec_parameters_to_context(dec, st->codecpar) < 0) return false;
    dec->pkt_timebase = st->time_base;
    if (type == AVMEDIA_TYPE_VIDEO) {
        dec->thread_count = threadCount();
        if (fast) { dec->skip_loop_filter = AVDISCARD_ALL; dec->flags2 |= AV_CODEC_FLAG2_FAST; }
    }
    return avcodec_open2(dec, c, nullptr) >= 0;
}
static bool isStill(AVFormatContext *f) {
    std::string n = f->iformat->name;
    return n == "image2" || (n.size() > 5 && n.compare(n.size() - 5, 5, "_pipe") == 0);
}
static int matrixRotation(const int32_t *m) {
    if (!m) return 0;
    double a = -av_display_rotation_get(m);
    return std::isnan(a) ? 0 : ((int)lround(a / 90) * 90 % 360 + 360) % 360;
}
static int streamRotation(AVStream *st) {
    size_t n = 0;
    const uint8_t *d = av_stream_get_side_data(st, AV_PKT_DATA_DISPLAYMATRIX, &n);
    return d && n >= 36 ? matrixRotation((const int32_t *)d) : 0;
}
static int exifRotation(AVFrame *f) {
    AVDictionaryEntry *e = av_dict_get(f->metadata, "Orientation", nullptr, 0);
    int o = e ? atoi(e->value) : 1;
    return o == 3 ? 180 : o == 6 ? 90 : o == 8 ? 270 : 0;
}

bool probeMedia(Media &m) {
    size_t s = m.path.find_last_of("/\\");
    m.name = s == std::string::npos ? m.path : m.path.substr(s + 1);
    m.missing = true;
    AVFormatContext *f = nullptr;
    if (avformat_open_input(&f, m.path.c_str(), nullptr, nullptr) < 0) return false;
    bool ok = avformat_find_stream_info(f, nullptr) >= 0;
    if (ok) {
        const AVCodec *vc = nullptr, *ac = nullptr;
        int v = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, &vc, 0);
        int a = av_find_best_stream(f, AVMEDIA_TYPE_AUDIO, -1, -1, &ac, 0);
        m.dur = f->duration > 0 ? f->duration / (double)AV_TIME_BASE : 0;
        m.hasA = a >= 0 && ac;
        m.hasV = v >= 0 && vc && !(f->streams[v]->disposition & AV_DISPOSITION_ATTACHED_PIC);
        m.kind = CK_AUDIO;
        if (m.hasV) {
            AVStream *st = f->streams[v];
            m.w = st->codecpar->width; m.h = st->codecpar->height;
            AVRational sar = av_guess_sample_aspect_ratio(f, st, nullptr);
            if (sar.num > 0 && sar.den > 0) m.w = std::max(2, (int)lround(m.w * av_q2d(sar)));
            AVRational r = av_guess_frame_rate(f, st, nullptr);
            m.fps = r.den ? av_q2d(r) : 0;
            m.kind = isStill(f) ? CK_IMAGE : CK_VIDEO;
            if (m.kind == CK_VIDEO && st->duration > 0 && !m.hasA) m.dur = st->duration * av_q2d(st->time_base);
            if (streamRotation(st) % 180) std::swap(m.w, m.h);
        }
        ok = (m.hasV && m.w > 0 && m.h > 0) || m.hasA;
    }
    avformat_close_input(&f);
    if (ok && m.kind == CK_IMAGE) {     // the EXIF turn is only known once decoded
        AVCodecContext *d = nullptr; AVStream *st = nullptr; AVFrame *fr = av_frame_alloc(); AVPacket *p = av_packet_alloc();
        ok = false;
        if (openStream(m.path, AVMEDIA_TYPE_VIDEO, f, d, st, false) && av_read_frame(f, p) >= 0) {
            avcodec_send_packet(d, p); avcodec_send_packet(d, nullptr);
            if (avcodec_receive_frame(d, fr) >= 0) { ok = true; if (exifRotation(fr) % 180) std::swap(m.w, m.h); }
        }
        av_frame_free(&fr); av_packet_free(&p); avcodec_free_context(&d); avformat_close_input(&f);
        m.dur = 0; m.hasA = false;
    }
    if (ok && m.kind != CK_IMAGE && m.dur <= 0) ok = false;
    m.missing = !ok;
    return ok;
}

// ---- VideoReader ----
bool VideoReader::open(const std::string &p, bool f) {
    close();
    path = p; fast = f;
    if (!openStream(p, AVMEDIA_TYPE_VIDEO, fmt, dec, st, f)) { close(); return false; }
    still = isStill(fmt);
    rot = streamRotation(st);
    t0 = fmt->start_time != AV_NOPTS_VALUE ? fmt->start_time / (double)AV_TIME_BASE : 0;
    cur = av_frame_alloc(); next = av_frame_alloc(); pkt = av_packet_alloc();
    return true;
}
void VideoReader::close() {
    av_frame_free(&cur); av_frame_free(&next); av_packet_free(&pkt);
    avcodec_free_context(&dec); avformat_close_input(&fmt);
    sws_freeContext(sws); sws = nullptr;
    have = haveNext = draining = approx = false; outT = -1;
    clearBack();
}
void VideoReader::clearBack() { for (auto &b : back) av_frame_free(&b.second); back.clear(); }
bool VideoReader::decode(AVFrame *f, double &t) {
    for (;;) {
        int r = avcodec_receive_frame(dec, f);
        if (r >= 0) {
            int64_t ts = f->best_effort_timestamp;
            t = ts == AV_NOPTS_VALUE ? (have ? curT + 0.033 : 0) : ts * av_q2d(st->time_base) - t0;
            return true;
        }
        if (r != AVERROR(EAGAIN) || draining) return false;
        for (;;) {
            r = av_read_frame(fmt, pkt);
            if (r < 0) { draining = true; avcodec_send_packet(dec, nullptr); break; }
            bool mine = pkt->stream_index == st->index;
            if (mine) avcodec_send_packet(dec, pkt);   // damaged packets are skipped
            av_packet_unref(pkt);
            if (mine) break;
        }
    }
}
bool VideoReader::seek(double t) {
    for (double back : {0.0, 1.0, 5.0, 20.0, 1e9}) {
        double s = std::max(t - back, 0.0);
        int64_t ts = (int64_t)((s + t0) / av_q2d(st->time_base));
        if (av_seek_frame(fmt, st->index, ts, AVSEEK_FLAG_BACKWARD) < 0 && av_seek_frame(fmt, st->index, 0, AVSEEK_FLAG_BYTE) < 0) continue;
        avcodec_flush_buffers(dec);
        draining = false; haveNext = false; have = false;
        if (decode(cur, curT)) {
            have = true;
            if (curT <= t + 1e-3 || s <= 0) { haveNext = decode(next, nextT); return true; }
        }
    }
    return have;
}
// Makes `cur` the frame shown at t, going backwards through the file.
bool VideoReader::stepBack(double t) {
    t = std::max(t, 0.0);
    bool covered = !back.empty() && t >= back.front().first - 1e-3 && t <= back.back().first + 1.0;
    if (!covered) {
        if (!seek(t)) return false;
        // Keep as many frames before t as fit in memory; the rest of the group is decoded again when reached.
        int bytes = av_image_get_buffer_size((AVPixelFormat)cur->format, cur->width, cur->height, 1);
        size_t cap = (size_t)std::min(std::max((fast ? 48 : 128) * 1048576 / std::max(bytes, 1), 3), 120);
        clearBack();
        auto keep = [&] {
            back.push_back({curT, av_frame_clone(cur)});
            if (back.size() > cap) { av_frame_free(&back.front().second); back.pop_front(); }
        };
        keep();
        while (haveNext && nextT <= t + 1e-3) { std::swap(cur, next); curT = nextT; haveNext = decode(next, nextT); keep(); }
    }
    while (back.size() > 1 && back.back().first > t + 1e-3) { av_frame_free(&back.back().second); back.pop_back(); }
    if (!back.back().second) return false;
    av_frame_unref(cur);
    av_frame_ref(cur, back.back().second);
    curT = back.back().first;
    haveNext = false;           // the decoder is elsewhere now
    return true;
}
const Image *VideoReader::get(double t, int w, int h, bool nearest, bool backward) {
    if (!fmt) return nullptr;
    w = std::max(w, 2); h = std::max(h, 2);
    t = std::max(t, 0.0);
    if (still) {
        if (!have) { if (!decode(cur, curT)) return nullptr; have = true; rot = exifRotation(cur); curT = 0; }
        return convert(w, h);
    }
    if (backward && !nearest) return stepBack(t) ? convert(w, h) : nullptr;
    if (!back.empty()) { clearBack(); have = false; if (!seek(t)) return nullptr; }     // was playing backwards
    if (!have && t < 1.0) { have = decode(cur, curT); if (have) haveNext = decode(next, nextT); }
    if (!have || t < curT - 1e-3 || (haveNext && t > nextT + 2.5)) { if (!seek(t)) return nullptr; }
    while (haveNext && nextT <= t + 1e-3 && !nearest) {
        std::swap(cur, next); curT = nextT;
        haveNext = decode(next, nextT);
    }
    return convert(w, h);
}
const Image *VideoReader::convert(int w, int h) {
    if (outT == curT && outW == w && outH == h) return &out;
    int sw = rot % 180 ? h : w, sh = rot % 180 ? w : h;
    AVPixelFormat pf = (AVPixelFormat)cur->format;
    bool full = cur->color_range == AVCOL_RANGE_JPEG;
    switch (pf) {   // the "J" formats are deprecated aliases for full range
        case AV_PIX_FMT_YUVJ420P: pf = AV_PIX_FMT_YUV420P; full = true; break;
        case AV_PIX_FMT_YUVJ422P: pf = AV_PIX_FMT_YUV422P; full = true; break;
        case AV_PIX_FMT_YUVJ444P: pf = AV_PIX_FMT_YUV444P; full = true; break;
        default: break;
    }
    int flags = fast ? SWS_FAST_BILINEAR : SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT;
    if (fast && sw * 2 < cur->width) flags = SWS_AREA;
    sws = sws_getCachedContext(sws, cur->width, cur->height, pf, sw, sh, AV_PIX_FMT_BGRA, flags, nullptr, nullptr, nullptr);
    if (!sws) return nullptr;
    int cs = cur->colorspace == AVCOL_SPC_BT709 || (cur->colorspace == AVCOL_SPC_UNSPECIFIED && cur->height >= 720) ? SWS_CS_ITU709
           : cur->colorspace == AVCOL_SPC_BT2020_NCL ? SWS_CS_BT2020 : SWS_CS_ITU601;
    sws_setColorspaceDetails(sws, sws_getCoefficients(cs), full, sws_getCoefficients(SWS_CS_ITU709), 1, 0, 1 << 16, 1 << 16);
    Image &d = rot ? tmp : out;
    d.create(sw, sh);
    uint8_t *dp[4] = {d.px}; int ds[4] = {d.stride};
    sws_scale(sws, cur->data, cur->linesize, 0, cur->height, dp, ds);
    const AVPixFmtDescriptor *pd = av_pix_fmt_desc_get(pf);
    d.alpha = pd && (pd->flags & (AV_PIX_FMT_FLAG_ALPHA | AV_PIX_FMT_FLAG_PAL));
    if (rot) {
        bool a = d.alpha;
        out.create(w, h);
        out.alpha = a;
        for (int y = 0; y < h; y++) {
            uint32_t *o = (uint32_t *)out.row(y);
            for (int x = 0; x < w; x++) {
                int sx = rot == 90 ? y : rot == 180 ? w - 1 - x : sw - 1 - y;
                int sy = rot == 90 ? sh - 1 - x : rot == 180 ? h - 1 - y : x;
                o[x] = ((const uint32_t *)tmp.row(sy))[sx];
            }
        }
    }
    outT = curT; outW = w; outH = h;
    return &out;
}

// ---- AudioReader ----
bool AudioReader::open(const std::string &p, float s, bool rev) {
    close();
    path = p; speed = s; reverse = rev;
    if (rev) {
        fwd = std::make_unique<AudioReader>();
        if (!fwd->open(p, 1)) { fwd.reset(); return false; }
        of = av_frame_alloc();
        return true;
    }
    if (!openStream(p, AVMEDIA_TYPE_AUDIO, fmt, dec, st, false)) { close(); return false; }
    t0 = fmt->start_time != AV_NOPTS_VALUE ? fmt->start_time / (double)AV_TIME_BASE : 0;
    fr = av_frame_alloc(); of = av_frame_alloc(); pkt = av_packet_alloc();
    return true;
}
void AudioReader::close() {
    av_frame_free(&fr); av_frame_free(&of); av_packet_free(&pkt);
    avfilter_graph_free(&g); src = sink = nullptr;
    avcodec_free_context(&dec); avformat_close_input(&fmt);
    fifo.clear(); rd = 0; nextPos = -1; eof = false;
    fwd.reset();
}
bool AudioReader::seek(double t) {
    t = std::max(t, 0.0);
    if (fwd) {
        avfilter_graph_free(&g); src = sink = nullptr;
        fifo.clear(); rd = 0; eof = false; revT = t;
        return true;
    }
    if (!fmt) return false;
    int64_t ts = (int64_t)((std::max(t - 0.1, 0.0) + t0) / av_q2d(st->time_base));
    if (av_seek_frame(fmt, st->index, ts, AVSEEK_FLAG_BACKWARD) < 0) av_seek_frame(fmt, st->index, 0, AVSEEK_FLAG_BYTE);
    avcodec_flush_buffers(dec);
    avfilter_graph_free(&g); src = sink = nullptr;
    fifo.clear(); rd = 0; eof = false; skipTo = t;
    return true;
}
bool AudioReader::graph(AVFrame *f) {
    avfilter_graph_free(&g);
    g = avfilter_graph_alloc();
    g->nb_threads = 1;
    AVChannelLayout cl{};
    if (f->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) av_channel_layout_default(&cl, f->ch_layout.nb_channels);
    else av_channel_layout_copy(&cl, &f->ch_layout);
    char lay[128], a[320];
    av_channel_layout_describe(&cl, lay, sizeof lay);
    av_channel_layout_uninit(&cl);
    snprintf(a, sizeof a, "sample_rate=%d:sample_fmt=%s:channel_layout=%s:time_base=1/%d", f->sample_rate, av_get_sample_fmt_name((AVSampleFormat)f->format), lay, f->sample_rate);
    if (avfilter_graph_create_filter(&src, avfilter_get_by_name("abuffer"), "in", a, nullptr, g) < 0) return false;
    if (avfilter_graph_create_filter(&sink, avfilter_get_by_name("abuffersink"), "out", nullptr, nullptr, g) < 0) return false;
    std::string d = "aresample=48000,aformat=sample_fmts=flt:channel_layouts=stereo";
    float s = speed;
    if (fabsf(s - 1) > 1e-3f) {
        while (s < 0.5f) { d += ",atempo=0.5"; s /= 0.5f; }
        while (s > 2.0f) { d += ",atempo=2.0"; s /= 2.0f; }
        char b[40]; snprintf(b, sizeof b, ",atempo=%.5f", s); d += b;
    }
    d += ",aformat=sample_fmts=flt:channel_layouts=stereo";
    AVFilterInOut *in = avfilter_inout_alloc(), *out = avfilter_inout_alloc();
    out->name = av_strdup("in"); out->filter_ctx = src; out->pad_idx = 0; out->next = nullptr;
    in->name = av_strdup("out"); in->filter_ctx = sink; in->pad_idx = 0; in->next = nullptr;
    int r = avfilter_graph_parse_ptr(g, d.c_str(), &in, &out, nullptr);
    avfilter_inout_free(&in); avfilter_inout_free(&out);
    if (r < 0 || avfilter_graph_config(g, nullptr) < 0) return false;
    gRate = f->sample_rate; gFmt = f->format; gCh = f->ch_layout.nb_channels;
    return true;
}
void AudioReader::drain() {
    while (sink && av_buffersink_get_frame(sink, of) >= 0) {
        const float *s = (const float *)of->data[0];
        fifo.insert(fifo.end(), s, s + (size_t)of->nb_samples * 2);
        av_frame_unref(of);
    }
}
// Reads the second before revT, turns it round and feeds it to the speed filter.
bool AudioReader::fillReverse() {
    if (revT <= 1e-6) {
        eof = true;
        if (src && av_buffersrc_add_frame(src, nullptr) >= 0) drain();
        return true;
    }
    int n = (int)llround(std::min(revT, 1.0) * 48000);
    if (n < 1) { revT = 0; return true; }
    double from = revT - n / 48000.0;
    std::vector<float> b((size_t)n * 2, 0.f);
    fwd->seek(from);
    fwd->read(b.data(), n);         // a short read past the end stays silent
    revT = from;
    AVFrame *f = av_frame_alloc();
    f->format = AV_SAMPLE_FMT_FLT; f->sample_rate = 48000; f->nb_samples = n;
    av_channel_layout_default(&f->ch_layout, 2);
    bool ok = av_frame_get_buffer(f, 0) >= 0;
    if (ok) {
        float *d = (float *)f->data[0];
        for (int i = 0; i < n; i++) { d[i * 2] = b[(size_t)(n - 1 - i) * 2]; d[i * 2 + 1] = b[(size_t)(n - 1 - i) * 2 + 1]; }
        ok = push(f);
    }
    av_frame_free(&f);
    if (!ok) eof = true;
    return ok;
}
bool AudioReader::push(AVFrame *f) {
    if (!g || gRate != f->sample_rate || gFmt != f->format || gCh != f->ch_layout.nb_channels) if (!graph(f)) return false;
    f->pts = AV_NOPTS_VALUE;
    if (av_buffersrc_add_frame(src, f) >= 0) drain();
    return true;
}
bool AudioReader::fill() {
    if (eof) return false;
    if (fwd) return fillReverse();
    int r = avcodec_receive_frame(dec, fr);
    if (r == AVERROR(EAGAIN)) {
        for (;;) {
            if (av_read_frame(fmt, pkt) < 0) { avcodec_send_packet(dec, nullptr); break; }
            bool mine = pkt->stream_index == st->index;
            if (mine) avcodec_send_packet(dec, pkt);
            av_packet_unref(pkt);
            if (mine) break;
        }
        return true;
    }
    if (r < 0) {
        eof = true;
        if (src) { if (av_buffersrc_add_frame(src, nullptr) >= 0) drain(); }
        return true;
    }
    if (skipTo >= 0) {      // line up exactly with the requested start
        double t = fr->best_effort_timestamp == AV_NOPTS_VALUE ? skipTo : fr->best_effort_timestamp * av_q2d(st->time_base) - t0;
        int64_t drop = llround((skipTo - t) * fr->sample_rate);
        if (drop >= fr->nb_samples) { av_frame_unref(fr); return true; }
        if (drop > 0) {
            bool planar = av_sample_fmt_is_planar((AVSampleFormat)fr->format);
            int bps = av_get_bytes_per_sample((AVSampleFormat)fr->format), ch = fr->ch_layout.nb_channels;
            size_t off = (size_t)drop * bps * (planar ? 1 : ch), len = (size_t)(fr->nb_samples - drop) * bps * (planar ? 1 : ch);
            av_frame_make_writable(fr);
            for (int i = 0; i < (planar ? ch : 1); i++) memmove(fr->extended_data[i], fr->extended_data[i] + off, len);
            fr->nb_samples -= (int)drop;
        } else if (drop < 0) {
            size_t pad = (size_t)std::min(-drop * 48000.0 / fr->sample_rate / speed, 48000.0 * 600);
            fifo.insert(fifo.end(), pad * 2, 0.f);
        }
        skipTo = -1;
    }
    bool ok = push(fr);
    if (!ok) eof = true;
    av_frame_unref(fr);
    return ok;
}
int AudioReader::read(float *dst, int n) {
    if (!fmt && !fwd) return 0;
    while ((fifo.size() - rd) / 2 < (size_t)n && fill()) {}
    int m = (int)std::min<size_t>(n, (fifo.size() - rd) / 2);
    std::copy_n(fifo.begin() + rd, (size_t)m * 2, dst);
    rd += (size_t)m * 2;
    if (rd > 1 << 16) { fifo.erase(fifo.begin(), fifo.begin() + rd); rd = 0; }
    return m;
}

// ---- Writer ----
Writer::~Writer() {
    if (fmt && fmt->pb) avio_closep(&fmt->pb);
    avcodec_free_context(&vc); avcodec_free_context(&ac);
    av_frame_free(&vf); av_frame_free(&af); av_packet_free(&pkt);
    sws_freeContext(sws); avformat_free_context(fmt);
}
bool Writer::open(const std::string &path, const Opt &o, std::string &err) {
    if (avformat_alloc_output_context2(&fmt, nullptr, o.video ? "mp4" : "ipod", path.c_str()) < 0) { err = "Cannot create the output format."; return false; }
    pkt = av_packet_alloc();
    if (o.video) {
        vc = avcodec_alloc_context3(avcodec_find_encoder_by_name("libx264"));
        vc->width = o.w; vc->height = o.h; vc->pix_fmt = AV_PIX_FMT_YUV420P;
        vc->time_base = {1, o.fps}; vc->framerate = {o.fps, 1};
        vc->gop_size = o.gop ? o.gop : o.fps * 4;
        vc->thread_count = o.threads;
        vc->colorspace = AVCOL_SPC_BT709; vc->color_primaries = AVCOL_PRI_BT709; vc->color_trc = AVCOL_TRC_BT709; vc->color_range = AVCOL_RANGE_MPEG;
        vc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        av_opt_set(vc->priv_data, "preset", o.preset, 0);
        if (o.tune) av_opt_set(vc->priv_data, "tune", o.tune, 0);
        av_opt_set_double(vc->priv_data, "crf", o.crf, 0);
        if (avcodec_open2(vc, nullptr, nullptr) < 0) { err = "The H.264 encoder could not start (not enough memory?)."; return false; }
        vs = avformat_new_stream(fmt, nullptr);
        vs->time_base = vc->time_base; vs->avg_frame_rate = vc->framerate;
        avcodec_parameters_from_context(vs->codecpar, vc);
        vf = av_frame_alloc(); vf->format = vc->pix_fmt; vf->width = o.w; vf->height = o.h;
        if (av_frame_get_buffer(vf, 0) < 0) { err = "Not enough memory."; return false; }
        sws = sws_getContext(o.w, o.h, AV_PIX_FMT_BGRA, o.w, o.h, AV_PIX_FMT_YUV420P, SWS_BILINEAR, nullptr, nullptr, nullptr);
        sws_setColorspaceDetails(sws, sws_getCoefficients(SWS_CS_ITU709), 1, sws_getCoefficients(SWS_CS_ITU709), 0, 0, 1 << 16, 1 << 16);
    }
    if (o.audio) {
        ac = avcodec_alloc_context3(avcodec_find_encoder(AV_CODEC_ID_AAC));
        ac->sample_rate = 48000; ac->sample_fmt = AV_SAMPLE_FMT_FLTP; ac->bit_rate = 192000;
        av_channel_layout_default(&ac->ch_layout, 2);
        ac->time_base = {1, 48000};
        ac->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        if (avcodec_open2(ac, nullptr, nullptr) < 0) { err = "The AAC encoder could not start."; return false; }
        as = avformat_new_stream(fmt, nullptr);
        as->time_base = ac->time_base;
        avcodec_parameters_from_context(as->codecpar, ac);
        af = av_frame_alloc(); af->format = ac->sample_fmt; af->nb_samples = ac->frame_size; af->sample_rate = 48000;
        av_channel_layout_copy(&af->ch_layout, &ac->ch_layout);
        av_frame_get_buffer(af, 0);
    }
    if (avio_open(&fmt->pb, path.c_str(), AVIO_FLAG_WRITE) < 0) { err = "Cannot write to this location. Is the file open in another program?"; return false; }
    AVDictionary *d = nullptr;
    av_dict_set(&d, "movflags", "+faststart", 0);
    int r = avformat_write_header(fmt, &d);
    av_dict_free(&d);
    if (r < 0) { err = "Cannot write the file header."; return false; }
    header = true;
    return true;
}
bool Writer::encode(AVCodecContext *c, AVStream *s, AVFrame *f) {
    if (avcodec_send_frame(c, f) < 0) return false;
    for (;;) {
        int r = avcodec_receive_packet(c, pkt);
        if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return true;
        if (r < 0) return false;
        av_packet_rescale_ts(pkt, c->time_base, s->time_base);
        pkt->stream_index = s->index;
        if (c == vc && !pkt->duration) pkt->duration = av_rescale_q(1, c->time_base, s->time_base);
        if (av_interleaved_write_frame(fmt, pkt) < 0) return false;    // disk full, drive removed
    }
}
bool Writer::video(const Image &im) {
    if (av_frame_make_writable(vf) < 0) return false;
    const uint8_t *sp[4] = {im.px}; int ss[4] = {im.stride};
    sws_scale(sws, sp, ss, 0, im.h, vf->data, vf->linesize);
    vf->pts = vn++;
    return encode(vc, vs, vf);
}
bool Writer::audioFrame(int n) {
    if (av_frame_make_writable(af) < 0) return false;
    float *l = (float *)af->data[0], *r = (float *)af->data[1];
    for (int i = 0; i < ac->frame_size; i++) { l[i] = i < n ? buf[i * 2] : 0; r[i] = i < n ? buf[i * 2 + 1] : 0; }
    af->pts = an; an += ac->frame_size;
    buf.erase(buf.begin(), buf.begin() + (size_t)n * 2);
    return encode(ac, as, af);
}
bool Writer::audio(const float *s, int n) {
    buf.insert(buf.end(), s, s + (size_t)n * 2);
    while ((int)buf.size() / 2 >= ac->frame_size) if (!audioFrame(ac->frame_size)) return false;
    return true;
}
bool Writer::finish() {
    if (!header) return false;
    bool ok = true;
    if (ac) { if (!buf.empty()) ok = audioFrame((int)buf.size() / 2); ok = encode(ac, as, nullptr) && ok; }
    if (vc) ok = encode(vc, vs, nullptr) && ok;
    ok = av_write_trailer(fmt) >= 0 && ok;
    ok = avio_closep(&fmt->pb) >= 0 && ok;
    header = false;
    return ok;
}
