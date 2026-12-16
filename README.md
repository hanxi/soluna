<div align="center">

Sokol + Lua = Soluna

</div>

# Soluna

[Live Examples / 在线示例](https://cloudwu.github.io/soluna/)

Soluna is a 2D game framework for Lua. It is built on top of [sokol](https://github.com/floooh/sokol), integrates ltask for multithreading, and runs on Windows, Linux, macOS, and modern browsers through WebAssembly.

Soluna 是一个 Lua 2D 游戏框架。它基于 [sokol](https://github.com/floooh/sokol)，整合 ltask 作为多线程框架，可运行在 Windows、Linux、macOS 以及通过 WebAssembly 支持的现代浏览器中。

[![Nightly](/../../actions/workflows/nightly.yml/badge.svg)](/../../actions/workflows/nightly.yml)

## Documentation / 文档

- [API Reference / API 参考](./docs)
- [Examples / 示例](./test)
- [Wiki](https://github.com/cloudwu/soluna/wiki)

## Precompiled Binaries / 预编译二进制文件

Precompiled binaries for Windows, Linux, macOS, Android, and WebAssembly are available from [Nightly Releases](/../../releases/tag/nightly).

Windows、Linux、macOS、Android 和 WebAssembly 的预编译二进制文件可从 [Nightly Releases](/../../releases/tag/nightly) 下载。

## Building from Source / 从源码构建

Soluna can be built with `make` on Windows and with `luamake` on all supported platforms. The GitHub Action in [`.github/actions/soluna`](./.github/actions/soluna) shows the exact CI build flow.

Soluna 可在 Windows 上通过 `make` 构建，也可在所有支持平台上通过 `luamake` 构建。[`.github/actions/soluna`](./.github/actions/soluna) 展示了 CI 使用的完整构建流程。

### Android sample / Android 示例

On Linux x86-64, set `ANDROID_HOME` and install GCC, G++, Ninja, JDK 17, `flock`, and `zip`.
在 Linux x86-64 上设置 `ANDROID_HOME`，安装 GCC、G++、Ninja、JDK 17、`flock` 和 `zip`。

```sh
git submodule update --init --recursive
sdkmanager --install 'ndk;28.2.13676358' 'platforms;android-35' 'build-tools;35.0.0' 'platform-tools'
bin/luamake-bin/bin/linux/luamake apk
"$ANDROID_HOME/platform-tools/adb" install -r build/android/release/soluna-android.apk
```

[Drag the rotating square](test/android/sample/package/main.lua) on Android 10+ with OpenGL ES 3.1 (`arm64-v8a` or `x86_64`).
The sample reads its Lua files directly from the APK. It uses a NativeActivity subclass and a local debug key.
在 Android 10+、OpenGL ES 3.1 的 `arm64-v8a` 或 `x86_64` 设备上，[用手指拖动旋转的方块](test/android/sample/package/main.lua)。
示例使用 NativeActivity 子类和本地调试签名，直接从 APK 读取 Lua 文件。

Use `-apkdir "path/to/output"` to choose where to save the APK. Intermediate files stay in the build directory.
使用 `-apkdir "path/to/output"` 指定 APK 的输出目录。中间文件仍保存在构建目录中。

For Ubuntu CI, set `target: android` and read the APK path from `SOLUNA_PATH`.
Nightly builds use a new debug key each run. Uninstalling the previous APK clears its data.

在 Ubuntu CI 中设置 `target: android`，从 `SOLUNA_PATH` 获取 APK 路径。
Nightly 每次使用新的调试密钥，更新前需卸载旧版，卸载会清除应用数据。

Copy [test/android/sample](test/android/sample) to start a game and run `luamake -android_project /path/to/project apk`.
Change the package name in `AndroidManifest.xml`. Keep `org.soluna.SolunaActivity` and `android:extractNativeLibs="true"`.
Put Android resources in `res/` and game files, including `main.game`, in `package/`. Leave `package/res/` unused.
Build each extension for both `arm64-v8a` and `x86_64` and place it in `package/lib/<abi>/lib<name>.so`.
Set `ANDROID_DEBUG_KEYSTORE` to reuse a debug key or pass `-android_unsigned 1` to sign separately.

复制 [test/android/sample](test/android/sample) 作为游戏项目，用 `luamake -android_project /path/to/project apk` 打包。
修改 `AndroidManifest.xml` 中的包名，保留 `org.soluna.SolunaActivity` 和 `android:extractNativeLibs="true"`。
Android 资源放在 `res/`，`main.game` 和游戏文件放在 `package/`，请勿使用 `package/res/`。
每个原生扩展都要为 `arm64-v8a` 和 `x86_64` 分别编译，放入 `package/lib/<abi>/lib<name>.so`。
设置 `ANDROID_DEBUG_KEYSTORE` 复用调试密钥，或加 `-android_unsigned 1` 自行签名。

[Launcher SVG / 启动器图标](test/android/sample/launcher_icon.svg) · [yuchanns, discussion #61](https://github.com/cloudwu/soluna/discussions/61)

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
