#!/bin/bash
# Cross-compiles FFmpeg + x264 + dav1d as static libraries that run on Windows 7.
# needs: g++-mingw-w64-{i686,x86-64}-posix libz-mingw-w64-dev nasm meson ninja-build pkg-config
# usage: build-deps.sh x86|x64 <dir with source tarballs> <work dir>
set -euo pipefail
ARCH=$1; SRC=$(realpath "$2"); mkdir -p "$3"; WORK=$(realpath "$3")
JOBS=${JOBS:-$(nproc)}
if [ "$ARCH" = x86 ]; then T=i686-w64-mingw32; CPU=x86; FA=x86_32; else T=x86_64-w64-mingw32; CPU=x86_64; FA=x86_64; fi
# 0x0601 = Windows 7: headers then hide every newer API.
CF="-O2 -D_WIN32_WINNT=0x0601 -DWINVER=0x0601"
[ "$ARCH" = x86 ] && CF="$CF -march=i686 -msse2 -mfpmath=sse -mstackrealign"
P=$WORK/$ARCH/prefix; B=$WORK/$ARCH/build; mkdir -p "$P" "$B"; cd "$B"
export PKG_CONFIG_LIBDIR=$P/lib/pkgconfig
[ -d x264 ] || { mkdir x264; tar xf "$SRC"/x264_*.orig.tar.gz -C x264 --strip-components=1; }
[ -d dav1d ] || { mkdir dav1d; tar xf "$SRC"/dav1d_*.orig.tar.xz -C dav1d --strip-components=1; }
[ -d ffmpeg ] || { mkdir ffmpeg; tar xf "$SRC"/ffmpeg_*.orig.tar.xz -C ffmpeg --strip-components=1; }

if [ ! -f "$P/lib/libx264.a" ]; then (cd x264
  ./configure --host=$T --cross-prefix=$T- --prefix="$P" --enable-static --disable-cli \
    --disable-opencl --bit-depth=8 --extra-cflags="$CF"
  make -j"$JOBS"; make install); fi

if [ ! -f "$P/lib/libdav1d.a" ]; then (cd dav1d
  cat > cross.txt <<X
[binaries]
c = '$T-gcc-posix'
ar = '$T-ar'
strip = '$T-strip'
windres = '$T-windres'
pkg-config = 'pkg-config'
[built-in options]
c_args = [$(for f in $CF; do printf "'%s'," "$f"; done)]
[host_machine]
system = 'windows'
cpu_family = '$CPU'
cpu = '$CPU'
endian = 'little'
X
  meson setup b --cross-file cross.txt --prefix="$P" --libdir=lib --buildtype=release \
    --default-library=static -Denable_tools=false -Denable_tests=false
  ninja -C b -j"$JOBS" install); fi

if [ ! -f "$P/lib/libavformat.a" ]; then (cd ffmpeg
  ./configure --prefix="$P" --arch=$FA --target-os=mingw32 --cross-prefix=$T- --enable-cross-compile \
    --cc=$T-gcc-posix --pkg-config=pkg-config --pkg-config-flags=--static --extra-cflags="$CF" \
    --enable-gpl --enable-libx264 --enable-libdav1d --disable-autodetect --enable-zlib --enable-w32threads \
    --disable-programs --disable-doc --disable-debug --disable-network --disable-avdevice --disable-postproc \
    --disable-encoders --enable-encoder=libx264,aac,pcm_s16le \
    --disable-muxers --enable-muxer=mp4,ipod,wav \
    --disable-filters --enable-filter=abuffer,abuffersink,aformat,aresample,atempo,anull \
    --disable-hwaccels --disable-protocols --enable-protocol=file --disable-bsfs \
    --enable-bsf=aac_adtstoasc,extract_extradata,h264_mp4toannexb,hevc_mp4toannexb,vp9_superframe_split,av1_frame_merge
  make -j"$JOBS"; make install); fi
echo "deps ready: $P"
