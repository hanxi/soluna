#!/bin/sh
# Run the native input handlers on Linux with the NDK declarations.
set -eu
tools=${ANDROID_HOME:?}/ndk/28.2.13676358/toolchains/llvm/prebuilt/linux-x86_64
mkdir -p tmp
exe=$(mktemp tmp/input.XXXXXX)
trap 'rm -f "$exe"' EXIT
"$tools/bin/clang" -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
	-D__ANDROID__ -D_GNU_SOURCE '-D__INTRODUCED_IN(x)=' '-D__RENAME_IF_FILE_OFFSET64(x)=' \
	-idirafter "$tools/sysroot/usr/include" -Isrc -I3rd -I3rd/lua \
	test/android/input.c -o "$exe" -pthread -lm
"$exe"
echo "Android input OK"
