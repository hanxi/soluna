#!/usr/bin/env bash
# Single-threaded Soluna Canvas host for WeChat. Additional emcc inputs
# (e.g. static Lua extension modules) follow the three positional arguments.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
lua="${ENGINE:-$here/..}/3rd/lua"
assets=${1:?staged Lua files}
out=${2:?output project}
host=${3:?runtime source}
shift 3
mkdir -p "$out"
cp "$here"/{host.js,socket.js} "$out/"
emcc -O2 -DMAKE_LIB -I"$lua" "$lua/onelua.c" "$host" "$@" \
    --embed-file "$assets@/" -sMODULARIZE -sEXPORT_NAME=createSoluna \
    -sENVIRONMENT=shell -sWASM_BIGINT=0 -sDYNAMIC_EXECUTION=0 -sALLOW_MEMORY_GROWTH \
    -sEXPORTED_RUNTIME_METHODS=ccall,FS -o "$out/soluna.js"
sed -i '1i var WebAssembly=WXWebAssembly,WebSocket=require("./socket.js");' "$out/soluna.js"
sed -n '/^\* Copyright (C) 1994-.*Lua.org/,/^\*.*\*\//p' "$lua/lua.h" > "$out/LICENSE.lua"
