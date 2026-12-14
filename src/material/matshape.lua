local render = require "soluna.render"
local shapemat = require "soluna.material.shape"

local ctx = ...
shapemat.set_material_id(ctx.id)

local vertex_max = ctx.settings.shape_vertex_max
local shape_vertex = render.buffer {
	type = "vertex",
	label = "shape-vertex",
	size = shapemat.vertex_size * vertex_max,
}

local shape_bindings = render.bindings()
shape_bindings:vbuffer(0, shape_vertex)

local material = {
	cobj = shapemat.new {
		vertex_buffer = shape_vertex,
		bindings = shape_bindings,
		transient_buffer = ctx.transient_buffer,
		shape_bank = ctx.shape_bank,
		max_vertex = vertex_max,
		upload_size = ctx.settings.shape_upload_size or 0,
	},
}

return material
