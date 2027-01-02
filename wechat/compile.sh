#!/usr/bin/env bash
# Single-threaded Soluna Canvas host for WeChat. Additional emcc inputs
# (e.g. static Lua extension modules) follow the three positional arguments.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
assets=${1:?staged Lua files}
out=${2:?output project}
host=${3:?canvas or custom runtime source}
shift 3
mkdir -p "$out"
cp "$here"/{host.js,socket.js} "$out/"
bash "$here/../canvas/compile.sh" "$out/soluna.js" "$host" "$@" \
    --extern-pre-js "$here/pre.js" --embed-file "$assets@/" -sEXPORT_NAME=createSoluna \
    -sENVIRONMENT=shell -sWASM_BIGINT=0 -sDYNAMIC_EXECUTION=0
