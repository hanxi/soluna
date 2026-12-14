#include <lua.h>
#include <lauxlib.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "sokol/sokol_gfx.h"
#include "shape.glsl.h"
#include "batch.h"
#include "shapebank.h"
#include "material_util.h"
#include "render_bindings.h"
#include "transient.h"
#include "render_target.h"

#define PIXEL_SCALE 256.0f
#define MATERIAL_TYPE "SOLUNA_MATERIAL_SHAPE"

struct shape_command {
	int32_t marker;		// -1 : no texture
	uint32_t id;
	uint32_t color;		// ARGB
	uint32_t pad;
};

typedef char shape_command_size_check[(sizeof(struct shape_command) == 16) ? 1 : -1];

struct material_shape {
	sg_pipeline pip;
	sg_buffer vbuf;
	struct render_bindings *bind;
	struct transient_buffer *tb;
	struct shape_bank *bank;
	int max_vertex;
	int upload_size;	// bytes per frame, <= 0 : no limit
};

static int material_id = 0;
static struct shape_bank *current_bank = NULL;

// Copy the pending id ranges into the persistent vertex buffer, with a
// per frame budget. A single shape is always copied as a whole, even if
// it is larger than the budget, or it could never be uploaded.
static void
upload_dirty(lua_State *L, struct material_shape *m) {
	struct shape_bank *b = m->bank;
	if (b == NULL || b->dirty_n <= 0)
		return;
	int budget = m->upload_size;
	while (b->dirty_n > 0) {
		struct shape_dirty *d = &b->dirty[0];
		int first = (int)d->first;
		int end_id = first + (int)d->n;		// exclusive
		int take_end = first;
		size_t bytes = 0;
		while (take_end < end_id) {
			size_t sz = (size_t)b->range[take_end - 1].count * sizeof(struct shape_geo_vertex);
			if (take_end > first && budget > 0 && bytes + sz > (size_t)budget)
				break;
			bytes += sz;
			++take_end;
		}
		uint32_t from = b->range[first - 1].offset;
		// take_end is an exclusive id, so the last shape of this batch is take_end - 1
		struct shape_range *last = &b->range[take_end - 2];
		uint32_t to = last->offset + last->count;
		util_transient_buffer_append(L, m->tb, m->vbuf, &b->v[from],
			(size_t)(to - from) * sizeof(struct shape_geo_vertex),
			(size_t)from * sizeof(struct shape_geo_vertex));
		int i;
		for (i = first; i < take_end; i++)
			b->ready[i - 1] = 1;
		if (take_end == end_id) {
			--b->dirty_n;
			if (b->dirty_n > 0)
				memmove(d, d + 1, (size_t)b->dirty_n * sizeof(*d));
		} else {
			d->first = take_end;
			d->n = end_id - take_end;
		}
		if (budget > 0) {
			budget -= (int)bytes;
			if (budget <= 0)
				break;
		}
	}
}

static int
lreset(lua_State *L) {
	struct material_shape *m = (struct material_shape *)luaL_checkudata(L, 1, MATERIAL_TYPE);
	upload_dirty(L, m);
	return 0;
}

static int
lsubmit(lua_State *L) {
	return 0;
}

static int
ldraw(lua_State *L) {
	struct material_shape *m = (struct material_shape *)luaL_checkudata(L, 1, MATERIAL_TYPE);
	struct draw_primitive *prim = (struct draw_primitive *)lua_touserdata(L, 2);
	int prim_n = luaL_checkinteger(L, 3);
	if (prim_n <= 0)
		return 0;
	struct render_target *rt = (struct render_target *)lua_touserdata(L, 5);
	vs_params_t vs;
	memcpy(vs.framesize, rt->framesize, sizeof(vs.framesize));
	// In an MSAA swapchain, collapse the fringe triangles and let the
	// rasterizer determine coverage from the solid mesh.
	int multisampled = rt->swapchain && rt->pass.swapchain.sample_count > 1;
	float pixel = rt->dpi_scale > 0.0f ? 1.0f / rt->dpi_scale : 1.0f;
	vs.expand = multisampled ? 0.0f : pixel;

	sg_apply_pipeline(m->pip);
	sg_apply_uniforms(UB_vs_params, &(sg_range){ &vs, sizeof(vs) });

	struct shape_bank *b = m->bank;
	int i;
	for (i = 0; i < prim_n; i++) {
		struct draw_primitive *p = &prim[i * 2];
		struct shape_command *c = (struct shape_command *)&prim[i * 2 + 1];
		assert(p->sprite == -material_id);
		uint32_t id = c->id;
		if (id == 0 || id > (uint32_t)b->n || !b->ready[id - 1])
			continue;
		struct shape_range *r = &b->range[id - 1];
		if (r->count == 0)
			continue;
		item_params_t item;
		util_sr_matrix(p->sr, item.xform);
		item.origin_sr[0] = (float)p->x / PIXEL_SCALE;
		item.origin_sr[1] = (float)p->y / PIXEL_SCALE;
		uint32_t color = c->color;
		item.color[0] = (float)((color >> 16) & 0xff) / 255.0f;
		item.color[1] = (float)((color >> 8) & 0xff) / 255.0f;
		item.color[2] = (float)(color & 0xff) / 255.0f;
		item.color[3] = (float)((color >> 24) & 0xff) / 255.0f;
		sg_apply_uniforms(UB_item_params, &(sg_range){ &item, sizeof(item) });
		m->bind->bindings.vertex_buffer_offsets[0] = (size_t)r->offset * sizeof(struct shape_geo_vertex);
		sg_apply_bindings(&m->bind->bindings);
		sg_draw(0, r->count, 1);
	}
	return 0;
}

static void
init_pipeline(struct material_shape *m) {
	sg_pipeline_desc desc = {
		.primitive_type = SG_PRIMITIVETYPE_TRIANGLES,
		.layout.attrs = {
			[ATTR_shape_position].format = SG_VERTEXFORMAT_FLOAT2,
			[ATTR_shape_normal].format = SG_VERTEXFORMAT_FLOAT2,
			[ATTR_shape_coverage].format = SG_VERTEXFORMAT_FLOAT,
		},
	};
	m->pip = util_make_pipeline(&desc, shape_shader_desc, "shape-pipeline", 1, 1);
}

static int
lnew_material_shape(lua_State *L) {
	luaL_checktype(L, 1, LUA_TTABLE);
	struct material_shape *m = (struct material_shape *)lua_newuserdatauv(L, sizeof(*m), 4);
	m->upload_size = 0;
	m->bank = NULL;
	util_ref_object(L, &m->vbuf, 1, "vertex_buffer", "SOKOL_BUFFER", 0);
	util_ref_object(L, &m->bind, 2, "bindings", "SOKOL_BINDINGS", 1);
	util_ref_object(L, &m->tb, 3, "transient_buffer", "SOKOL_TRANSIENT", 0);
	if (lua_getfield(L, 1, "shape_bank") != LUA_TLIGHTUSERDATA)
		return luaL_error(L, "Missing .shape_bank");
	m->bank = (struct shape_bank *)lua_touserdata(L, -1);
	lua_pop(L, 1);
	if (lua_getfield(L, 1, "max_vertex") != LUA_TNUMBER)
		return luaL_error(L, "Missing .max_vertex");
	m->max_vertex = lua_tointeger(L, -1);
	lua_pop(L, 1);
	if (lua_getfield(L, 1, "upload_size") == LUA_TNUMBER)
		m->upload_size = lua_tointeger(L, -1);
	lua_pop(L, 1);
	if (m->max_vertex <= 0 || m->max_vertex != m->bank->max_vertex)
		return luaL_error(L, "Invalid shape max vertex %d (bank %d)", m->max_vertex, m->bank->max_vertex);
	current_bank = m->bank;
	init_pipeline(m);

	if (luaL_newmetatable(L, MATERIAL_TYPE)) {
		luaL_Reg l[] = {
			{ "__index", NULL },
			{ "submit", lsubmit },
			{ "draw", ldraw },
			{ "reset", lreset },
			{ NULL, NULL },
		};
		luaL_setfuncs(L, l, 0);

		lua_pushvalue(L, -1);
		lua_setfield(L, -2, "__index");
	}
	lua_setmetatable(L, -2);
	return 1;
}

static int
lset_material_id(lua_State *L) {
	int id = luaL_checkinteger(L, 1);
	if (id <= 0) {
		return luaL_error(L, "Invalid shape material id %d", id);
	}
	material_id = id;
	return 0;
}

static int
lshape(lua_State *L) {
	if (material_id <= 0) {
		return luaL_error(L, "Shape material is not registered");
	}
	int id = luaL_checkinteger(L, 1);
	if (id <= 0) {
		return luaL_error(L, "Invalid shape id %d", id);
	}
	uint32_t color = (uint32_t)luaL_checkinteger(L, 2);
	if (!(color & 0xff000000))
		color |= 0xff000000;
	struct shape_command *c = (struct shape_command *)lua_newuserdatauv(L, sizeof(*c), 1);
	c->marker = -1;
	c->id = (uint32_t)id;
	c->color = color;
	c->pad = 0;
	lua_pushinteger(L, material_id);
	lua_setiuservalue(L, -2, 1);
	return 1;
}

static int
lbbox(lua_State *L) {
	if (current_bank == NULL)
		return luaL_error(L, "Shape material is not created");
	int id = luaL_checkinteger(L, 1);
	if (id <= 0 || id > current_bank->n)
		return luaL_error(L, "Invalid shape id %d", id);
	struct shape_range *r = &current_bank->range[id - 1];
	lua_pushnumber(L, r->minx);
	lua_pushnumber(L, r->miny);
	lua_pushnumber(L, r->maxx);
	lua_pushnumber(L, r->maxy);
	return 4;
}

int
luaopen_material_shape(lua_State *L) {
	luaL_checkversion(L);
	luaL_Reg l[] = {
		{ "set_material_id", lset_material_id },
		{ "shape", lshape },
		{ "bbox", lbbox },
		{ "new", lnew_material_shape },
		{ NULL, NULL },
	};
	luaL_newlib(L, l);
	lua_pushinteger(L, sizeof(struct shape_geo_vertex));
	lua_setfield(L, -2, "vertex_size");
	return 1;
}
