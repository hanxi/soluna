local fs = require "bee.filesystem"
local subprocess = require "bee.subprocess"

local luamake, mode, builddir, projectdir, unsigned_only, lock = ...
local source = "src/platform/android"
local project = projectdir ~= "-" and projectdir
local manifest = (project or source) .. "/AndroidManifest.xml"
local res = (project or source) .. "/res"
local payload = project and (project .. "/package")
local targets = {
	{ abi = "arm64-v8a", arch = "aarch64" },
	{ abi = "x86_64", arch = "x86_64" },
}

local function run(args, cwd)
	local process = assert(subprocess.spawn {
		args,
		cwd = cwd,
		searchPath = true,
	})
	local code = process:wait()
	if code ~= 0 then
		error(("%s exited with status %d"):format(args[1], code))
	end
end

if lock ~= "--locked" then
	-- The host, ABI, and APK staging directories are shared by builds of the same output.
	fs.create_directories(fs.path(builddir))
	run {
		"flock", "--no-fork", "--", builddir, luamake, "lua", arg[0],
		luamake, mode, builddir, projectdir, unsigned_only, "--locked",
	}
	return
end

-- LuaMake's build directory arguments are relative to the source tree.
builddir = tostring(fs.relative(fs.path(builddir), fs.current_path()))

local function copy(from, to)
	local input <close> = assert(io.open(from, "rb"))
	local output <close> = assert(io.open(to, "wb"))
	assert(output:write(input:read "a"))
end

local sdk = assert(os.getenv "ANDROID_SDK_ROOT" or os.getenv "ANDROID_HOME", "Set ANDROID_HOME to your Android SDK")
local ndk = sdk .. "/ndk/28.2.13676358"
local tools = sdk .. "/build-tools/35.0.0"
local jar = sdk .. "/platforms/android-35/android.jar"
local toolchain = ndk .. "/toolchains/llvm/prebuilt/linux-x86_64"
local sysroot = toolchain .. "/sysroot"
local stage = builddir .. "/runtime"

for _, path in ipairs { sysroot, tools .. "/aapt2", tools .. "/d8", tools .. "/zipalign", jar } do
	assert(fs.exists(fs.path(path)), "Missing Android SDK/NDK component: " .. path)
end
assert(fs.exists(fs.path(manifest)), "Missing AndroidManifest.xml: " .. manifest)
if payload then
	assert(fs.exists(fs.path(payload .. "/main.game")), "Missing main.game in " .. payload)
	local reserved = { "AndroidManifest.xml", "resources.arsc", "classes.dex" }
	for _, target in ipairs(targets) do
		local libdir = "lib/" .. target.abi .. "/"
		reserved[#reserved + 1] = libdir .. "libsoluna_android.so"
		reserved[#reserved + 1] = libdir .. "libc++_shared.so"
	end
	for _, path in ipairs(reserved) do
		assert(not fs.exists(fs.path(payload .. "/" .. path)), "APK build provides " .. path)
	end
end

fs.remove_all(fs.path(stage))
local host_dir = builddir .. "/host"
local host_bin = host_dir .. "/bin"
run { luamake, "build", "-mode", mode, "-builddir", host_dir, "-bindir", host_bin, "lua" }

for _, target in ipairs(targets) do
	local dir = builddir .. "/" .. target.abi
	run {
		luamake, "-os", "android", "-ndk", ndk .. "/", "-arch", target.arch,
		"-mode", mode, "-builddir", dir, "-host_lua_dir", host_bin, "libsoluna_android",
	}
	local libdir = stage .. "/lib/" .. target.abi
	fs.create_directories(fs.path(libdir))
	copy(dir .. "/bin/libsoluna_android.so", libdir .. "/libsoluna_android.so")
	run {
		toolchain .. "/bin/llvm-strip", "--strip-unneeded",
		sysroot .. "/usr/lib/" .. target.arch .. "-linux-android/libc++_shared.so",
		"-o", libdir .. "/libc++_shared.so",
	}
end

local classes = builddir .. "/classes"
local activity = builddir .. "/activity.jar"
fs.remove_all(fs.path(classes))
fs.create_directories(fs.path(classes))
run { "javac", "--release", "11", "-classpath", jar, "-d", classes, source .. "/SolunaActivity.java" }
run { "jar", "cf", activity, "-C", classes, "." }
run { tools .. "/d8", "--min-api", "29", "--lib", jar, "--output", stage, activity }

local resources = builddir .. "/resources.zip"
local unsigned = builddir .. "/unsigned.apk"
local aligned = builddir .. "/aligned.apk"
local output = builddir .. "/soluna-android.apk"
run { tools .. "/aapt2", "compile", "--dir", res, "-o", resources }
run {
	tools .. "/aapt2", "link", "-I", jar, "--manifest", manifest,
	"--min-sdk-version", "29", "--target-sdk-version", "35", "--version-code", "1",
	"--version-name", "nightly", "-o", unsigned, resources,
}
local archive = tostring(fs.absolute(fs.path(unsigned)))
run({ "zip", "-q", "-0", "-r", archive, "classes.dex", "lib" }, stage)
if payload then
	run({ "zip", "-q", "-r", "-n", ".so", archive, "." }, payload)
else
	run({ "zip", "-q", archive, "main.game", "android_demo.lua" }, "test/android")
	run({ "zip", "-q", archive, "solidquad.lua" }, "test")
end
run { tools .. "/zipalign", "-P", "16", "-f", "4", unsigned, aligned }

if unsigned_only == "1" then
	assert(os.rename(aligned, output))
	print("Unsigned APK: " .. output)
	return
end
assert(fs.exists(fs.path(tools .. "/apksigner")), "Missing Android SDK component: apksigner")

local keystore = os.getenv "ANDROID_DEBUG_KEYSTORE"
if not keystore then
	keystore = builddir .. "/debug.keystore"
	if not fs.exists(fs.path(keystore)) then
		run {
			"keytool", "-genkeypair", "-keystore", keystore, "-alias", "androiddebugkey",
			"-storepass", "android", "-keypass", "android", "-dname", "CN=Android Debug",
			"-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
		}
	end
end
local signed = builddir .. "/signed.apk"
run {
	tools .. "/apksigner", "sign", "--ks", keystore, "--ks-key-alias", "androiddebugkey",
	"--ks-pass", "pass:android", "--key-pass", "pass:android", "--v4-signing-enabled", "false",
	"--out", signed, aligned,
}
run { tools .. "/apksigner", "verify", signed }
run { tools .. "/zipalign", "-c", "-P", "16", "4", signed }
assert(os.rename(signed, output))
print("APK: " .. output)
