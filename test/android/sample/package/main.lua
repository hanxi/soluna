local app = require "soluna.app"
local url = require "soluna.url"
local font = require "soluna.font"
local sysfont = require "soluna.font.system"
local quad = require "soluna.material.quad"
local text = require "soluna.material.text"

local args = ...
local batch = args.batch
local square = quad.quad(128, 128, 0xffad42)

local function draw_square(count, x, y)
	batch:layer(1, count * math.pi / 180, x, y)
	batch:add(square, -64, -64)
	batch:layer()
end

local function load_font()
	local candidates = { "Noto Sans CJK SC", "Noto Serif CJK SC", "Noto Sans SC", "Roboto" }
	for _, name in ipairs(candidates) do
		local ok, data = pcall(sysfont.ttfdata, name)
		if ok and data then
			font.import(data)
			local fontid = font.name(name)
			if fontid then
				return fontid
			end
		end
	end
end

local fontid = load_font()
if not fontid then
	local x, y = args.width / 2, args.height / 2
	local function move(tx, ty)
		x, y = tx, ty
	end
	return {
		touch_begin = move,
		touch_moved = move,
		window_resize = function(w, h) move(w / 2, h / 2) end,
		frame = function(count) draw_square(count, x, y) end,
	}
end

local heading = text.block(font.cobj(), fontid, 26, 0xffffff, "LV")
local label, layout = text.block(font.cobj(), fontid, 18, 0xf5f8fb, "LV")
local button = quad.quad(202, 48, 0x315a81)
local field = quad.quad(418, 54, 0x223d57)

local KEY_BACKSPACE <const> = 259
local sample = "Soluna clipboard"
local long_sample = ("中"):rep(300) .. ("x"):rep(8100)
local input = {}
local hint = "Paste with Ctrl+V or the keyboard."
local status = hint
local source = ""
local scale, mouse_x, mouse_y = 1, 0, 0
local editing, focus = false, false

local function close_ime()
	app.set_ime_rect(nil)
	editing = false
end

local function copy(value)
	app.set_clipboard_text(value)
	status = ("Copied %d characters"):format(utf8.len(value))
end

local buttons = {
	{ "Open URL", function()
		close_ime()
		url.open "https://github.com/cloudwu/soluna"
	end },
	{ "Copy sample", function() copy(sample) end },
	{ "Copy long text", function() copy(long_sample) end },
	{ "Clear", function()
		close_ime()
		input, source, status = {}, "", hint
	end },
}

local callback = {}

function callback.window_resize(w, h)
	scale = math.min(w / 450, h / 680)
	app.set_ime_font("sans-serif", 18 * scale)
end
callback.window_resize(args.width, args.height)

local function button_position(i)
	return 16 + (i - 1) % 2 * 216, 126 + (i - 1) // 2 * 58
end

function callback.touch_begin(x, y)
	x, y = x / scale, y / scale
	for i, item in ipairs(buttons) do
		local bx, by = button_position(i)
		if x >= bx and x < bx + 202 and y >= by and y < by + 48 then
			item[2]()
			return
		end
	end
	if x >= 16 and x < 434 and y >= 252 and y < 306 then
		editing, focus = true, true
	end
end

function callback.mouse_move(x, y)
	mouse_x, mouse_y = x, y
end

function callback.mouse_button(code, pressed)
	if code == 0 and pressed == 1 then callback.touch_begin(mouse_x, mouse_y) end
end

function callback.char(code)
	input[#input + 1] = code
	source = "char"
end

function callback.key(code, pressed)
	if code == KEY_BACKSPACE and pressed == 1 then
		input[#input] = nil
	end
end

function callback.clipboard_pasted(value)
	for _, code in utf8.codes(value) do input[#input + 1] = code end
	source = "clipboard_pasted"
	status = (value == sample or value == long_sample) and "Clipboard round trip OK" or "Pasted clipboard text"
end

local function preview()
	if #input == 0 then return editing and "" or "Tap to type" end
	local out = {}
	for i = math.max(1, #input - 19), #input do
		local code = input[i]
		out[#out + 1] = utf8.char(code < 32 and 32 or code)
	end
	return table.concat(out)
end

function callback.frame(count)
	batch:layer(scale, 0, 0)
	batch:add(heading("Soluna Android", 418, 38), 16, 54)
	batch:add(label(("%s  %d chars"):format(source, #input), 418, 32), 16, 88)
	for i, item in ipairs(buttons) do
		local x, y = button_position(i)
		batch:add(button, x, y)
		batch:add(label(item[1], 178, 32), x + 14, y + 8)
	end
	batch:add(field, 16, 252)
	local value = preview()
	batch:add(label(value, 394, 26), 28, 262)
	if editing then
		local x, y, w, h, _, descent = layout(value, 394, 26):cursor(utf8.len(value))
		app.set_ime_rect({
			x = (28 + x) * scale, y = (262 + y - descent) * scale,
			width = w * scale, height = h * scale,
			text_color = 0xffffff,
		}, focus)
		focus = false
	end
	batch:add(label(status, 418, 66), 16, 320)
	draw_square(count, 225, 510)
	batch:layer()
end

return callback
