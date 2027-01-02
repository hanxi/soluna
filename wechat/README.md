# WeChat Mini Game target

This target runs a single Lua VM compiled with Emscripten inside WXWebAssembly. WeChat supplies the screen canvas, offscreen textures, packaged images, audio, keyboard and touch events. It does not require a web page, WebGPU or SharedArrayBuffer.

## Build

On Linux with Emscripten 4.0.17 and Python 3, run from the Soluna root.

```sh
git submodule update --init 3rd/lua
python3 wechat/pack.py test/solidquad.game build/wechat
```

Import the output directory as a Mini Game in WeChat DevTools. Choose an empty output path for each build. The default AppID is for preview. Pass `--appid` to use your own. The packer reads entry and background from the descriptor. List additional assets and Lua modules relative to the descriptor after the output path. Only name files and directories intended for distribution.

The composite GitHub Action accepts `target: wechat`, `wechat_game` (workspace-relative descriptor), `wechat_assets` (one relative path per line) and `wechat_appid`. Its `SOLUNA_PATH` output points to the project directory.

## Supported surface

The default adapter implements frame and touch callbacks, focus loss, an elapsed-time counter based on elapsed milliseconds, batch layers, single-image sprite tables, RGBA preload, solid quads, embedded file reads and simple sounds by filename stem. PNG/JPEG images and WAV/MP3 audio stay in the package. Lua and data files are embedded in the WASM filesystem. The initial target has no native Sokol renderer, shader pipeline, sliced sprites, font atlas or ltask worker threads.

Projects with custom rendering or statically linked Lua modules can use the [shared Canvas host](../canvas/README.md) via `bash wechat/compile.sh STAGED_FILES OUTPUT canvas EXTENSION_C [EMCC_FLAGS...]`. To supply your own boot and event functions, replace `canvas EXTENSION_C` with your runtime source path. Provide a staged `canvas.lua` and a project entry `game.js` that calls `require("./host.js")(options)`. Pass image paths in `options.images`, a sound name map in `options.sounds`, and extend the drawing bridge with `options.configure(bridge, context, runtime)`. This hook runs after the WASM module and images load, before Lua starts. The optional `beforeBoot(FS)` and `print(line)` hooks support persistent game files. The socket adapter provides the binary WebSocket subset for soluna-net. Keep game rules and scene logic in the same Lua modules used on other platforms.

The compiler includes `wechat/pre.js` through Emscripten's `--extern-pre-js`. The WXWebAssembly and WebSocket bindings are local to the generated CommonJS module. Use the generated `soluna.js`, `soluna.wasm`, `host.js` and `socket.js` together.

Custom renderers can use `bridge.label(text, x, y, width, height, size, color, align)` for text and solid fills. A positive size selects the system font in pixels. Zero draws a rectangle. A negative size draws a rounded rectangle with radius `-size`, capped at half the shorter edge.
