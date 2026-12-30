#!/bin/bash
# Builds FeatherCut.exe.  usage: build.sh x86|x64 <work dir used by build-deps.sh>
set -euo pipefail
ARCH=$1; WORK=$(realpath "$2"); cd "$(dirname "$0")"
[ "$ARCH" = x86 ] && T=i686-w64-mingw32 || T=x86_64-w64-mingw32
P=$WORK/$ARCH/prefix; O=$WORK/$ARCH/obj; mkdir -p "$O" "$WORK/$ARCH/out"
F="-std=c++17 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 -DUNICODE -D_UNICODE -I$P/include"
L="-static -municode -mwindows -s -Wl,--major-subsystem-version=6,--minor-subsystem-version=1,--major-os-version=6,--minor-os-version=1"
# 32-bit: SSE2 is enough for any Windows 7 PC; allow 4 GB of address space on 64-bit Windows.
[ "$ARCH" = x86 ] && F="$F -march=i686 -msse2 -mfpmath=sse -mstackrealign" && L="$L -Wl,--large-address-aware"
# Only recompile what changed (any header change rebuilds everything).
NEWEST=$(ls -t src/*.h build.sh | head -1)
for f in src/*.cpp; do o=$O/$(basename "$f" .cpp).o; [ "$o" -nt "$f" ] && [ "$o" -nt "$NEWEST" ] || echo "$f"; done | xargs -r -P "$(nproc)" -I{} sh -c "$T-g++-posix $F -c {} -o $O/\$(basename {} .cpp).o"
$T-windres app.rc "$O/resources.o"
$T-g++-posix "$O"/*.o $L -L"$P/lib" -lavfilter -lavformat -lavcodec -lswresample -lswscale -lavutil -lx264 -ldav1d -lz \
  -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lshell32 -lole32 -loleaut32 -luuid -lwinmm -lbcrypt -lshlwapi -luser32 -ladvapi32 -lws2_32 -lwinhttp -lcrypt32 -o "$WORK/$ARCH/out/FeatherCut.exe"
ls -la "$WORK/$ARCH/out/FeatherCut.exe"
