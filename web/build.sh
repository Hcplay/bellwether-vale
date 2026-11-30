#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=dist
mkdir -p "$out"
native=app/src/main/cpp
sources=()
for source in "$native"/*.cpp; do
    [[ "$source" == */JniBridge.cpp ]] || sources+=("$source")
done
"${EMXX:-em++}" -std=c++17 -O3 -DNDEBUG -I"$native" -Iweb/compat \
    web/bridge.cpp "${sources[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_ES6=1 \
    -sEXPORT_NAME=createVale -sENVIRONMENT=web -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sEXPORTED_RUNTIME_METHODS=FS,HEAPF32 \
    -o "$out/engine.mjs"
cp web/{index.html,style.css,game.mjs,sound.mjs,text.mjs,robots.txt} LICENSE "$out/"
cp web/CREDITS.txt "$out/CREDITS.txt"
python3 web/package_assets.py binary "$out/engine.wasm"
if [[ -d web/payload ]]; then
    cp web/payload/assets.gz.* "$out/"
else
    python3 web/package_assets.py assets "$out"
fi
