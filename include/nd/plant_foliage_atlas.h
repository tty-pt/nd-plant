/*
 * plant_foliage_atlas.h — Pure-C Startup-Baked Botanical Branchlet Texture Atlas.
 *
 * Lives in external/nd-plant/include/nd/plant_foliage_atlas.h so all botanical
 * foliage texture generation belongs to nd-plant.
 *
 * Generates a deterministic 512x512 RGBA8 botanical branchlet atlas (2x2 tiles of 256x256)
 * with an 8-level CPU mipmap chain (levels 0..7, down to 4x4 so tiles stay 100% isolated)
 * using alpha-coverage preservation across mip levels so distant crowns remain
 * lush and never thin out or shimmer.
 *
 * Tile layout (u = longitudinal stem [0..1] along +X, v = lateral width [0..1] along +Y),
 * indexed strictly by continuous leaf morphology traits (never species IDs):
 *   (0, 0) Tile 0: ACICULAR — Pectinate needle shoot with central + lateral woody twigs & ~240 needles
 *   (1, 0) Tile 1: OVATE    — Forked broadleaf shoot with overlapping serrated ovate/elliptic leaves & venation
 *   (0, 1) Tile 2: LOBED    — Forked shoot with overlapping pinnately/palmately lobed leaves & venation
 *   (1, 1) Tile 3: PINNATE  — Feathery compound bipinnate/pinnate pinnae & slender lanceolate frond shoot
 *
 * RGBA8 Channel Packing:
 *   R: Botanical shade / depth / vein highlight [0..255]
 *   G: Tangent micro-normal roll across leaf fold / needle ridge (128 = neutral, 0..255 -> -1..+1)
 *   B: Woody twig / rachis / petiole mask (0 = chlorophyll foliage, 255 = woody bark twig)
 *   A: Anti-aliased botanical silhouette alpha coverage [0..255]
 */

#ifndef ND_PLANT_FOLIAGE_ATLAS_H
#define ND_PLANT_FOLIAGE_ATLAS_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#define ND_FOL_ATLAS_SIZE   1024
#define ND_FOL_TILE_SIZE    512
#define ND_FOL_MIP_LEVELS   9   /* 1024 -> 512 -> 256 -> 128 -> 64 -> 32 -> 16 -> 8 -> 4 (each 2x2 tile >= 2x2) */

static inline uint32_t nd_fa_hash(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7FEB352Du;
	x ^= x >> 15;
	x *= 0x846CA68Bu;
	x ^= x >> 16;
	return x;
}

static inline float nd_fa_rand01(uint32_t seed)
{
	return (float)(nd_fa_hash(seed) & 0xFFFFu) * (1.0f / 65535.0f);
}

static inline float nd_fa_clampf(float v, float lo, float hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline float nd_fa_smoothstep(float e0, float e1, float x)
{
	float t = nd_fa_clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static inline uint8_t nd_fa_u8(float v)
{
	int i = (int)(nd_fa_clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
	return (uint8_t)i;
}

/* Over-composite a botanical feature pixel into a 512x512 tile region of the 1024x1024 RGBA8 atlas */
static inline void nd_fa_blend_px(uint8_t *atlas, int ox, int oy, int px, int py,
                                  float shade, float bump, float wood, float alpha)
{
	if (px < 0 || px >= ND_FOL_TILE_SIZE || py < 0 || py >= ND_FOL_TILE_SIZE) return;
	if (alpha <= 0.004f) return;
	uint8_t *dst = atlas + (((oy + py) * ND_FOL_ATLAS_SIZE) + (ox + px)) * 4;
	float da = (float)dst[3] * (1.0f / 255.0f);
	/* Ambient occlusion darkening on underlying layers when a new leaf/needle overlaps them */
	float over_occl = 1.0f - 0.14f * alpha * da;
	float out_a = alpha + da * (1.0f - alpha);
	if (out_a <= 1e-4f) return;
	/* Straight-alpha compositing weighted by incoming alpha so interior detail stays crisp */
	float w = alpha / out_a;
	float dr = (float)dst[0] * (1.0f / 255.0f) * over_occl;
	float dg = (float)dst[1] * (1.0f / 255.0f);
	float db = (float)dst[2] * (1.0f / 255.0f);
	if (da <= 0.004f) {
		dr = shade; dg = bump; db = wood;
	} else {
		dr = dr + (shade - dr) * w;
		dg = dg + (bump  - dg) * w;
		db = db + (wood  - db) * w;
	}
	dst[0] = nd_fa_u8(dr);
	dst[1] = nd_fa_u8(dg);
	dst[2] = nd_fa_u8(db);
	dst[3] = nd_fa_u8(out_a);
}

/* Rasterize a tapered curved woody twig segment from (x0,y0) to (x1,y1) in normalized tile coords [0..1] */
static inline void nd_fa_draw_twig(uint8_t *atlas, int ox, int oy,
                                   float x0, float y0, float x1, float y1,
                                   float r0, float r1, float curve, float shade_mul)
{
	const float S = (float)ND_FOL_TILE_SIZE;
	float dx = x1 - x0, dy = y1 - y0;
	float len = sqrtf(dx * dx + dy * dy);
	if (len < 1e-4f) return;
	float nx = -dy / len, ny = dx / len;
	float pad = fmaxf(r0, r1) + fabsf(curve) + 2.5f / S;
	int min_x = (int)floorf((fminf(x0, x1) - pad) * S);
	int max_x = (int)ceilf((fmaxf(x0, x1) + pad) * S);
	int min_y = (int)floorf((fminf(y0, y1) - pad) * S);
	int max_y = (int)ceilf((fmaxf(y0, y1) + pad) * S);
	if (min_x < 0) min_x = 0;
	if (max_x >= ND_FOL_TILE_SIZE) max_x = ND_FOL_TILE_SIZE - 1;
	if (min_y < 0) min_y = 0;
	if (max_y >= ND_FOL_TILE_SIZE) max_y = ND_FOL_TILE_SIZE - 1;

	float aa = 1.25f / S;
	for (int py = min_y; py <= max_y; py++) {
		float fy = ((float)py + 0.5f) / S;
		for (int px = min_x; px <= max_x; px++) {
			float fx = ((float)px + 0.5f) / S;
			float rx = fx - x0, ry = fy - y0;
			float t = (rx * dx + ry * dy) / (len * len);
			if (t < -0.04f || t > 1.04f) continue;
			float tc = nd_fa_clampf(t, 0.0f, 1.0f);
			float bend = curve * 4.0f * tc * (1.0f - tc);
			float cx = x0 + dx * tc + nx * bend;
			float cy = y0 + dy * tc + ny * bend;
			float sd = (fx - cx) * nx + (fy - cy) * ny;
			float along_err = (t < 0.0f) ? (-t * len) : ((t > 1.0f) ? ((t - 1.0f) * len) : 0.0f);
			float d = sqrtf(sd * sd + along_err * along_err);
			float rad = r0 + (r1 - r0) * tc;
			float a = 1.0f - nd_fa_smoothstep(rad - aa, rad + aa, d);
			if (a <= 0.005f) continue;
			float cyl = nd_fa_clampf(sd / fmaxf(rad, 1e-4f), -1.0f, 1.0f);
			/* Bark micro-ring ridges along the woody twig */
			float bark_ring = 0.05f * sinf(tc * len * 140.0f + cyl * 2.5f);
			float shade = shade_mul * (0.58f + 0.28f * sqrtf(fmaxf(0.0f, 1.0f - cyl * cyl)) + 0.10f * tc + bark_ring);
			float bump = 0.5f + 0.45f * cyl;
			nd_fa_blend_px(atlas, ox, oy, px, py, shade, bump, 0.96f, a);
		}
	}
}

/* Rasterize a single curved acicular needle with tapered tip and 3D ridge sheen */
static inline void nd_fa_draw_needle(uint8_t *atlas, int ox, int oy,
                                     float x0, float y0, float ang, float len,
                                     float half_w, float curve, float shade_base)
{
	const float S = (float)ND_FOL_TILE_SIZE;
	float ca = cosf(ang), sa = sinf(ang);
	float nx = -sa, ny = ca;
	float x1 = x0 + ca * len, y1 = y0 + sa * len;
	float pad = half_w + fabsf(curve) + 2.0f / S;
	int min_x = (int)floorf((fminf(x0, x1) - pad) * S);
	int max_x = (int)ceilf((fmaxf(x0, x1) + pad) * S);
	int min_y = (int)floorf((fminf(y0, y1) - pad) * S);
	int max_y = (int)ceilf((fmaxf(y0, y1) + pad) * S);
	if (min_x < 0) min_x = 0;
	if (max_x >= ND_FOL_TILE_SIZE) max_x = ND_FOL_TILE_SIZE - 1;
	if (min_y < 0) min_y = 0;
	if (max_y >= ND_FOL_TILE_SIZE) max_y = ND_FOL_TILE_SIZE - 1;

	float aa = 1.15f / S;
	for (int py = min_y; py <= max_y; py++) {
		float fy = ((float)py + 0.5f) / S;
		for (int px = min_x; px <= max_x; px++) {
			float fx = ((float)px + 0.5f) / S;
			float rx = fx - x0, ry = fy - y0;
			float u = (rx * ca + ry * sa) / fmaxf(len, 1e-4f);
			if (u < -0.03f || u > 1.03f) continue;
			float uc = nd_fa_clampf(u, 0.0f, 1.0f);
			float v = (rx * nx + ry * ny) - curve * uc * uc;
			float w = half_w * (0.85f + 0.25f * sinf(uc * 3.14159265f)) * (1.0f - 0.82f * uc * uc);
			float end_pen = (u < 0.0f) ? (-u * len) : ((u > 1.0f) ? ((u - 1.0f) * len) : 0.0f);
			float dist = sqrtf(fmaxf(0.0f, fabsf(v) - w) * fmaxf(0.0f, fabsf(v) - w) + end_pen * end_pen);
			float a = (fabsf(v) <= w && end_pen <= 0.0f)
				? 1.0f
				: (1.0f - nd_fa_smoothstep(0.0f, aa, dist));
			if (a <= 0.005f) continue;
			float vn = nd_fa_clampf(v / fmaxf(w, 1e-4f), -1.0f, 1.0f);
			float ridge = 1.0f - fabsf(vn);
			/* Glaucous stomatal band highlight along needle center & basal pulvinus cushion */
			float pulvinus = (uc < 0.07f) ? (1.0f - uc / 0.07f) : 0.0f;
			float shade = shade_base * (0.72f + 0.28f * uc + 0.16f * ridge * ridge);
			float bump = 0.5f + 0.42f * vn;
			nd_fa_blend_px(atlas, ox, oy, px, py, shade, bump, 0.02f + 0.65f * pulvinus, a);
		}
	}
}

/* Rasterize a botanical leaf blade (mode 0 = serrated ovate/elliptic, mode 1 = deeply lobed, mode 2 = narrow leaflet/lanceolate) */
static inline void nd_fa_draw_leaf(uint8_t *atlas, int ox, int oy,
                                   float x0, float y0, float ang,
                                   float len, float max_w, int mode,
                                   float shade_base, uint32_t seed)
{
	const float S = (float)ND_FOL_TILE_SIZE;
	float ca = cosf(ang), sa = sinf(ang);
	float nx = -sa, ny = ca;
	float x1 = x0 + ca * len, y1 = y0 + sa * len;
	float pad = max_w * 1.15f + 3.0f / S;
	int min_x = (int)floorf((fminf(x0, x1) - pad) * S);
	int max_x = (int)ceilf((fmaxf(x0, x1) + pad) * S);
	int min_y = (int)floorf((fminf(y0, y1) - pad) * S);
	int max_y = (int)ceilf((fmaxf(y0, y1) + pad) * S);
	if (min_x < 0) min_x = 0;
	if (max_x >= ND_FOL_TILE_SIZE) max_x = ND_FOL_TILE_SIZE - 1;
	if (min_y < 0) min_y = 0;
	if (max_y >= ND_FOL_TILE_SIZE) max_y = ND_FOL_TILE_SIZE - 1;

	float bend_dir = (nd_fa_rand01(seed + 11u) - 0.5f) * 0.18f * len;
	float aa = 1.20f / S;
	for (int py = min_y; py <= max_y; py++) {
		float fy = ((float)py + 0.5f) / S;
		for (int px = min_x; px <= max_x; px++) {
			float fx = ((float)px + 0.5f) / S;
			float rx = fx - x0, ry = fy - y0;
			float u = (rx * ca + ry * sa) / fmaxf(len, 1e-4f);
			if (u < -0.02f || u > 1.03f) continue;
			float uc = nd_fa_clampf(u, 0.0f, 1.0f);
			float v = (rx * nx + ry * ny) - bend_dir * uc * (1.0f - uc);
			float av = fabsf(v);

			/* Silhouette half-width profile w(u) with petiole stem at base (uc < 0.09) */
			float w;
			if (uc < 0.085f) {
				w = max_w * (0.07f + 0.18f * (uc / 0.085f));
			} else if (mode == 0) {
				/* Serrated ovate/elliptic leaf (Birch / Beech / Alder) */
				float ub = (uc - 0.085f) / 0.915f;
				float base_prof = powf(fmaxf(0.0f, sinf(ub * 3.14159265f)), 0.70f) * (1.10f - 0.36f * ub);
				float tooth = 1.0f + 0.085f * sinf(ub * 42.0f) * sinf(ub * 3.14159265f);
				w = max_w * base_prof * tooth;
			} else if (mode == 1) {
				/* Deeply pinnately/palmately lobed leaf (Oak / Maple) */
				float ub = (uc - 0.085f) / 0.915f;
				float env = powf(fmaxf(0.0f, sinf(ub * 3.14159265f)), 0.60f) * (0.96f + 0.26f * sinf(ub * 2.4f));
				float lobe_wave = 0.64f + 0.40f * cosf((ub * 3.8f - 0.42f) * 6.2831853f);
				float tip_lobe = (ub > 0.78f) ? (1.0f - 0.65f * ((ub - 0.78f) / 0.22f)) : 1.0f;
				w = max_w * env * nd_fa_clampf(lobe_wave, 0.24f, 1.14f) * tip_lobe;
			} else {
				/* Slender curving lanceolate blade / compound pinnule */
				float ub = (uc - 0.06f) / 0.94f;
				float env = powf(fmaxf(0.0f, sinf(fmaxf(0.0f, ub) * 3.14159265f)), 0.56f) * (1.12f - 0.56f * ub);
				w = max_w * env;
			}
			float end_d = (u < 0.0f) ? (-u * len) : ((u > 1.0f) ? ((u - 1.0f) * len) : 0.0f);
			float edge_d = av - w;
			float sdf = (edge_d > 0.0f || end_d > 0.0f)
				? sqrtf(fmaxf(0.0f, edge_d) * fmaxf(0.0f, edge_d) + end_d * end_d)
				: edge_d;
			float a = 1.0f - nd_fa_smoothstep(-aa * 0.35f, aa, sdf);
			if (a <= 0.005f) continue;

			float vn = (w > 1e-4f) ? nd_fa_clampf(v / w, -1.0f, 1.0f) : 0.0f;
			float avn = fabsf(vn);
			/* Raised central midrib + primary & secondary chevron lateral venation */
			float midrib = expf(-avn * 20.0f) * (1.0f - 0.52f * uc);
			float vein_phase = (mode == 2)
				? (avn * 18.0f)
				: (uc * ((mode == 1) ? 8.0f : 12.0f) - avn * 2.5f);
			float lat_vein_cos = cosf(vein_phase * 6.2831853f);
			float lat_vein_sin = sinf(vein_phase * 6.2831853f);
			float lat_vein = powf(0.5f + 0.5f * lat_vein_cos, 5.0f) * (1.0f - avn * 0.65f) * 0.60f;
			/* Inter-vein mesophyll pillowing (lamina domes slightly between lateral veins) */
			float pillow = (0.5f - 0.5f * lat_vein_cos) * (1.0f - avn * 0.5f) * 0.08f;
			/* Subtle cup-fold across leaf blade & sunlit tip/margin gradient */
			float fold = (1.0f - avn * 0.26f) * (0.84f + 0.22f * uc) + pillow;
			float shade = shade_base * fold + midrib * 0.12f + lat_vein * 0.08f;
			float bump = 0.5f + 0.36f * vn + ((vn >= 0.0f) ? -0.12f : 0.12f) * midrib + 0.11f * lat_vein_sin * (1.0f - avn * 0.5f);
			float wood = (uc < 0.095f && avn < 0.35f) ? (0.85f * (1.0f - uc / 0.095f)) : (midrib * 0.18f);
			nd_fa_blend_px(atlas, ox, oy, px, py, shade, bump, wood, a);
		}
	}
}

/* Tile (0, 0): High-Frequency Acicular Pectinate Needle Spray */
static inline void nd_fa_bake_conifer_tile(uint8_t *atlas, int ox, int oy)
{
	nd_fa_draw_twig(atlas, ox, oy, 0.02f, 0.50f, 0.88f, 0.50f, 0.015f, 0.0040f, 0.012f, 0.72f);

	static const float sub_u[12]   = { 0.06f, 0.09f, 0.19f, 0.22f, 0.33f, 0.36f, 0.47f, 0.50f, 0.61f, 0.64f, 0.75f, 0.77f };
	static const float sub_ang[12] = { 0.96f, -0.94f, 0.88f, -0.86f, 0.78f, -0.76f, 0.68f, -0.66f, 0.56f, -0.54f, 0.42f, -0.40f };
	static const float sub_len[12] = { 0.38f, 0.37f, 0.41f, 0.40f, 0.39f, 0.38f, 0.34f, 0.33f, 0.27f, 0.26f, 0.19f, 0.18f };
	for (int s = 0; s < 12; s++) {
		float sx0 = sub_u[s];
		float sy0 = 0.50f + 0.012f * 4.0f * sx0 * (1.0f - sx0);
		float sx1 = sx0 + cosf(sub_ang[s]) * sub_len[s];
		float sy1 = sy0 + sinf(sub_ang[s]) * sub_len[s];
		nd_fa_draw_twig(atlas, ox, oy, sx0, sy0, sx1, sy1, 0.0075f, 0.0022f, (s & 1) ? -0.009f : 0.009f, 0.68f);

		if (s < 10) {
			float fx0 = sx0 + (sx1 - sx0) * 0.42f;
			float fy0 = sy0 + (sy1 - sy0) * 0.42f;
			float fang = sub_ang[s] + ((s & 1) ? -0.48f : 0.48f);
			float flen = sub_len[s] * 0.50f;
			float fx1 = fx0 + cosf(fang) * flen;
			float fy1 = fy0 + sinf(fang) * flen;
			nd_fa_draw_twig(atlas, ox, oy, fx0, fy0, fx1, fy1, 0.0046f, 0.0016f, 0.0f, 0.64f);
			int n_fork = 16;
			for (int k = 0; k < n_fork; k++) {
				uint32_t h = nd_fa_hash(1900u + (uint32_t)s * 131u + (uint32_t)k * 23u);
				float t = 0.08f + 0.88f * ((float)k / (float)(n_fork - 1));
				float bx = fx0 + (fx1 - fx0) * t;
				float by = fy0 + (fy1 - fy0) * t;
				for (int side = -1; side <= 1; side += 2) {
					float jit = (nd_fa_rand01(h + (uint32_t)(side + 2)) - 0.5f) * 0.24f;
					float nang = fang + (float)side * (0.56f + 0.20f * (1.0f - t)) + jit;
					float nlen = (0.056f + 0.020f * nd_fa_rand01(h + 9u)) * (1.0f - 0.28f * t);
					float sh = 0.34f + 0.56f * t + 0.10f * nd_fa_rand01(h + 19u);
					nd_fa_draw_needle(atlas, ox, oy, bx, by, nang, nlen, 0.0036f, (float)side * 0.005f, sh);
				}
			}
		}

		int n_sub = 24;
		for (int k = 0; k < n_sub; k++) {
			uint32_t h = nd_fa_hash(1000u + (uint32_t)s * 97u + (uint32_t)k * 17u);
			float t = 0.06f + 0.92f * ((float)k / (float)(n_sub - 1));
			float bx = sx0 + (sx1 - sx0) * t;
			float by = sy0 + (sy1 - sy0) * t;
			for (int side = -1; side <= 1; side += 2) {
				float jitter = (nd_fa_rand01(h + (uint32_t)(side + 2)) - 0.5f) * 0.26f;
				float nang = sub_ang[s] + (float)side * (0.54f + 0.24f * (1.0f - t)) + jitter;
				float nlen = (0.064f + 0.022f * nd_fa_rand01(h + 9u)) * (1.0f - 0.30f * t);
				float sh = 0.32f + 0.58f * t + 0.10f * nd_fa_rand01(h + 23u);
				nd_fa_draw_needle(atlas, ox, oy, bx, by, nang, nlen, 0.0038f, (float)side * 0.006f, sh);
			}
		}
		for (int k = -2; k <= 2; k++) {
			float nang = sub_ang[s] + (float)k * 0.20f;
			nd_fa_draw_needle(atlas, ox, oy, sx1 * 0.96f + sx0 * 0.04f, sy1 * 0.96f + sy0 * 0.04f,
			                  nang, 0.058f, 0.0036f, 0.0f, 0.94f);
		}
	}

	int n_main = 36;
	for (int k = 0; k < n_main; k++) {
		uint32_t h = nd_fa_hash(5000u + (uint32_t)k * 31u);
		float t = 0.04f + 0.90f * ((float)k / (float)(n_main - 1));
		float bx = 0.02f + 0.86f * t;
		float by = 0.50f + 0.012f * 4.0f * t * (1.0f - t);
		for (int side = -1; side <= 1; side += 2) {
			float jitter = (nd_fa_rand01(h + (uint32_t)(side + 3)) - 0.5f) * 0.26f;
			float nang = (float)side * (0.60f + 0.26f * (1.0f - t * 0.7f)) + jitter;
			float nlen = (0.072f + 0.024f * nd_fa_rand01(h + 13u)) * (1.0f - 0.32f * t * t);
			float sh = 0.42f + 0.48f * t + 0.10f * nd_fa_rand01(h + 37u);
			nd_fa_draw_needle(atlas, ox, oy, bx, by, nang, nlen, 0.0038f, (float)side * 0.006f, sh);
		}
	}
	for (int k = -3; k <= 3; k++) {
		float ang = (float)k * 0.18f;
		nd_fa_draw_needle(atlas, ox, oy, 0.87f, 0.50f, ang, 0.068f, 0.0036f, 0.0f, 0.96f);
	}
}

/* Tile (1, 0): High-Frequency Multi-Forked Broadleaf Ovate/Elliptic Sprig (~195 distinct crisp leaves) */
static inline void nd_fa_bake_ovate_tile(uint8_t *atlas, int ox, int oy)
{
	nd_fa_draw_twig(atlas, ox, oy, 0.02f, 0.50f, 0.86f, 0.50f, 0.014f, 0.0034f, 0.015f, 0.72f);
	static const float tw_u[10]   = { 0.08f, 0.11f, 0.22f, 0.26f, 0.38f, 0.42f, 0.54f, 0.58f, 0.69f, 0.72f };
	static const float tw_ang[10] = { 0.92f, -0.90f, 0.82f, -0.80f, 0.70f, -0.68f, 0.56f, -0.54f, 0.42f, -0.40f };
	static const float tw_len[10] = { 0.36f, 0.35f, 0.39f, 0.38f, 0.36f, 0.35f, 0.30f, 0.29f, 0.21f, 0.20f };

	/* Pass 1: Woody sub-twigs + deep shadowed inner leaf layer */
	for (int s = 0; s < 10; s++) {
		float sx0 = tw_u[s], sy0 = 0.50f + 0.015f * 4.0f * sx0 * (1.0f - sx0);
		float sx1 = sx0 + cosf(tw_ang[s]) * tw_len[s];
		float sy1 = sy0 + sinf(tw_ang[s]) * tw_len[s];
		nd_fa_draw_twig(atlas, ox, oy, sx0, sy0, sx1, sy1, 0.0068f, 0.0020f, (s & 1) ? -0.009f : 0.009f, 0.68f);

		float fx0 = sx0 + (sx1 - sx0) * 0.44f;
		float fy0 = sy0 + (sy1 - sy0) * 0.44f;
		float fang = tw_ang[s] + ((s & 1) ? -0.50f : 0.50f);
		float flen = tw_len[s] * 0.50f;
		float fx1 = fx0 + cosf(fang) * flen;
		float fy1 = fy0 + sinf(fang) * flen;
		nd_fa_draw_twig(atlas, ox, oy, fx0, fy0, fx1, fy1, 0.0044f, 0.0015f, 0.0f, 0.64f);

		for (int k = 0; k < 7; k++) {
			uint32_t h = nd_fa_hash(2100u + (uint32_t)s * 83u + (uint32_t)k * 29u);
			if ((h % 7u) == 0u) continue; /* Organic dappled gap along twig */
			float t = 0.16f + 0.78f * ((float)k / 6.0f);
			float bx = sx0 + (sx1 - sx0) * t;
			float by = sy0 + (sy1 - sy0) * t;
			float side = (k & 1) ? 1.0f : -1.0f;
			float lang = tw_ang[s] + side * (0.58f + 0.28f * nd_fa_rand01(h)) + (nd_fa_rand01(h + 3u) - 0.5f) * 0.22f;
			float llen = (0.056f + 0.018f * nd_fa_rand01(h + 7u)) * (1.04f - 0.22f * t);
			float lw   = llen * 0.37f;
			float sh   = 0.30f + 0.24f * t + 0.08f * nd_fa_rand01(h + 11u);
			nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, lw, 0, sh, h);
		}
	}

	/* Pass 2: Bright sunlit outer leaf layer on forks and terminal tips */
	for (int s = 0; s < 10; s++) {
		float sx0 = tw_u[s], sy0 = 0.50f + 0.015f * 4.0f * sx0 * (1.0f - sx0);
		float sx1 = sx0 + cosf(tw_ang[s]) * tw_len[s];
		float sy1 = sy0 + sinf(tw_ang[s]) * tw_len[s];
		float fx0 = sx0 + (sx1 - sx0) * 0.44f;
		float fy0 = sy0 + (sy1 - sy0) * 0.44f;
		float fang = tw_ang[s] + ((s & 1) ? -0.50f : 0.50f);
		float flen = tw_len[s] * 0.50f;

		for (int k = 0; k < 6; k++) {
			uint32_t h = nd_fa_hash(2600u + (uint32_t)s * 97u + (uint32_t)k * 31u);
			float t = 0.20f + 0.78f * ((float)k / 5.0f);
			float bx = fx0 + cosf(fang) * (flen * t);
			float by = fy0 + sinf(fang) * (flen * t);
			float side = (k & 1) ? -1.0f : 1.0f;
			float lang = fang + side * 0.52f + (nd_fa_rand01(h) - 0.5f) * 0.24f;
			float llen = 0.052f + 0.018f * nd_fa_rand01(h + 5u);
			float sh   = 0.72f + 0.24f * t + 0.04f * nd_fa_rand01(h + 13u);
			nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, llen * 0.38f, 0, sh, h + 17u);
		}
		for (int r = -1; r <= 1; r++) {
			uint32_t h = nd_fa_hash(2900u + (uint32_t)s * 41u + (uint32_t)(r + 2));
			float lang = tw_ang[s] + (float)r * 0.36f + (nd_fa_rand01(h) - 0.5f) * 0.14f;
			float llen = 0.058f + 0.014f * nd_fa_rand01(h + 3u);
			nd_fa_draw_leaf(atlas, ox, oy, sx1 * 0.95f + sx0 * 0.05f, sy1 * 0.95f + sy0 * 0.05f,
			                lang, llen, llen * 0.38f, 0, 0.90f + 0.08f * nd_fa_rand01(h + 9u), h);
		}
	}
	for (int k = 0; k < 18; k++) {
		uint32_t h = nd_fa_hash(2990u + (uint32_t)k * 53u);
		float t = 0.08f + 0.84f * ((float)k / 17.0f);
		float bx = 0.03f + 0.83f * t;
		float by = 0.50f + 0.015f * 4.0f * t * (1.0f - t);
		float side = (k & 1) ? 1.0f : -1.0f;
		float lang = side * (0.48f + 0.26f * (1.0f - t)) + (nd_fa_rand01(h) - 0.5f) * 0.20f;
		float llen = 0.060f + 0.016f * nd_fa_rand01(h + 9u);
		float sh   = 0.68f + 0.28f * t;
		nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, llen * 0.38f, 0, sh, h);
	}
}

/* Tile (0, 1): High-Frequency Multi-Forked Deeply Lobed Broadleaf Sprig (~155 crisp lobed leaves) */
static inline void nd_fa_bake_lobed_tile(uint8_t *atlas, int ox, int oy)
{
	nd_fa_draw_twig(atlas, ox, oy, 0.02f, 0.50f, 0.85f, 0.50f, 0.015f, 0.0038f, -0.013f, 0.72f);
	static const float tw_u[9]   = { 0.09f, 0.13f, 0.24f, 0.29f, 0.41f, 0.45f, 0.57f, 0.61f, 0.72f };
	static const float tw_ang[9] = { 0.88f, -0.86f, 0.78f, -0.76f, 0.66f, -0.64f, 0.52f, -0.50f, 0.38f };
	static const float tw_len[9] = { 0.36f, 0.35f, 0.38f, 0.37f, 0.34f, 0.33f, 0.27f, 0.26f, 0.19f };

	/* Pass 1: Woody forks + deep shadowed inner lobed leaves */
	for (int s = 0; s < 9; s++) {
		float sx0 = tw_u[s], sy0 = 0.50f - 0.013f * 4.0f * sx0 * (1.0f - sx0);
		float sx1 = sx0 + cosf(tw_ang[s]) * tw_len[s];
		float sy1 = sy0 + sinf(tw_ang[s]) * tw_len[s];
		nd_fa_draw_twig(atlas, ox, oy, sx0, sy0, sx1, sy1, 0.0076f, 0.0022f, (s & 1) ? 0.009f : -0.009f, 0.68f);

		float fx0 = sx0 + (sx1 - sx0) * 0.46f;
		float fy0 = sy0 + (sy1 - sy0) * 0.46f;
		float fang = tw_ang[s] + ((s & 1) ? -0.48f : 0.48f);
		float flen = tw_len[s] * 0.48f;
		nd_fa_draw_twig(atlas, ox, oy, fx0, fy0, fx0 + cosf(fang) * flen, fy0 + sinf(fang) * flen,
		                0.0046f, 0.0016f, 0.0f, 0.64f);

		for (int k = 0; k < 6; k++) {
			uint32_t h = nd_fa_hash(3100u + (uint32_t)s * 79u + (uint32_t)k * 37u);
			if ((h % 7u) == 0u) continue;
			float t = 0.18f + 0.74f * ((float)k / 5.0f);
			float bx = sx0 + (sx1 - sx0) * t;
			float by = sy0 + (sy1 - sy0) * t;
			float side = (k & 1) ? 1.0f : -1.0f;
			float lang = tw_ang[s] + side * (0.60f + 0.24f * nd_fa_rand01(h));
			float llen = 0.068f + 0.018f * nd_fa_rand01(h + 5u);
			float sh   = 0.30f + 0.26f * t + 0.06f * nd_fa_rand01(h + 9u);
			nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, llen * 0.44f, 1, sh, h);
		}
	}

	/* Pass 2: Bright sunlit outer lobed rosettes */
	for (int s = 0; s < 9; s++) {
		float sx0 = tw_u[s], sy0 = 0.50f - 0.013f * 4.0f * sx0 * (1.0f - sx0);
		float sx1 = sx0 + cosf(tw_ang[s]) * tw_len[s];
		float sy1 = sy0 + sinf(tw_ang[s]) * tw_len[s];
		float fx0 = sx0 + (sx1 - sx0) * 0.46f;
		float fy0 = sy0 + (sy1 - sy0) * 0.46f;
		float fang = tw_ang[s] + ((s & 1) ? -0.48f : 0.48f);
		float flen = tw_len[s] * 0.48f;
		for (int k = 0; k < 4; k++) {
			uint32_t h = nd_fa_hash(3350u + (uint32_t)s * 89u + (uint32_t)k * 23u);
			float t = 0.28f + 0.70f * ((float)k / 3.0f);
			float bx = fx0 + cosf(fang) * (flen * t);
			float by = fy0 + sinf(fang) * (flen * t);
			float side = (k & 1) ? -1.0f : 1.0f;
			float lang = fang + side * 0.52f + (nd_fa_rand01(h) - 0.5f) * 0.20f;
			float llen = 0.064f + 0.018f * nd_fa_rand01(h + 3u);
			float sh   = 0.72f + 0.24f * t;
			nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, llen * 0.44f, 1, sh, h);
		}
		for (int r = -2; r <= 2; r++) {
			uint32_t h = nd_fa_hash(3500u + (uint32_t)s * 103u + (uint32_t)(r + 3) * 19u);
			float lang = tw_ang[s] + (float)r * 0.40f + (nd_fa_rand01(h) - 0.5f) * 0.14f;
			float llen = (0.068f + 0.016f * nd_fa_rand01(h + 7u)) * (1.0f - 0.06f * fabsf((float)r));
			float sh   = 0.76f + 0.05f * (float)(r + 2) + 0.06f * nd_fa_rand01(h + 13u);
			nd_fa_draw_leaf(atlas, ox, oy, sx0 * 0.10f + sx1 * 0.90f, sy0 * 0.10f + sy1 * 0.90f,
			                lang, llen, llen * 0.44f, 1, sh, h);
		}
	}
	for (int k = 0; k < 14; k++) {
		uint32_t h = nd_fa_hash(3900u + (uint32_t)k * 61u);
		float t = 0.10f + 0.84f * ((float)k / 13.0f);
		float bx = 0.04f + 0.81f * t;
		float by = 0.50f - 0.013f * 4.0f * t * (1.0f - t);
		float side = (k & 1) ? 1.0f : -1.0f;
		float lang = side * (0.48f + 0.25f * (1.0f - t)) + (nd_fa_rand01(h) - 0.5f) * 0.18f;
		float llen = 0.072f + 0.016f * nd_fa_rand01(h + 11u);
		float sh   = 0.68f + 0.28f * t;
		nd_fa_draw_leaf(atlas, ox, oy, bx, by, lang, llen, llen * 0.44f, 1, sh, h);
	}
}

/* Tile (1, 1): Fine Feathery Bipinnate Pinnae & Delicate Lanceolate Pinnule Spray */
static inline void nd_fa_bake_blade_tile(uint8_t *atlas, int ox, int oy)
{
	nd_fa_draw_twig(atlas, ox, oy, 0.02f, 0.50f, 0.89f, 0.50f, 0.010f, 0.0024f, 0.009f, 0.72f);

	static const float pin_u[12]   = { 0.06f, 0.09f, 0.19f, 0.22f, 0.33f, 0.36f, 0.47f, 0.50f, 0.61f, 0.64f, 0.75f, 0.77f };
	static const float pin_ang[12] = { 0.90f, -0.88f, 0.82f, -0.80f, 0.74f, -0.72f, 0.64f, -0.62f, 0.52f, -0.50f, 0.40f, -0.38f };
	static const float pin_len[12] = { 0.36f, 0.35f, 0.39f, 0.38f, 0.37f, 0.36f, 0.32f, 0.31f, 0.25f, 0.24f, 0.18f, 0.17f };
	for (int p = 0; p < 12; p++) {
		float px0 = pin_u[p];
		float py0 = 0.50f + 0.009f * 4.0f * px0 * (1.0f - px0);
		float px1 = px0 + cosf(pin_ang[p]) * pin_len[p];
		float py1 = py0 + sinf(pin_ang[p]) * pin_len[p];
		nd_fa_draw_twig(atlas, ox, oy, px0, py0, px1, py1, 0.0048f, 0.0015f, (p & 1) ? -0.005f : 0.005f, 0.66f);

		int n_pinnules = 14;
		for (int k = 0; k < n_pinnules; k++) {
			uint32_t h = nd_fa_hash(6000u + (uint32_t)p * 71u + (uint32_t)k * 19u);
			float t = 0.08f + 0.88f * ((float)k / (float)(n_pinnules - 1));
			float bx = px0 + (px1 - px0) * t;
			float by = py0 + (py1 - py0) * t;
			for (int side = -1; side <= 1; side += 2) {
				float ang = pin_ang[p] + (float)side * 0.74f + (nd_fa_rand01(h) - 0.5f) * 0.16f;
				float len = (0.056f - 0.014f * t) * (0.90f + 0.20f * nd_fa_rand01(h + 7u));
				float sh = 0.38f + 0.56f * t + 0.06f * nd_fa_rand01(h + 13u);
				nd_fa_draw_leaf(atlas, ox, oy, bx, by, ang, len, 0.012f, 2, sh, h + (uint32_t)(side * 11));
			}
		}
	}

	int n_pairs = 20;
	for (int i = 0; i < n_pairs; i++) {
		uint32_t h = nd_fa_hash(4000u + (uint32_t)i * 37u);
		float t = 0.05f + 0.90f * ((float)i / (float)(n_pairs - 1));
		float bx = 0.03f + 0.85f * t;
		float by = 0.50f + 0.009f * 4.0f * t * (1.0f - t);
		for (int side = -1; side <= 1; side += 2) {
			float jit = (nd_fa_rand01(h + (uint32_t)(side + 5)) - 0.5f) * 0.18f;
			float ang = (float)side * (0.58f + 0.26f * (1.0f - t)) + jit;
			float len = (0.072f - 0.018f * t) * (0.90f + 0.20f * nd_fa_rand01(h + 19u));
			float sh = 0.56f + 0.40f * t;
			nd_fa_draw_leaf(atlas, ox, oy, bx, by, ang, len, 0.014f, 2, sh, h + (uint32_t)(side * 13));
		}
	}
}

/* Bake full 1024x1024 level-0 botanical branchlet albedo atlas (RGBA8) */
static inline void nd_foliage_atlas_bake_level0(uint8_t *rgba1024)
{
	memset(rgba1024, 0, (size_t)ND_FOL_ATLAS_SIZE * (size_t)ND_FOL_ATLAS_SIZE * 4u);
	nd_fa_bake_conifer_tile(rgba1024, 0,                0);
	nd_fa_bake_ovate_tile  (rgba1024, ND_FOL_TILE_SIZE, 0);
	nd_fa_bake_lobed_tile  (rgba1024, 0,                ND_FOL_TILE_SIZE);
	nd_fa_bake_blade_tile  (rgba1024, ND_FOL_TILE_SIZE, ND_FOL_TILE_SIZE);
}

/* Build normal/depth/translucency tile from already-baked albedo tile (reads shade/bump/wood from albedo) */
static inline void nd_fa_bake_normals_tile(const uint8_t *albedo, uint8_t *norm, int ox, int oy,
                                           float relief_gain, float trans_gain)
{
	const float inv255 = 1.0f / 255.0f;
	for (int py = 0; py < ND_FOL_TILE_SIZE; py++) {
		int ym = (py > 0) ? (py - 1) : py;
		int yp = (py + 1 < ND_FOL_TILE_SIZE) ? (py + 1) : py;
		for (int px = 0; px < ND_FOL_TILE_SIZE; px++) {
			size_t idx = ((size_t)(oy + py) * (size_t)ND_FOL_ATLAS_SIZE + (size_t)(ox + px)) * 4u;
			const uint8_t *c = albedo + idx;
			uint8_t *dst = norm + idx;
			if (c[3] <= 1u) {
				dst[0] = 128;
				dst[1] = 128;
				dst[2] = 0;
				dst[3] = 0;
				continue;
			}
			int xm = (px > 0) ? (px - 1) : px;
			int xp = (px + 1 < ND_FOL_TILE_SIZE) ? (px + 1) : px;
			float shade = (float)c[0] * inv255;
			float bump  = (float)c[1] * inv255;
			float wood  = (float)c[2] * inv255;
			float h_c   = shade + 0.18f * wood;

			const uint8_t *cl = albedo + ((size_t)(oy + py) * (size_t)ND_FOL_ATLAS_SIZE + (size_t)(ox + xm)) * 4u;
			const uint8_t *cr = albedo + ((size_t)(oy + py) * (size_t)ND_FOL_ATLAS_SIZE + (size_t)(ox + xp)) * 4u;
			const uint8_t *cu = albedo + ((size_t)(oy + ym) * (size_t)ND_FOL_ATLAS_SIZE + (size_t)(ox + px)) * 4u;
			const uint8_t *cd = albedo + ((size_t)(oy + yp) * (size_t)ND_FOL_ATLAS_SIZE + (size_t)(ox + px)) * 4u;

			float hl = (cl[3] > 12u) ? ((float)cl[0] * inv255 + 0.18f * (float)cl[2] * inv255) : h_c;
			float hr = (cr[3] > 12u) ? ((float)cr[0] * inv255 + 0.18f * (float)cr[2] * inv255) : h_c;
			float hu = (cu[3] > 12u) ? ((float)cu[0] * inv255 + 0.18f * (float)cu[2] * inv255) : h_c;
			float hd = (cd[3] > 12u) ? ((float)cd[0] * inv255 + 0.18f * (float)cd[2] * inv255) : h_c;

			float dx = (hr - hl) * 0.5f;
			float dy = (hd - hu) * 0.5f;
			float roll = (bump - 0.5f) * 2.0f;
			float nx = nd_fa_clampf(-dx * relief_gain + roll * 0.48f, -0.90f, 0.90f);
			float ny = nd_fa_clampf(-dy * relief_gain - roll * 0.22f, -0.90f, 0.90f);
			float n2 = nx * nx + ny * ny;
			if (n2 > 0.85f) {
				float s = sqrtf(0.85f / n2);
				nx *= s;
				ny *= s;
			}
			float dz = nd_fa_clampf(0.24f + 0.44f * shade + 0.32f * wood, 0.0f, 1.0f);
			float trans = nd_fa_clampf((1.0f - wood * 0.92f) * trans_gain * (0.65f + 0.35f * (1.0f - 0.35f * shade)), 0.03f, 0.98f);

			dst[0] = nd_fa_u8(0.5f + 0.5f * nx);
			dst[1] = nd_fa_u8(0.5f + 0.5f * ny);
			dst[2] = nd_fa_u8(dz);
			dst[3] = nd_fa_u8(trans);
		}
	}
}

static inline void nd_fa_bake_conifer_normals(const uint8_t *albedo, uint8_t *norm, int ox, int oy)
{
	nd_fa_bake_normals_tile(albedo, norm, ox, oy, 3.6f, 0.72f);
}

static inline void nd_fa_bake_ovate_normals(const uint8_t *albedo, uint8_t *norm, int ox, int oy)
{
	nd_fa_bake_normals_tile(albedo, norm, ox, oy, 3.0f, 0.94f);
}

static inline void nd_fa_bake_lobed_normals(const uint8_t *albedo, uint8_t *norm, int ox, int oy)
{
	nd_fa_bake_normals_tile(albedo, norm, ox, oy, 3.2f, 0.90f);
}

static inline void nd_fa_bake_blade_normals(const uint8_t *albedo, uint8_t *norm, int ox, int oy)
{
	nd_fa_bake_normals_tile(albedo, norm, ox, oy, 2.8f, 0.98f);
}

/* Bake full 1024x1024 level-0 companion normal/depth/translucency atlas (RGBA8)
 *   R: Object-space Nx (0..255 -> -1..+1)
 *   G: Object-space Ny (0..255 -> -1..+1)
 *   B: Depth Dz / branchlet thickness (0..255 -> 0..max_depth)
 *   A: Subsurface translucency / backlit glow factor (0..255) */
static inline void nd_foliage_atlas_bake_normals_level0(const uint8_t *rgba1024, uint8_t *norm1024)
{
	memset(norm1024, 0, (size_t)ND_FOL_ATLAS_SIZE * (size_t)ND_FOL_ATLAS_SIZE * 4u);
	nd_fa_bake_conifer_normals(rgba1024, norm1024, 0,                0);
	nd_fa_bake_ovate_normals  (rgba1024, norm1024, ND_FOL_TILE_SIZE, 0);
	nd_fa_bake_lobed_normals  (rgba1024, norm1024, 0,                ND_FOL_TILE_SIZE);
	nd_fa_bake_blade_normals  (rgba1024, norm1024, ND_FOL_TILE_SIZE, ND_FOL_TILE_SIZE);
}

/* Castano Coverage-Preserving 2x2 Box Downsample:
 * Pass 1: alpha-weighted RGB box downsample + measure source coverage at alpha threshold 92/255.
 * Pass 2: binary-search a uniform alpha scale in [1.0, 1.85] so mip alpha-test coverage matches
 *         source coverage — preserving airy leaf cutouts without bloating into solid mittens
 *         or thinning away at distance. */
static inline void nd_foliage_atlas_downsample(const uint8_t *src, int sw, int sh, uint8_t *dst)
{
	const uint8_t alpha_ref = 92u;
	int dw = (sw > 1) ? (sw >> 1) : 1;
	int dh = (sh > 1) ? (sh >> 1) : 1;
	uint32_t src_pass = 0u;
	uint32_t src_total = (uint32_t)sw * (uint32_t)sh;
	for (uint32_t i = 0u; i < src_total; i++) {
		if (src[i * 4u + 3u] >= alpha_ref) src_pass++;
	}
	float target_cov = (src_total > 0u) ? ((float)src_pass / (float)src_total) : 0.0f;

	for (int y = 0; y < dh; y++) {
		int sy0 = y * 2;
		int sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : sy0;
		for (int x = 0; x < dw; x++) {
			int sx0 = x * 2;
			int sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : sx0;
			const uint8_t *p[4] = {
				src + (sy0 * sw + sx0) * 4,
				src + (sy0 * sw + sx1) * 4,
				src + (sy1 * sw + sx0) * 4,
				src + (sy1 * sw + sx1) * 4
			};
			float sum_a = 0.0f;
			float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f;
			for (int k = 0; k < 4; k++) {
				float a = (float)p[k][3] * (1.0f / 255.0f);
				sum_a += a;
				sum_r += (float)p[k][0] * a;
				sum_g += (float)p[k][1] * a;
				sum_b += (float)p[k][2] * a;
			}
			uint8_t *o = dst + (y * dw + x) * 4;
			if (sum_a > 1e-4f) {
				float inv_a = 1.0f / sum_a;
				o[0] = (uint8_t)nd_fa_clampf(sum_r * inv_a, 0.0f, 255.0f);
				o[1] = (uint8_t)nd_fa_clampf(sum_g * inv_a, 0.0f, 255.0f);
				o[2] = (uint8_t)nd_fa_clampf(sum_b * inv_a, 0.0f, 255.0f);
			} else {
				o[0] = 46; o[1] = 68; o[2] = 32;
			}
			o[3] = nd_fa_u8(sum_a * 0.25f);
		}
	}

	uint32_t dst_total = (uint32_t)dw * (uint32_t)dh;
	if (dst_total >= 4u && target_cov > 0.01f && target_cov < 0.98f) {
		float lo = 1.0f, hi = 1.85f;
		for (int it = 0; it < 6; it++) {
			float mid = 0.5f * (lo + hi);
			uint32_t pass = 0u;
			float thresh_f = (float)alpha_ref / mid;
			uint8_t eff_ref = (thresh_f < 1.0f) ? 1u : ((thresh_f > 255.0f) ? 255u : (uint8_t)thresh_f);
			for (uint32_t i = 0u; i < dst_total; i++) {
				if (dst[i * 4u + 3u] >= eff_ref) pass++;
			}
			float cov = (float)pass / (float)dst_total;
			if (cov < target_cov) lo = mid;
			else                  hi = mid;
		}
		float scale = 0.5f * (lo + hi);
		for (uint32_t i = 0u; i < dst_total; i++) {
			float a = (float)dst[i * 4u + 3u] * scale;
			dst[i * 4u + 3u] = (a >= 255.0f) ? 255u : (uint8_t)(a + 0.5f);
		}
	}
}

/* Grass-specific 2x2 box downsample: fills empty texels with dark botanical green (46,68,32)
 * to eliminate mip haloing while preserving transparent gaps between blades/fascicles. */
static inline void nd_grass_atlas_downsample(const uint8_t *src, int sw, int sh, uint8_t *dst)
{
	int dw = (sw > 1) ? (sw >> 1) : 1;
	int dh = (sh > 1) ? (sh >> 1) : 1;
	for (int y = 0; y < dh; y++) {
		int sy0 = y * 2;
		int sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : sy0;
		for (int x = 0; x < dw; x++) {
			int sx0 = x * 2;
			int sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : sx0;
			const uint8_t *p[4] = {
				src + (sy0 * sw + sx0) * 4,
				src + (sy0 * sw + sx1) * 4,
				src + (sy1 * sw + sx0) * 4,
				src + (sy1 * sw + sx1) * 4
			};
			float sum_a = 0.0f, max_a = 0.0f;
			float sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f;
			for (int k = 0; k < 4; k++) {
				float a = (float)p[k][3] * (1.0f / 255.0f);
				sum_a += a;
				if (a > max_a) max_a = a;
				sum_r += (float)p[k][0] * a;
				sum_g += (float)p[k][1] * a;
				sum_b += (float)p[k][2] * a;
			}
			float avg_a = sum_a * 0.25f;
			float cov_a = nd_fa_clampf(avg_a * 0.94f + max_a * 0.14f, 0.0f, 1.0f);
			uint8_t out_a = nd_fa_u8(cov_a);
			uint8_t *o = dst + (y * dw + x) * 4;
			if (out_a > 0u && sum_a > 1e-4f) {
				float inv_a = 1.0f / sum_a;
				o[0] = (uint8_t)nd_fa_clampf(sum_r * inv_a, 0.0f, 255.0f);
				o[1] = (uint8_t)nd_fa_clampf(sum_g * inv_a, 0.0f, 255.0f);
				o[2] = (uint8_t)nd_fa_clampf(sum_b * inv_a, 0.0f, 255.0f);
			} else {
				o[0] = 46; o[1] = 68; o[2] = 32;
			}
			o[3] = out_a;
		}
	}
}

/* 2x2 box downsample for companion normal/depth/translucency atlas */
static inline void nd_foliage_atlas_downsample_normals(const uint8_t *src, int sw, int sh, uint8_t *dst)
{
	int dw = (sw > 1) ? (sw >> 1) : 1;
	int dh = (sh > 1) ? (sh >> 1) : 1;
	for (int y = 0; y < dh; y++) {
		int sy0 = y * 2;
		int sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : sy0;
		for (int x = 0; x < dw; x++) {
			int sx0 = x * 2;
			int sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : sx0;
			const uint8_t *p[4] = {
				src + (sy0 * sw + sx0) * 4,
				src + (sy0 * sw + sx1) * 4,
				src + (sy1 * sw + sx0) * 4,
				src + (sy1 * sw + sx1) * 4
			};
			float sum_nx = 0.0f, sum_ny = 0.0f, sum_dz = 0.0f, sum_tr = 0.0f;
			int count = 0;
			for (int k = 0; k < 4; k++) {
				if (p[k][3] > 0u) {
					sum_nx += ((float)p[k][0] * (1.0f / 255.0f)) * 2.0f - 1.0f;
					sum_ny += ((float)p[k][1] * (1.0f / 255.0f)) * 2.0f - 1.0f;
					sum_dz += (float)p[k][2] * (1.0f / 255.0f);
					sum_tr += (float)p[k][3] * (1.0f / 255.0f);
					count++;
				}
			}
			uint8_t *o = dst + (y * dw + x) * 4;
			if (count > 0) {
				float inv_c = 1.0f / (float)count;
				float nx = sum_nx * inv_c;
				float ny = sum_ny * inv_c;
				float n2 = nx * nx + ny * ny;
				if (n2 > 0.85f) {
					float s = sqrtf(0.85f / n2);
					nx *= s;
					ny *= s;
				}
				o[0] = nd_fa_u8(0.5f + 0.5f * nx);
				o[1] = nd_fa_u8(0.5f + 0.5f * ny);
				o[2] = nd_fa_u8(sum_dz * inv_c);
				o[3] = nd_fa_u8(sum_tr * inv_c);
			} else {
				o[0] = 128; o[1] = 128; o[2] = 0; o[3] = 0;
			}
		}
	}
}

/* ============================================================================
 * Companion 1024x512 Grass Tuft & Sedge Card Atlas (2 horizontal 512x512 tiles)
 *   Tile 0 (0,   0): Open-spaced Multi-Fascicle Meadow Grass Tuft + slender seed culms
 *   Tile 1 (512, 0): Tall Prairie Sedge Fascicles & Seed Plumes (>60% open negative space)
 *
 * Orientation matches branchlet atlas: u (px: 0..511) runs base->tip (0..1),
 * v (py: 0..511) spans laterally across tuft width (0..1).
 * ============================================================================ */
#define ND_GRASS_ATLAS_W    1024
#define ND_GRASS_ATLAS_H    512
#define ND_GRASS_TILE_SIZE  512
#define ND_GRASS_MIP_LEVELS 9   /* 1024x512 -> ... -> 4x2 (2x2 per tile minimum) */

static inline void nd_ga_blend_px(uint8_t *atlas, int ox, int oy, int px, int py,
                                  float shade, float bump, float straw, float alpha)
{
	if (px < 0 || px >= ND_GRASS_TILE_SIZE || py < 0 || py >= ND_GRASS_TILE_SIZE) return;
	if (alpha <= 0.004f) return;
	uint8_t *dst = atlas + (((oy + py) * ND_GRASS_ATLAS_W) + (ox + px)) * 4;
	float da = (float)dst[3] * (1.0f / 255.0f);
	float over_occl = 1.0f - 0.05f * alpha * da;
	float out_a = alpha + da * (1.0f - alpha);
	if (out_a <= 1e-4f) return;
	float w = alpha / out_a;
	float dr = (float)dst[0] * (1.0f / 255.0f) * over_occl;
	float dg = (float)dst[1] * (1.0f / 255.0f);
	float db = (float)dst[2] * (1.0f / 255.0f);
	if (da <= 0.004f) {
		dr = shade; dg = bump; db = straw;
	} else {
		dr = dr + (shade - dr) * w;
		dg = dg + (bump  - dg) * w;
		db = db + (straw - db) * w;
	}
	dst[0] = nd_fa_u8(dr);
	dst[1] = nd_fa_u8(dg);
	dst[2] = nd_fa_u8(db);
	dst[3] = nd_fa_u8(out_a);
}

/* Rasterize a ground-rooted arched grass blade growing along +px (u) across py (v) */
static inline void nd_ga_draw_blade(uint8_t *atlas, int ox, int oy,
                                    float v0, float u_len, float lean_v, float bend_v,
                                    float base_w, float shade_base, float straw_bias, uint32_t seed)
{
	const float S = (float)ND_GRASS_TILE_SIZE;
	float pad = base_w + fabsf(lean_v) + fabsf(bend_v) + 3.0f / S;
	int min_x = 1; /* Leave px=0 empty so bilinear/mipmap clamp never leaks a flat green bar across card bottoms */
	int max_x = (int)ceilf((u_len + 3.0f / S) * S);
	int min_y = (int)floorf((fminf(v0, v0 + lean_v + bend_v) - pad) * S);
	int max_y = (int)ceilf((fmaxf(v0, v0 + lean_v + bend_v) + pad) * S);
	if (max_x >= ND_GRASS_TILE_SIZE) max_x = ND_GRASS_TILE_SIZE - 1;
	if (min_y < 0) min_y = 0;
	if (max_y >= ND_GRASS_TILE_SIZE) max_y = ND_GRASS_TILE_SIZE - 1;

	float aa = 1.15f / S;
	float tip_dry = 0.08f + 0.14f * nd_fa_rand01(seed + 13u);
	for (int py = min_y; py <= max_y; py++) {
		float fv = ((float)py + 0.5f) / S;
		for (int px = min_x; px <= max_x; px++) {
			float fu = ((float)px + 0.5f) / S;
			float t = fu / fmaxf(0.05f, u_len);
			if (t < 0.0f || t > 1.02f) continue;
			float tc = nd_fa_clampf(t, 0.0f, 1.0f);
			float cv = v0 + lean_v * tc + bend_v * tc * tc;
			float dv = fv - cv;
			float w = base_w * (1.02f - 0.14f * tc) * powf(fmaxf(0.0f, 1.0f - tc * 0.97f), 0.78f);
			float a = 1.0f - nd_fa_smoothstep(w - aa, w + aa, fabsf(dv));
			if (px < 8) a *= nd_fa_smoothstep(0.5f, 7.5f, (float)px);
			if (t > 1.0f) a *= 1.0f - nd_fa_smoothstep(1.0f, 1.02f, t);
			if (a <= 0.005f) continue;

			float cross = nd_fa_clampf(dv / fmaxf(w, 1e-4f), -1.0f, 1.0f);
			float keel = 0.09f * expf(-cross * cross * 10.0f);
			float rib  = 0.03f * cosf(cross * 12.0f);
			float shade = shade_base * (0.82f + 0.18f * powf(tc, 0.65f) + keel + rib) * (0.94f + 0.06f * (1.0f - cross * cross));
			float bump = nd_fa_clampf(0.5f + 0.42f * cross + (dv >= 0.0f ? -0.10f : 0.10f), 0.04f, 0.96f);
			float straw = nd_fa_clampf(straw_bias + nd_fa_smoothstep(0.84f, 1.0f, tc) * tip_dry, 0.0f, 1.0f);
			nd_ga_blend_px(atlas, ox, oy, px, py, shade, bump, straw, a);
		}
	}
}

/* Rasterize a slender jointed grass culm + seed panicle / grain head */
static inline void nd_ga_draw_seed_culm(uint8_t *atlas, int ox, int oy,
                                        float v0, float u_len, float lean_v, float bend_v,
                                        float culm_w, float head_w, uint32_t seed)
{
	nd_ga_draw_blade(atlas, ox, oy, v0, u_len * 0.94f, lean_v * 0.94f, bend_v * 0.94f, culm_w, 0.86f, 0.46f, seed);
	const float S = (float)ND_GRASS_TILE_SIZE;
	for (int k = 0; k < 14; k++) {
		uint32_t h = nd_fa_hash(seed + (uint32_t)k * 29u);
		float kt = 0.68f + 0.30f * ((float)k / 13.0f);
		float cu = u_len * kt;
		float cv = v0 + lean_v * kt + bend_v * kt * kt + ((k & 1) ? 1.0f : -1.0f) * head_w * (0.45f + 0.40f * nd_fa_rand01(h));
		float r = head_w * (0.55f + 0.35f * sinf(((float)k / 13.0f) * 3.14159265f));
		int min_x = (int)floorf((cu - r * 1.5f) * S);
		int max_x = (int)ceilf((cu + r * 1.5f) * S);
		int min_y = (int)floorf((cv - r * 1.5f) * S);
		int max_y = (int)ceilf((cv + r * 1.5f) * S);
		for (int py = min_y; py <= max_y; py++) {
			float fv = ((float)py + 0.5f) / S;
			for (int px = min_x; px <= max_x; px++) {
				float fu = ((float)px + 0.5f) / S;
				float du = (fu - cu) / fmaxf(r * 1.4f, 1e-4f);
				float dv = (fv - cv) / fmaxf(r * 0.8f, 1e-4f);
				float d = sqrtf(du * du + dv * dv);
				float a = 1.0f - nd_fa_smoothstep(0.70f, 1.05f, d);
				if (a <= 0.01f) continue;
				float shade = 0.80f + 0.20f * (1.0f - d) + 0.08f * nd_fa_rand01(h + 7u);
				nd_ga_blend_px(atlas, ox, oy, px, py, shade, 0.5f + 0.25f * dv, 0.78f, a);
			}
		}
	}
}

static inline void nd_ga_bake_meadow_tile(uint8_t *atlas, int ox, int oy)
{
	/* Three distinct, spaced-apart delicate sub-fascicles with slender tapering blades and clean sky/ground gaps */
	static const float fasc_c[3] = { 0.20f, 0.50f, 0.80f };
	for (int f = 0; f < 3; f++) {
		float vc = fasc_c[f];
		/* Back recessed fine blades */
		for (int i = 0; i < 9; i++) {
			uint32_t h = nd_fa_hash(7100u + (uint32_t)f * 131u + (uint32_t)i * 43u);
			float rel = ((float)i / 8.0f) - 0.5f;
			float v0 = vc + rel * 0.068f + (nd_fa_rand01(h) - 0.5f) * 0.012f;
			float u_len = 0.34f + 0.42f * nd_fa_rand01(h + 3u);
			float lean = rel * 0.22f + (nd_fa_rand01(h + 7u) - 0.5f) * 0.06f;
			float bend = rel * 0.16f + (nd_fa_rand01(h + 11u) - 0.5f) * 0.05f;
			float bw = 0.0074f + 0.0026f * nd_fa_rand01(h + 17u);
			nd_ga_draw_blade(atlas, ox, oy, v0, u_len, lean, bend, bw, 0.88f, 0.06f, h);
		}
		/* Forefront arched wispy tapered blades */
		for (int i = 0; i < 9; i++) {
			uint32_t h = nd_fa_hash(7300u + (uint32_t)f * 167u + (uint32_t)i * 61u);
			float rel = ((float)i / 8.0f) - 0.5f;
			float v0 = vc + rel * 0.062f + (nd_fa_rand01(h) - 0.5f) * 0.010f;
			float u_len = 0.44f + 0.46f * nd_fa_rand01(h + 5u);
			float lean = rel * 0.24f + (nd_fa_rand01(h + 9u) - 0.5f) * 0.06f;
			float bend = rel * 0.19f + (nd_fa_rand01(h + 13u) - 0.5f) * 0.05f;
			float bw = 0.0082f + 0.0028f * nd_fa_rand01(h + 23u);
			nd_ga_draw_blade(atlas, ox, oy, v0, u_len, lean, bend, bw, 0.98f, 0.02f, h);
		}
	}
	/* Three delicate meadow grass panicle culms rising between fascicles */
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.22f, 0.94f, -0.09f, -0.05f, 0.0052f, 0.010f, 7501u);
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.52f, 0.91f,  0.03f,  0.04f, 0.0050f, 0.009f, 7543u);
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.78f, 0.91f,  0.08f,  0.05f, 0.0052f, 0.010f, 7599u);
}

static inline void nd_ga_bake_prairie_tile(uint8_t *atlas, int ox, int oy)
{
	/* Three taller arching prairie sedge fascicles with fine sinuous leaves & crisp negative space */
	static const float fasc_c[3] = { 0.20f, 0.50f, 0.80f };
	for (int f = 0; f < 3; f++) {
		float vc = fasc_c[f];
		for (int i = 0; i < 8; i++) {
			uint32_t h = nd_fa_hash(8100u + (uint32_t)f * 139u + (uint32_t)i * 47u);
			float rel = ((float)i / 7.0f) - 0.5f;
			float v0 = vc + rel * 0.064f + (nd_fa_rand01(h) - 0.5f) * 0.010f;
			float u_len = 0.50f + 0.38f * nd_fa_rand01(h + 3u);
			float lean = rel * 0.23f + (nd_fa_rand01(h + 11u) - 0.5f) * 0.06f;
			float bend = rel * 0.19f;
			float bw = 0.0072f + 0.0024f * nd_fa_rand01(h + 19u);
			nd_ga_draw_blade(atlas, ox, oy, v0, u_len, lean, bend, bw, 0.90f, 0.10f, h);
		}
		for (int i = 0; i < 8; i++) {
			uint32_t h = nd_fa_hash(8700u + (uint32_t)f * 173u + (uint32_t)i * 53u);
			float rel = ((float)i / 7.0f) - 0.5f;
			float v0 = vc + rel * 0.058f;
			float u_len = 0.48f + 0.42f * nd_fa_rand01(h + 7u);
			float lean = rel * 0.21f + (nd_fa_rand01(h + 13u) - 0.5f) * 0.06f;
			float bw = 0.0080f + 0.0026f * nd_fa_rand01(h + 29u);
			nd_ga_draw_blade(atlas, ox, oy, v0, u_len, lean, rel * 0.18f, bw, 0.98f, 0.05f, h);
		}
	}
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.21f, 0.96f, -0.09f, -0.06f, 0.0056f, 0.012f, 8411u);
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.51f, 0.97f,  0.02f,  0.03f, 0.0056f, 0.013f, 8459u);
	nd_ga_draw_seed_culm(atlas, ox, oy, 0.79f, 0.92f,  0.09f,  0.07f, 0.0056f, 0.012f, 8507u);
}

static inline void nd_grass_atlas_bake_level0(uint8_t *rgba1024x512)
{
	memset(rgba1024x512, 0, (size_t)ND_GRASS_ATLAS_W * (size_t)ND_GRASS_ATLAS_H * 4u);
	nd_ga_bake_meadow_tile (rgba1024x512, 0, 0);
	nd_ga_bake_prairie_tile(rgba1024x512, ND_GRASS_TILE_SIZE, 0);
}

static inline void nd_grass_atlas_bake_normals_level0(const uint8_t *rgba512x256, uint8_t *norm512x256)
{
	const float inv255 = 1.0f / 255.0f;
	memset(norm512x256, 0, (size_t)ND_GRASS_ATLAS_W * (size_t)ND_GRASS_ATLAS_H * 4u);
	for (int tile = 0; tile < 2; tile++) {
		int ox = tile * ND_GRASS_TILE_SIZE;
		for (int py = 0; py < ND_GRASS_TILE_SIZE; py++) {
			int ym = (py > 0) ? (py - 1) : py;
			int yp = (py + 1 < ND_GRASS_TILE_SIZE) ? (py + 1) : py;
			for (int px = 0; px < ND_GRASS_TILE_SIZE; px++) {
				size_t idx = ((size_t)py * (size_t)ND_GRASS_ATLAS_W + (size_t)(ox + px)) * 4u;
				const uint8_t *c = rgba512x256 + idx;
				uint8_t *dst = norm512x256 + idx;
				if (c[3] <= 1u) {
					dst[0] = 128; dst[1] = 128; dst[2] = 0; dst[3] = 0;
					continue;
				}
				int xm = (px > 0) ? (px - 1) : px;
				int xp = (px + 1 < ND_GRASS_TILE_SIZE) ? (px + 1) : px;
				float shade = (float)c[0] * inv255;
				float bump  = (float)c[1] * inv255;
				float straw = (float)c[2] * inv255;

				const uint8_t *cl = rgba512x256 + ((size_t)py * (size_t)ND_GRASS_ATLAS_W + (size_t)(ox + xm)) * 4u;
				const uint8_t *cr = rgba512x256 + ((size_t)py * (size_t)ND_GRASS_ATLAS_W + (size_t)(ox + xp)) * 4u;
				const uint8_t *cu = rgba512x256 + ((size_t)ym * (size_t)ND_GRASS_ATLAS_W + (size_t)(ox + px)) * 4u;
				const uint8_t *cd = rgba512x256 + ((size_t)yp * (size_t)ND_GRASS_ATLAS_W + (size_t)(ox + px)) * 4u;

				float hl = (cl[3] > 12u) ? ((float)cl[0] * inv255) : shade;
				float hr = (cr[3] > 12u) ? ((float)cr[0] * inv255) : shade;
				float hu = (cu[3] > 12u) ? ((float)cu[0] * inv255) : shade;
				float hd = (cd[3] > 12u) ? ((float)cd[0] * inv255) : shade;

				float dx = (hr - hl) * 0.5f;
				float dy = (hd - hu) * 0.5f;
				float roll = (bump - 0.5f) * 2.0f;
				float nx = nd_fa_clampf(-dx * 3.0f + roll * 0.45f, -0.90f, 0.90f);
				float ny = nd_fa_clampf(-dy * 3.0f - roll * 0.25f, -0.90f, 0.90f);
				float n2 = nx * nx + ny * ny;
				if (n2 > 0.85f) {
					float s = sqrtf(0.85f / n2);
					nx *= s;
					ny *= s;
				}
				float dz = nd_fa_clampf(0.28f + 0.52f * shade, 0.0f, 1.0f);
				float trans = nd_fa_clampf((1.0f - straw * 0.65f) * 0.94f * (0.68f + 0.32f * shade), 0.08f, 0.98f);

				dst[0] = nd_fa_u8(0.5f + 0.5f * nx);
				dst[1] = nd_fa_u8(0.5f + 0.5f * ny);
				dst[2] = nd_fa_u8(dz);
				dst[3] = nd_fa_u8(trans);
			}
		}
	}
}

/* ============================================================================
 * Seamless Tileable 512x512 Bark Albedo-Detail & Tangent Normal Atlas
 * Periodic across x, y in [0..511] so GL_REPEAT cylinder/triplanar mapping
 * wraps continuously with zero UV seam artifacts.
 * ============================================================================ */
#define ND_BARK_ATLAS_SIZE 512
#define ND_BARK_MIP_LEVELS 9   /* 512 -> 256 -> 128 -> 64 -> 32 -> 16 -> 8 -> 4 -> 2 */

static inline float nd_bark_periodic_noise(int ix, int iy, int period_u, int period_v, uint32_t seed)
{
	uint32_t xu = (uint32_t)(ix & (period_u - 1));
	uint32_t yv = (uint32_t)(iy & (period_v - 1));
	uint32_t h = nd_fa_hash(seed ^ (xu * 73856093u) ^ (yv * 19349663u));
	return (float)(h & 0xFFFFu) * (1.0f / 65535.0f);
}

static inline float nd_bark_smooth_periodic(float u, float v, int freq_u, int freq_v, uint32_t seed)
{
	float px = (u - floorf(u)) * (float)freq_u;
	float py = (v - floorf(v)) * (float)freq_v;
	int x0 = ((int)floorf(px)) & (freq_u - 1);
	int y0 = ((int)floorf(py)) & (freq_v - 1);
	int x1 = (x0 + 1) & (freq_u - 1);
	int y1 = (y0 + 1) & (freq_v - 1);
	float sx = px - floorf(px);
	float sy = py - floorf(py);
	sx = sx * sx * (3.0f - 2.0f * sx);
	sy = sy * sy * (3.0f - 2.0f * sy);
	float n00 = nd_bark_periodic_noise(x0, y0, freq_u, freq_v, seed);
	float n10 = nd_bark_periodic_noise(x1, y0, freq_u, freq_v, seed);
	float n01 = nd_bark_periodic_noise(x0, y1, freq_u, freq_v, seed);
	float n11 = nd_bark_periodic_noise(x1, y1, freq_u, freq_v, seed);
	float nx0 = n00 + (n10 - n00) * sx;
	float nx1 = n01 + (n11 - n01) * sx;
	return nx0 + (nx1 - nx0) * sy;
}

/* Bake seamless 512x512 bark detail texture (R=ridge albedo, G=lichen/fiber grain, B=furrow AO, A=255) */
static inline void nd_bark_atlas_bake_level0(uint8_t *rgba512)
{
	const float two_pi = 6.28318530718f;
	for (int py = 0; py < ND_BARK_ATLAS_SIZE; py++) {
		float v = (float)py / (float)ND_BARK_ATLAS_SIZE;
		for (int px = 0; px < ND_BARK_ATLAS_SIZE; px++) {
			float u = (float)px / (float)ND_BARK_ATLAS_SIZE;

			/* Multi-octave anisotropic periodic bark ridges (elongated along v / tree height) */
			float warp_u = u + 0.052f * (nd_bark_smooth_periodic(u, v, 8, 4, 101u) - 0.5f)
			                 + 0.022f * sinf(two_pi * (v * 3.0f + u * 2.0f));
			float warp_v = v + 0.028f * (nd_bark_smooth_periodic(u, v, 16, 8, 203u) - 0.5f);

			/* Interlocking braided primary fissures + secondary ridges + horizontal cross-cracks */
			float f1 = fabsf(sinf(two_pi * (warp_u * 4.0f)));
			f1 = powf(f1, 0.72f);
			float f2 = nd_bark_smooth_periodic(warp_u, warp_v, 16, 8, 307u);
			float f3 = nd_bark_smooth_periodic(warp_u, warp_v, 32, 16, 409u);
			float fine = nd_bark_smooth_periodic(u, v, 64, 32, 521u);
			float micro = nd_bark_smooth_periodic(u, v, 128, 64, 641u);
			float cross_crack = nd_fa_smoothstep(0.10f, 0.28f, nd_bark_smooth_periodic(warp_u, warp_v, 16, 64, 719u));

			/* Deep bark furrow trough modulation + crisp scale plates & cross-checks */
			float plate = 0.40f * f1 + 0.32f * f2 + 0.16f * f3 + 0.08f * fine + 0.04f * micro;
			float furrow = nd_fa_smoothstep(0.20f, 0.56f, plate) * (0.78f + 0.22f * cross_crack);
			float micro_fiber = 0.88f + 0.18f * (fine - 0.5f) + 0.12f * (micro - 0.5f);
			float ridge_lum = nd_fa_clampf((0.28f + 0.72f * furrow) * micro_fiber, 0.14f, 1.0f);

			/* Moss/lichen fleck signal concentrated in shaded mid-deep crevices */
			float lichen = nd_fa_smoothstep(0.52f, 0.82f, nd_bark_smooth_periodic(u, v, 16, 16, 613u) * 0.65f + fine * 0.35f);
			float grain  = nd_fa_clampf(0.40f * furrow + 0.35f * micro + 0.25f * lichen, 0.0f, 1.0f);
			float ao     = nd_fa_clampf(0.20f + 0.80f * furrow, 0.0f, 1.0f);

			size_t idx = ((size_t)py * (size_t)ND_BARK_ATLAS_SIZE + (size_t)px) * 4u;
			rgba512[idx + 0] = nd_fa_u8(ridge_lum);
			rgba512[idx + 1] = nd_fa_u8(grain);
			rgba512[idx + 2] = nd_fa_u8(ao);
			rgba512[idx + 3] = 255u;
		}
	}
}

/* Bake seamless tangent-space normal map from bark heightfield using periodic wrap indices */
static inline void nd_bark_atlas_bake_normals_level0(const uint8_t *rgba512, uint8_t *norm512)
{
	const int S = ND_BARK_ATLAS_SIZE;
	const int mask = S - 1;
	const float inv255 = 1.0f / 255.0f;
	for (int py = 0; py < S; py++) {
		int ym = (py - 1) & mask;
		int yp = (py + 1) & mask;
		for (int px = 0; px < S; px++) {
			int xm = (px - 1) & mask;
			int xp = (px + 1) & mask;
			float hl = (float)rgba512[((size_t)py * S + xm) * 4u] * inv255;
			float hr = (float)rgba512[((size_t)py * S + xp) * 4u] * inv255;
			float hu = (float)rgba512[((size_t)ym * S + px) * 4u] * inv255;
			float hd = (float)rgba512[((size_t)yp * S + px) * 4u] * inv255;
			float ao = (float)rgba512[((size_t)py * S + px) * 4u + 2u] * inv255;

			float dx = (hr - hl) * 3.4f;
			float dy = (hd - hu) * 2.6f;
			float nx = -dx;
			float ny = -dy;
			float nz = 1.0f;
			float inv_l = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz);
			nx *= inv_l; ny *= inv_l; nz *= inv_l;

			size_t idx = ((size_t)py * (size_t)S + (size_t)px) * 4u;
			norm512[idx + 0] = nd_fa_u8(0.5f + 0.5f * nx);
			norm512[idx + 1] = nd_fa_u8(0.5f + 0.5f * ny);
			norm512[idx + 2] = nd_fa_u8(0.5f + 0.5f * nz);
			norm512[idx + 3] = nd_fa_u8(ao);
		}
	}
}

static inline void nd_bark_atlas_downsample(const uint8_t *src, int sw, int sh, uint8_t *dst)
{
	int dw = (sw > 1) ? (sw >> 1) : 1;
	int dh = (sh > 1) ? (sh >> 1) : 1;
	for (int y = 0; y < dh; y++) {
		int sy0 = y * 2, sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : sy0;
		for (int x = 0; x < dw; x++) {
			int sx0 = x * 2, sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : sx0;
			const uint8_t *p00 = src + (sy0 * sw + sx0) * 4;
			const uint8_t *p10 = src + (sy0 * sw + sx1) * 4;
			const uint8_t *p01 = src + (sy1 * sw + sx0) * 4;
			const uint8_t *p11 = src + (sy1 * sw + sx1) * 4;
			uint8_t *o = dst + (y * dw + x) * 4;
			for (int ch = 0; ch < 4; ch++)
				o[ch] = (uint8_t)(((uint32_t)p00[ch] + p10[ch] + p01[ch] + p11[ch] + 2u) >> 2u);
		}
	}
}

static inline void nd_bark_atlas_downsample_normals(const uint8_t *src, int sw, int sh, uint8_t *dst)
{
	int dw = (sw > 1) ? (sw >> 1) : 1;
	int dh = (sh > 1) ? (sh >> 1) : 1;
	const float inv255 = 1.0f / 255.0f;
	for (int y = 0; y < dh; y++) {
		int sy0 = y * 2, sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : sy0;
		for (int x = 0; x < dw; x++) {
			int sx0 = x * 2, sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : sx0;
			const uint8_t *p[4] = {
				src + (sy0 * sw + sx0) * 4, src + (sy0 * sw + sx1) * 4,
				src + (sy1 * sw + sx0) * 4, src + (sy1 * sw + sx1) * 4
			};
			float nx = 0.0f, ny = 0.0f, nz = 0.0f, ao = 0.0f;
			for (int k = 0; k < 4; k++) {
				nx += (float)p[k][0] * inv255 * 2.0f - 1.0f;
				ny += (float)p[k][1] * inv255 * 2.0f - 1.0f;
				nz += (float)p[k][2] * inv255 * 2.0f - 1.0f;
				ao += (float)p[k][3] * inv255;
			}
			float len = sqrtf(nx * nx + ny * ny + nz * nz);
			if (len > 1e-4f) { nx /= len; ny /= len; nz /= len; }
			else { nx = 0.0f; ny = 0.0f; nz = 1.0f; }
			uint8_t *o = dst + (y * dw + x) * 4;
			o[0] = nd_fa_u8(0.5f + 0.5f * nx);
			o[1] = nd_fa_u8(0.5f + 0.5f * ny);
			o[2] = nd_fa_u8(0.5f + 0.5f * nz);
			o[3] = nd_fa_u8(ao * 0.25f);
		}
	}
}

/* ============================================================================
 * Seamless Tileable 256x256 Terrain Micro-Detail & Tangent Normal Atlas
 *   R: Fine mineral/soil albedo height & grain [0..1] (mid=0.50)
 *   G: Micro-pebble / lichen / grit scatter signal [0..1]
 *   B: Micro-crevice ambient occlusion [0.36..1.0]
 *   A: 255
 * Normal atlas: tangent-space XYZ encoded in RGB + AO in A.
 * ============================================================================ */
#define ND_TERR_ATLAS_SIZE 256
#define ND_TERR_MIP_LEVELS 8   /* 256 -> 128 -> 64 -> 32 -> 16 -> 8 -> 4 -> 2 */

static inline void nd_terr_atlas_bake_level0(uint8_t *rgba256)
{
	for (int py = 0; py < ND_TERR_ATLAS_SIZE; py++) {
		float v = (float)py / (float)ND_TERR_ATLAS_SIZE;
		for (int px = 0; px < ND_TERR_ATLAS_SIZE; px++) {
			float u = (float)px / (float)ND_TERR_ATLAS_SIZE;
			float wu = u + 0.032f * (nd_bark_smooth_periodic(u, v, 8, 8, 1103u) - 0.5f);
			float wv = v + 0.032f * (nd_bark_smooth_periodic(u, v, 8, 8, 1201u) - 0.5f);

			float o1 = nd_bark_smooth_periodic(wu, wv, 8, 8, 1307u);
			float o2 = nd_bark_smooth_periodic(wu, wv, 16, 16, 1409u);
			float o3 = nd_bark_smooth_periodic(wu, wv, 32, 32, 1511u);
			float o4 = nd_bark_smooth_periodic(u, v, 64, 64, 1613u);
			float o5 = nd_bark_smooth_periodic(u, v, 128, 128, 1709u);

			/* Multi-scale crumbly soil clods, mineral facets & pebble relief */
			float clod = 0.34f * o1 + 0.30f * o2 + 0.20f * o3 + 0.11f * o4 + 0.05f * o5;
			float pebbles = nd_fa_smoothstep(0.62f, 0.84f, 0.55f * o2 + 0.45f * o4);
			float grit = 0.50f + (clod - 0.50f) * 0.82f + (pebbles - 0.20f) * 0.18f;
			float h_val = nd_fa_clampf(grit, 0.05f, 0.96f);
			float crevice_ao = nd_fa_clampf(0.42f + 0.58f * nd_fa_smoothstep(0.22f, 0.68f, clod), 0.36f, 1.0f);

			size_t idx = ((size_t)py * (size_t)ND_TERR_ATLAS_SIZE + (size_t)px) * 4u;
			rgba256[idx + 0] = nd_fa_u8(h_val);
			rgba256[idx + 1] = nd_fa_u8(pebbles);
			rgba256[idx + 2] = nd_fa_u8(crevice_ao);
			rgba256[idx + 3] = 255u;
		}
	}
}

static inline void nd_terr_atlas_bake_normals_level0(const uint8_t *rgba256, uint8_t *norm256)
{
	const int S = ND_TERR_ATLAS_SIZE;
	const int mask = S - 1;
	const float inv255 = 1.0f / 255.0f;
	for (int py = 0; py < S; py++) {
		int ym = (py - 1) & mask;
		int yp = (py + 1) & mask;
		for (int px = 0; px < S; px++) {
			int xm = (px - 1) & mask;
			int xp = (px + 1) & mask;
			float hl = (float)rgba256[((size_t)py * S + xm) * 4u] * inv255;
			float hr = (float)rgba256[((size_t)py * S + xp) * 4u] * inv255;
			float hu = (float)rgba256[((size_t)ym * S + px) * 4u] * inv255;
			float hd = (float)rgba256[((size_t)yp * S + px) * 4u] * inv255;
			float ao = (float)rgba256[((size_t)py * S + px) * 4u + 2u] * inv255;

			float dx = (hr - hl) * 2.4f;
			float dy = (hd - hu) * 2.4f;
			float nx = -dx;
			float ny = -dy;
			float nz = 1.0f;
			float inv_l = 1.0f / sqrtf(nx * nx + ny * ny + nz * nz);
			nx *= inv_l; ny *= inv_l; nz *= inv_l;

			size_t idx = ((size_t)py * (size_t)S + (size_t)px) * 4u;
			norm256[idx + 0] = nd_fa_u8(0.5f + 0.5f * nx);
			norm256[idx + 1] = nd_fa_u8(0.5f + 0.5f * ny);
			norm256[idx + 2] = nd_fa_u8(0.5f + 0.5f * nz);
			norm256[idx + 3] = nd_fa_u8(ao);
		}
	}
}

#endif /* ND_PLANT_FOLIAGE_ATLAS_H */
