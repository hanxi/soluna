#!/usr/bin/env bash
# Link a single-threaded Lua runtime for the web or a Mini Game.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
lua="${ENGINE:-$here/..}/3rd/lua"
out=${1:?output JS file}
host=${2:?canvas or custom runtime source}
shift 2
dir=$(dirname "$out")
mkdir -p "$dir"
if [[ $host == canvas ]]; then
    host="$here/runtime.c"
    set -- --embed-file "$here/soluna_canvas.lua@/soluna_canvas.lua" "$@"
fi
emcc -O2 -DMAKE_LIB -I"$lua" "$lua/onelua.c" "$host" "$@" \
    --pre-js "$here/pre.js" -sMODULARIZE -sALLOW_MEMORY_GROWTH \
    -sEXPORTED_RUNTIME_METHODS=ccall,FS -o "$out"
cp "$here/LICENSE" "$dir/LICENSE.canvas"
sed -n '/^\* Copyright (C) 1994-.*Lua.org/,/^\*.*\*\//p' "$lua/lua.h" > "$dir/LICENSE.lua"
