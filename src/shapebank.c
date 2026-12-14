#include <lua.h>
#include <lauxlib.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "shapebank.h"

#define SHAPEBANK_TYPE "SOLUNA_SHAPEBANK"

typedef char shape_vertex_size_check[(sizeof(struct shape_geo_vertex) == 20) ? 1 : -1];

// A dirty range is merged with its neighbour when they overlap or touch,
// so a burst of appends/uploads only costs a few copy commands.
static void
push_dirty(struct shape_bank *b, int first, int n) {
	int end = first + n;
	if (b->dirty_n > 0) {
		struct shape_dirty *last = &b->dirty[b->dirty_n - 1];
		int last_first = (int)last->first;
		int last_end = last_first + (int)last->n;
		if (first <= last_end && end >= last_first) {
			int s = first < last_first ? first : last_first;
			int e = end > last_end ? end : last_end;
			last->first = s;
			last->n = e - s;
			return;
		}
		if (b->dirty_n < b->max_shape) {
			b->dirty[b->dirty_n].first = first;
			b->dirty[b->dirty_n].n = n;
			++b->dirty_n;
			return;
		}
		// the dirty list is full, merge the new range into the tail
		int s = first < last_first ? first : last_first;
		int e = end > last_end ? end : last_end;
		last->first = s;
		last->n = e - s;
		return;
	}
	b->dirty[0].first = first;
	b->dirty[0].n = n;
	b->dirty_n = 1;
}

static void
check_geo(lua_State *L, int index, struct shape_geo_header *header, const char **vertices) {
	size_t sz;
	const char *data = luaL_checklstring(L, index, &sz);
	if (sz < sizeof(*header))
		luaL_error(L, "Invalid shape geometry size %d", (int)sz);
	memcpy(header, data, sizeof(*header));
	if (header->version != SHAPE_GEO_VERSION)
		luaL_error(L, "Invalid shape geometry version %d (expect %d)", header->version, SHAPE_GEO_VERSION);
	if (header->count == 0)
		luaL_error(L, "Empty shape geometry");
	if (sizeof(*header) + (size_t)header->count * sizeof(struct shape_geo_vertex) != sz)
		luaL_error(L, "Invalid shape geometry size %d (vertex %d)", (int)sz, (int)header->count);
	*vertices = data + sizeof(*header);
}

static void
set_range(struct shape_range *r, uint32_t offset, const struct shape_geo_header *header) {
	r->offset = offset;
	r->count = header->count;
	r->minx = header->minx;
	r->miny = header->miny;
	r->maxx = header->maxx;
	r->maxy = header->maxy;
}

static int
lbank_add(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)luaL_checkudata(L, 1, SHAPEBANK_TYPE);
	struct shape_geo_header header;
	const char *vertices = NULL;
	check_geo(L, 2, &header, &vertices);
	if (b->n >= b->max_shape)
		return luaL_error(L, "Too many shape (%d)", b->n);
	if ((size_t)b->vertex_n + header.count > (size_t)b->max_vertex)
		return luaL_error(L, "Too many shape vertex (%d + %d > %d)", b->vertex_n, (int)header.count, b->max_vertex);
	int id = b->n + 1;
	set_range(&b->range[b->n], b->vertex_n, &header);
	memcpy(&b->v[b->vertex_n], vertices, (size_t)header.count * sizeof(struct shape_geo_vertex));
	b->vertex_n += header.count;
	b->ready[b->n] = 0;
	++b->n;
	push_dirty(b, id, 1);
	lua_pushinteger(L, id);
	return 1;
}

static int
lbank_update(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)luaL_checkudata(L, 1, SHAPEBANK_TYPE);
	int id = luaL_checkinteger(L, 2);
	struct shape_geo_header header;
	const char *vertices = NULL;
	check_geo(L, 3, &header, &vertices);
	if (id <= 0 || id > b->n)
		return luaL_error(L, "Invalid shape id %d", id);
	struct shape_range *r = &b->range[id - 1];
	if (r->count != header.count)
		return luaL_error(L, "Shape vertex count changed (%d -> %d), use add instead", (int)r->count, (int)header.count);
	memcpy(&b->v[r->offset], vertices, (size_t)header.count * sizeof(struct shape_geo_vertex));
	r->minx = header.minx;
	r->miny = header.miny;
	r->maxx = header.maxx;
	r->maxy = header.maxy;
	push_dirty(b, id, 1);
	return 0;
}

static int
lbank_ptr(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)luaL_checkudata(L, 1, SHAPEBANK_TYPE);
	lua_pushlightuserdata(L, b);
	return 1;
}

static int
lbank_count(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)luaL_checkudata(L, 1, SHAPEBANK_TYPE);
	lua_pushinteger(L, b->n);
	return 1;
}

static int
lbank_bbox(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)luaL_checkudata(L, 1, SHAPEBANK_TYPE);
	int id = luaL_checkinteger(L, 2);
	if (id <= 0 || id > b->n)
		return luaL_error(L, "Invalid shape id %d", id);
	struct shape_range *r = &b->range[id - 1];
	lua_pushnumber(L, r->minx);
	lua_pushnumber(L, r->miny);
	lua_pushnumber(L, r->maxx);
	lua_pushnumber(L, r->maxy);
	return 4;
}

static int
lbank_gc(lua_State *L) {
	struct shape_bank *b = (struct shape_bank *)lua_touserdata(L, 1);
	free(b->mem);
	b->mem = NULL;
	return 0;
}

static int
lshape_newbank(lua_State *L) {
	int max_shape = luaL_checkinteger(L, 1);
	int max_vertex = luaL_checkinteger(L, 2);
	if (max_shape <= 0 || max_vertex <= 0)
		return luaL_error(L, "Invalid shape bank size (%d, %d)", max_shape, max_vertex);
	size_t range_sz = (size_t)max_shape * sizeof(struct shape_range);
	size_t dirty_sz = (size_t)max_shape * sizeof(struct shape_dirty);
	size_t ready_sz = ((size_t)max_shape + 3) & ~(size_t)3;	// keep the vertex array aligned
	size_t vertex_sz = (size_t)max_vertex * sizeof(struct shape_geo_vertex);
	if (vertex_sz / sizeof(struct shape_geo_vertex) != (size_t)max_vertex)
		return luaL_error(L, "Shape bank is too large (%d vertex)", max_vertex);
	size_t total = range_sz + dirty_sz + ready_sz + vertex_sz;

	struct shape_bank *b = (struct shape_bank *)lua_newuserdatauv(L, sizeof(*b), 0);
	b->n = 0;
	b->max_shape = max_shape;
	b->max_vertex = max_vertex;
	b->vertex_n = 0;
	b->dirty_n = 0;
	b->mem = NULL;
	void *mem = malloc(total);
	if (mem == NULL)
		return luaL_error(L, "Out of memory (%d bytes)", (int)total);
	b->mem = mem;
	char *ptr = (char *)mem;
	b->range = (struct shape_range *)ptr;
	ptr += range_sz;
	b->dirty = (struct shape_dirty *)ptr;
	ptr += dirty_sz;
	b->ready = (uint8_t *)ptr;
	ptr += ready_sz;
	b->v = (struct shape_geo_vertex *)ptr;
	memset(b->ready, 0, ready_sz);

	if (luaL_newmetatable(L, SHAPEBANK_TYPE)) {
		luaL_Reg l[] = {
			{ "__index", NULL },
			{ "__gc", lbank_gc },
			{ "add", lbank_add },
			{ "update", lbank_update },
			{ "ptr", lbank_ptr },
			{ "count", lbank_count },
			{ "bbox", lbank_bbox },
			{ NULL, NULL },
		};
		luaL_setfuncs(L, l, 0);

		lua_pushvalue(L, -1);
		lua_setfield(L, -2, "__index");
	}
	lua_setmetatable(L, -2);
	return 1;
}

int
luaopen_shapebank(lua_State *L) {
	luaL_checkversion(L);
	luaL_Reg l[] = {
		{ "new", lshape_newbank },
		{ NULL, NULL },
	};
	luaL_newlib(L, l);
	lua_pushinteger(L, sizeof(struct shape_geo_vertex));
	lua_setfield(L, -2, "vertex_size");
	return 1;
}
