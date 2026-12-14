#ifndef soluna_shape_geo_h
#define soluna_shape_geo_h

#include <stdint.h>

// The geometry data contract between the engine and the external
// shape builder modules (e.g. soluna-vg). The module triangulates a
// path and packs a header followed by vertex_count vertices into a
// single string, the engine copies it into a shared shape bank.

#define SHAPE_GEO_VERSION 1

struct shape_geo_header {
	uint32_t version;
	uint32_t count;
	float minx, miny, maxx, maxy;
};

struct shape_geo_vertex {
	float x, y;		// local position
	float nx, ny;		// outward normal of the AA fringe, 0 for inner vertex
	float coverage;		// 1 : fully inside, 0 : fully outside
};

#endif
