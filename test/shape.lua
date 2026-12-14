local soluna = require "soluna"
local matshape = require "soluna.material.shape"

soluna.set_window_title "soluna shape sample"

local VERSION <const> = 1

local function vertex(x, y, nx, ny, coverage)
	return string.pack("fffff", x, y, nx, ny, coverage)
end

local function geometry(vertices, minx, miny, maxx, maxy)
	return string.pack("I4I4ffff", VERSION, #vertices, minx, miny, maxx, maxy)
		.. table.concat(vertices)
end

local function rect(x, y, w, h)
	local v = {
		vertex(x, y, 0, 0, 1),
		vertex(x + w, y, 0, 0, 1),
		vertex(x, y + h, 0, 0, 1),
		vertex(x + w, y, 0, 0, 1),
		vertex(x + w, y + h, 0, 0, 1),
		vertex(x, y + h, 0, 0, 1),
	}
	return geometry(v, x, y, x + w, y + h)
end

local args = ...
local batch = args.batch

local ids = soluna.load_shapes {
	rect(0, 0, 100, 60),
	rect(0, 0, 100, 60),
}

local callback = {}

function callback.frame(count)
	-- the vertex count must not change, so the width is animated instead
	local w = 40 + count % 80
	soluna.update_shapes { { id = ids[2], geo = rect(0, 0, w, 40) } }
	batch:add(matshape.shape(ids[1], 0xffff4040), 120, 80)
	batch:add(matshape.shape(ids[2], 0xff40ff40), 320, 80)
	batch:layer(2, 0.4, 100, 300)
	batch:add(matshape.shape(ids[1], 0x804040ff), 0, 0)
	batch:layer()
end

return callback
