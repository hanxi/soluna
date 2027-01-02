# WebAssembly host

Build with LuaMake 1.11 and Emscripten 4.0.17 on Linux. Run these commands from the repository root with the submodules initialized. The native Lua interpreter generates the embedded scripts.

```sh
luamake build -mode release -builddir build/host lua
luamake -mode release -compiler emcc -builddir build/web soluna
```

The WebGPU bindings are part of the link. The local Emscripten port loads after Dawn so it can handle empty groups and use the sequence overload for dynamic offsets on shared memory. Debug and release builds use the same source.

## Loading a side module

For a project with an extlua side module, add its path to the second command.

```sh
luamake -mode release -compiler emcc -builddir build/web \
    -wasm_side_module ../game/plugin.wasm soluna
```

The path is relative to the Soluna root or absolute. LuaMake tracks the file as a link dependency. Emscripten retains the functions and exception tags needed by the side module with `MAIN_MODULE=2`. Setting `AUTOLOAD_DYLIBS=0` leaves loading to extlua. Deploy `bin/emcc/release/soluna.js` and `soluna.wasm` together with the exact side module used at link time. Provide that file in the virtual filesystem before the game loads the extension.

## Frame timing and render scale

Both `createApp` callbacks are optional. By default Sokol uses the browser's animation frames and device pixel ratio.

```js
import createApp from "./soluna.js"

await createApp({
  canvas: document.querySelector("canvas"),
  solunaRequestFrame: tick => window.requestAnimationFrame(tick),
  solunaGetPixelRatio: () => Math.min(2, window.devicePixelRatio)
})
```

Schedule each tick once with a timestamp in milliseconds. The pixel ratio callback runs at initialization and on resize. Return a positive, finite number. Dispatch a window `resize` event after changing a render-scale preference. The callbacks are scoped to the app.

## Binding tests

Run the real linked bindings in Node with a simulated GPU encoder and frame scheduler.

```sh
mkdir -p build
emcc test/wasm/bindings.c -O2 -pthread -sALLOW_MEMORY_GROWTH \
    --use-port=src/platform/wasm/soluna_webgpu.py \
    --js-library=src/platform/wasm/soluna_display.js -o build/bindings.js
node build/bindings.js
```
