# FeatherCut

A light, offline video editor for Windows 7 and later. It is a single native `.exe` (about 19 MB) with nothing to install: no .NET, no browser engine, no graphics card needed, no account.

## Use it

Unzip and run `FeatherCut.exe` on 32-bit or older PCs, or `FeatherCut-64bit.exe` on 64-bit Windows (faster exports). Not sure which? The 32-bit one runs everywhere.

1. Press **Import**, or drop files on the window.
2. Drag clips to the timeline. **S** splits, **Del** deletes, drag the ends to trim.
3. Press **Export**.

| | |
| --- | --- |
| Timeline | Any number of video, picture, text and sound tracks; snapping; automatic gap closing; undo |
| Clips | Size, position, rotation, crop, opacity, speed 0.1x to 10x with natural pitch, flip, blurred background, keyframes |
| Look | 13 filters, colour controls, 9 effects, 9 transitions, green screen |
| Text | 8 styles, any installed font, outline, shadow, box, animations, `.srt` subtitles; Arabic and Urdu are joined and ordered correctly |
| Sound | Volume, fades, waveforms, separate audio from video |
| Formats | Reads nearly everything (H.264, HEVC, VP9, AV1, MP3, PNG...). Writes MP4 (H.264 + AAC), M4A, PNG frames |
| Shapes | 16:9, 9:16, 1:1, 4:5, 4:3, 21:9 |

### On a slow computer

- Videos larger than about 1000x600 get a small background copy for smooth preview. Exports always use the original. Copies unused for 30 days are deleted. Turn this off in the menu.
- Set the preview to **Fast** below the picture.
- Export at **720p** with **Fastest** encoding.

### Not included

Auto captions, AI tools, stock music, reverse playback, voice recording and cloud storage.

## Build

Cross-compiled on Ubuntu 24.04:

```bash
sudo apt-get install g++-mingw-w64-{i686,x86-64}-posix libz-mingw-w64-dev nasm meson ninja-build pkg-config dpkg-dev
mkdir -p work/src && (cd work/src && apt-get source --download-only ffmpeg x264 dav1d)   # needs deb-src enabled
./build-deps.sh x86 work/src work     # once per architecture: x86 or x64
./build.sh x86 work                   # -> work/x86/out/FeatherCut.exe
```

Tests (`tests/engine.py` needs Wine, ffmpeg and an X display):

```bash
g++ -std=c++17 -fsanitize=address,undefined tests/model_test.cpp src/model.cpp && ./a.out
tests/media.sh work/media
python3 tests/engine.py work/x86/out/FeatherCut.exe work/media work/out
```

| File | Contents |
| --- | --- |
| `src/model.*` | Project, editing rules, file format |
| `src/media.*` | FFmpeg reading and writing |
| `src/render.*` | Compositor, effects, audio mixer, export |
| `src/player.*` | Realtime preview, background thumbnails and proxies |
| `src/win.*` | Text drawing and Windows helpers |
| `src/ui.*`, `app.*`, `panels.cpp`, `timeline.cpp`, `main.cpp` | Interface |

Command line: `FeatherCut.exe --render project.fcut out.mp4 [height]`

## Licence

GNU GPL version 2 or later (see `LICENSE`), because it includes x264 and FFmpeg built with GPL parts. It also contains dav1d (BSD 2-Clause) and zlib. If you share the program, share this source with it.
