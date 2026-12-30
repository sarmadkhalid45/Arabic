"""End-to-end engine checks: renders projects with the real exe (under Wine) and inspects the output with ffmpeg.
usage: engine.py <FeatherCut.exe> <media dir> <out dir>     (media made by tests/media.sh)"""
import concurrent.futures as cf, math, os, struct, subprocess, sys
exe, M, O = (os.path.abspath(p) for p in sys.argv[1:4])
os.makedirs(O, exist_ok=True)
W = lambda p: "Z:" + p.replace("/", "\\")
esc = lambda s: s.replace("\\", "\\\\").replace("\n", "\\n")

def render(name, media, tracks, w=320, h=180, fps=30, ext="mp4", height=None):
    s = f"FEATHERCUT 1\nw={w}\nh={h}\nfps={fps}\nnextId=100\nmagnet=0\n"
    for i, f in enumerate(media): s += f"[media]\nid={i+1}\npath={esc(W(os.path.join(M, f)))}\n"
    n = 10
    for tr in tracks:
        s += f"[track]\naudio={int(tr.get('audio', 0))}\nmuted={int(tr.get('muted', 0))}\n"
        for c in tr["clips"]:
            keys = c.pop("keys", []); s += f"[clip]\nid={n}\n"; n += 1
            for k, v in c.items(): s += f"{k}={esc(v) if isinstance(v, str) else v}\n"
            for k in keys: s += "key=" + ",".join(map(str, k)) + "\n"
    p = f"{O}/{name}.fcut"; open(p, "w", encoding="utf8").write(s)
    out = f"{O}/{name}.{ext}"
    r = subprocess.run(["wine", exe, "--render", W(p), W(out)] + ([str(height)] if height else []), capture_output=True, text=True, timeout=100)
    assert r.returncode == 0, f"{name}: exit {r.returncode} {r.stderr[-300:]}"
    return out
def raw(f, *a): return subprocess.run(["ffmpeg", "-v", "error", "-i", f, *a, "-"], capture_output=True, check=True).stdout
def luma(f):    # mean luma of the centre 16x16 of each frame
    d = raw(f, "-vf", "crop=16:16,format=gray,scale=1:1:flags=area", "-f", "rawvideo"); return list(d)
def pixels(f, t, w, h):
    d = raw(f, "-ss", str(t), "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24"); return lambda x, y: tuple(d[(y*w+x)*3:(y*w+x)*3+3])
def pcm(f):
    d = raw(f, "-f", "s16le", "-ac", "1", "-ar", "48000"); return struct.unpack(f"<{len(d)//2}h", d)
rms = lambda s: math.sqrt(sum(x*x for x in s) / max(1, len(s)))
def freq(s): return sum(1 for a, b in zip(s, s[1:]) if a < 0 <= b) * 48000 / len(s)
near = lambda a, b, t=14: all(abs(x-y) <= t for x, y in zip(a, b))

def t_frames():     # frame n of the source has luma 20+n, so every edit can be checked to the frame
    f = render("frames", ["ramp.mp4"], [{"clips": [
        dict(kind=0, media=1, start=0, dur=1, **{"in": 0}), dict(kind=0, media=1, start=1, dur=1, **{"in": 3.5}),
        dict(kind=0, media=1, start=2, dur=1, **{"in": 1}), dict(kind=0, media=1, start=3, dur=1, speed=2, **{"in": 2})]}])
    y = luma(f); assert len(y) == 120, len(y)
    want = [20+i for i in range(30)] + [125+i for i in range(30)] + [50+i for i in range(30)] + [80+2*i for i in range(30)]
    bad = [(i, a, b) for i, (a, b) in enumerate(zip(y, want)) if abs(a-b) > 1]; assert not bad, bad[:8]
def t_audio():
    f = render("audio", ["hd.mp4", "b.mkv", "music.mp3"], [
        {"clips": [dict(kind=0, media=1, start=0, dur=2, volume=0.5)]},
        {"audio": 1, "clips": [dict(kind=2, media=2, start=3, dur=2, speed=2), dict(kind=2, media=3, start=6, dur=2, fadeIn=1, **{"in": 5})]}], ext="m4a")
    s = pcm(f); sec = lambda a, b: s[int(a*48000):int(b*48000)]
    assert abs(len(s)/48000 - 8) < 0.06, len(s)/48000
    assert abs(freq(sec(.5, 1.5)) - 440) < 3, freq(sec(.5, 1.5))
    assert rms(sec(2.1, 2.9)) < 5
    assert abs(freq(sec(3.3, 4.7)) - 880) < 12, ("pitch must survive 2x speed", freq(sec(3.3, 4.7)))
    on = next(i for i in range(int(2.5*48000), len(s)) if abs(s[i]) > 200) / 48000; assert abs(on - 3) < 0.03, on
    assert rms(sec(6.1, 6.2)) < rms(sec(7.2, 7.8)) * 0.35
def t_layers():
    f = render("layers", ["green.mp4", "logo.png", "ramp.mp4"], [
        {"clips": [dict(kind=0, media=3, start=0, dur=2, **{"in": 1})]},
        {"clips": [dict(kind=0, media=1, start=0, dur=2, chroma=1)]},
        {"clips": [dict(kind=1, media=2, start=0, dur=2, scale=0.5, x=-0.25, y=-0.25)]}])
    p = pixels(f, 1, 320, 180)
    assert near(p(160, 90), (235, 10, 10), 40), p(160, 90)              # red square kept
    g = p(290, 150); assert max(g) - min(g) < 8, ("green removed", g)
    assert near(p(80, 45), (255, 255, 0), 30), p(80, 45)                # opaque part of the logo
    c = p(26, 8); assert c[2] > c[0] + 25, ("half transparent blue", c)
def t_transform():
    f = render("transform", ["logo.png", "green.mp4"], [{"clips": [dict(kind=0, media=2, start=0, dur=2)]},
        {"clips": [dict(kind=1, media=1, start=0, dur=2, keys=[(0, -.3, 0, .3, 0, 1), (2, .3, 0, .3, 90, 1)])]}])
    a, b = pixels(f, 0.0, 320, 180), pixels(f, 1.95, 320, 180)
    assert near(a(64, 90), (255, 255, 0), 30), a(64, 90); assert near(b(256, 90), (255, 255, 0), 30), b(256, 90)
    assert near(a(256, 90), (0, 255, 0), 40), a(256, 90)
def t_transitions():
    cl = [dict(kind=0, media=1, start=0, dur=1, **{"in": 0.5})] + [dict(kind=0, media=1, start=i, dur=1, trans=i, transDur=.6, **{"in": (i*1.7) % 4}) for i in range(1, 10)]
    f = render("transitions", ["ramp.mp4"], [{"clips": cl}]); y = luma(f); assert len(y) == 300
    assert y[60] < 40 or y[69] < 40, y[60:75]           # fade through black gets dark
    assert max(y[90:110]) > 215, y[90:110]              # fade through white gets bright
def t_text():
    f = render("text", ["ramp.mp4"], [{"clips": [dict(kind=0, media=1, start=0, dur=3)]}, {"clips": [
        dict(kind=3, start=0, dur=1, text="Hello\nWorld", fontSize=.2), dict(kind=3, start=1, dur=1, text="السلام علیکم", fontSize=.25, font="DejaVu Sans"),
        dict(kind=3, start=2, dur=1, text="Typing", animIn=9, animInDur=.9, boxAlpha=.8, boxColor=0xFF0000)]}], w=640, h=360)
    for t in (.5, 1.5, 2.9):
        d = raw(f, "-ss", str(t), "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "gray"); assert sum(v > 235 for v in d) > 800, (t, sum(v > 235 for v in d))
def t_look():
    k = [dict(kind=0, media=1, start=i*.2, dur=.2, filter=i % 14, effect=i % 10, effectAmt=.7, blurBg=i % 2, vignette=.3, rot=i*3, cropL=.1) for i in range(20)]
    f = render("look", ["tall.mp4"], [{"clips": k}], w=640, h=360); assert len(luma(f)) == 120
def t_formats():
    f = render("vertical", ["hd.mp4", "tall.mp4"], [{"clips": [dict(kind=0, media=1, start=0, dur=.5, blurBg=1), dict(kind=0, media=2, start=.5, dur=.5)]}], w=1080, h=1920, height=480)
    r = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height,codec_name,pix_fmt,r_frame_rate,color_space", "-of", "csv=p=0", f], capture_output=True, text=True).stdout
    assert "480,854" in r.replace("852", "854") and "yuv420p" in r and "h264" in r and "aac" in r and "bt709" in r, r
def t_reverse():
    r = lambda **k: dict(kind=0, media=1, reverse=1, **k)
    f = render("reverse", ["ramp.mp4"], [{"clips": [r(start=0, dur=2, **{"in": 1}), r(start=2, dur=1, speed=2, **{"in": 3}), dict(kind=0, media=1, start=3, dur=1, **{"in": 1})]}])
    y = luma(f); want = [20+89-i for i in range(60)] + [20+149-2*i for i in range(30)] + [50+i for i in range(30)]
    bad = [(i, a, b) for i, (a, b) in enumerate(zip(y, want)) if abs(a-b) > 2]; assert len(y) == 120 and not bad, bad[:8]
def t_reverse_sound():      # chirp.wav: 300 Hz, then 1200 Hz from 2 s on
    for sp in (1, 2):
        f = render(f"revsound{sp}", ["chirp.wav"], [{"clips": []}, {"audio": 1, "clips": [dict(kind=2, media=1, start=0, dur=4/sp, speed=sp, reverse=1)]}], ext="m4a"); s = pcm(f)
        a, b = s[int(.3*48000/sp):int(1.7*48000/sp)], s[int(2.3*48000/sp):int(3.7*48000/sp)]
        assert abs(freq(a) - 1200) < 15 and abs(freq(b) - 300) < 6, (sp, freq(a), freq(b)); assert min(rms(a[i:i+2400]) for i in range(0, len(a)-2400, 2400)) > 0.8 * rms(a)
def t_unicode():
    f = render("ویڈیو é", ["میری ویڈیو é.mp4"], [{"clips": [dict(kind=0, media=1, start=0, dur=1)]}]); assert len(luma(f)) == 30
def t_rotated():    # phone video: stored sideways with a rotation flag, red at the top when upright
    f = render("rotated", ["phone.mp4"], [{"clips": [dict(kind=0, media=1, start=0, dur=1)]}], w=180, h=320)
    p = pixels(f, 0.5, 180, 320); assert near(p(90, 40), (255, 0, 0), 40) and near(p(90, 280), (0, 0, 255), 40), (p(90, 40), p(90, 280))
def t_codecs():
    fs = ["c_hevc.mp4", "c_vp9.webm", "c_av1.mkv", "c_mpeg4.avi", "c_wmv.wmv", "c_gif.gif", "c_mjpeg.mov", "c_10bit.mkv", "c_jpg.jpg", "c_webp.webp"]
    f = render("codecs", fs, [{"clips": [dict(kind=1 if i > 7 else 0, media=i+1, start=i*.5, dur=.5) for i in range(len(fs))]}])
    for i, n in enumerate(fs): c = pixels(f, i*.5+.25, 320, 180)(160, 90); assert near(c, (230, 120, 30), 26), (n, c)
tests = {k[2:]: v for k, v in globals().items() if k.startswith("t_")}
bad = 0
with cf.ThreadPoolExecutor(3) as ex:
    fs = {n: ex.submit(f) for n, f in tests.items()}
    for n, f in fs.items():
        try: f.result(); print("ok  ", n)
        except Exception as e: bad += 1; print("FAIL", n, type(e).__name__, str(e)[:600])
sys.exit(bad > 0)
