<div align="center">

Sokol + Lua = Soluna

</div>

# Soluna

[Live Examples / 在线示例](https://cloudwu.github.io/soluna/)

Soluna is a 2D game framework for Lua. It is built on top of [sokol](https://github.com/floooh/sokol), integrates ltask for multithreading, and runs on Windows, Linux, macOS, Android, and modern browsers through WebAssembly.

Soluna 是一个 Lua 2D 游戏框架。它基于 [sokol](https://github.com/floooh/sokol)，整合 ltask 作为多线程框架，可运行在 Windows、Linux、macOS、Android 以及通过 WebAssembly 支持的现代浏览器中。

[![Nightly](/../../actions/workflows/nightly.yml/badge.svg)](/../../actions/workflows/nightly.yml)

## Documentation / 文档

- [API Reference / API 参考](./docs)
- [Examples / 示例](./test)
- [Wiki](https://github.com/cloudwu/soluna/wiki)

## Precompiled Binaries / 预编译二进制文件

Precompiled binaries for Windows, Linux, macOS, Android, and WebAssembly are available from [Nightly Releases](/../../releases/tag/nightly).

Windows、Linux、macOS、Android 和 WebAssembly 的预编译产物可从 [Nightly Releases](/../../releases/tag/nightly) 下载。

## Building from Source / 从源码构建

Soluna can be built with `make` on Windows and with `luamake` on all supported platforms. The GitHub Action in [`.github/actions/soluna`](./.github/actions/soluna) shows the exact CI build flow.

Soluna 可在 Windows 上通过 `make` 构建，也可在所有支持平台上通过 `luamake` 构建。[`.github/actions/soluna`](./.github/actions/soluna) 展示了 CI 使用的完整构建流程。

### GitHub Actions Integration / GitHub Actions 集成

```yaml
- uses: actions/checkout@v6
  with:
    repository: cloudwu/soluna
    ref: <a fixed commit hash to avoid breaking changes>
    path: soluna
    submodules: recursive
- uses: ./soluna/.github/actions/soluna
  id: soluna
  with:
    soluna_path: soluna
- run: |
    echo "Soluna binary is at ${{ steps.soluna.outputs.SOLUNA_PATH }}"
    echo "Soluna WASM binary is at ${{ steps.soluna.outputs.SOLUNA_WASM_PATH }}"
    echo "Soluna js glue is at ${{ steps.soluna.outputs.SOLUNA_JS_PATH }}"
```

## Android APK / Android 安装包

Build on Linux x86-64 with `ANDROID_HOME` set, JDK 11+, Ninja, `zip`, and `flock`.
在 Linux x86-64 上设置 `ANDROID_HOME`，安装 JDK 11+、Ninja、`zip` 和 `flock`。

```sh
git submodule update --init --recursive
sdkmanager --install 'ndk;28.2.13676358' 'platforms;android-35' 'build-tools;35.0.0'
luamake apk
adb install build/android/release/soluna-android.apk
```

The sample targets `arm64-v8a` and `x86_64` devices with Android 10+ and OpenGL ES 3.1.
示例支持 Android 10+、OpenGL ES 3.1 及 `arm64-v8a`、`x86_64`。

The [Android sample](test/android/android_demo.lua) tests solid sprites, URL opening, clipboard paste, and the soft keyboard.
[Android 示例](test/android/android_demo.lua)可测试纯色精灵绘制、打开 URL、剪贴板和软键盘。

Set `ANDROID_DEBUG_KEYSTORE` to reuse a debug key. Nightly upgrades require uninstalling the previous APK, which clears app data.
设置 `ANDROID_DEBUG_KEYSTORE` 可复用调试密钥。更新 Nightly 前需卸载旧版，卸载会清除应用数据。

On Ubuntu CI, set `target: android` and read `SOLUNA_PATH` for the APK.
在 Ubuntu CI 中设置 `target: android`，从 `SOLUNA_PATH` 获取 APK。

To package a game, run `luamake -android_project /path/to/project apk`. The directory contains
`AndroidManifest.xml`, `res/`, and `package/`. Put `main.game`, game files, and any native
extensions under `package/`, with extensions in `lib/<abi>/lib<name>.so`. In the manifest,
use `org.soluna.SolunaActivity` and set `android.app.lib_name` to `soluna_android`, as in the
[sample manifest](src/platform/android/AndroidManifest.xml). Pass `-android_unsigned 1` to sign the APK separately.

游戏项目用 `luamake -android_project /path/to/project apk` 打包。项目目录包含 `AndroidManifest.xml`、
`res/` 和 `package/`。将 `main.game` 和游戏文件放入 `package/`，原生扩展放入其下的
`lib/<abi>/lib<name>.so`。参考[示例清单](src/platform/android/AndroidManifest.xml)填写 Activity
和原生库名。自行签名时加 `-android_unsigned 1`。

[Launcher SVG / 启动器图标](src/platform/android/launcher_icon.svg) · [yuchanns, discussion #61](https://github.com/cloudwu/soluna/discussions/61)

## Local Website Build / 本地构建与运行网站

The website is an Astro app in `website/`. It renders the homepage from this README, generates API pages from `docs/`, and builds live example pages from `test/`.

网站是位于 `website/` 目录的 Astro 应用。它使用本 README 生成首页，从 `docs/` 生成 API 页面，并从 `test/` 生成在线示例页面。

Build the WebAssembly runtime from the repository root first:

先在仓库根目录构建 WebAssembly runtime：

```bash
luamake -compiler emcc
luamake -compiler emcc sample
```

Then install dependencies and start the local dev server:

然后安装依赖并启动本地开发服务器：

```bash
cd website
pnpm install
pnpm run dev
```

## Projects Made with Soluna / 使用 Soluna 制作的项目

- [Deep Future](https://github.com/cloudwu/deepfuture), a digital version of the board game Deep Future. / 电子版桌游《深远未来》。

## License / 许可证

Soluna is licensed under the MIT License. See [LICENSE](./LICENSE) for details.

Soluna 使用 MIT 许可证。详情见 [LICENSE](./LICENSE)。
