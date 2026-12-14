#ifndef soluna_shapebank_h
#define soluna_shapebank_h

#include <stdint.h>
#include "shape_geo.h"

struct shape_range {
	uint32_t offset;
	uint32_t count;
	float minx, miny, maxx, maxy;
};

// A modified id range [first, first + n), 1 based.
struct shape_dirty {
	uint32_t first;
	uint32_t n;
};

struct shape_bank {
	int n;			// allocated shapes, 1 based id
	int max_shape;
	int max_vertex;
	int vertex_n;
	int dirty_n;	// pending upload ranges, consumed by the material reset
	struct shape_range *range;
	struct shape_dirty *dirty;
	uint8_t *ready;		// vertices are copied to GPU
	struct shape_geo_vertex *v;
	void *mem;
};

#endif
