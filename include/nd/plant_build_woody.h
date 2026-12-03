/*
 * plant_build_woody.h — Unified 3D Woody Tree Mesh Builder (Stage 4b of nd-plant).
 *
 * Builds all woody tree architectures (EXCURRENT conifers & columnar spires, DECIDUOUS
 * domes, savannah umbrellas, rainforest emergents, pachycaul bottle-trunks, and weeping
 * willows/birches) across all continuous ontogeny ages [0.02..1.0] (Seedling -> Veteran)
 * and any crossbred PlantGenome.
 *
 * Architectural Guarantees:
 *   - Pure isotropic metric conversion from PlantPhenotype meters (zero floor-teleport
 *     vertical sticks, zero tanhf radial walls, zero mid-trunk stub pegs, zero 140-card cap).
 *   - Strict monotonic taper along non-pachycaul trunks and all lateral limbs; smooth organic
 *     bottle swell only when genome.architecture.pachycaul_bulge > 0.05.
 *   - Grounded catenary root buttresses (z = -2.0 floor anchor, zero floating spider legs).
 *   - Coupled wood + true 3D multi-plane foliage shoot clusters sized from shoot_cluster_m,
 *     wrapping every terminal shoot and spire apex so no bare sticks poke above the canopy.
 */

#ifndef ND_PLANT_BUILD_WOODY_H
#define ND_PLANT_BUILD_WOODY_H

#include "plant_mesh_prim.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline void
nd_m3d_build_woody_tree(const PlantInstance *plant,
                        uint32_t detail_level,
                        PlantGeometryOutput *out)
{
	if (!plant || !out || !out->builder)
		return;

	nd_mesh3d_builder_t *b = out->builder;
	const PlantGenome *g = &plant->genome;
	const PlantPhenotype *pheno = &plant->phenotype;
	uint32_t v_start = b->vert_count;
	uint32_t i_start = b->idx_count;

	PlantArchClass aclass = g->architecture.arch_class;
	PlantCrownForm cform  = g->architecture.crown_form;
	float age_norm = (plant->age_norm > 0.01f) ? plant->age_norm : ((detail_level == 0u) ? 0.72f : 0.36f);
	plant_ontogeny_t ont = plant_eval_ontogeny(age_norm, aclass);

	bool is_excurrent   = (aclass == PLANT_ARCH_CLASS_EXCURRENT);
	bool is_columnar    = (cform == PLANT_CROWN_COLUMNAR);
	bool is_vase        = (cform == PLANT_CROWN_VASE_UMBRELLA);
	bool is_emergent    = (cform == PLANT_CROWN_EMERGENT_BROAD);
	bool is_bottle      = (cform == PLANT_CROWN_BOTTLE_CROWN);
	bool is_weeping     = (cform == PLANT_CROWN_WEEPING || g->architecture.orthotropy < -0.15f);
	bool is_heavy_weep  = (g->architecture.orthotropy < -0.20f);
	bool is_savannah_va = (is_vase && g->architecture.crown_flatness < 0.45f);

	float wu_per_m = ND_MESH3D_WU_PER_METER;
	float h_total = (out->target_h_wu > 1.0f)
		? out->target_h_wu
		: fmaxf(14.0f, pheno->height_m * wu_per_m);
	float w_total = (out->target_w_wu > 1.0f)
		? out->target_w_wu
		: fmaxf(10.0f, g->physiology.mature_crown_width_m * ont.crown_w_scale * wu_per_m);

	/* Clean isotropic-first metric scale (gentle horizontal fit within [0.75..1.35] of scale_z) */
	float scale_z = (pheno->height_m > 1e-3f) ? ((h_total * 0.88f) / pheno->height_m) : wu_per_m;
	float scale_xy = scale_z;
	if (pheno->crown_radius_m > 1e-3f) {
		float desired_r = w_total * (is_columnar ? 0.32f : 0.44f);
		scale_xy = plant_clampf(desired_r / pheno->crown_radius_m,
		                        scale_z * (is_columnar ? 0.55f : 0.75f),
		                        scale_z * 1.35f);
	}

	uint32_t c_bark_dark  = nd_m3d_pack_color4(g->allometry.bark_dark);
	uint32_t c_bark_mid   = nd_m3d_pack_color4(g->allometry.bark_mid);
	uint32_t c_bark_light = nd_m3d_pack_color4(g->allometry.bark_light);
	uint32_t c_leaf_deep  = nd_m3d_pack_color4(g->leaf.adaxial_deep);
	uint32_t c_leaf_mid   = nd_m3d_pack_color4(g->leaf.adaxial_mid);
	uint32_t c_leaf_lit   = nd_m3d_pack_color4(g->leaf.adaxial_lit);
	uint32_t c_leaf_high  = nd_m3d_pack_color4(g->leaf.abaxial_high);
	uint32_t c_fl_prim    = nd_m3d_pack_color4(g->flower.primary_color);
	uint32_t c_fl_sec     = nd_m3d_pack_color4(g->flower.secondary_color);
	uint32_t c_fr_imm     = nd_m3d_pack_color4(g->fruit.immature_color);
	uint32_t c_fr_mat     = nd_m3d_pack_color4(g->fruit.mature_color);

	uint8_t bark_class    = g->allometry.bark_class;
	float fol_atlas_base  = nd_m3d_fol_atlas_from_genome(g);
	uint32_t inst_seed    = (uint32_t)(plant->instance_id ^ (g->genetic_seed >> 17));
	uint8_t max_order_draw = (detail_level == 0u) ? 3u : 2u;
	if (is_excurrent && max_order_draw > 2u)
		max_order_draw = 2u;

	/* Single-source clear-bole height fraction synchronized with plant_model.h */
	float clear_bole_eff = plant_effective_clear_bole(
		g->architecture.clear_bole_fraction, age_norm, aclass, cform, g->architecture.crown_flatness);

	/* Identify woody child topology across drawn orders */
	bool has_woody_child[PLANT_MAX_UNITS];
	memset(has_woody_child, 0, sizeof(has_woody_child));
	for (uint32_t u_idx = 0u; u_idx < pheno->unit_count && u_idx < PLANT_MAX_UNITS; u_idx++) {
		const PlantGrowthUnit *u = &pheno->units[u_idx];
		if (u->branch_order <= max_order_draw &&
		    u->parent_unit != PLANT_INVALID_ID &&
		    u->parent_unit < PLANT_MAX_UNITS) {
			has_woody_child[u->parent_unit] = true;
		}
	}

	/* Exact botanical DBH basal radius in world units from normalized phenotype */
	float pheno_r0_wu = (pheno->trunk_base_radius_m > 1e-4f)
		? (pheno->trunk_base_radius_m * scale_z)
		: (h_total * plant_clampf(g->allometry.basal_radius_ratio, 0.015f, 0.10f));
	float target_r0_wu = plant_clampf(pheno_r0_wu, 0.85f, h_total * 0.125f);
	float r_norm_scale = (pheno->unit_count > 0u && pheno->units[0].base_radius_m > 1e-4f)
		? (target_r0_wu / (pheno->units[0].base_radius_m * scale_z))
		: 1.0f;

	float pachy_bulge = plant_clampf(g->architecture.pachycaul_bulge, 0.0f, 0.65f) *
	                    plant_smoothstep(0.18f, 0.72f, age_norm);
	float flare_eff = plant_clampf(g->allometry.root_flare_strength * ont.flare_mult, 0.0f, 1.25f);
	float collar_flare = is_bottle ? (0.18f + 0.16f * flare_eff) : (0.22f + 0.36f * flare_eff);
	float crook_mag = (0.018f + 0.095f * g->architecture.tortuosity) * ont.gnarl_mult;

	float unit_tip_pos[PLANT_MAX_UNITS][3];
	float unit_dir[PLANT_MAX_UNITS][3];
	float unit_tip_rad[PLANT_MAX_UNITS];
	uint8_t unit_valid[PLANT_MAX_UNITS];
	memset(unit_valid, 0, sizeof(unit_valid));

	uint32_t wood_v_start = b->vert_count;
	float trunk_apex[3] = { 0.0f, 0.0f, h_total * 0.88f };
	float max_trunk_z = 0.0f;
	float trunk_base_x = 0.0f, trunk_base_y = 0.0f;
	float fol_min_z = h_total * fmaxf(clear_bole_eff, (age_norm < 0.15f) ? 0.12f : 0.18f);

	/* =====================================================================
	 * PASS 1: Emit Monotonic Woody Trunk, Grounded Buttresses & Limbs
	 * ===================================================================== */
	for (uint8_t pass_ord = 0u; pass_ord <= max_order_draw; pass_ord++) {
		for (uint32_t a_idx = 0u; a_idx < pheno->axis_count; a_idx++) {
			const PlantAxis *ax = &pheno->axes[a_idx];
			if (!ax->alive || ax->is_root_axis || ax->first_unit == PLANT_INVALID_ID)
				continue;
			if (ax->order != pass_ord)
				continue;

			float pts[24][3];
			float radii[24];
			int n_pts = 0;

			/* Socket child axis seamlessly onto parent's exact rendered spine point */
			float shift_x = 0.0f, shift_y = 0.0f, shift_z = 0.0f;
			float p_rad_socket = target_r0_wu;
			if (ax->order >= 1u) {
				if (ax->parent_unit == PLANT_INVALID_ID ||
				    ax->parent_unit >= PLANT_MAX_UNITS || !unit_valid[ax->parent_unit])
					continue;
				/* Never draw bare woody conifer whorls below the live needle skirt */
				if (is_excurrent && unit_tip_pos[ax->parent_unit][2] < fol_min_z * (age_norm < 0.55f ? 0.68f : 0.90f))
					continue;
				const PlantGrowthUnit *u0 = &pheno->units[ax->first_unit];
				shift_x = unit_tip_pos[ax->parent_unit][0] - u0->base_pos.x * scale_xy;
				shift_y = unit_tip_pos[ax->parent_unit][1] - u0->base_pos.y * scale_xy;
				shift_z = unit_tip_pos[ax->parent_unit][2] - u0->base_pos.z * scale_z;
				p_rad_socket = unit_tip_rad[ax->parent_unit];
			}

			PlantUnitId uid = ax->first_unit;
			uint32_t guard = 0u;
			float prev_x = 0.0f, prev_y = 0.0f, prev_z = 0.0f;
			float prev_r = target_r0_wu;

			while (uid != PLANT_INVALID_ID && uid < pheno->unit_count && guard < 20u) {
				const PlantGrowthUnit *u = &pheno->units[uid];
				guard++;

				float x0 = u->base_pos.x * scale_xy + shift_x;
				float y0 = u->base_pos.y * scale_xy + shift_y;
				float z0 = u->base_pos.z * scale_z  + shift_z;
				float x1 = u->tip_pos.x  * scale_xy + shift_x;
				float y1 = u->tip_pos.y  * scale_xy + shift_y;
				float z1 = u->tip_pos.z  * scale_z  + shift_z;

				/* Ensure continuous welded joints along the axis */
				if (n_pts > 0) {
					float jdx = prev_x - x0, jdy = prev_y - y0, jdz = prev_z - z0;
					x0 = prev_x; y0 = prev_y; z0 = prev_z;
					x1 += jdx;   y1 += jdy;   z1 += jdz;
				}
				if (ax->order == 0u && n_pts == 0) {
					z0 = 0.0f;
					trunk_base_x = x0;
					trunk_base_y = y0;
				}

				/* Gentle organic crookedness along each woody segment */
				uint32_t useed = (uint32_t)(u->topo_hash ^ (u->topo_hash >> 32));
				float seg_len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
				if (seg_len > 1.5f && crook_mag > 0.005f) {
					float c_scale = crook_mag * seg_len * ((ax->order == 0u) ? 0.35f : 0.55f);
					x1 += nd_m3d_rand_signed(useed + 11u) * c_scale;
					y1 += nd_m3d_rand_signed(useed + 23u) * c_scale;
				}
				if (z1 < 1.2f) z1 = 1.2f;

				/* Smooth monotonic Da Vinci vascular radii */
				float r0 = fmaxf(0.24f, u->base_radius_m * scale_z * r_norm_scale);
				float r1 = fmaxf(0.16f, u->tip_radius_m  * scale_z * r_norm_scale);

				if (ax->order == 0u) {
					float hz0 = plant_clampf(z0 / fmaxf(1.0f, h_total), 0.0f, 1.0f);
					float hz1 = plant_clampf(z1 / fmaxf(1.0f, h_total), 0.0f, 1.0f);
					if (pachy_bulge > 0.05f) {
						/* Smooth baobab bottle trunk swelling in mid-bole, tapering above 0.55 H */
						float b0 = (hz0 < 0.72f) ? (1.0f + pachy_bulge * sinf(powf(hz0 / 0.72f, 0.80f) * 3.14159265f)) : 1.0f;
						float b1 = (hz1 < 0.72f) ? (1.0f + pachy_bulge * sinf(powf(hz1 / 0.72f, 0.80f) * 3.14159265f)) : 1.0f;
						float base_t0 = target_r0_wu * (1.0f - 0.55f * hz0);
						float base_t1 = target_r0_wu * (1.0f - 0.55f * hz1);
						r0 = fmaxf(0.60f, base_t0 * b0);
						r1 = fmaxf(0.45f, base_t1 * b1);
					} else {
						/* Strict smooth monotonic trunk taper (zero upward widening!) */
						float env0 = target_r0_wu * powf(fmaxf(0.06f, 1.0f - 0.90f * hz0), is_excurrent ? 0.92f : 0.76f);
						float env1 = target_r0_wu * powf(fmaxf(0.04f, 1.0f - 0.90f * hz1), is_excurrent ? 0.92f : 0.76f);
						r0 = 0.55f * env0 + 0.45f * fminf(r0, target_r0_wu);
						r1 = 0.55f * env1 + 0.45f * fminf(r1, r0);
						if (n_pts > 0 && r0 > prev_r) r0 = prev_r;
						if (r1 > r0 * 0.96f) r1 = r0 * 0.96f;
					}
					if (z1 > max_trunk_z) {
						max_trunk_z = z1;
						trunk_apex[0] = x1;
						trunk_apex[1] = y1;
						trunk_apex[2] = z1;
					}
				} else {
					/* Lateral boughs & twigs: socket cleanly into parent (<= 0.72x parent radius) */
					float max_lat = (ax->order == 1u)
						? fminf(p_rad_socket * (is_bottle ? 0.52f : (is_excurrent ? 0.42f : 0.72f)), target_r0_wu * 0.65f)
						: fminf(p_rad_socket * 0.68f, target_r0_wu * 0.34f);
					if (n_pts == 0) {
						r0 = plant_clampf(r0, 0.28f, fmaxf(0.32f, max_lat));
					} else if (r0 > prev_r) {
						r0 = prev_r;
					}
					r1 = fminf(r1, r0 * 0.84f);
					if (r1 < 0.14f) r1 = 0.14f;
				}

				if (n_pts == 0) {
					pts[0][0] = x0; pts[0][1] = y0; pts[0][2] = z0;
					radii[0]  = r0;
					n_pts = 1;
				}
				if (n_pts < 22) {
					pts[n_pts][0] = x1; pts[n_pts][1] = y1; pts[n_pts][2] = z1;
					radii[n_pts]  = r1;
					n_pts++;
				}

				/* Record exact rendered unit frame for child sockets & coupled foliage */
				if (uid < PLANT_MAX_UNITS) {
					unit_tip_pos[uid][0]  = x1;
					unit_tip_pos[uid][1]  = y1;
					unit_tip_pos[uid][2]  = z1;
					float d[3] = { x1 - x0, y1 - y0, z1 - z0 };
					nd_m3d_norm3(d);
					unit_dir[uid][0] = d[0];
					unit_dir[uid][1] = d[1];
					unit_dir[uid][2] = d[2];
					unit_tip_rad[uid] = r1;
					unit_valid[uid]   = 1u;
				}

				prev_x = x1; prev_y = y1; prev_z = z1;
				prev_r = r1;
				uid = u->next_in_axis;
			}

			/* Always close terminal woody apex smoothly to a fine tapered point */
			if (n_pts >= 2 && n_pts < 24) {
				float tx = pts[n_pts - 1][0] - pts[n_pts - 2][0];
				float ty = pts[n_pts - 1][1] - pts[n_pts - 2][1];
				float tz = pts[n_pts - 1][2] - pts[n_pts - 2][2];
				float tlen = sqrtf(tx * tx + ty * ty + tz * tz);
				if (tlen > 1e-4f) {
					float cap_ext = fmaxf(0.45f, fminf(radii[n_pts - 1] * 1.15f, h_total * 0.04f));
					pts[n_pts][0] = pts[n_pts - 1][0] + (tx / tlen) * cap_ext;
					pts[n_pts][1] = pts[n_pts - 1][1] + (ty / tlen) * cap_ext;
					pts[n_pts][2] = pts[n_pts - 1][2] + (tz / tlen) * cap_ext;
					radii[n_pts]  = 0.08f;
					n_pts++;
				}
			}

			if (n_pts >= 2) {
				int sides = (ax->order == 0u)
					? ((detail_level == 0u) ? 8 : 6)
					: ((ax->order == 1u)
						? (is_excurrent ? 5 : ((detail_level == 0u) ? 6 : 5))
						: 4);
				uint32_t aseed = (uint32_t)(ax->topo_hash ^ (ax->topo_hash >> 32));
				nd_m3d_add_axis_spline_tube_ex(b, pts, radii, n_pts, sides,
				                               (ax->order >= 1u) ? 1 : 0,
				                               (ax->order == 0u) ? collar_flare : 0.0f,
				                               c_bark_dark, c_bark_mid, c_bark_light,
				                               bark_class, h_total, aseed);
			}
		}
	}

	/* Grounded catenary root buttresses scaled smoothly by root_flare_strength * ont.flare_mult */
	if (flare_eff > 0.28f && h_total > 75.0f && g->architecture.basal_stem_count <= 1u) {
		int n_fins = (detail_level == 0u) ? ((flare_eff >= 0.72f) ? 6 : 4)
		                                  : ((flare_eff >= 0.72f) ? 4 : 3);
		float fin_h = h_total * (0.06f + 0.13f * plant_clampf(flare_eff, 0.0f, 1.15f));
		float fin_reach = target_r0_wu * (1.05f + 0.75f * plant_clampf(flare_eff, 0.0f, 1.15f));
		float fin_thick = fmaxf(1.2f, target_r0_wu * 0.34f);
		for (int fi = 0; fi < n_fins; fi++) {
			float fang = ((float)fi / (float)n_fins) * 6.2831853f +
			             nd_m3d_rand_signed(inst_seed + (uint32_t)fi * 59u) * 0.24f;
			float fh_v = fin_h * (0.85f + 0.28f * nd_m3d_rand01(inst_seed + (uint32_t)fi * 71u));
			float fr_v = fin_reach * (0.88f + 0.24f * nd_m3d_rand01(inst_seed + (uint32_t)fi * 97u));
			nd_m3d_add_root_buttress(b, trunk_base_x, trunk_base_y, fang, target_r0_wu,
			                         fh_v, fr_v, fin_thick,
			                         c_bark_dark, c_bark_mid, c_bark_light,
			                         bark_class, h_total, inst_seed + (uint32_t)fi * 131u);
		}
	}

	/* =====================================================================
	 * PASS 2: Coupled Volumetric 3D Foliage Shoot Clusters (Zero Starvation)
	 * ===================================================================== */
	uint32_t fol_v_start = b->vert_count;

	/* Botanical cluster radius in world units directly from genome.architecture.shoot_cluster_m */
	float cluster_m = (g->architecture.shoot_cluster_m > 0.15f) ? g->architecture.shoot_cluster_m : 1.25f;
	float lod_cl_boost = (detail_level == 0u) ? 1.00f : 1.09f;
	float base_cl_r = cluster_m * scale_z * (0.48f + 0.58f * ont.crown_w_scale) * lod_cl_boost;
	/* Clamp so seedlings stay lush & proportional and mature canopies stay rich and continuous */
	float min_cl_r = (age_norm < 0.16f) ? (h_total * 0.135f) : (h_total * 0.078f);
	float max_cl_r = fmaxf(h_total * 0.22f, w_total * 0.30f);
	base_cl_r = plant_clampf(base_cl_r, min_cl_r, max_cl_r);

	float dome_cz = h_total * (0.50f + 0.30f * clear_bole_eff);
	int cluster_planes = (detail_level == 0u) ? 3 : 2;

	/* Track whether any lateral foliage emitted (for very young seedlings with 0 lateral axes) */
	uint32_t clusters_emitted = 0u;

	if (is_excurrent) {
		/* EXCURRENT CONIFERS & COLUMNAR CYPRESSES:
		 * Every drawn order-1 whorl tip and order-2 shoot emits dense crossed 3D needle sprays
		 * scaled conically toward the apex, plus a seamless continuous spire/flame wrap! */
		for (uint32_t u_idx = 0u; u_idx < pheno->unit_count && u_idx < PLANT_MAX_UNITS; u_idx++) {
			if (!unit_valid[u_idx])
				continue;
			const PlantGrowthUnit *u = &pheno->units[u_idx];
			if (u->branch_order == 0u)
				continue;
			bool is_tip = !has_woody_child[u_idx];
			bool is_mid_whorl = (u->branch_order == 1u && (u->next_in_axis != PLANT_INVALID_ID || age_norm < 0.30f));
			if (!is_tip && !is_mid_whorl)
				continue;

			float tx = unit_tip_pos[u_idx][0];
			float ty = unit_tip_pos[u_idx][1];
			float tz = unit_tip_pos[u_idx][2];
			if (tz < fol_min_z * 0.65f)
				continue;

			float hz = plant_clampf(tz / fmaxf(1.0f, h_total), 0.0f, 1.0f);
			float taper = is_columnar
				? (0.72f + 0.32f * sinf(hz * 3.14159265f))
				: (1.16f - 0.58f * hz * hz);
			float cl_r = base_cl_r * taper * (is_tip ? 1.04f : 0.84f);
			if (is_columnar)
				cl_r = fminf(cl_r, w_total * 0.42f);

			float dx = unit_dir[u_idx][0], dy = unit_dir[u_idx][1], dz = unit_dir[u_idx][2];
			float rxy = hypotf(tx, ty);
			if (rxy > 1.0f) {
				dx = dx * 0.45f + (tx / rxy) * 0.55f;
				dy = dy * 0.45f + (ty / rxy) * 0.55f;
			}
			float v_sc = is_columnar ? 1.55f : 1.18f;
			uint32_t useed = (uint32_t)(u->topo_hash ^ (u->topo_hash >> 32));

			uint32_t cl_v0 = b->vert_count;
			nd_m3d_add_shoot_cluster_3d(b, tx, ty, fmaxf(tz, fol_min_z + cl_r * 0.25f),
			                            dx, dy, is_columnar ? 0.72f : (dz * 0.5f + 0.08f),
			                            cl_r, v_sc,
			                            0.0f, 0.0f, dome_cz,
			                            is_tip ? cluster_planes : 2,
			                            fol_atlas_base,
			                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
			                            h_total, useed);
			for (uint32_t vi = cl_v0; vi < b->vert_count; vi++) {
				if (b->verts[vi].pos[2] < fol_min_z)
					b->verts[vi].pos[2] = fol_min_z;
			}
			clusters_emitted++;
		}

		/* Seamless Conical Spire / Columnar Cypress Flame Wrap:
		 * - Italian cypress: unbroken flame envelope from fol_min_z right over trunk_apex[2]
		 * - Conical conifers: dense overlapping upper spire from 0.56*max_trunk_z to 1.03*max_trunk_z
		 *   so NO bare vertical trunk stick ever pokes out above the living needle crown! */
		int n_spire_tiers = is_columnar
			? ((detail_level == 0u) ? 9 : 7)
			: ((detail_level == 0u) ? 5 : 4);
		float z_bot = is_columnar ? (fol_min_z + h_total * 0.04f) : (max_trunk_z * 0.56f);
		float z_top = max_trunk_z * 1.03f;
		for (int st = 0; st < n_spire_tiers; st++) {
			float ft = (float)st / (float)fmaxf(1, n_spire_tiers - 1);
			float z_tier = z_bot + (z_top - z_bot) * ft;
			float sr;
			if (is_columnar) {
				/* Smooth Tuscan cypress flame silhouette: fuller lower-mid, tapering smoothly to pointed apex */
				float flame = 0.36f + 0.74f * sinf(powf(ft, 0.78f) * 3.14159265f);
				if (ft > 0.88f) flame = 0.26f + 0.32f * (1.0f - ft) / 0.12f;
				sr = fminf(base_cl_r * 0.92f, w_total * 0.44f) * flame;
			} else {
				float taper = 1.05f - 0.58f * ft;
				sr = base_cl_r * 0.92f * taper;
			}
			int n_ang = (st == n_spire_tiers - 1) ? 2 : 3;
			for (int k = 0; k < n_ang; k++) {
				float ang = ((float)k / (float)n_ang) * 6.2831853f + (float)st * 1.25f + (float)(inst_seed & 7u) * 0.3f;
				float ca = cosf(ang), sa = sinf(ang);
				float cx = trunk_apex[0] * ft + ca * sr * (is_columnar ? 0.14f : 0.26f);
				float cy = trunk_apex[1] * ft + sa * sr * (is_columnar ? 0.14f : 0.26f);
				uint32_t sv0 = b->vert_count;
				nd_m3d_add_shoot_cluster_3d(b, cx, cy, z_tier,
				                            ca * (is_columnar ? 0.24f : 0.54f),
				                            sa * (is_columnar ? 0.24f : 0.54f),
				                            is_columnar ? 0.96f : (0.55f + 0.35f * ft),
				                            sr, is_columnar ? 1.65f : 1.22f,
				                            0.0f, 0.0f, dome_cz,
				                            2, fol_atlas_base,
				                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
				                            h_total, inst_seed ^ (uint32_t)(st * 193 + k * 79 + 41));
				for (uint32_t vi = sv0; vi < b->vert_count; vi++) {
					if (b->verts[vi].pos[2] < fol_min_z)
						b->verts[vi].pos[2] = fol_min_z;
				}
				clusters_emitted++;
			}
		}
	} else {
		/* DECIDUOUS BROADLEAVES (Dome, Vase/Umbrella, Emergent, Bottle-Crown, Weeping):
		 * Every terminal shoot (and upper sub-terminal bough nodes for lush inner volume)
		 * emits a true 3D crossed shoot cluster directly at the woody twig tip! */
		float v_scale = is_savannah_va ? 0.76f : (is_emergent ? 0.82f : (is_bottle ? 0.88f : 1.06f));

		for (uint32_t u_idx = 0u; u_idx < pheno->unit_count && u_idx < PLANT_MAX_UNITS; u_idx++) {
			if (!unit_valid[u_idx])
				continue;
			const PlantGrowthUnit *u = &pheno->units[u_idx];
			bool is_tip = !has_woody_child[u_idx];
			if (u->branch_order == 0u) {
				/* Emit crown-top cluster on trunk apex when young seedling/sapling or exposed sympodial apex */
				if (!is_tip && age_norm >= 0.26f)
					continue;
			}
			bool is_subterm = (!is_tip && u->branch_order >= 1u &&
			                   (age_norm < 0.28f || u->branch_order == 2u ||
			                    (u->branch_order == 1u && u->next_in_axis == PLANT_INVALID_ID)));
			if (!is_tip && !is_subterm)
				continue;

			float tx = unit_tip_pos[u_idx][0];
			float ty = unit_tip_pos[u_idx][1];
			float tz = unit_tip_pos[u_idx][2];

			/* On Acacia savannah umbrella, keep mid-crown order-1 V-vase scaffold clean & bare */
			if (is_savannah_va && tz < fol_min_z)
				continue;
			if (tz < fol_min_z * 0.88f)
				continue;

			float dx = unit_dir[u_idx][0], dy = unit_dir[u_idx][1], dz = unit_dir[u_idx][2];
			float rxy = hypotf(tx, ty);
			if (rxy > 1.5f) {
				dx = dx * 0.40f + (tx / rxy) * 0.60f;
				dy = dy * 0.40f + (ty / rxy) * 0.60f;
			}
			uint32_t useed = (uint32_t)(u->topo_hash ^ (u->topo_hash >> 32));
			float cl_r = base_cl_r * (is_tip ? (0.98f + 0.24f * nd_m3d_rand01(useed + 7u)) : 0.82f);
			/* Lift center very slightly on high tips so foliage crowns wrap cleanly above twigs */
			float cl_z = fmaxf(fol_min_z + cl_r * 0.28f, tz + cl_r * (is_savannah_va ? 0.22f : 0.14f));

			uint32_t cl_v0 = b->vert_count;
			nd_m3d_add_shoot_cluster_3d(b, tx, ty, cl_z,
			                            dx, dy, fmaxf(0.08f, dz * 0.45f + 0.18f),
			                            cl_r, v_scale,
			                            0.0f, 0.0f, dome_cz,
			                            is_tip ? cluster_planes : 2,
			                            fol_atlas_base,
			                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
			                            h_total, useed);

			/* Respect clear-bole floor without flattening the upper canopy */
			for (uint32_t vi = cl_v0; vi < b->vert_count; vi++) {
				if (b->verts[vi].pos[2] < fol_min_z)
					b->verts[vi].pos[2] = fol_min_z;
			}
			clusters_emitted++;

			/* Graceful pendulous weeping curtains on Salix babylonica & Betula pendula */
			if (is_weeping && (is_tip || is_heavy_weep) && u->branch_order >= (is_heavy_weep ? 1u : 2u)) {
				int n_drapes = is_heavy_weep ? ((detail_level == 0u) ? (is_tip ? 3 : 2) : 1) : ((useed & 1u) ? 1 : 0);
				float weep_floor = h_total * (is_heavy_weep ? 0.19f : 0.24f);
				for (int wd = 0; wd < n_drapes; wd++) {
					float w_ang = atan2f(dy, dx) + ((float)wd - 0.5f * (float)(n_drapes - 1)) * 0.48f;
					float ca = cosf(w_ang), sa = sinf(w_ang);
					float drop_avail = fmaxf(h_total * 0.12f, (cl_z - weep_floor) * 0.88f);
					float drop_len = fminf(drop_avail, h_total * (is_heavy_weep ? 0.42f : 0.20f));
					uint32_t wv0 = b->vert_count;
					nd_m3d_add_branchlet_card(b,
					                          tx + ca * cl_r * 0.28f,
					                          ty + sa * cl_r * 0.28f,
					                          cl_z,
					                          ca * (is_heavy_weep ? 0.24f : 0.36f),
					                          sa * (is_heavy_weep ? 0.24f : 0.36f),
					                          is_heavy_weep ? -0.96f : -0.88f,
					                          drop_len, drop_len * 0.04f, 0.0f,
					                          drop_len * (is_heavy_weep ? 0.34f : 0.26f),
					                          drop_len * 0.04f,
					                          (wd & 1) ? 0.55f : -0.55f,
					                          0.0f, 0.0f, dome_cz,
					                          is_heavy_weep ? ND_MAT3D_FOL_BLADE : fol_atlas_base,
					                          c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
					                          h_total);
					for (uint32_t vi = wv0; vi < b->vert_count; vi++) {
						if (b->verts[vi].pos[2] < weep_floor)
							b->verts[vi].pos[2] = weep_floor;
					}
				}
			}
		}

		/* Young seedlings carry delicate foliage along their mid-upper leader stem */
		if (age_norm < 0.16f && max_trunk_z > 4.0f) {
			for (int sl = 0; sl < 3; sl++) {
				float ft = 0.42f + 0.22f * (float)sl;
				float ang = (float)sl * 2.39996f + (float)(inst_seed & 31u) * 0.2f;
				float ca = cosf(ang), sa = sinf(ang);
				float sr = base_cl_r * (0.72f + 0.12f * (float)sl);
				uint32_t sv0 = b->vert_count;
				nd_m3d_add_shoot_cluster_3d(b,
				                            trunk_apex[0] * ft + ca * sr * 0.28f,
				                            trunk_apex[1] * ft + sa * sr * 0.28f,
				                            fmaxf(fol_min_z + sr * 0.20f, max_trunk_z * ft),
				                            ca * 0.72f, sa * 0.72f, 0.58f,
				                            sr, v_scale,
				                            0.0f, 0.0f, dome_cz,
				                            2, fol_atlas_base,
				                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
				                            h_total, inst_seed ^ (uint32_t)(sl * 137 + 19));
				for (uint32_t vi = sv0; vi < b->vert_count; vi++) {
					if (b->verts[vi].pos[2] < fol_min_z)
						b->verts[vi].pos[2] = fol_min_z;
				}
				clusters_emitted++;
			}
		}

		/* Ensure the highest crown twigs & trunk apex always have a soft dome cap */
		if (clusters_emitted == 0u || max_trunk_z > 0.0f) {
			float max_fol_z_now = 0.0f;
			for (uint32_t vi = fol_v_start; vi < b->vert_count; vi++) {
				if (b->verts[vi].pos[2] > max_fol_z_now)
					max_fol_z_now = b->verts[vi].pos[2];
			}
			if (clusters_emitted == 0u || max_fol_z_now < max_trunk_z + h_total * 0.015f) {
				nd_m3d_add_shoot_cluster_3d(b,
				                            trunk_apex[0], trunk_apex[1],
				                            fmaxf(fol_min_z + base_cl_r * 0.3f, max_trunk_z + base_cl_r * 0.15f),
				                            0.25f, 0.15f, 0.85f,
				                            base_cl_r * 0.95f, v_scale,
				                            0.0f, 0.0f, dome_cz,
				                            cluster_planes, fol_atlas_base,
				                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
				                            h_total, inst_seed ^ 0x5A3Cu);
			}
		}
	}

	/* =====================================================================
	 * PASS 3: Reproductive Organs (Blossoms, Fruits & Cones) Gated by Ontogeny
	 * ===================================================================== */
	if (ont.repro_enable >= 0.35f &&
	    (g->flower.has_flowers || g->fruit.fruit_type != PLANT_FRUIT_NONE)) {
		uint32_t blossoms_emitted = 0u;
		uint32_t fruits_emitted = 0u;
		uint32_t max_blossoms = (detail_level == 0u) ? 28u : 10u;
		uint32_t max_fruits   = (detail_level == 0u) ? 14u : 4u;

		for (uint32_t o_idx = 0u; o_idx < pheno->organ_count; o_idx++) {
			const PlantOrgan *org = &pheno->organs[o_idx];
			if (org->parent_unit == PLANT_INVALID_ID || org->parent_unit >= PLANT_MAX_UNITS ||
			    !unit_valid[org->parent_unit])
				continue;
			float ox = unit_tip_pos[org->parent_unit][0];
			float oy = unit_tip_pos[org->parent_unit][1];
			float oz = unit_tip_pos[org->parent_unit][2];
			if (oz < fol_min_z)
				continue;
			uint32_t oseed = (uint32_t)(org->topo_hash ^ (org->topo_hash >> 32));

			if (org->type == PLANT_ORGAN_FLOWER && blossoms_emitted < max_blossoms && org->branch_order >= 2u) {
				float frad = plant_clampf(org->length_m * 0.55f * scale_z, 2.2f, w_total * 0.048f);
				float fh = frad * 0.42f;
				uint32_t col_shade = nd_m3d_lerp_col(c_fl_prim, c_fl_sec, 0.35f);
				nd_m3d_add_blossom_star(b,
				                        ox + nd_m3d_rand_signed(oseed + 3u) * base_cl_r * 0.42f,
				                        oy + nd_m3d_rand_signed(oseed + 9u) * base_cl_r * 0.42f,
				                        oz + base_cl_r * 0.25f,
				                        frad, fh, c_fl_prim, col_shade, c_fl_sec, h_total);
				blossoms_emitted++;
			} else if (org->type == PLANT_ORGAN_FRUIT && fruits_emitted < max_fruits && org->branch_order >= 1u) {
				float frad = plant_clampf(org->width_m * 0.45f * scale_z, 1.1f, w_total * 0.028f);
				float flen = plant_clampf(org->length_m * 0.55f * scale_z, 1.8f, frad * 2.0f);
				if (g->fruit.fruit_type == PLANT_FRUIT_CONE || g->fruit.fruit_type == PLANT_FRUIT_ACHENE) {
					nd_m3d_add_trunk_tube_ex(b, ox, oy, oz, frad,
					                         ox, oy, oz + flen, frad * 0.75f,
					                         5, 1, c_fr_imm, c_fr_mat, c_fr_mat,
					                         ND_PLANT_BARK_FISSURED, 0.01f, h_total, oseed);
				} else {
					nd_m3d_add_fruit_berry(b, ox, oy, oz, frad,
					                       ((oseed & 3u) == 0u) ? c_fr_imm : c_fr_mat,
					                       c_fr_imm, h_total);
				}
				fruits_emitted++;
			}
		}
	}

	/* =====================================================================
	 * PASS 4: Ellipsoidal Crown-Cavity AO & Spherical Dome Normal Blending
	 * ===================================================================== */
	nd_m3d_apply_crown_ao(b, wood_v_start, fol_v_start);

	/* Recompute actual emitted bounding width & height for slice metadata */
	float max_r_emitted = w_total * 0.5f;
	float max_z_emitted = h_total;
	for (uint32_t vi = v_start; vi < b->vert_count; vi++) {
		float r = hypotf(b->verts[vi].pos[0], b->verts[vi].pos[1]);
		if (r > max_r_emitted) max_r_emitted = r;
		if (b->verts[vi].pos[2] > max_z_emitted) max_z_emitted = b->verts[vi].pos[2];
	}
	nd_m3d_finalize_slice(b, v_start, i_start,
	                      (out->target_w_wu > 1.0f) ? out->target_w_wu : (max_r_emitted * 2.0f),
	                      (out->target_h_wu > 1.0f) ? out->target_h_wu : max_z_emitted,
	                      out->out_slice);
}

#ifdef __cplusplus
}
#endif

#endif /* !ND_PLANT_BUILD_WOODY_H */
