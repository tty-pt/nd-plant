/*
 * plant_mesh_prim.h — Low-Level 3D Botanical Mesh Primitives & Types (Stage 4a of nd-plant).
 *
 * Pure-C, zero-allocation geometry emitters shared across woody trees, rosette palms/ferns,
 * shrubs, succulents, herbs, and living-meadow props:
 *   - nd_mesh3d_vert_t (48 B) & nd_mesh3d_builder_t
 *   - Parallel-transported Catmull-Rom bark tubes (nd_m3d_add_axis_spline_tube_ex)
 *   - Grounded catenary root buttresses (nd_m3d_add_root_buttress)
 *   - 3D intersecting multi-plane foliage shoot clusters (nd_m3d_add_shoot_cluster_3d)
 *   - 3D catenary-arched pinnate fronds (nd_m3d_add_frond_arch)
 *   - Blossoms, berries/cones, cladodes, arching blades, bracts, and ellipsoidal crown AO
 */

#ifndef ND_PLANT_MESH_PRIM_H
#define ND_PLANT_MESH_PRIM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include "plant.h"
#include "plant_foliage_atlas.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ND_MESH3D_NONE             0u
#define ND_MESH3D_PLANT_BASE       1u
#define ND_MESH3D_PLANT_COUNT      (ND_PLANT_MAX * 8u)  /* 248 plant slots (dynamic LRU cache or static atlas) */
#define ND_MESH3D_STONE_BASE       (ND_MESH3D_PLANT_BASE + ND_MESH3D_PLANT_COUNT)
#define ND_MESH3D_STONE_COUNT      51u   /* NDS_SP_COUNT = 51 stone/mineral specimens */
#define ND_MESH3D_MEADOW_BASE      (ND_MESH3D_STONE_BASE + ND_MESH3D_STONE_COUNT)
#define ND_MESH3D_MEADOW_COUNT     12u   /* 6 botanical archetypes x 2 variants */
#define ND_MESH3D_UNDERSTORY_BASE  (ND_MESH3D_MEADOW_BASE + ND_MESH3D_MEADOW_COUNT)
#define ND_MESH3D_UNDERSTORY_COUNT 4u    /* 4 forest-floor understory props */
#define ND_MESH3D_SHRUB_BASE       (ND_MESH3D_UNDERSTORY_BASE + ND_MESH3D_UNDERSTORY_COUNT)
#define ND_MESH3D_SHRUB_COUNT      10u   /* 5 mid-story shrub/fern/snag archetypes x 2 variants */
#define ND_MESH3D_TOTAL            (ND_MESH3D_SHRUB_BASE + ND_MESH3D_SHRUB_COUNT) /* 326 (0..325 inclusive) */

#define ND_MESH3D_MAX_VERTS   786432u
#define ND_MESH3D_MAX_INDICES 3145728u

/* Material class encoded in nd_mesh3d_vert_t.col[3] */
#define ND_MAT3D_BARK           0.00f
#define ND_MAT3D_FOLIAGE_CORE   0.185f
#define ND_MAT3D_FOL_CONIFER    0.200f
#define ND_MAT3D_FOL_OVATE      0.240f
#define ND_MAT3D_FOL_LOBED      0.280f
#define ND_MAT3D_FOL_BLADE      0.320f
#define ND_MAT3D_FOL_GRASS      0.356f
#define ND_MAT3D_FOL_GRASS_TALL 0.390f
#define ND_MAT3D_FOLIAGE        0.250f
#define ND_MAT3D_FOLIAGE_FRINGE 0.320f
#define ND_MAT3D_BLOSSOM        0.50f
#define ND_MAT3D_STONE_MATTE    0.75f
#define ND_MAT3D_CRYSTAL_ORE    1.00f

/* Canonical 3D World-Unit Scale Constants: 45.0 wu/m (1.69 m human = 76.05 wu) */
#define ND_MESH3D_LAMB_HEIGHT_M  0.40f
#define ND_MESH3D_LAMB_BODY_WU   18.0f
#define ND_MESH3D_WU_PER_METER   45.0f

/* 48 bytes (12 floats) per 3D template vertex (matches locations 0, 1, 2 in s_vs_mesh3d) */
typedef struct {
	float pos[4];  /* xyz: local 3D pos in world units (x=East, y=South, z=Up), w: wind weight or packed cardU+wind */
	float norm[4]; /* xyz: unit 3D surface normal, w: ambient occlusion [0.12..1.0] */
	float col[4];  /* rgb: continuous 24-bit physical albedo [0..1], a: ND_MAT3D_* material class */
} nd_mesh3d_vert_t;

/* 112 bytes (28 floats) per 3D mesh instance (matches locations 3..9 in s_vs_mesh3d) */
typedef struct {
	float base_scale[4]; /* xyz: torus world base_pos relative to cur_origin, w: horizontal scale_xy */
	float axis_e[4];     /* xyz: rotated East tangent basis, w: vertical scale_z */
	float axis_s[4];     /* xyz: rotated South tangent basis, w: wind sway_sx */
	float axis_n[4];     /* xyz: torus Zenith normal basis, w: wind sway_sy */
	float tint[4];       /* rgba: instance tint & distance fade alpha */
	float param[4];      /* x: world wx, y: world wy, z: ground wz, w: flags (+0 dry, +16 inWaterTile) */
	float terr[4];       /* x: terrain slope dz/dx, y: terrain slope dz/dy, z: curvature, w: shadow flags */
} nd_seven_gl_mesh3d_inst_t;

typedef struct {
	uint32_t first_vert;
	uint32_t vert_count;
	uint32_t first_idx;
	uint32_t idx_count;
	float    mesh_w_wu;
	float    mesh_h_wu;
	uint16_t sprite_w;
	uint16_t sprite_h;
	uint8_t  anchor_y;
	uint8_t  shadow_rx;
	uint8_t  shadow_ry;
	uint8_t  pad0;
} nd_mesh3d_slice_t;

typedef struct {
	nd_mesh3d_vert_t *verts;
	uint32_t          vert_count;
	uint32_t          vert_cap;
	uint32_t         *indices;
	uint32_t          idx_count;
	uint32_t          idx_cap;
} nd_mesh3d_builder_t;

typedef struct {
	nd_mesh3d_builder_t *builder;
	nd_mesh3d_slice_t   *out_slice;
	float                target_w_wu;
	float                target_h_wu;
} PlantGeometryOutput;

/* =========================================================================
 * Low-Level Deterministic Hash, Color & Vertex Emission Helpers
 * ========================================================================= */

static inline uint32_t
nd_m3d_pack_rgb3(const uint8_t rgb[3])
{
	return 0xFF000000u | ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | (uint32_t)rgb[2];
}

static inline uint32_t
nd_m3d_rgb24(uint32_t rrggbb)
{
	return 0xFF000000u | (rrggbb & 0xFFFFFFu);
}

static inline uint32_t
nd_m3d_pack_color4(PlantColor4 c)
{
	int r = (int)(plant_clampf(c.r, 0.0f, 1.0f) * 255.0f + 0.5f);
	int g = (int)(plant_clampf(c.g, 0.0f, 1.0f) * 255.0f + 0.5f);
	int b = (int)(plant_clampf(c.b, 0.0f, 1.0f) * 255.0f + 0.5f);
	return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline void
nd_m3d_plant_metric_dims(unsigned sp_idx, unsigned is_big,
                         float *out_w_wu, float *out_h_wu, float *out_ay_wu)
{
	unsigned idx = (sp_idx < ND_PLANT_MAX) ? sp_idx : 10u;
	const nd_plant_genes_t *g = &s_nd_plant_specs[idx].genes;
	float w_wu = (float)(is_big ? g->big_w : g->small_w);
	float h_wu = (float)(is_big ? g->big_h : g->small_h);
	float ay_wu = fmaxf(1.5f, fminf(9.0f, h_wu * 0.06f));
	if (out_w_wu)  *out_w_wu  = w_wu;
	if (out_h_wu)  *out_h_wu  = h_wu;
	if (out_ay_wu) *out_ay_wu = ay_wu;
}

static inline uint32_t
nd_m3d_hash(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7FEB352Du;
	x ^= x >> 15;
	x *= 0x846CA68Bu;
	x ^= x >> 16;
	return x;
}

static inline float
nd_m3d_rand01(uint32_t seed)
{
	return (float)(nd_m3d_hash(seed) & 0xFFFFFFu) / 16777215.0f;
}

static inline float
nd_m3d_rand_signed(uint32_t seed)
{
	return nd_m3d_rand01(seed) * 2.0f - 1.0f;
}

static inline void
nd_m3d_norm3(float v[3])
{
	float l2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
	if (l2 > 1e-12f) {
		float inv = 1.0f / sqrtf(l2);
		v[0] *= inv;
		v[1] *= inv;
		v[2] *= inv;
	} else {
		v[0] = 0.0f;
		v[1] = 0.0f;
		v[2] = 1.0f;
	}
}

static inline void
nd_m3d_unpack_rgb(uint32_t c, float out_rgb[3])
{
	uint32_t r = ((c >> 16) & 0xFFu);
	uint32_t g = ((c >> 8)  & 0xFFu);
	uint32_t b = (c & 0xFFu);
	out_rgb[0] = (float)r / 255.0f;
	out_rgb[1] = (float)g / 255.0f;
	out_rgb[2] = (float)b / 255.0f;
}

static inline uint32_t
nd_m3d_lerp_col(uint32_t c0, uint32_t c1, float t)
{
	if (t <= 0.0f) return c0;
	if (t >= 1.0f) return c1;
	int r0 = (int)((c0 >> 16) & 0xFFu), g0 = (int)((c0 >> 8) & 0xFFu), b0 = (int)(c0 & 0xFFu);
	int r1 = (int)((c1 >> 16) & 0xFFu), g1 = (int)((c1 >> 8) & 0xFFu), b1 = (int)(c1 & 0xFFu);
	int r = r0 + (int)((float)(r1 - r0) * t + 0.5f);
	int g = g0 + (int)((float)(g1 - g0) * t + 0.5f);
	int b = b0 + (int)((float)(b1 - b0) * t + 0.5f);
	if (r < 0) r = 0; else if (r > 255) r = 255;
	if (g < 0) g = 0; else if (g > 255) g = 255;
	if (b < 0) b = 0; else if (b > 255) b = 255;
	return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static inline uint32_t
nd_m3d_push_vert(nd_mesh3d_builder_t *b,
                 float x, float y, float z, float wind_w,
                 float nx, float ny, float nz, float ao,
                 uint32_t col, float mat_class)
{
	if (b->vert_count >= b->vert_cap)
		return (uint32_t)(b->vert_count ? b->vert_count - 1u : 0u);
	uint32_t idx = b->vert_count++;
	nd_mesh3d_vert_t *v = &b->verts[idx];
	float n[3] = { nx, ny, nz };
	nd_m3d_norm3(n);
	v->pos[0] = x;
	v->pos[1] = y;
	v->pos[2] = z;
	v->pos[3] = wind_w < 0.0f ? 0.0f : wind_w;
	v->norm[0] = n[0];
	v->norm[1] = n[1];
	v->norm[2] = n[2];
	v->norm[3] = ao < 0.12f ? 0.12f : (ao > 1.0f ? 1.0f : ao);
	nd_m3d_unpack_rgb(col, v->col);
	v->col[3] = mat_class;
	return idx;
}

static inline void
nd_m3d_push_tri(nd_mesh3d_builder_t *b, uint32_t i0, uint32_t i1, uint32_t i2)
{
	if (b->idx_count + 3u > b->idx_cap)
		return;
	b->indices[b->idx_count++] = i0;
	b->indices[b->idx_count++] = i1;
	b->indices[b->idx_count++] = i2;
}

static inline void
nd_m3d_emit_faceted_tri(nd_mesh3d_builder_t *b,
                        const float p0[3], const float p1[3], const float p2[3],
                        float wind0, float wind1, float wind2,
                        float ao0, float ao1, float ao2,
                        uint32_t col0, uint32_t col1, uint32_t col2,
                        float mat_class)
{
	float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
	float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
	float n[3] = {
		e1[1] * e2[2] - e1[2] * e2[1],
		e1[2] * e2[0] - e1[0] * e2[2],
		e1[0] * e2[1] - e1[1] * e2[0]
	};
	nd_m3d_norm3(n);
	uint32_t v0 = nd_m3d_push_vert(b, p0[0], p0[1], p0[2], wind0, n[0], n[1], n[2], ao0, col0, mat_class);
	uint32_t v1 = nd_m3d_push_vert(b, p1[0], p1[1], p1[2], wind1, n[0], n[1], n[2], ao1, col1, mat_class);
	uint32_t v2 = nd_m3d_push_vert(b, p2[0], p2[1], p2[2], wind2, n[0], n[1], n[2], ao2, col2, mat_class);
	nd_m3d_push_tri(b, v0, v1, v2);
}

/* Select procedural foliage atlas channel from leaf morphology */
static inline float
nd_m3d_fol_atlas_from_genome(const PlantGenome *g)
{
	if (g->leaf.complexity == PLANT_LEAF_NEEDLE)
		return ND_MAT3D_FOL_CONIFER;
	if (g->leaf.complexity == PLANT_LEAF_BIPINNATE ||
	    g->leaf.complexity == PLANT_LEAF_PINNATE ||
	    g->leaf.shape == PLANT_LEAF_SHAPE_LINEAR)
		return ND_MAT3D_FOL_BLADE;
	if (g->leaf.shape == PLANT_LEAF_SHAPE_PINNATELY_LOBED ||
	    g->leaf.shape == PLANT_LEAF_SHAPE_PALMATELY_LOBED)
		return ND_MAT3D_FOL_LOBED;
	return ND_MAT3D_FOL_OVATE;
}

/* =========================================================================
 * 3D Vascular Bark Tubes & Grounded Root Buttresses
 * ========================================================================= */

static inline void
nd_m3d_add_trunk_tube_ex(nd_mesh3d_builder_t *b,
                         float x0, float y0, float z0, float r0,
                         float x1, float y1, float z1, float r1,
                         int sides, int rings,
                         uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                         uint8_t bark_type, float crook_mag, float total_h, uint32_t seed)
{
	if (sides < 5) sides = 5;
	if (sides > 10) sides = 10;
	if (rings < 1) rings = 1;
	if (rings > 7) rings = 7;

	float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
	float len = sqrtf(dx * dx + dy * dy + dz * dz);
	if (len < 1e-4f) return;
	float axis[3] = { dx / len, dy / len, dz / len };
	float up_ref[3] = { 0.0f, 1.0f, 0.0f };
	if (fabsf(axis[1]) > 0.85f) {
		up_ref[0] = 1.0f; up_ref[1] = 0.0f; up_ref[2] = 0.0f;
	}
	float u_vec[3] = {
		up_ref[1] * axis[2] - up_ref[2] * axis[1],
		up_ref[2] * axis[0] - up_ref[0] * axis[2],
		up_ref[0] * axis[1] - up_ref[1] * axis[0]
	};
	nd_m3d_norm3(u_vec);
	float v_vec[3] = {
		axis[1] * u_vec[2] - axis[2] * u_vec[1],
		axis[2] * u_vec[0] - axis[0] * u_vec[2],
		axis[0] * u_vec[1] - axis[1] * u_vec[0]
	};
	nd_m3d_norm3(v_vec);

	float bow_u = crook_mag * len * nd_m3d_rand_signed(seed + 17u);
	float bow_v = crook_mag * 0.65f * len * nd_m3d_rand_signed(seed + 53u);
	float s_curve = crook_mag * 0.35f * len * nd_m3d_rand_signed(seed + 97u);

	uint32_t ring_verts[8][11];
	for (int ir = 0; ir <= rings; ir++) {
		float t = (float)ir / (float)rings;
		float arch = sinf(t * 3.14159265f);
		float s_arch = sinf(t * 6.2831853f);
		float du = bow_u * arch + s_curve * s_arch;
		float dv = bow_v * arch - s_curve * 0.5f * s_arch;
		float cx = x0 + dx * t + u_vec[0] * du + v_vec[0] * dv;
		float cy = y0 + dy * t + u_vec[1] * du + v_vec[1] * dv;
		float cz = z0 + dz * t + u_vec[2] * du + v_vec[2] * dv;
		float rad = r0 + (r1 - r0) * t;

		float flare_h = fmaxf(4.0f, total_h * 0.07f);
		float flare = (cz < flare_h && z0 < 1.5f)
			? (1.0f + 0.30f * (1.0f - cz / flare_h) * (1.0f - cz / flare_h))
			: 1.0f;
		float wind_w = (total_h > 1.0f) ? fminf(0.45f, (cz / total_h) * 0.36f) : 0.1f;
		float h_norm = (total_h > 1.0f) ? fminf(1.0f, fmaxf(0.0f, cz / total_h)) : t;
		float canopy_occl = (h_norm > 0.35f)
			? (0.72f - 0.14f * sinf((h_norm - 0.35f) * 4.5f))
			: (0.64f + 0.30f * (h_norm / 0.35f));

		for (int is = 0; is < sides; is++) {
			float ang = ((float)is / (float)sides) * 6.2831853f;
			float twist_ang = (bark_type == ND_PLANT_BARK_FLUTED) ? (ang + t * 1.45f) : ang;
			float ca = cosf(ang), sa = sinf(ang);
			float rib = 1.0f;
			if (bark_type == ND_PLANT_BARK_RIBBED) {
				rib = 1.0f + 0.16f * cosf(ang * (float)sides);
			} else if (bark_type == ND_PLANT_BARK_FLUTED) {
				rib = 1.0f + 0.15f * cosf(twist_ang * 3.0f + (float)(seed & 7u));
			} else if (flare > 1.02f) {
				rib = 1.0f + 0.14f * cosf(ang * 4.0f + (float)(seed & 7u)) * (flare - 1.0f);
			} else {
				rib = 1.0f + 0.03f * cosf(ang * 3.0f + t * 3.14f);
			}
			float rr = rad * flare * rib;
			float nx = u_vec[0] * ca + v_vec[0] * sa;
			float ny = u_vec[1] * ca + v_vec[1] * sa;
			float nz = u_vec[2] * ca + v_vec[2] * sa;
			float vx = cx + nx * rr;
			float vy = cy + ny * rr;
			float vz = fmaxf(-0.4f, cz + nz * rr);

			float sky_bias = 0.50f + 0.50f * nz;
			uint32_t h = nd_m3d_hash(seed + (uint32_t)(ir * 37 + is * 17));
			float grain = (((float)(h & 0xFFu) / 255.0f) - 0.5f) * 0.22f;
			float shade_t = fminf(1.0f, fmaxf(0.0f, 0.48f + 0.24f * sky_bias + 0.14f * h_norm + grain));
			uint32_t col = (shade_t < 0.42f)
				? nd_m3d_lerp_col(col_dark, col_mid, 0.35f + 0.65f * (shade_t / 0.42f))
				: nd_m3d_lerp_col(col_mid, col_lit, (shade_t - 0.42f) / 0.58f);

			if (bark_type == ND_PLANT_BARK_BIRCH) {
				if (h_norm < 0.14f || (h & 7u) == 0u) {
					col = nd_m3d_lerp_col(col_dark, col_mid, 0.32f);
				} else {
					col = nd_m3d_lerp_col(col_mid, col_lit, fminf(1.0f, shade_t * 1.15f));
				}
			} else if (bark_type == ND_PLANT_BARK_SCOTS) {
				if (h_norm > 0.34f) {
					float up_t = fminf(1.0f, (h_norm - 0.34f) / 0.30f);
					uint32_t upper_c = nd_m3d_lerp_col(col_mid, col_lit, 0.35f + 0.65f * shade_t);
					col = nd_m3d_lerp_col(col, upper_c, up_t * 0.88f);
				} else {
					col = nd_m3d_lerp_col(col_dark, col_mid, 0.30f + shade_t * 0.70f);
				}
			}
			float bark_mat = ND_MAT3D_BARK + (float)(bark_type & 7u) * 0.005f;
			ring_verts[ir][is] = nd_m3d_push_vert(b, vx, vy, vz, wind_w, nx, ny, nz, canopy_occl, col, bark_mat);
		}
	}
	for (int ir = 0; ir < rings; ir++) {
		for (int is = 0; is < sides; is++) {
			int next_s = (is + 1) % sides;
			uint32_t a = ring_verts[ir][is];
			uint32_t b0 = ring_verts[ir][next_s];
			uint32_t c = ring_verts[ir + 1][next_s];
			uint32_t d = ring_verts[ir + 1][is];
			nd_m3d_push_tri(b, a, b0, c);
			nd_m3d_push_tri(b, a, c, d);
		}
	}
}

/* Continuous Catmull-Rom Parallel-Transported Multi-Joint Bark Axis Tube:
 * Twist-free Bishop frame sweep with controllable root collar flare and organic bark ribbing. */
static inline void
nd_m3d_add_axis_spline_tube_ex(nd_mesh3d_builder_t *b,
                               const float (*in_pts)[3],
                               const float *in_radii,
                               int in_n_pts,
                               int sides,
                               int is_lateral,
                               float collar_flare,
                               uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                               uint8_t bark_type, float total_h, uint32_t seed)
{
	if (!in_pts || !in_radii || in_n_pts < 2) return;
	if (sides < 4) sides = 4;
	if (sides > 12) sides = 12;
	if (in_n_pts > 24) in_n_pts = 24;

	float pts[48][3];
	float radii[48];
	int n_pts = 0;
	if (in_n_pts >= 3 && in_n_pts <= 20) {
		for (int i = 0; i < in_n_pts - 1 && n_pts < 46; i++) {
			const float *p0 = in_pts[(i > 0) ? (i - 1) : 0];
			const float *p1 = in_pts[i];
			const float *p2 = in_pts[i + 1];
			const float *p3 = in_pts[(i + 2 < in_n_pts) ? (i + 2) : (in_n_pts - 1)];
			float r1 = in_radii[i], r2 = in_radii[i + 1];
			pts[n_pts][0] = p1[0]; pts[n_pts][1] = p1[1]; pts[n_pts][2] = p1[2];
			radii[n_pts] = r1;
			n_pts++;
			float sdx = p2[0] - p1[0], sdy = p2[1] - p1[1], sdz = p2[2] - p1[2];
			float slen = sqrtf(sdx * sdx + sdy * sdy + sdz * sdz);
			int is_collar_seg = (is_lateral && i == 0);
			int is_cap_seg = (i == in_n_pts - 2 && r2 < 0.15f);
			if ((!is_lateral || sides >= 6) && !is_collar_seg && !is_cap_seg &&
			    slen > fmaxf(r1 * 2.5f, 8.0f) && n_pts < 46) {
				pts[n_pts][0] = 0.5625f * (p1[0] + p2[0]) - 0.0625f * (p0[0] + p3[0]);
				pts[n_pts][1] = 0.5625f * (p1[1] + p2[1]) - 0.0625f * (p0[1] + p3[1]);
				pts[n_pts][2] = 0.5625f * (p1[2] + p2[2]) - 0.0625f * (p0[2] + p3[2]);
				radii[n_pts]  = 0.5f * (r1 + r2);
				n_pts++;
			}
		}
		pts[n_pts][0] = in_pts[in_n_pts - 1][0];
		pts[n_pts][1] = in_pts[in_n_pts - 1][1];
		pts[n_pts][2] = in_pts[in_n_pts - 1][2];
		radii[n_pts]  = in_radii[in_n_pts - 1];
		n_pts++;
	} else {
		n_pts = in_n_pts;
		for (int i = 0; i < n_pts; i++) {
			pts[i][0] = in_pts[i][0]; pts[i][1] = in_pts[i][1]; pts[i][2] = in_pts[i][2];
			radii[i] = in_radii[i];
		}
	}

	float tang[48][3];
	for (int i = 0; i < n_pts; i++) {
		int i0 = (i > 0) ? (i - 1) : 0;
		int i1 = (i + 1 < n_pts) ? (i + 1) : (n_pts - 1);
		float tx = pts[i1][0] - pts[i0][0];
		float ty = pts[i1][1] - pts[i0][1];
		float tz = pts[i1][2] - pts[i0][2];
		float len = sqrtf(tx * tx + ty * ty + tz * tz);
		if (len < 1e-4f) {
			tang[i][0] = 0.0f; tang[i][1] = 0.0f; tang[i][2] = 1.0f;
		} else {
			tang[i][0] = tx / len; tang[i][1] = ty / len; tang[i][2] = tz / len;
		}
	}

	float t_prev[3] = { tang[0][0], tang[0][1], tang[0][2] };
	float up_ref[3] = { 0.0f, 1.0f, 0.0f };
	if (fabsf(t_prev[1]) > 0.85f) {
		up_ref[0] = 1.0f; up_ref[1] = 0.0f; up_ref[2] = 0.0f;
	}
	float u_vec[3] = {
		up_ref[1] * t_prev[2] - up_ref[2] * t_prev[1],
		up_ref[2] * t_prev[0] - up_ref[0] * t_prev[2],
		up_ref[0] * t_prev[1] - up_ref[1] * t_prev[0]
	};
	nd_m3d_norm3(u_vec);
	float v_vec[3] = {
		t_prev[1] * u_vec[2] - t_prev[2] * u_vec[1],
		t_prev[2] * u_vec[0] - t_prev[0] * u_vec[2],
		t_prev[0] * u_vec[1] - t_prev[1] * u_vec[0]
	};
	nd_m3d_norm3(v_vec);

	uint32_t ring_verts[48][13];
	for (int i = 0; i < n_pts; i++) {
		if (i > 0) {
			float *t_cur = tang[i];
			float dot_u = u_vec[0] * t_cur[0] + u_vec[1] * t_cur[1] + u_vec[2] * t_cur[2];
			u_vec[0] -= dot_u * t_cur[0];
			u_vec[1] -= dot_u * t_cur[1];
			u_vec[2] -= dot_u * t_cur[2];
			float u_len2 = u_vec[0] * u_vec[0] + u_vec[1] * u_vec[1] + u_vec[2] * u_vec[2];
			if (u_len2 < 1e-6f) {
				float alt[3] = { 0.0f, 0.0f, 1.0f };
				if (fabsf(t_cur[2]) > 0.9f) {
					alt[0] = 1.0f; alt[1] = 0.0f; alt[2] = 0.0f;
				}
				u_vec[0] = alt[1] * t_cur[2] - alt[2] * t_cur[1];
				u_vec[1] = alt[2] * t_cur[0] - alt[0] * t_cur[2];
				u_vec[2] = alt[0] * t_cur[1] - alt[1] * t_cur[0];
			}
			nd_m3d_norm3(u_vec);
			v_vec[0] = t_cur[1] * u_vec[2] - t_cur[2] * u_vec[1];
			v_vec[1] = t_cur[2] * u_vec[0] - t_cur[0] * u_vec[2];
			v_vec[2] = t_cur[0] * u_vec[1] - t_cur[1] * u_vec[0];
			nd_m3d_norm3(v_vec);
			t_prev[0] = t_cur[0]; t_prev[1] = t_cur[1]; t_prev[2] = t_cur[2];
		}

		float t = (float)i / (float)(n_pts - 1);
		float cx = pts[i][0], cy = pts[i][1], cz = pts[i][2];
		float rad = radii[i];

		float flare_h = fmaxf(6.0f, total_h * 0.13f);
		float flare = 1.0f;
		if (!is_lateral && collar_flare > 0.01f && cz < flare_h && pts[0][2] < 1.5f) {
			float f0 = fmaxf(0.0f, 1.0f - cz / flare_h);
			flare = 1.0f + collar_flare * powf(f0, 2.3f);
		} else if (is_lateral && i == 0) {
			flare = 1.18f;
		} else if (is_lateral && i == 1) {
			flare = 1.05f;
		}

		float wind_w = (total_h > 1.0f) ? fminf(0.45f, (cz / total_h) * 0.36f) : 0.1f;
		float h_norm = (total_h > 1.0f) ? fminf(1.0f, fmaxf(0.0f, cz / total_h)) : t;
		float canopy_occl = (h_norm > 0.35f)
			? (0.76f - 0.10f * sinf((h_norm - 0.35f) * 4.5f))
			: (0.64f + 0.30f * (h_norm / 0.35f));

		for (int is = 0; is < sides; is++) {
			float ang = ((float)is / (float)sides) * 6.2831853f;
			float twist_ang = (bark_type == ND_PLANT_BARK_FLUTED) ? (ang + t * 1.45f) : ang;
			float ca = cosf(ang), sa = sinf(ang);
			float rib = 1.0f;
			float rib_wave = 0.0f, rib_deriv = 0.0f;
			float v_ao = canopy_occl;
			if (bark_type == ND_PLANT_BARK_RIBBED) {
				float n_ribs = (sides >= 12) ? 6.0f : ((sides >= 8) ? 4.0f : 3.0f);
				rib_wave  = cosf(ang * n_ribs);
				rib_deriv = -0.85f * sinf(ang * n_ribs);
				rib = 1.0f + 0.24f * rib_wave;
				v_ao *= (rib_wave < 0.0f) ? 0.56f : 1.0f;
			} else if (bark_type == ND_PLANT_BARK_FLUTED) {
				rib_wave  = cosf(twist_ang * 3.0f + (float)(seed & 7u));
				rib_deriv = -0.45f * sinf(twist_ang * 3.0f + (float)(seed & 7u));
				rib = 1.0f + 0.15f * rib_wave;
			} else if (!is_lateral && flare > 1.02f) {
				float fl_w = (flare - 1.0f);
				float ph = (float)(seed & 15u) * 0.42f;
				rib_wave  = 0.65f * cosf(ang * 5.0f + ph) + 0.35f * sinf(ang * 3.0f - ph * 0.7f);
				rib_deriv = (-0.70f * sinf(ang * 5.0f + ph) + 0.28f * cosf(ang * 3.0f - ph * 0.7f)) * fl_w;
				rib = 1.0f + 0.28f * rib_wave * fl_w;
				float lobe_t = fminf(1.0f, fmaxf(0.0f, 0.5f + 0.5f * rib_wave));
				v_ao *= (1.0f - fminf(0.55f, fl_w * 0.85f) * (1.0f - lobe_t));
			} else {
				rib = 1.0f + 0.04f * cosf(ang * 3.0f + t * 3.14f);
			}
			float rr = rad * flare * rib;
			float tan_x = -u_vec[0] * sa + v_vec[0] * ca;
			float tan_y = -u_vec[1] * sa + v_vec[1] * ca;
			float tan_z = -u_vec[2] * sa + v_vec[2] * ca;
			float nx = u_vec[0] * ca + v_vec[0] * sa - tan_x * (0.45f * rib_deriv);
			float ny = u_vec[1] * ca + v_vec[1] * sa - tan_y * (0.45f * rib_deriv);
			float nz = u_vec[2] * ca + v_vec[2] * sa - tan_z * (0.45f * rib_deriv);
			float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
			if (nlen > 1e-4f) { nx /= nlen; ny /= nlen; nz /= nlen; }
			float vx = cx + (u_vec[0] * ca + v_vec[0] * sa) * rr;
			float vy = cy + (u_vec[1] * ca + v_vec[1] * sa) * rr;
			float vz = cz + (u_vec[2] * ca + v_vec[2] * sa) * rr;
			if (!is_lateral && i == 0 && pts[0][2] < 1.5f) {
				vz = -2.0f;
			} else if (vz < -2.0f) {
				vz = -2.0f;
			}

			float sky_bias = 0.50f + 0.50f * nz;
			uint32_t h = nd_m3d_hash(seed + (uint32_t)(i * 37 + is * 17));
			float grain = (((float)(h & 0xFFu) / 255.0f) - 0.5f) * 0.22f;
			float shade_t = fminf(1.0f, fmaxf(0.0f, 0.48f + 0.24f * sky_bias + 0.14f * h_norm + grain));
			uint32_t col = (shade_t < 0.42f)
				? nd_m3d_lerp_col(col_dark, col_mid, 0.35f + 0.65f * (shade_t / 0.42f))
				: nd_m3d_lerp_col(col_mid, col_lit, (shade_t - 0.42f) / 0.58f);

			if (bark_type == ND_PLANT_BARK_RIBBED) {
				col = (rib_wave > 0.25f)
					? nd_m3d_lerp_col(col_mid, col_lit, 0.45f + 0.55f * rib_wave)
					: nd_m3d_lerp_col(col_dark, col_mid, 0.50f + 0.50f * (rib_wave + 1.0f));
			} else if (bark_type == ND_PLANT_BARK_BIRCH) {
				if ((!is_lateral && i == 0 && pts[0][2] < 1.5f) || (is_lateral && i == 0) || ((h & 15u) == 0u)) {
					col = nd_m3d_lerp_col(col_dark, col_mid, 0.38f);
				} else {
					col = nd_m3d_lerp_col(col_mid, col_lit, fminf(1.0f, 0.48f + shade_t * 0.62f));
				}
			} else if (bark_type == ND_PLANT_BARK_SCOTS) {
				if (h_norm > 0.34f) {
					float up_t = fminf(1.0f, (h_norm - 0.34f) / 0.30f);
					uint32_t upper_c = nd_m3d_lerp_col(col_mid, col_lit, 0.35f + 0.65f * shade_t);
					col = nd_m3d_lerp_col(col, upper_c, up_t * 0.88f);
				} else {
					col = nd_m3d_lerp_col(col_dark, col_mid, 0.30f + shade_t * 0.70f);
				}
			}
			float bark_mat = ND_MAT3D_BARK + (float)(bark_type & 7u) * 0.005f;
			ring_verts[i][is] = nd_m3d_push_vert(b, vx, vy, vz, wind_w, nx, ny, nz, v_ao, col, bark_mat);
		}
	}
	for (int i = 0; i < n_pts - 1; i++) {
		for (int is = 0; is < sides; is++) {
			int next_s = (is + 1) % sides;
			uint32_t a  = ring_verts[i][is];
			uint32_t b0 = ring_verts[i][next_s];
			uint32_t c  = ring_verts[i + 1][next_s];
			uint32_t d  = ring_verts[i + 1][is];
			nd_m3d_push_tri(b, a, b0, c);
			nd_m3d_push_tri(b, a, c, d);
		}
	}
}

static inline void
nd_m3d_add_axis_spline_tube(nd_mesh3d_builder_t *b,
                            const float (*in_pts)[3],
                            const float *in_radii,
                            int in_n_pts,
                            int sides,
                            int is_lateral,
                            uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                            uint8_t bark_type, float total_h, uint32_t seed)
{
	nd_m3d_add_axis_spline_tube_ex(b, in_pts, in_radii, in_n_pts, sides, is_lateral, 0.45f,
	                               col_dark, col_mid, col_lit, bark_type, total_h, seed);
}

/* Grounded Catenary Root Buttress Fin:
 * Sweeps smoothly from the lower trunk collar down into the soil (z = -2.0) with a solid
 * grounded ventral underside — zero hovering spider-leg arches! */
static inline void
nd_m3d_add_root_buttress(nd_mesh3d_builder_t *b,
                         float bx, float by,
                         float ang, float trunk_r0,
                         float fin_h, float fin_reach, float fin_thick,
                         uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                         uint8_t bark_type, float total_h, uint32_t seed)
{
	float ca = cosf(ang), sa = sinf(ang);
	float px = -sa, py = ca;
	float bark_mat = ND_MAT3D_BARK + (float)(bark_type & 7u) * 0.005f;
	(void)seed;

	/* 4 cross-sections from inside trunk core (t=0) out to soil edge (t=1) */
	uint32_t v_top[4], v_left[4], v_right[4];
	for (int s = 0; s < 4; s++) {
		float t = (float)s / 3.0f;
		float r_dist = trunk_r0 * 0.45f + fin_reach * t;
		float z_ridge = fin_h * powf(1.0f - t, 1.85f) - 1.8f * t;
		float z_soil  = -2.0f;
		float hw = fin_thick * (1.0f - 0.58f * t);
		float cx = bx + ca * r_dist;
		float cy = by + sa * r_dist;
		float ww = (total_h > 1.0f) ? fminf(0.08f, fmaxf(0.0f, z_ridge / total_h) * 0.15f) : 0.0f;
		float ao_top = 0.58f + 0.24f * (1.0f - t);
		float ao_bot = 0.34f + 0.16f * t;

		v_top[s] = nd_m3d_push_vert(b, cx, cy, z_ridge, ww,
		                            ca * 0.55f, sa * 0.55f, 0.84f, ao_top,
		                            nd_m3d_lerp_col(col_mid, col_lit, 0.45f * (1.0f - t)), bark_mat);
		v_left[s] = nd_m3d_push_vert(b, cx - px * hw, cy - py * hw, z_soil, 0.0f,
		                             -px * 0.85f + ca * 0.30f, -py * 0.85f + sa * 0.30f, 0.32f, ao_bot,
		                             nd_m3d_lerp_col(col_dark, col_mid, 0.45f), bark_mat);
		v_right[s] = nd_m3d_push_vert(b, cx + px * hw, cy + py * hw, z_soil, 0.0f,
		                              px * 0.85f + ca * 0.30f, py * 0.85f + sa * 0.30f, 0.32f, ao_bot,
		                              nd_m3d_lerp_col(col_dark, col_mid, 0.45f), bark_mat);
	}
	for (int s = 0; s < 3; s++) {
		nd_m3d_push_tri(b, v_left[s], v_top[s], v_top[s + 1]);
		nd_m3d_push_tri(b, v_left[s], v_top[s + 1], v_left[s + 1]);
		nd_m3d_push_tri(b, v_top[s], v_right[s], v_right[s + 1]);
		nd_m3d_push_tri(b, v_top[s], v_right[s + 1], v_top[s + 1]);
	}
	nd_m3d_push_tri(b, v_left[3], v_top[3], v_right[3]);
}

/* =========================================================================
 * UV-Encoded Foliage Branchlet Cards, 3D Shoot Clusters & Pinnate Fronds
 * ========================================================================= */

static inline float
nd_m3d_pack_card_u_wind(float u, float wind_w)
{
	float uc = fminf(1.0f, fmaxf(0.0f, u));
	float wc = fminf(0.98f, fmaxf(0.02f, wind_w));
	float u_idx = floorf(uc * 249.0f + 1.0f);
	return u_idx + wc;
}

static inline float
nd_m3d_pack_card_mat_v(float fol_base, float v)
{
	float vc = fminf(1.0f, fmaxf(0.0f, v));
	float span = (fol_base >= 0.319f) ? 0.030f : 0.038f;
	return fol_base + vc * span;
}

/* 3-row x 2-wing doubly curved UV-encoded botanical branchlet sheet (6 verts, 4 tris) */
static inline void
nd_m3d_add_branchlet_card(nd_mesh3d_builder_t *b,
                          float x0, float y0, float z0,
                          float dir_x, float dir_y, float dir_z,
                          float length, float height_arc, float drop_end,
                          float base_half_w, float cup_dz, float roll_rad,
                          float dome_cx, float dome_cy, float dome_cz,
                          float fol_base,
                          uint32_t col_deep, uint32_t col_mid, uint32_t col_lit, uint32_t col_high,
                          float total_h)
{
	float fwd[3] = { dir_x, dir_y, dir_z };
	nd_m3d_norm3(fwd);
	float up_ref[3] = { 0.0f, 0.0f, 1.0f };
	if (fabsf(fwd[2]) > 0.92f) { up_ref[0] = 1.0f; up_ref[2] = 0.0f; }
	float side0[3] = {
		fwd[1] * up_ref[2] - fwd[2] * up_ref[1],
		fwd[2] * up_ref[0] - fwd[0] * up_ref[2],
		fwd[0] * up_ref[1] - fwd[1] * up_ref[0]
	};
	nd_m3d_norm3(side0);
	float up0[3] = {
		side0[1] * fwd[2] - side0[2] * fwd[1],
		side0[2] * fwd[0] - side0[0] * fwd[2],
		side0[0] * fwd[1] - side0[1] * fwd[0]
	};
	nd_m3d_norm3(up0);

	float cr = cosf(roll_rad), sr = sinf(roll_rad);
	float side[3] = {
		side0[0] * cr + up0[0] * sr,
		side0[1] * cr + up0[1] * sr,
		side0[2] * cr + up0[2] * sr
	};
	float card_up[3] = {
		-side0[0] * sr + up0[0] * cr,
		-side0[1] * sr + up0[1] * cr,
		-side0[2] * sr + up0[2] * cr
	};

	float mat_left  = nd_m3d_pack_card_mat_v(fol_base, 0.02f);
	float mat_right = nd_m3d_pack_card_mat_v(fol_base, 0.98f);

	uint32_t v_left[3], v_right[3];
	for (int s = 0; s <= 2; s++) {
		float u = (float)s * 0.5f;
		float width_prof = (s == 0) ? 0.48f : ((s == 1) ? 1.08f : 0.42f);
		float hw = base_half_w * width_prof;
		float reach = length * u;
		float arc_z = height_arc * sinf(u * 2.35f) - drop_end * u * u;
		float cx = x0 + fwd[0] * reach;
		float cy = y0 + fwd[1] * reach;
		float cz = fmaxf(0.4f, z0 + fwd[2] * reach + arc_z);

		float wx_l = cx - side[0] * hw - card_up[0] * (cup_dz * width_prof);
		float wy_l = cy - side[1] * hw - card_up[1] * (cup_dz * width_prof);
		float wz_l = fmaxf(0.4f, cz - side[2] * hw - card_up[2] * (cup_dz * width_prof));

		float wx_r = cx + side[0] * hw - card_up[0] * (cup_dz * width_prof);
		float wy_r = cy + side[1] * hw - card_up[1] * (cup_dz * width_prof);
		float wz_r = fmaxf(0.4f, cz + side[2] * hw - card_up[2] * (cup_dz * width_prof));

		uint32_t c_base = nd_m3d_lerp_col(col_deep, col_mid, 0.52f);
		uint32_t c_edge = (s == 0) ? c_base : ((s == 1) ? col_lit : col_high);
		float h_frac = fminf(1.0f, fmaxf(0.0f, cz / fmaxf(1.0f, total_h)));
		float r_dist = sqrtf(cx * cx + cy * cy);
		float r_frac = fminf(1.0f, r_dist / fmaxf(4.0f, total_h * 0.28f));
		float crown_exp = fminf(1.0f, 0.26f + 0.40f * h_frac + 0.34f * r_frac);
		float ao = fminf(1.0f, (0.32f + 0.46f * crown_exp) * (0.60f + 0.40f * u) + 0.20f * u * crown_exp);
		float raw_ww = fminf(0.98f, fmaxf(0.14f, h_frac) * (0.40f + 0.60f * u));
		float pw_wing = nd_m3d_pack_card_u_wind(u, raw_ww);

		float dm[3] = { cx - dome_cx, cy - dome_cy, (cz - dome_cz) * 1.18f + 2.4f };
		nd_m3d_norm3(dm);
		float nm[3] = {
			dm[0] * 0.72f + card_up[0] * 0.28f,
			dm[1] * 0.72f + card_up[1] * 0.28f,
			dm[2] * 0.72f + card_up[2] * 0.28f
		};
		float nl[3] = {
			nm[0] - side[0] * 0.24f,
			nm[1] - side[1] * 0.24f,
			nm[2] - side[2] * 0.24f
		};
		float nr[3] = {
			nm[0] + side[0] * 0.24f,
			nm[1] + side[1] * 0.24f,
			nm[2] + side[2] * 0.24f
		};

		v_left[s]  = nd_m3d_push_vert(b, wx_l, wy_l, wz_l, pw_wing,
		                              nl[0], nl[1], nl[2], ao,
		                              c_edge, mat_left);
		v_right[s] = nd_m3d_push_vert(b, wx_r, wy_r, wz_r, pw_wing,
		                              nr[0], nr[1], nr[2], ao,
		                              c_edge, mat_right);
	}
	for (int s = 0; s < 2; s++) {
		nd_m3d_push_tri(b, v_left[s], v_right[s], v_right[s + 1]);
		nd_m3d_push_tri(b, v_left[s], v_right[s + 1], v_left[s + 1]);
	}
}

/* True 3D Multi-Plane Intersecting Shoot Cluster (12 or 18 verts, 8 or 12 tris):
 * Replaces single flat horizontal cards with 2-3 intersecting arched sheets rotated in yaw,
 * pitch, and axial roll (+/-54 deg) around the twig tip so canopies have genuine 3D volume
 * from eye-level, oblique, and top-down angles with zero edge-on pancake disappearing. */
static inline void
nd_m3d_add_shoot_cluster_3d(nd_mesh3d_builder_t *b,
                            float ax, float ay, float az,
                            float dir_x, float dir_y, float dir_z,
                            float rad_wu, float vertical_scale,
                            float dome_cx, float dome_cy, float dome_cz,
                            int n_planes, float fol_base,
                            uint32_t col_deep, uint32_t col_mid, uint32_t col_lit, uint32_t col_high,
                            float total_h, uint32_t seed)
{
	if (n_planes < 2) n_planes = 2;
	if (n_planes > 3) n_planes = 3;
	float base_az = atan2f(dir_y, dir_x);
	float len = fmaxf(4.0f, rad_wu * 1.65f);
	float hw  = fmaxf(2.4f, rad_wu * 0.72f);
	float v_s = plant_clampf(vertical_scale, 0.55f, 1.45f);
	float jit = nd_m3d_rand_signed(seed + 13u) * 0.28f;

	/* Plane 0: Primary vaulted horizontal-to-tilted arched canopy spray */
	{
		float a0 = base_az + jit;
		float ca = cosf(a0), sa = sinf(a0);
		float dz0 = plant_clampf(dir_z * 0.55f + 0.14f, -0.25f, 0.65f);
		float sx = ax - ca * (len * 0.34f);
		float sy = ay - sa * (len * 0.34f);
		float sz = fmaxf(0.8f, az - dz0 * (len * 0.24f) - len * 0.04f);
		nd_m3d_add_branchlet_card(b, sx, sy, sz,
		                          ca, sa, dz0,
		                          len, len * 0.20f * v_s, len * 0.14f * v_s,
		                          hw, hw * 0.16f, nd_m3d_rand_signed(seed + 29u) * 0.24f,
		                          dome_cx, dome_cy, dome_cz,
		                          fol_base, col_deep, col_mid, col_lit, col_high, total_h);
	}

	/* Plane 1: Crossed diagonal vertical-volume plane (+58 deg roll, +62 deg yaw) */
	{
		float a1 = base_az + 1.08f + jit * 0.7f;
		float ca = cosf(a1), sa = sinf(a1);
		float dz1 = plant_clampf(dir_z * 0.40f + 0.34f * v_s, -0.15f, 0.78f);
		float sx = ax - ca * (len * 0.38f);
		float sy = ay - sa * (len * 0.38f);
		float sz = fmaxf(0.8f, az - dz1 * (len * 0.30f));
		nd_m3d_add_branchlet_card(b, sx, sy, sz,
		                          ca, sa, dz1,
		                          len * 0.94f, len * 0.18f * v_s, len * 0.12f * v_s,
		                          hw * (0.86f + 0.16f * v_s), hw * 0.12f, 1.02f,
		                          dome_cx, dome_cy, dome_cz,
		                          fol_base, col_deep, col_mid, col_lit, col_high, total_h);
	}

	/* Plane 2: Counter-crossed diagonal plane (-58 deg roll, -65 deg yaw) for full 360-deg puff */
	if (n_planes >= 3) {
		float a2 = base_az - 1.14f + jit * 0.6f;
		float ca = cosf(a2), sa = sinf(a2);
		float dz2 = plant_clampf(dir_z * 0.35f + 0.24f * v_s, -0.20f, 0.72f);
		float sx = ax - ca * (len * 0.38f);
		float sy = ay - sa * (len * 0.38f);
		float sz = fmaxf(0.8f, az - dz2 * (len * 0.28f));
		nd_m3d_add_branchlet_card(b, sx, sy, sz,
		                          ca, sa, dz2,
		                          len * 0.90f, len * 0.16f * v_s, len * 0.14f * v_s,
		                          hw * (0.84f + 0.16f * v_s), hw * 0.12f, -1.04f,
		                          dome_cx, dome_cy, dome_cz,
		                          fol_base, col_deep, col_mid, col_lit, col_high, total_h);
	}
}

/* 5-Segment 3D Catenary-Arched Pinnate Frond (for Royal Palm & Tree Fern):
 * Emits a curved midrib spine + two angled V-trough pinnae wings along a parabolic arch. */
static inline void
nd_m3d_add_frond_arch(nd_mesh3d_builder_t *b,
                      float x0, float y0, float z0,
                      float az_rad, float pitch_up,
                      float frond_len, float droop_amt, float half_w,
                      float dome_cx, float dome_cy, float dome_cz,
                      uint32_t col_deep, uint32_t col_mid, uint32_t col_lit, uint32_t col_high,
                      float total_h)
{
	float ca = cosf(az_rad), sa = sinf(az_rad);
	float px = -sa, py = ca;
	float mat_left  = nd_m3d_pack_card_mat_v(ND_MAT3D_FOL_BLADE, 0.02f);
	float mat_mid   = nd_m3d_pack_card_mat_v(ND_MAT3D_FOL_BLADE, 0.50f);
	float mat_right = nd_m3d_pack_card_mat_v(ND_MAT3D_FOL_BLADE, 0.98f);

	const int segs = 5;
	uint32_t vl[6], vm[6], vr[6];
	for (int s = 0; s <= segs; s++) {
		float u = (float)s / (float)segs;
		float reach = frond_len * u * (1.0f - 0.14f * u * u);
		float cz = fmaxf(0.8f, z0 + frond_len * (pitch_up * u - droop_amt * u * u));
		float cx = x0 + ca * reach;
		float cy = y0 + sa * reach;

		float w_prof = sinf(powf(u, 0.65f) * 3.00f);
		if (s == 0) w_prof = 0.22f;
		if (s == segs) w_prof = 0.08f;
		float hw = half_w * fmaxf(0.08f, w_prof);
		float v_drop = hw * (0.26f + 0.18f * u); /* Natural V-trough pinnae droop */

		float h_frac = plant_clampf(cz / fmaxf(1.0f, total_h), 0.0f, 1.0f);
		float raw_ww = plant_clampf(0.18f + 0.78f * u * h_frac, 0.04f, 0.96f);
		float pw = nd_m3d_pack_card_u_wind(u, raw_ww);
		float ao = 0.42f + 0.56f * u;

		float dm[3] = { cx - dome_cx, cy - dome_cy, (cz - dome_cz) * 1.1f + 3.0f };
		nd_m3d_norm3(dm);
		uint32_t cm = (u < 0.35f) ? col_deep : ((u < 0.72f) ? col_mid : col_lit);
		uint32_t ce = (u < 0.25f) ? col_mid : ((u < 0.75f) ? col_lit : col_high);

		vl[s] = nd_m3d_push_vert(b, cx - px * hw, cy - py * hw, fmaxf(0.6f, cz - v_drop), pw,
		                         dm[0] - px * 0.35f, dm[1] - py * 0.35f, dm[2] + 0.30f, ao, ce, mat_left);
		vm[s] = nd_m3d_push_vert(b, cx, cy, cz, pw,
		                         dm[0], dm[1], dm[2] + 0.45f, ao * 0.88f, cm, mat_mid);
		vr[s] = nd_m3d_push_vert(b, cx + px * hw, cy + py * hw, fmaxf(0.6f, cz - v_drop), pw,
		                         dm[0] + px * 0.35f, dm[1] + py * 0.35f, dm[2] + 0.30f, ao, ce, mat_right);
	}
	for (int s = 0; s < segs; s++) {
		nd_m3d_push_tri(b, vl[s], vm[s], vm[s + 1]);
		nd_m3d_push_tri(b, vl[s], vm[s + 1], vl[s + 1]);
		nd_m3d_push_tri(b, vm[s], vr[s], vr[s + 1]);
		nd_m3d_push_tri(b, vm[s], vr[s + 1], vm[s + 1]);
	}
}

/* 3D Cupped Leaf-Frond Spray (for herbaceous cauline leaves) */
static inline void
nd_m3d_add_leaf_frond_spray(nd_mesh3d_builder_t *b,
                            float x0, float y0, float z0,
                            float dir_x, float dir_y,
                            float length, float height_arc, float drop_end,
                            float base_half_w, float cup_dz,
                            uint32_t col_deep, uint32_t col_mid, uint32_t col_lit, uint32_t col_high,
                            float total_h)
{
	nd_m3d_add_branchlet_card(b, x0, y0, z0,
	                          dir_x, dir_y, 0.22f,
	                          length, height_arc, drop_end,
	                          base_half_w, cup_dz, 0.0f,
	                          0.0f, 0.0f, total_h * 0.45f,
	                          ND_MAT3D_FOL_OVATE,
	                          col_deep, col_mid, col_lit, col_high, total_h);
}

/* Multi-Card Foliage Bough Cluster (used by shrubs, herbs, and understory props) */
static inline void
nd_m3d_add_foliage_bough_cluster_ex(nd_mesh3d_builder_t *b,
                                    float cx, float cy, float cz,
                                    float rx, float ry, float rz,
                                    float fol_base,
                                    uint32_t col_deep, uint32_t col_mid, uint32_t col_lit, uint32_t col_high,
                                    float total_h, uint32_t seed)
{
	float rad = 0.5f * (rx + ry);
	float v_scale = plant_clampf(rz / fmaxf(2.0f, rad), 0.65f, 1.35f);
	float az = nd_m3d_rand01(seed + 19u) * 6.2831853f;
	nd_m3d_add_shoot_cluster_3d(b, cx, cy, cz,
	                            cosf(az), sinf(az), 0.18f,
	                            rad, v_scale,
	                            cx, cy, cz - rz * 0.25f,
	                            3, fol_base,
	                            col_deep, col_mid, col_lit, col_high,
	                            total_h, seed);
}

/* 3D Arching Monocot Sword-Blade / Broad Tropical Paddle / Basal Rosette Leaf */
static inline void
nd_m3d_add_arching_blade(nd_mesh3d_builder_t *b,
                         float x0, float y0, float z0,
                         float dir_x, float dir_y,
                         float length, float height_arc, float drop_end,
                         float base_half_w,
                         uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                         float total_h)
{
	float pdir[2] = { -dir_y, dir_x };
	float pl = sqrtf(pdir[0] * pdir[0] + pdir[1] * pdir[1]);
	if (pl > 1e-5f) { pdir[0] /= pl; pdir[1] /= pl; }

	const int segs = 7;
	uint32_t v_left[8], v_mid[8], v_right[8];
	for (int s = 0; s <= segs; s++) {
		float t = (float)s / (float)segs;
		float reach = length * t;
		float z = fmaxf(0.4f, z0 + height_arc * sinf(t * 2.15f) - drop_end * t * t);
		float w_prof = sinf(powf(t, 0.72f) * 3.04f);
		if (s == 0) w_prof = 0.24f;
		if (s == segs) w_prof = 0.04f;
		float hw = base_half_w * fmaxf(0.04f, w_prof);
		float cup_z = hw * 0.16f;
		float cx = x0 + dir_x * reach;
		float cy = y0 + dir_y * reach;

		float nx = dir_x * 0.38f;
		float ny = dir_y * 0.38f;
		float nz = 0.92f - 0.42f * t;

		uint32_t col_m = (t < 0.35f) ? col_dark : ((t < 0.70f) ? col_mid : col_lit);
		uint32_t col_e = (t < 0.25f) ? col_dark : col_lit;
		float ao = 0.48f + 0.52f * t;
		float ww = fminf(0.95f, fmaxf(0.12f, z / fmaxf(1.0f, total_h)) * (0.35f + 0.65f * t));

		v_left[s]  = nd_m3d_push_vert(b, cx - pdir[0] * hw, cy - pdir[1] * hw, fmaxf(0.4f, z + cup_z), ww,
		                              nx - pdir[0] * 0.34f, ny - pdir[1] * 0.34f, nz, ao, col_e, ND_MAT3D_FOLIAGE_CORE);
		v_mid[s]   = nd_m3d_push_vert(b, cx, cy, z, ww,
		                              nx, ny, nz + 0.10f, ao * 0.92f, col_m, ND_MAT3D_FOLIAGE_CORE);
		v_right[s] = nd_m3d_push_vert(b, cx + pdir[0] * hw, cy + pdir[1] * hw, fmaxf(0.4f, z + cup_z), ww,
		                              nx + pdir[0] * 0.34f, ny + pdir[1] * 0.34f, nz, ao, col_e, ND_MAT3D_FOLIAGE_CORE);
	}
	for (int s = 0; s < segs; s++) {
		nd_m3d_push_tri(b, v_left[s], v_mid[s], v_mid[s + 1]);
		nd_m3d_push_tri(b, v_left[s], v_mid[s + 1], v_left[s + 1]);
		nd_m3d_push_tri(b, v_mid[s], v_right[s], v_right[s + 1]);
		nd_m3d_push_tri(b, v_mid[s], v_right[s + 1], v_mid[s + 1]);
	}
}

/* 3D N-Petal Radial Flower Corolla / Capitulum with Contrasting Central Disc */
static inline void
nd_m3d_add_blossom_star_ex(nd_mesh3d_builder_t *b,
                           float cx, float cy, float cz,
                           float r_outer, float r_height,
                           uint32_t col_petal_lit, uint32_t col_petal_shade, uint32_t col_center,
                           float total_h,
                           int n_petals, float disc_frac, float tilt_pitch)
{
	if (n_petals < 5) n_petals = 5;
	if (n_petals > 16) n_petals = 16;
	float ww = fminf(0.95f, cz / fmaxf(1.0f, total_h));
	float h_cup = fminf(r_height, r_outer * 0.34f);
	float ct_tilt = cosf(tilt_pitch);
	float st_tilt = sinf(tilt_pitch);
	float ny_n = st_tilt, nz_n = ct_tilt;
	uint32_t v_top = nd_m3d_push_vert(b, cx, cy + ny_n * h_cup * 0.65f, fmaxf(0.4f, cz + nz_n * h_cup * 0.65f), ww,
	                                  0.0f, ny_n, nz_n, 0.99f, col_center, ND_MAT3D_BLOSSOM);
	uint32_t v_bot = nd_m3d_push_vert(b, cx, cy - ny_n * h_cup * 0.45f, fmaxf(0.4f, cz - nz_n * h_cup * 0.45f), ww,
	                                  0.0f, -ny_n, -nz_n, 0.58f, col_petal_shade, ND_MAT3D_BLOSSOM);
	uint32_t disc[16], tips[16], clefts[16];
	float step = 6.2831853f / (float)n_petals;
	float r_disc  = r_outer * plant_clampf(disc_frac, 0.24f, 0.60f);
	float r_cleft = r_disc + (r_outer - r_disc) * 0.20f;
	for (int i = 0; i < n_petals; i++) {
		float ang_tip   = (float)i * step;
		float ang_cleft = ang_tip + 0.5f * step;
		float ct = cosf(ang_tip),   st = sinf(ang_tip);
		float cc = cosf(ang_cleft), sc = sinf(ang_cleft);

		float dx_d = ct * r_disc,  dy_d = st * r_disc * ct_tilt + ny_n * h_cup * 0.48f,  dz_d = -st * r_disc * st_tilt + nz_n * h_cup * 0.48f;
		float dx_t = ct * r_outer, dy_t = st * r_outer * ct_tilt + ny_n * h_cup * 0.22f, dz_t = -st * r_outer * st_tilt + nz_n * h_cup * 0.22f;
		float dx_c = cc * r_cleft, dy_c = sc * r_cleft * ct_tilt + ny_n * h_cup * 0.30f, dz_c = -sc * r_cleft * st_tilt + nz_n * h_cup * 0.30f;

		disc[i] = nd_m3d_push_vert(b, cx + dx_d, cy + dy_d, fmaxf(0.4f, cz + dz_d), ww,
		                           ct * 0.22f, ny_n * 0.90f + st * 0.15f, nz_n * 0.90f, 0.94f, col_center, ND_MAT3D_BLOSSOM);
		tips[i] = nd_m3d_push_vert(b, cx + dx_t, cy + dy_t, fmaxf(0.4f, cz + dz_t), ww,
		                           ct * 0.35f, ny_n * 0.85f + st * 0.22f, nz_n * 0.85f, 0.96f, col_petal_lit, ND_MAT3D_BLOSSOM);
		clefts[i] = nd_m3d_push_vert(b, cx + dx_c, cy + dy_c, fmaxf(0.4f, cz + dz_c), ww,
		                             cc * 0.28f, ny_n * 0.88f + sc * 0.18f, nz_n * 0.88f, 0.84f, col_petal_shade, ND_MAT3D_BLOSSOM);
	}
	for (int i = 0; i < n_petals; i++) {
		int next = (i + 1) % n_petals;
		int prev = (i + n_petals - 1) % n_petals;
		nd_m3d_push_tri(b, disc[i], disc[next], v_top);
		nd_m3d_push_tri(b, disc[i], tips[i], clefts[i]);
		nd_m3d_push_tri(b, disc[i], clefts[prev], tips[i]);
		nd_m3d_push_tri(b, disc[i], disc[next], clefts[i]);
		nd_m3d_push_tri(b, clefts[i], tips[i], v_bot);
		nd_m3d_push_tri(b, tips[next], clefts[i], v_bot);
	}
}

static inline void
nd_m3d_add_blossom_star(nd_mesh3d_builder_t *b,
                        float cx, float cy, float cz,
                        float r_outer, float r_height,
                        uint32_t col_petal_lit, uint32_t col_petal_shade, uint32_t col_center,
                        float total_h)
{
	nd_m3d_add_blossom_star_ex(b, cx, cy, cz, r_outer, r_height,
	                           col_petal_lit, col_petal_shade, col_center,
	                           total_h, 5, 0.32f, 0.26f);
}

static inline void
nd_m3d_add_fruit_berry(nd_mesh3d_builder_t *b,
                       float cx, float cy, float cz,
                       float rad, uint32_t col_ripe, uint32_t col_shade,
                       float total_h)
{
	float ww = fminf(0.92f, cz / fmaxf(1.0f, total_h));
	uint32_t v_top = nd_m3d_push_vert(b, cx, cy, cz + rad * 0.88f, ww,
	                                  0.0f, 0.0f, 1.0f, 0.95f, col_ripe, ND_MAT3D_BLOSSOM);
	uint32_t v_bot = nd_m3d_push_vert(b, cx, cy, fmaxf(0.4f, cz - rad * 0.88f), ww,
	                                  0.0f, 0.0f, -1.0f, 0.55f, col_shade, ND_MAT3D_BLOSSOM);
	uint32_t ring[6];
	for (int i = 0; i < 6; i++) {
		float ang = ((float)i / 6.0f) * 6.2831853f;
		float ca = cosf(ang), sa = sinf(ang);
		ring[i] = nd_m3d_push_vert(b, cx + ca * rad, cy + sa * rad, fmaxf(0.4f, cz), ww,
		                           ca * 0.86f, sa * 0.86f, 0.35f, 0.90f, col_ripe, ND_MAT3D_BLOSSOM);
	}
	for (int i = 0; i < 6; i++) {
		int next = (i + 1) % 6;
		nd_m3d_push_tri(b, ring[i], ring[next], v_top);
		nd_m3d_push_tri(b, ring[next], ring[i], v_bot);
	}
}

static inline void
nd_m3d_add_cladode_pad(nd_mesh3d_builder_t *b,
                       float bx, float by, float bz,
                       float dir_x, float dir_y, float dir_z,
                       float face_yaw,
                       float pad_len, float pad_w, float pad_thick,
                       uint32_t col_dark, uint32_t col_mid, uint32_t col_lit,
                       float total_h, uint32_t seed,
                       float out_tip[3])
{
	float t_vec[3] = { dir_x, dir_y, dir_z };
	nd_m3d_norm3(t_vec);
	float ref_u[3] = { cosf(face_yaw), sinf(face_yaw), 0.0f };
	float dot_ut = ref_u[0] * t_vec[0] + ref_u[1] * t_vec[1] + ref_u[2] * t_vec[2];
	float u_vec[3] = { ref_u[0] - dot_ut * t_vec[0], ref_u[1] - dot_ut * t_vec[1], ref_u[2] - dot_ut * t_vec[2] };
	if (u_vec[0] * u_vec[0] + u_vec[1] * u_vec[1] + u_vec[2] * u_vec[2] < 1e-4f) {
		u_vec[0] = 1.0f; u_vec[1] = 0.0f; u_vec[2] = 0.0f;
	}
	nd_m3d_norm3(u_vec);
	float v_vec[3] = {
		t_vec[1] * u_vec[2] - t_vec[2] * u_vec[1],
		t_vec[2] * u_vec[0] - t_vec[0] * u_vec[2],
		t_vec[0] * u_vec[1] - t_vec[1] * u_vec[0]
	};
	nd_m3d_norm3(v_vec);

	static const float zf[5] = { 0.00f, 0.25f, 0.56f, 0.84f, 1.00f };
	static const float wf[5] = { 0.28f, 0.72f, 1.00f, 0.82f, 0.22f };
	static const float tf[5] = { 0.72f, 1.00f, 0.96f, 0.78f, 0.26f };
	uint32_t rv[5][8];
	float mat = ND_MAT3D_BARK + (float)(ND_PLANT_BARK_RIBBED & 7u) * 0.005f;
	for (int r = 0; r < 5; r++) {
		float cx = bx + t_vec[0] * (pad_len * zf[r]);
		float cy = by + t_vec[1] * (pad_len * zf[r]);
		float cz = bz + t_vec[2] * (pad_len * zf[r]);
		float rx = pad_w * 0.5f * wf[r];
		float ry = pad_thick * 0.5f * tf[r];
		float ww = fminf(0.40f, fmaxf(0.02f, cz / fmaxf(1.0f, total_h)) * 0.30f);
		for (int s = 0; s < 8; s++) {
			float ang = ((float)s / 8.0f) * 6.2831853f;
			float ca = cosf(ang), sa = sinf(ang);
			float px = cx + u_vec[0] * (ca * rx) + v_vec[0] * (sa * ry);
			float py = cy + u_vec[1] * (ca * rx) + v_vec[1] * (sa * ry);
			float pz = fmaxf(-1.0f, cz + u_vec[2] * (ca * rx) + v_vec[2] * (sa * ry));
			float nx = u_vec[0] * (ca / fmaxf(0.2f, rx)) + v_vec[0] * (sa / fmaxf(0.2f, ry));
			float ny = u_vec[1] * (ca / fmaxf(0.2f, rx)) + v_vec[1] * (sa / fmaxf(0.2f, ry));
			float nz = u_vec[2] * (ca / fmaxf(0.2f, rx)) + v_vec[2] * (sa / fmaxf(0.2f, ry)) + (r == 4 ? 0.6f : 0.0f);
			float nl = sqrtf(nx * nx + ny * ny + nz * nz);
			if (nl > 1e-4f) { nx /= nl; ny /= nl; nz /= nl; }
			uint32_t h = nd_m3d_hash(seed + (uint32_t)(r * 23 + s * 11));
			float st = plant_clampf(0.38f + 0.34f * zf[r] + 0.18f * nz + (((float)(h & 63u) / 63.0f) - 0.5f) * 0.14f, 0.0f, 1.0f);
			uint32_t col = (st < 0.45f)
				? nd_m3d_lerp_col(col_dark, col_mid, st / 0.45f)
				: nd_m3d_lerp_col(col_mid, col_lit, (st - 0.45f) / 0.55f);
			float ao = 0.62f + 0.36f * zf[r];
			rv[r][s] = nd_m3d_push_vert(b, px, py, pz, ww, nx, ny, nz, ao, col, mat);
		}
	}
	for (int r = 0; r < 4; r++) {
		for (int s = 0; s < 8; s++) {
			int ns = (s + 1) & 7;
			nd_m3d_push_tri(b, rv[r][s], rv[r][ns], rv[r + 1][ns]);
			nd_m3d_push_tri(b, rv[r][s], rv[r + 1][ns], rv[r + 1][s]);
		}
	}
	float tx = bx + t_vec[0] * (pad_len * 1.03f);
	float ty = by + t_vec[1] * (pad_len * 1.03f);
	float tz = fmaxf(0.5f, bz + t_vec[2] * (pad_len * 1.03f));
	uint32_t v_apex = nd_m3d_push_vert(b, tx, ty, tz, fminf(0.40f, tz / fmaxf(1.0f, total_h) * 0.30f),
	                                   t_vec[0], t_vec[1], t_vec[2], 0.96f, col_lit, mat);
	for (int s = 0; s < 8; s++) {
		nd_m3d_push_tri(b, rv[4][s], rv[4][(s + 1) & 7], v_apex);
	}
	if (out_tip) {
		out_tip[0] = tx;
		out_tip[1] = ty;
		out_tip[2] = tz;
	}
}

static inline void
nd_m3d_add_pendulous_bracts(nd_mesh3d_builder_t *b,
                            float x0, float y0, float z0,
                            float dir_x, float dir_y,
                            float raceme_len, float bract_w,
                            uint32_t col_prim, uint32_t col_tip,
                            float total_h)
{
	float rx = -dir_y, ry = dir_x;
	int n_bracts = 6;
	float prev_x = x0, prev_y = y0, prev_z = z0;
	for (int i = 0; i < n_bracts; i++) {
		float t = (float)(i + 1) / (float)n_bracts;
		float side = (i & 1) ? 1.0f : -1.0f;
		float cx = x0 + dir_x * (raceme_len * 0.16f * t) + rx * (side * bract_w * 0.25f);
		float cy = y0 + dir_y * (raceme_len * 0.16f * t) + ry * (side * bract_w * 0.25f);
		float cz = fmaxf(2.0f, z0 - raceme_len * t);
		nd_m3d_add_trunk_tube_ex(b, prev_x, prev_y, prev_z, fmaxf(0.35f, bract_w * 0.14f),
		                         cx, cy, cz, fmaxf(0.30f, bract_w * 0.12f),
		                         4, 1, col_prim, col_prim, col_tip,
		                         ND_PLANT_BARK_HERB, 0.01f, total_h, (uint32_t)(i * 31 + 7));
		float blen = bract_w * (1.85f - 0.55f * t);
		float bw   = bract_w * (0.58f - 0.15f * t);
		float bx = cx + (dir_x * 0.55f + rx * side * 0.84f) * blen;
		float by = cy + (dir_y * 0.55f + ry * side * 0.84f) * blen;
		float bz = fmaxf(1.5f, cz - blen * 0.28f);
		float mx = 0.5f * (cx + bx), my = 0.5f * (cy + by), mz = 0.5f * (cz + bz) + bw * 0.55f;
		float ww = fminf(0.90f, cz / fmaxf(1.0f, total_h));
		uint32_t v0 = nd_m3d_push_vert(b, cx, cy, cz + bw * 0.35f, ww, 0.0f, 0.0f, 1.0f, 0.90f, col_prim, ND_MAT3D_BLOSSOM);
		uint32_t v1 = nd_m3d_push_vert(b, mx + dir_x * bw * 0.3f, my + dir_y * bw * 0.3f, mz, ww, dir_x, dir_y, 0.6f, 0.96f, col_prim, ND_MAT3D_BLOSSOM);
		uint32_t v2 = nd_m3d_push_vert(b, mx - dir_x * bw * 0.3f, my - dir_y * bw * 0.3f, cz - bw * 0.45f, ww, -dir_x, -dir_y, -0.4f, 0.72f, col_prim, ND_MAT3D_BLOSSOM);
		uint32_t v3 = nd_m3d_push_vert(b, bx, by, bz, ww, dir_x * 0.5f, dir_y * 0.5f, 0.5f, 0.98f, col_tip, ND_MAT3D_BLOSSOM);
		nd_m3d_push_tri(b, v0, v1, v3);
		nd_m3d_push_tri(b, v0, v3, v2);
		nd_m3d_push_tri(b, v1, v2, v3);
		prev_x = cx; prev_y = cy; prev_z = cz;
	}
}

/* =========================================================================
 * Ellipsoidal Crown-Cavity AO & Spherical Dome Normal Post-Pass
 * ========================================================================= */

static inline void
nd_m3d_apply_crown_ao(nd_mesh3d_builder_t *b, uint32_t wood_v_start, uint32_t fol_v_start)
{
	if (!b || fol_v_start >= b->vert_count)
		return;
	float fxmin = 1e9f, fxmax = -1e9f;
	float fymin = 1e9f, fymax = -1e9f;
	float fzmin = 1e9f, fzmax = -1e9f;
	uint32_t fol_cnt = 0u;
	for (uint32_t vi = fol_v_start; vi < b->vert_count; vi++) {
		float m = b->verts[vi].col[3];
		if (m >= 0.18f && m <= 0.36f) {
			float vx = b->verts[vi].pos[0];
			float vy = b->verts[vi].pos[1];
			float vz = b->verts[vi].pos[2];
			if (vx < fxmin) fxmin = vx;
			if (vx > fxmax) fxmax = vx;
			if (vy < fymin) fymin = vy;
			if (vy > fymax) fymax = vy;
			if (vz < fzmin) fzmin = vz;
			if (vz > fzmax) fzmax = vz;
			fol_cnt++;
		}
	}
	if (fol_cnt < 6u)
		return;

	float ccx = 0.5f * (fxmin + fxmax);
	float ccy = 0.5f * (fymin + fymax);
	float ccz = 0.5f * (fzmin + fzmax);
	float crx = fmaxf(4.0f, 0.5f * (fxmax - fxmin));
	float cry = fmaxf(4.0f, 0.5f * (fymax - fymin));
	float crz = fmaxf(4.0f, 0.5f * (fzmax - fzmin));
	float fz_span = fmaxf(4.0f, fzmax - fzmin);

	for (uint32_t vi = fol_v_start; vi < b->vert_count; vi++) {
		float m = b->verts[vi].col[3];
		if (m < 0.18f || m > 0.36f)
			continue;
		float dx_c = (b->verts[vi].pos[0] - ccx) / crx;
		float dy_c = (b->verts[vi].pos[1] - ccy) / cry;
		float dz_c = (b->verts[vi].pos[2] - ccz) / crz;
		float d_shell = sqrtf(dx_c * dx_c + dy_c * dy_c + dz_c * dz_c);
		float h_crown = plant_clampf((b->verts[vi].pos[2] - fzmin) / fz_span, 0.0f, 1.0f);
		float s_t = plant_clampf((d_shell - 0.14f) / 0.90f, 0.0f, 1.0f);
		s_t = s_t * s_t * (3.0f - 2.0f * s_t);
		float card_ao = b->verts[vi].norm[3];
		float cavity_ao = plant_clampf(0.14f + 0.54f * s_t + 0.30f * h_crown, 0.14f, 1.00f);
		b->verts[vi].norm[3] = plant_clampf(cavity_ao * (0.78f + 0.26f * card_ao), 0.14f, 1.00f);

		float dome_n[3] = { dx_c, dy_c, dz_c * 1.15f + 0.18f };
		nd_m3d_norm3(dome_n);
		float nx = dome_n[0] * 0.68f + b->verts[vi].norm[0] * 0.32f;
		float ny = dome_n[1] * 0.68f + b->verts[vi].norm[1] * 0.32f;
		float nz = dome_n[2] * 0.68f + b->verts[vi].norm[2] * 0.32f;
		float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
		if (nlen > 1e-4f) {
			b->verts[vi].norm[0] = nx / nlen;
			b->verts[vi].norm[1] = ny / nlen;
			b->verts[vi].norm[2] = nz / nlen;
		}
	}

	/* Gently shade woody limbs tucked deep inside the leafy crown vault */
	for (uint32_t vi = wood_v_start; vi < fol_v_start; vi++) {
		float vz = b->verts[vi].pos[2];
		if (vz <= fzmin - crz * 0.15f)
			continue;
		float dx_c = (b->verts[vi].pos[0] - ccx) / crx;
		float dy_c = (b->verts[vi].pos[1] - ccy) / cry;
		float dz_c = (vz - ccz) / crz;
		float d_shell = sqrtf(dx_c * dx_c + dy_c * dy_c + dz_c * dz_c);
		if (d_shell < 1.02f) {
			float w_t = plant_clampf((d_shell - 0.18f) / 0.84f, 0.0f, 1.0f);
			w_t = w_t * w_t * (3.0f - 2.0f * w_t);
			float shade_m = 0.32f + 0.66f * w_t;
			b->verts[vi].norm[3] = plant_clampf(b->verts[vi].norm[3] * shade_m, 0.16f, 1.0f);
		}
	}
}

/* Finalize nd_mesh3d_slice_t metadata from emitted mesh bounds */
static inline void
nd_m3d_finalize_slice(nd_mesh3d_builder_t *b, uint32_t v_start, uint32_t i_start,
                      float w_total, float h_total, nd_mesh3d_slice_t *out_slice)
{
	if (!out_slice)
		return;
	float max_sp = 72.0f;
	float sp_scale = (w_total > max_sp || h_total > max_sp)
		? (max_sp / fmaxf(w_total, h_total))
		: 1.0f;
	uint16_t sw = (uint16_t)fmaxf(8.0f, fminf(248.0f, floorf(w_total * sp_scale + 0.5f)));
	uint16_t sh = (uint16_t)fmaxf(6.0f, fminf(248.0f, floorf(h_total * sp_scale + 0.5f)));
	out_slice->first_vert = v_start;
	out_slice->vert_count = b->vert_count - v_start;
	out_slice->first_idx  = i_start;
	out_slice->idx_count  = b->idx_count - i_start;
	out_slice->mesh_w_wu  = w_total;
	out_slice->mesh_h_wu  = h_total;
	out_slice->sprite_w   = sw;
	out_slice->sprite_h   = sh;
	out_slice->anchor_y   = (uint8_t)(sh > 64 ? 6u : 3u);
	out_slice->shadow_rx  = (uint8_t)(sw * 0.34f);
	out_slice->shadow_ry  = (uint8_t)(sw * 0.22f);
	out_slice->pad0       = 0;
}

#ifdef __cplusplus
}
#endif

#endif /* !ND_PLANT_MESH_PRIM_H */
