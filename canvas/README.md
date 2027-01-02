# Single-threaded Canvas host

Web Canvas and [WeChat Mini Games](../wechat/README.md) can run the same Lua VM, event loop and statically linked C modules. This target needs Emscripten 4.0.17 and the `3rd/lua` submodule. It works without pthreads, shared memory or WebGPU.

## Build

Supply a C extension and a project bootstrap named `canvas.lua`. The browser command produces an ES module and a WASM binary.

```sh
bash canvas/compile.sh build/web/lite.js canvas project/extension.c \
    --embed-file project/canvas.lua@/canvas.lua --embed-file project/main.lua@/main.lua \
    -sEXPORT_ES6 -sENVIRONMENT=web
```

For WeChat put both Lua files in a staging directory and pass the same extension to the Mini Game compiler.

```sh
bash wechat/compile.sh project/staged build/wechat canvas project/extension.c
```

Additional Emscripten options such as `--pre-js` or static libraries may follow the extension. The `canvas` argument selects the included [runtime](runtime.c) and [Lua adapter](soluna_canvas.lua). Passing the path to a custom C runtime instead preserves the original standalone host interface. Ship the generated licenses with the output.

## Project extension

Implement `int soluna_canvas_init(lua_State *L)` in the extension. Soluna calls it in protected mode after opening the Lua libraries, with the drawing table at stack index 1. Register C modules with `luaL_requiref` and pop the returned modules before adding methods to the table. Return zero results. See [the WeChat texture extension](../wechat/texture.c).

The engine assigns this table to `canvas` and runs `canvas.lua` with the surface dimensions. A minimal bootstrap is

```lua
local width,height=...
local start=require "soluna_canvas"
start("main.lua",{width=width,height=height})
```

The entry script receives the same table with a `batch` field. Return a table of event handlers. The adapter maintains the elapsed time in seconds, calls `frame` with a frame counter, and forwards resize, focus loss, keyboard and touch events. Add custom events to `callbacks` after startup.

## Browser bridge

Set the Emscripten module's `canvasGame` property to an object implementing `layer`, `sprite`, `label` and `action` before calling `module._boot(width,height)`. Use `module.solunaCanvasLabel.bind(null, ctx, "system-ui,sans-serif")` for the default label implementation. Positive font sizes draw text. Zero fills a rectangle and negative values set the corner radius. See [the Mini Game bridge](../wechat/host.js) for the drawing and input conventions.

Dispatch events with `module.ccall("event","number",["string","number","number","string"],[name,x,y,text])`. For `frame`, pass elapsed milliseconds in `x`. Both boot and event return zero on failure.
