#include <lua.h>
#include <lauxlib.h>
#include <math.h>
#include <stdio.h>

#include "material_util.h"

void
util_ref_object(lua_State *L, void *ptr, int uv_index, const char *key, const char *luatype, int direct) {
	if (lua_getfield(L, 1, key) != LUA_TUSERDATA)
		luaL_error(L, "Invalid key .%s", key);
	void *obj = luaL_checkudata(L, -1, luatype);
	lua_pushvalue(L, -1);
	// ud, object, object
	lua_setiuservalue(L, -3, uv_index);
	if (!direct) {
		lua_pushlightuserdata(L, ptr);
		lua_call(L, 1, 0);
	} else {
		lua_pop(L, 1);
		void **ref = (void **)ptr;
		*ref = obj;
	}
}

void
util_submit_material(lua_State *L, int batch_n, void *mat, util_submit_func submit) {
	struct draw_primitive *prim = lua_touserdata(L, 2);
	int prim_n = luaL_checkinteger(L, 3);
	int i = 0;
	for (;;) {
		int n = prim_n - i;
		if (n > batch_n) {
			submit(L, mat, prim, batch_n);
			i += batch_n;
			prim += batch_n;
		} else {
			submit(L, mat, prim, n);
			i += batch_n;
			break;
		}
	}
}

sg_pipeline
util_make_pipeline(sg_pipeline_desc *desc, util_shader_desc_func func, const char *what, int blend, int per_vertex) {
	sg_shader shd = sg_make_shader(func(sg_query_backend()));
	if (sg_query_shader_state(shd) != SG_RESOURCESTATE_VALID) {
		fprintf(stderr, "Failed to create shader for %s!\n", what);
	}
	desc->shader = shd;
	// 2d pipeline doesn't need depth
	desc->depth = (sg_depth_state) {
		.pixel_format = SG_PIXELFORMAT_NONE,
		.write_enabled = false,
		.compare = SG_COMPAREFUNC_ALWAYS,
	};
	if (desc->primitive_type == 0) {
		desc->primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP;
	}
	desc->label = what;
	// NOTE: SG_VERTEXSTEP_PER_VERTEX is 0, so an explicit per-vertex layout
	// cannot be distinguished from the default one. Callers that draw a
	// triangle list must pass per_vertex to keep the vertex step.
	if (desc->layout.buffers[0].step_func == 0 && !per_vertex) {
		desc->layout.buffers[0].step_func = SG_VERTEXSTEP_PER_INSTANCE;
	}
	if (blend) {
		desc->colors[0].blend = (sg_blend_state) {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA
		};
	}
	sg_pipeline pip = sg_make_pipeline(desc);
	if (sg_query_pipeline_state(pip) != SG_RESOURCESTATE_VALID) {
		fprintf(stderr, "failed to create pipeline %s\n", what);
	}
	return pip;
}

void
util_transient_buffer_append(lua_State *L, struct transient_buffer *tb, sg_buffer buffer, const void *ptr, size_t sz, size_t from) {
	size_t offset;
	sg_buffer *staging = transient_buffer_append(tb, ptr, sz, &offset);
	if (staging == NULL)
		luaL_error(L, "transient buffer overflow");

	sg_copy_buffer_to_buffer_desc *desc = transient_buffer_alloc_command(tb, TRANSIENT_BUFFER);
	desc->src.buffer = *staging;
	desc->src.offset = offset;
	desc->dst.buffer = buffer;
	desc->dst.offset = from;
	desc->size = sz;
}

void
util_sr_matrix(uint32_t sr, float m[4]) {
	uint32_t scale_fix = sr >> 12;
	float scale = 1.0f;
	if (scale_fix != 0) {
		if (scale_fix >= 0xff000) {
			scale = (float)(scale_fix & 0xfff) * (1.0f / 4096.0f);
		} else {
			scale = (float)scale_fix * (1.0f / 256.0f) + 1.0f;
		}
	}
	uint32_t rot_fix = sr & 0xfff;
	if (rot_fix == 0) {
		m[0] = scale;
		m[1] = 0.0f;
		m[2] = 0.0f;
		m[3] = scale;
	} else {
		const float pi = 3.1415927f;
		float rot = (float)rot_fix * (pi / 2048.0f);
		float cosr = cosf(rot) * scale;
		float sinr = sinf(rot) * scale;
		m[0] = cosr;
		m[1] = -sinr;
		m[2] = sinr;
		m[3] = cosr;
	}
}
