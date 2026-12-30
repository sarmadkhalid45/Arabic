#!/bin/bash
# Fetches the caption engine (Vosk) and its small English model.  usage: get-captions.sh <new output folder>
# Put the resulting "captions" folder next to FeatherCut.exe.  Needs curl, unzip and mingw's strip.
set -euo pipefail
OUT=$1/captions; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$OUT/English" "$OUT/engine32" "$OUT/engine64"
get() { curl -fsSL -o "$T/$1" "$2"; echo "$3  $T/$1" | sha256sum -c --quiet; }
wheel() { curl -fsSL "https://pypi.org/pypi/vosk/$1/json" | grep -o "https://[^\"]*$2.whl"; }
get w32.zip "$(wheel 0.3.44 win32)" 93895a51b8bd7b4c780eef05a3d99bf2af03f02fe5f4e4bba3da17bd0fd69138
get w64.zip "$(wheel 0.3.45 win_amd64)" 6994ddc68556c7e5730c3b6f6bad13320e3519b13ce3ed2aa25a86724e7c10ac
get model.zip https://repo1.maven.org/maven2/com/alphacephei/vosk-model-en/0.3.45/vosk-model-en-0.3.45.aar 8a5792fccaf873b4745dbd1b3fe19d8a77a15898e806674020eea820424771cd
unzip -qoj "$T/w32.zip" 'vosk/*.dll' -d "$OUT/engine32"; unzip -qoj "$T/w64.zip" 'vosk/*.dll' -d "$OUT/engine64"
i686-w64-mingw32-strip "$OUT"/engine32/*.dll; x86_64-w64-mingw32-strip "$OUT"/engine64/*.dll
unzip -qo "$T/model.zip" 'assets/model-en-us/*' -d "$T/m"; cp -r "$T"/m/assets/model-en-us/* "$OUT/English/"
cat > "$OUT/LICENSE.txt" <<'EOT'
The speech engine (Vosk, with Kaldi) and the English model are (c) Alpha Cephei Inc. and contributors,
licensed under the Apache License 2.0: https://www.apache.org/licenses/LICENSE-2.0
Source: https://github.com/alphacep/vosk-api
libstdc++, libgcc (GPL 3 with the GCC Runtime Library Exception) and winpthreads (MIT) belong to the engine.
EOT
[ -f /usr/share/common-licenses/Apache-2.0 ] && cat /usr/share/common-licenses/Apache-2.0 >> "$OUT/LICENSE.txt"
echo "ready: $OUT"
