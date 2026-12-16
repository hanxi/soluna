-- Run from the repository root: soluna entry=test/android/ime.lua
local app = require "soluna.app"
local file = require "soluna.file"
local font = require "soluna.font"
local sysfont = require "soluna.font.system"

-- Run the APK entry with a known font and capture the rectangle sent to the IME.
local font_name = font.name
function sysfont.ttfdata()
	return file.load "website/public/fonts/SourceHanSansSC-Regular.ttf"
end
function font.name()
	return font_name "Source Han Sans SC"
end
local rect
function app.set_ime_rect(r)
	rect = r
end

local args = ...
args.width, args.height = 450, 680
local demo = assert(load(file.load "test/android/sample/package/main.lua"))(args)
demo.touch_begin(34, 265)

local function cursor()
	demo.frame(1)
	assert(rect and rect.width > 0 and rect.height > 0)
	return rect.x
end

local left = cursor()
demo.char(utf8.codepoint "中")
local x = cursor()
assert(x > left, "The IME should follow committed text")
demo.clipboard_pasted "文"
assert(cursor() > x)
demo.key(259, 1)
assert(cursor() == x)
demo.window_resize(900, 1360)
assert(cursor() == x * 2)
demo.touch_begin(500, 400)
assert(not rect)
print "Android IME layout OK"
return { frame = function() app.quit() end }
