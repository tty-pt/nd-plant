/*
 * plant_build_flora.h — Non-Tree Flora & Groundcover Prop Builders (Stage 4c of nd-plant).
 *
 * Clean, age-aware 3D builders for the 16 non-tree botanical species:
 *   - ROSETTE  : Royal Palm (crownshaft + 3D catenary fronds), Giant Tree Fern (fibrous caudex + lacy fronds)
 *   - SUCCULENT: Columnar Ribbed Cactus, Opuntia Prickly Pear cladode paddles
 *   - CLUMP    : Giant Bamboo culms, Cattail/Bulrush reeds + spadix, Woody Shrubs (Sagebrush, Blackberry)
 *   - HERB     : Heliconia lobster-claw, Flax, Wild Carrot, Tomato, Daisy, Reindeer Lichen, Giant Sunflower
 * Plus the Living Meadow clump, forest-floor understory log/stump, and mid-story shrub prop builders.
 */

#ifndef ND_PLANT_BUILD_FLORA_H
#define ND_PLANT_BUILD_FLORA_H

#include "plant_mesh_prim.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline void
nd_m3d_build_non_tree_flora(const PlantInstance *plant,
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

	float wu_per_m = ND_MESH3D_WU_PER_METER;
	float h_total = (out->target_h_wu > 1.0f)
		? out->target_h_wu
		: fmaxf(6.0f, pheno->height_m * wu_per_m);
	float w_total = (out->target_w_wu > 1.0f)
		? out->target_w_wu
		: fmaxf(6.0f, g->physiology.mature_crown_width_m * ont.crown_w_scale * wu_per_m);

	float scale_z = (pheno->height_m > 1e-3f) ? ((h_total * 0.90f) / pheno->height_m) : wu_per_m;
	float scale_xy = scale_z;
	if (pheno->crown_radius_m > 1e-3f && aclass == PLANT_ARCH_CLASS_CLUMP) {
		scale_xy = plant_clampf((w_total * 0.44f) / pheno->crown_radius_m, scale_z * 0.72f, scale_z * 1.40f);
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

	uint32_t inst_seed = (uint32_t)(plant->instance_id ^ (g->genetic_seed >> 17));
	float fol_atlas_base = nd_m3d_fol_atlas_from_genome(g);
	float basal_ratio = plant_clampf(g->allometry.basal_radius_ratio, 0.008f, 0.12f);

	/* ---------------------------------------------------------------------
	 * 1. ROSETTE ARCHETYPES: Royal Palm & Giant Tree Fern
	 * --------------------------------------------------------------------- */
	if (aclass == PLANT_ARCH_CLASS_ROSETTE || cform == PLANT_CROWN_ROSETTE) {
		bool is_palm = (g->physiology.mature_height_m >= 6.0f);
		float r0 = fmaxf(1.8f, h_total * basal_ratio * (is_palm ? 1.08f : 1.02f));
		float trunk_h = h_total * (is_palm ? 0.80f : 0.64f);
		float lean_ang = nd_m3d_rand01(inst_seed + 11u) * 6.2831853f;
		float lean_r = h_total * (is_palm ? 0.065f : 0.045f);
		float clx = cosf(lean_ang) * lean_r;
		float cly = sinf(lean_ang) * lean_r;

		float tpts[7][3];
		float trads[7];
		for (int k = 0; k < 7; k++) {
			float tk = (float)k / 6.0f;
			float bow = sinf(tk * 3.14159265f) * 0.45f + tk * tk;
			tpts[k][0] = clx * bow;
			tpts[k][1] = cly * bow;
			tpts[k][2] = trunk_h * tk;
			/* Subtle smooth palm column taper (no 10.45 m pipe-model blowup!) */
			float swell = is_palm ? (1.0f + 0.10f * sinf(tk * 3.14159265f)) : 1.0f;
			trads[k] = fmaxf(1.2f, r0 * (1.0f - 0.34f * tk) * swell);
		}
		nd_m3d_add_axis_spline_tube_ex(b, tpts, trads, 7, (detail_level == 0u) ? 8 : 6, 0,
		                               is_palm ? 0.28f : 0.22f,
		                               c_bark_dark, c_bark_mid, c_bark_light,
		                               g->allometry.bark_class, h_total, inst_seed);

		float crown_x = tpts[6][0], crown_y = tpts[6][1], crown_z = tpts[6][2];
		if (is_palm) {
			/* Smooth bright green Royal Palm crownshaft above pale ringed trunk */
			float cs_h = h_total * 0.12f;
			float cs_pts[3][3] = {
				{ crown_x, crown_y, crown_z - r0 * 0.35f },
				{ crown_x + clx * 0.05f, crown_y + cly * 0.05f, crown_z + cs_h * 0.50f },
				{ crown_x + clx * 0.08f, crown_y + cly * 0.08f, crown_z + cs_h }
			};
			float cs_r[3] = { trads[6] * 0.96f, trads[6] * 0.92f, trads[6] * 0.72f };
			nd_m3d_add_axis_spline_tube_ex(b, cs_pts, cs_r, 3, 7, 1, 0.0f,
			                               c_leaf_deep, c_leaf_mid, c_leaf_lit,
			                               ND_PLANT_BARK_HERB, h_total, inst_seed + 53u);
			crown_x = cs_pts[2][0];
			crown_y = cs_pts[2][1];
			crown_z = cs_pts[2][2];
		}

		/* 3D Catenary-Arched Pinnate Fronds radiating in staggered botanical whorls */
		int n_tiers = is_palm ? ((detail_level == 0u) ? 3 : 2) : 2;
		int n_per_tier = (detail_level == 0u) ? 7 : 5;
		float frond_len_base = is_palm
			? fmaxf(w_total * 0.68f, h_total * 0.30f)
			: fmaxf(w_total * 0.54f, h_total * 0.48f);

		for (int tier = 0; tier < n_tiers; tier++) {
			float t_pitch = (tier == 0) ? 0.64f : ((tier == 1) ? 0.24f : -0.08f);
			float t_droop = (tier == 0) ? 0.36f : ((tier == 1) ? 0.50f : 0.60f);
			float t_len   = frond_len_base * ((tier == 0) ? 0.84f : ((tier == 1) ? 1.05f : 0.96f));
			float t_hw    = t_len * (is_palm ? 0.28f : 0.30f);
			float phase   = (float)tier * (2.0943951f / (float)n_per_tier);
			for (int f = 0; f < n_per_tier; f++) {
				float fang = ((float)f / (float)n_per_tier) * 6.2831853f + phase +
				             nd_m3d_rand_signed(inst_seed + (uint32_t)(tier * 37 + f * 17)) * 0.14f;
				nd_m3d_add_frond_arch(b, crown_x, crown_y, crown_z - (float)tier * (trads[6] * 0.42f),
				                      fang, t_pitch, t_len, t_droop, t_hw,
				                      crown_x, crown_y, crown_z - t_len * 0.20f,
				                      c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high, h_total);
			}
		}

		nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
		return;
	}

	/* ---------------------------------------------------------------------
	 * 2. SUCCULENT ARCHETYPES: Opuntia Prickly Pear & Columnar Cactus
	 * --------------------------------------------------------------------- */
	if (aclass == PLANT_ARCH_CLASS_SUCCULENT || cform == PLANT_CROWN_CACTUS_PAD || cform == PLANT_CROWN_CACTUS_COL) {
		if (cform == PLANT_CROWN_CACTUS_PAD || g->architecture.crown_flatness < 0.70f) {
			/* Articulated branching 3D Opuntia cladode paddles */
			float pad_len = h_total * 0.34f;
			float pad_w   = w_total * 0.24f;
			float pad_th  = fmaxf(1.8f, pad_w * 0.24f);
			float base_tip[3] = { 0.0f, 0.0f, pad_len };
			nd_m3d_add_cladode_pad(b, 0.0f, 0.0f, -0.8f, 0.04f, -0.02f, 0.99f, 0.15f,
			                       pad_len * 1.08f, pad_w * 1.15f, pad_th * 1.25f,
			                       c_bark_dark, c_bark_mid, c_bark_light, h_total, inst_seed + 11u, base_tip);
			int n_mid = (detail_level == 0u) ? 4 : 3;
			for (int m = 0; m < n_mid; m++) {
				float mang = ((float)m / (float)n_mid) * 6.2831853f + (float)(inst_seed & 7u) * 0.25f;
				float cm = cosf(mang), sm = sinf(mang);
				float m_bx = base_tip[0] * 0.65f + cm * (pad_w * 0.26f);
				float m_by = base_tip[1] * 0.65f + sm * (pad_w * 0.26f);
				float m_bz = base_tip[2] * (0.72f + 0.16f * (float)(m & 1));
				float mid_tip[3];
				nd_m3d_add_cladode_pad(b, m_bx, m_by, m_bz,
				                       cm * 0.62f, sm * 0.62f, 0.78f, mang + 1.1f,
				                       pad_len * (0.95f + 0.12f * (float)(m & 1)),
				                       pad_w * 0.96f, pad_th,
				                       c_bark_dark, c_bark_mid, c_bark_light, h_total, inst_seed + (uint32_t)m * 43u, mid_tip);
				int n_top = (detail_level == 0u) ? 2 : 1;
				for (int tp = 0; tp < n_top; tp++) {
					float tang = mang + ((tp == 0) ? -0.45f : 0.48f);
					float ct = cosf(tang), st = sinf(tang);
					float top_tip[3];
					nd_m3d_add_cladode_pad(b,
					                       mid_tip[0] - cm * pad_w * 0.12f,
					                       mid_tip[1] - sm * pad_w * 0.12f,
					                       mid_tip[2] - pad_len * 0.12f,
					                       ct * 0.44f, st * 0.44f, 0.89f, tang + 0.65f,
					                       pad_len * 0.84f, pad_w * 0.84f, pad_th * 0.86f,
					                       c_bark_dark, c_bark_mid, c_bark_light, h_total,
					                       inst_seed + (uint32_t)(m * 19 + tp * 71), top_tip);
					if (ont.repro_enable >= 0.35f) {
						if (g->flower.has_flowers && ((m + tp) & 1) == 0) {
							float frad = fmaxf(2.4f, w_total * 0.068f);
							nd_m3d_add_blossom_star_ex(b, top_tip[0], top_tip[1], top_tip[2] + frad * 0.25f,
							                           frad, frad * 0.45f, c_fl_prim, c_fl_sec, c_fl_sec,
							                           h_total, 8, 0.34f, 0.22f);
						} else if (g->fruit.fruit_type == PLANT_FRUIT_BERRY) {
							float brad = fmaxf(1.8f, w_total * 0.042f);
							nd_m3d_add_fruit_berry(b, top_tip[0], top_tip[1], top_tip[2] + brad * 0.35f,
							                       brad, c_fr_mat, c_fr_imm, h_total);
						}
					}
				}
			}
		} else {
			/* Fluted Columnar Cactus: 12-ribbed main stem + curved ascending candelabra arms */
			float stem_r = fmaxf(2.4f, h_total * basal_ratio * 0.92f);
			float mpts[6][3];
			float mrads[6];
			for (int k = 0; k < 6; k++) {
				float tk = (float)k / 5.0f;
				mpts[k][0] = sinf(tk * 2.4f) * stem_r * 0.18f;
				mpts[k][1] = cosf(tk * 1.9f) * stem_r * 0.12f;
				mpts[k][2] = (k == 0) ? -1.0f : (h_total * (0.04f + 0.92f * tk));
				mrads[k]   = (k == 5) ? (stem_r * 0.58f) : (stem_r * (0.94f + 0.10f * sinf(tk * 3.14159f)));
			}
			nd_m3d_add_axis_spline_tube_ex(b, mpts, mrads, 6, 12, 0, 0.08f,
			                               c_bark_dark, c_bark_mid, c_bark_light,
			                               ND_PLANT_BARK_RIBBED, h_total, inst_seed);
			int n_arms = (age_norm < 0.28f) ? 1 : ((detail_level == 0u) ? 3 : 2);
			for (int a = 0; a < n_arms; a++) {
				float ang = ((float)a / (float)n_arms) * 6.2831853f + (float)(inst_seed & 7u) * 0.35f;
				float ca = cosf(ang), sa = sinf(ang);
				float az0 = h_total * (0.30f + 0.14f * (float)a);
				float arm_out = w_total * (0.28f + 0.08f * (float)(a & 1));
				float arm_h   = h_total * (0.36f + 0.10f * (float)((a + 1) & 1));
				float arm_r   = stem_r * 0.72f;
				float apts[5][3] = {
					{ ca * stem_r * 0.60f, sa * stem_r * 0.60f, az0 },
					{ ca * arm_out * 0.78f, sa * arm_out * 0.78f, az0 + arm_h * 0.08f },
					{ ca * arm_out,         sa * arm_out,         az0 + arm_h * 0.36f },
					{ ca * arm_out * 0.98f, sa * arm_out * 0.98f, az0 + arm_h * 0.76f },
					{ ca * arm_out * 0.96f, sa * arm_out * 0.96f, fminf(h_total * 0.92f, az0 + arm_h) }
				};
				float arads[5] = { arm_r * 0.76f, arm_r * 0.92f, arm_r, arm_r * 0.90f, arm_r * 0.52f };
				nd_m3d_add_axis_spline_tube_ex(b, apts, arads, 5, 10, 1, 0.0f,
				                               c_bark_dark, c_bark_mid, c_bark_light,
				                               ND_PLANT_BARK_RIBBED, h_total, inst_seed + (uint32_t)a * 61u);
				if (ont.repro_enable >= 0.35f && g->flower.has_flowers) {
					nd_m3d_add_blossom_star_ex(b, apts[4][0], apts[4][1], apts[4][2] + arm_r * 0.4f,
					                           fmaxf(2.4f, stem_r * 0.85f), stem_r * 0.35f,
					                           c_fl_prim, c_fl_sec, c_fl_sec, h_total, 8, 0.34f, 0.20f);
				}
			}
			if (ont.repro_enable >= 0.35f && g->flower.has_flowers) {
				nd_m3d_add_blossom_star_ex(b, mpts[5][0], mpts[5][1], mpts[5][2] + stem_r * 0.3f,
				                           fmaxf(2.6f, stem_r * 0.92f), stem_r * 0.38f,
				                           c_fl_prim, c_fl_sec, c_fl_sec, h_total, 8, 0.34f, 0.16f);
			}
		}
		nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
		return;
	}

	/* ---------------------------------------------------------------------
	 * 3. SPECIALIZED CLUMP & TROPICAL HERB ARCHETYPES:
	 *    Bamboo, Cattail/Bulrush, Heliconia
	 * --------------------------------------------------------------------- */
	bool is_graminoid = ((g->leaf.shape == PLANT_LEAF_SHAPE_LINEAR ||
	                      g->leaf.shape == PLANT_LEAF_SHAPE_LANCEOLATE) &&
	                     g->leaf.venation_type == PLANT_VENATION_PARALLELODROMOUS);
	bool is_bamboo = (is_graminoid && g->physiology.mature_height_m >= 3.0f);
	bool is_heliconia = (aclass == PLANT_ARCH_CLASS_HERB &&
	                     g->architecture.model == PLANT_ARCH_MCCLURE &&
	                     g->flower.inflorescence == PLANT_INFLORESCENCE_RACEME &&
	                     g->flower.corolla_type == PLANT_COROLLA_TUBULAR);

	if (is_bamboo) {
		int n_culms = (detail_level == 0u) ? 7 : 5;
		for (int c = 0; c < n_culms; c++) {
			uint32_t cseed = nd_m3d_hash(inst_seed ^ (uint32_t)(c * 131 + 17));
			float c_ang = ((float)c / (float)n_culms) * 6.2831853f + (float)(inst_seed & 7u) * 0.22f;
			float ca = cosf(c_ang), sa = sinf(c_ang);
			float base_r = (c == 0) ? 0.0f : (w_total * (0.072f + 0.052f * ((float)(c & 1))));
			float ch = h_total * ((c == 0) ? 0.98f : (0.76f + 0.20f * nd_m3d_rand01(cseed)));
			float lean = w_total * ((c == 0) ? 0.12f : (0.30f + 0.22f * nd_m3d_rand01(cseed ^ 0x55u)));
			float culm_r0 = plant_clampf(h_total * basal_ratio * 0.85f, 1.4f, w_total * 0.025f);
			float cpts[7][3];
			float crads[7];
			for (int k = 0; k < 7; k++) {
				float tk = (float)k / 6.0f;
				float arch = lean * tk * tk;
				cpts[k][0] = ca * (base_r + arch);
				cpts[k][1] = sa * (base_r + arch);
				cpts[k][2] = ch * (tk - 0.05f * tk * tk * tk);
				crads[k]   = culm_r0 * (1.0f - 0.62f * tk);
			}
			nd_m3d_add_axis_spline_tube_ex(b, cpts, crads, 7, (detail_level == 0u) ? 6 : 5, 0, 0.06f,
			                               c_bark_dark, c_bark_mid, c_bark_light,
			                               g->allometry.bark_class, h_total, cseed);
			for (int k = 2; k <= 6; k++) {
				float tk = (float)k / 6.0f;
				int n_sprays = (detail_level == 0u) ? 3 : 2;
				for (int sp = 0; sp < n_sprays; sp++) {
					float sang = c_ang + ((float)sp - 0.5f * (float)(n_sprays - 1)) * 1.45f + (float)(k & 1) * 0.55f;
					float sca = cosf(sang), ssa = sinf(sang);
					float flen = w_total * (0.22f + 0.12f * (1.0f - fabsf(tk - 0.72f)));
					float fhw  = flen * 0.42f;
					nd_m3d_add_branchlet_card(b, cpts[k][0], cpts[k][1], cpts[k][2],
					                          sca * 0.92f, ssa * 0.92f, -0.18f + 0.20f * (1.0f - tk),
					                          flen, flen * 0.14f, flen * 0.24f,
					                          fhw, flen * 0.08f, (sp & 1) ? 0.38f : -0.38f,
					                          0.0f, 0.0f, h_total * 0.65f,
					                          ND_MAT3D_FOL_BLADE,
					                          c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high, h_total);
				}
			}
		}
		nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
		return;
	}

	if (is_graminoid) {
		int n_blades = (detail_level == 0u) ? 9 : 6;
		for (int i = 0; i < n_blades; i++) {
			float ang = ((float)i / (float)n_blades) * 6.2831853f + (float)(inst_seed & 7u) * 0.22f;
			float ca = cosf(ang), sa = sinf(ang);
			nd_m3d_add_arching_blade(b, ca * w_total * 0.07f, sa * w_total * 0.07f, 0.0f,
			                         ca, sa,
			                         w_total * (0.28f + 0.07f * (float)(i & 1)),
			                         h_total * (0.64f + 0.10f * (float)(i % 3)),
			                         h_total * 0.16f, w_total * 0.068f,
			                         c_leaf_deep, c_leaf_mid, (i & 1) ? c_leaf_high : c_leaf_lit, h_total);
		}
		if (g->flower.inflorescence == PLANT_INFLORESCENCE_SPIKE && ont.repro_enable >= 0.25f) {
			int n_culms = (detail_level == 0u) ? 3 : 2;
			uint32_t c_spadix_dark = nd_m3d_lerp_col(0xFF0A0A0Au, c_fl_prim, 0.55f);
			uint32_t c_spadix_mid  = c_fl_prim;
			uint32_t c_spadix_lit  = nd_m3d_lerp_col(c_fl_prim, c_fl_sec, 0.22f);
			uint32_t c_pollen_dark = nd_m3d_lerp_col(c_fl_prim, c_fl_sec, 0.55f);
			for (int c = 0; c < n_culms; c++) {
				float c_ang = ((float)c / (float)n_culms) * 6.2831853f + 0.55f + (float)(inst_seed & 3u) * 0.25f;
				float cx0 = cosf(c_ang) * (w_total * 0.06f);
				float cy0 = sinf(c_ang) * (w_total * 0.06f);
				float cx1 = cosf(c_ang) * (w_total * (0.11f + 0.03f * (float)c));
				float cy1 = sinf(c_ang) * (w_total * (0.11f + 0.03f * (float)c));
				float ch  = h_total * (0.94f - 0.05f * (float)c);
				float sp_z0 = ch * 0.62f, sp_z1 = ch * 0.86f;
				float sp_x0 = cx0 + (cx1 - cx0) * 0.62f, sp_y0 = cy0 + (cy1 - cy0) * 0.62f;
				float sp_x1 = cx0 + (cx1 - cx0) * 0.86f, sp_y1 = cy0 + (cy1 - cy0) * 0.86f;
				float culm_r = fmaxf(0.8f, w_total * 0.016f);
				float spad_r = fmaxf(1.8f, w_total * 0.044f);
				nd_m3d_add_trunk_tube_ex(b, cx0, cy0, 0.0f, culm_r * 1.15f, sp_x0, sp_y0, sp_z0, culm_r,
				                         5, 2, c_leaf_deep, c_leaf_mid, c_leaf_lit,
				                         ND_PLANT_BARK_HERB, 0.01f, h_total, inst_seed + (uint32_t)c * 59u);
				nd_m3d_add_trunk_tube_ex(b, sp_x0, sp_y0, sp_z0, spad_r, sp_x1, sp_y1, sp_z1, spad_r * 0.95f,
				                         7, 2, c_spadix_dark, c_spadix_mid, c_spadix_lit,
				                         ND_PLANT_BARK_HERB, 0.004f, h_total, inst_seed + (uint32_t)c * 83u);
				nd_m3d_add_trunk_tube_ex(b, sp_x1, sp_y1, sp_z1, culm_r * 0.90f, cx1, cy1, ch, culm_r * 0.35f,
				                         5, 1, c_pollen_dark, c_fl_sec, c_fl_sec,
				                         ND_PLANT_BARK_HERB, 0.004f, h_total, inst_seed + (uint32_t)c * 107u);
			}
		}
		nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
		return;
	}

	if (is_heliconia) {
		int n_blades = (detail_level == 0u) ? 7 : 5;
		float blade_w = w_total * plant_clampf(0.16f + 0.20f * g->leaf.width_ratio.mean, 0.14f, 0.24f);
		for (int i = 0; i < n_blades; i++) {
			float ang = ((float)i / (float)n_blades) * 6.2831853f + (float)(inst_seed & 7u) * 0.30f;
			float ca = cosf(ang), sa = sinf(ang);
			float stem_h = h_total * (0.28f + 0.14f * (float)(i % 3));
			float sx = ca * w_total * 0.12f, sy = sa * w_total * 0.12f;
			nd_m3d_add_trunk_tube_ex(b, sx * 0.35f, sy * 0.35f, 0.0f, fmaxf(0.9f, w_total * 0.025f),
			                         sx, sy, stem_h, fmaxf(0.6f, w_total * 0.018f),
			                         5, 2, c_leaf_deep, c_leaf_mid, c_leaf_lit,
			                         ND_PLANT_BARK_HERB, 0.01f, h_total, inst_seed + (uint32_t)i * 37u);
			nd_m3d_add_arching_blade(b, sx, sy, stem_h * 0.88f, ca, sa,
			                         w_total * (0.42f + 0.08f * (float)(i & 1)),
			                         h_total * (0.56f + 0.10f * (float)(i % 3)),
			                         h_total * 0.14f, blade_w,
			                         c_leaf_deep, c_leaf_mid, (i & 1) ? c_leaf_high : c_leaf_lit, h_total);
		}
		if (ont.repro_enable >= 0.25f) {
			int n_racemes = (detail_level == 0u) ? 3 : 2;
			for (int r = 0; r < n_racemes; r++) {
				float rang = ((float)r / (float)n_racemes) * 6.2831853f + 0.45f + (float)(inst_seed & 3u) * 0.35f;
				float cr = cosf(rang), sr = sinf(rang);
				float rx0 = cr * w_total * 0.26f, ry0 = sr * w_total * 0.26f;
				float rz0 = h_total * (0.68f - 0.07f * (float)r);
				nd_m3d_add_trunk_tube_ex(b, cr * w_total * 0.05f, sr * w_total * 0.05f, 0.0f, fmaxf(0.8f, w_total * 0.020f),
				                         rx0, ry0, rz0, fmaxf(0.55f, w_total * 0.014f),
				                         4, 2, c_leaf_deep, c_leaf_mid, c_fl_prim,
				                         ND_PLANT_BARK_HERB, 0.01f, h_total, inst_seed + (uint32_t)r * 97u);
				nd_m3d_add_pendulous_bracts(b, rx0, ry0, rz0, cr, sr,
				                            h_total * 0.42f, fmaxf(2.4f, w_total * 0.078f),
				                            c_fl_prim, c_fl_sec, h_total);
			}
		}
		nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
		return;
	}

	/* ---------------------------------------------------------------------
	 * 4. WOODY SHRUBS (Sagebrush, Blackberry) & HERBACEOUS PLANTS
	 *    (Flax, Wild Carrot, Tomato, Daisy, Reindeer Lichen, Sunflower)
	 * --------------------------------------------------------------------- */
	bool is_shrub = (aclass == PLANT_ARCH_CLASS_CLUMP);
	uint32_t wood_v_start = b->vert_count;

	if (!is_shrub) {
		/* Basal leaf rosette for herbaceous plants */
		int n_rosette = (detail_level == 0u) ? 7 : 5;
		float blade_w = w_total * plant_clampf(0.08f + 0.12f * g->leaf.width_ratio.mean, 0.08f, 0.18f);
		for (int i = 0; i < n_rosette; i++) {
			float ang = ((float)i / (float)n_rosette) * 6.2831853f + (float)(inst_seed & 7u) * 0.25f;
			float ca = cosf(ang), sa = sinf(ang);
			nd_m3d_add_arching_blade(b, 0.0f, 0.0f, 0.4f, ca, sa,
			                         w_total * (0.34f + 0.05f * (float)(i & 1)),
			                         h_total * 0.22f, h_total * 0.08f, blade_w,
			                         c_leaf_deep, c_leaf_mid, c_leaf_lit, h_total);
		}
		if (g->fruit.fruit_type == PLANT_FRUIT_BERRY) {
			nd_m3d_add_foliage_bough_cluster_ex(b, 0.0f, 0.0f, h_total * 0.44f,
			                                    w_total * 0.36f, w_total * 0.34f, h_total * 0.30f,
			                                    fol_atlas_base,
			                                    c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
			                                    h_total, inst_seed + 173u);
		}
	}

	/* Sweep MTG woody shrub / herbaceous stem axes */
	uint8_t max_ord = (detail_level == 0u) ? 2u : 1u;
	float unit_tip_pos[PLANT_MAX_UNITS][3];
	float unit_dir[PLANT_MAX_UNITS][3];
	uint8_t unit_valid[PLANT_MAX_UNITS];
	bool has_child[PLANT_MAX_UNITS];
	memset(unit_valid, 0, sizeof(unit_valid));
	memset(has_child, 0, sizeof(has_child));

	for (uint32_t ui = 0u; ui < pheno->unit_count && ui < PLANT_MAX_UNITS; ui++) {
		const PlantGrowthUnit *u = &pheno->units[ui];
		if (u->branch_order <= max_ord && u->parent_unit != PLANT_INVALID_ID && u->parent_unit < PLANT_MAX_UNITS)
			has_child[u->parent_unit] = true;
	}

	float target_stem_r = is_shrub
		? plant_clampf(h_total * basal_ratio * 0.82f, 0.55f, 3.2f)
		: plant_clampf(h_total * basal_ratio * 0.72f, 0.35f, 2.4f);

	for (uint8_t ord = 0u; ord <= max_ord; ord++) {
		for (uint32_t a_idx = 0u; a_idx < pheno->axis_count; a_idx++) {
			const PlantAxis *ax = &pheno->axes[a_idx];
			if (!ax->alive || ax->is_root_axis || ax->first_unit == PLANT_INVALID_ID || ax->order != ord)
				continue;

			float pts[20][3];
			float radii[20];
			int n_pts = 0;

			float shift_x = 0.0f, shift_y = 0.0f, shift_z = 0.0f;
			if (ord >= 1u && ax->parent_unit != PLANT_INVALID_ID && ax->parent_unit < PLANT_MAX_UNITS && unit_valid[ax->parent_unit]) {
				const PlantGrowthUnit *u0 = &pheno->units[ax->first_unit];
				shift_x = unit_tip_pos[ax->parent_unit][0] - u0->base_pos.x * scale_xy;
				shift_y = unit_tip_pos[ax->parent_unit][1] - u0->base_pos.y * scale_xy;
				shift_z = unit_tip_pos[ax->parent_unit][2] - u0->base_pos.z * scale_z;
			}

			PlantUnitId uid = ax->first_unit;
			uint32_t guard = 0u;
			float prev_x = 0.0f, prev_y = 0.0f, prev_z = 0.0f;
			while (uid != PLANT_INVALID_ID && uid < pheno->unit_count && guard < 16u) {
				const PlantGrowthUnit *u = &pheno->units[uid];
				guard++;
				float x0 = u->base_pos.x * scale_xy + shift_x;
				float y0 = u->base_pos.y * scale_xy + shift_y;
				float z0 = u->base_pos.z * scale_z  + shift_z;
				float x1 = u->tip_pos.x  * scale_xy + shift_x;
				float y1 = u->tip_pos.y  * scale_xy + shift_y;
				float z1 = u->tip_pos.z  * scale_z  + shift_z;
				if (n_pts > 0) {
					float jx = prev_x - x0, jy = prev_y - y0, jz = prev_z - z0;
					x0 = prev_x; y0 = prev_y; z0 = prev_z;
					x1 += jx; y1 += jy; z1 += jz;
				}
				if (ord == 0u && n_pts == 0) z0 = 0.0f;
				if (z1 < 0.6f) z1 = 0.6f;

				float ord_sc = powf(0.66f, (float)ord);
				float r0 = fmaxf(0.18f, target_stem_r * ord_sc * (1.0f - 0.12f * (float)n_pts));
				float r1 = fmaxf(0.12f, r0 * 0.78f);

				if (n_pts == 0) {
					pts[0][0] = x0; pts[0][1] = y0; pts[0][2] = z0;
					radii[0] = r0;
					n_pts = 1;
				}
				if (n_pts < 18) {
					pts[n_pts][0] = x1; pts[n_pts][1] = y1; pts[n_pts][2] = z1;
					radii[n_pts] = r1;
					n_pts++;
				}
				if (uid < PLANT_MAX_UNITS) {
					unit_tip_pos[uid][0] = x1;
					unit_tip_pos[uid][1] = y1;
					unit_tip_pos[uid][2] = z1;
					float d[3] = { x1 - x0, y1 - y0, z1 - z0 };
					nd_m3d_norm3(d);
					unit_dir[uid][0] = d[0];
					unit_dir[uid][1] = d[1];
					unit_dir[uid][2] = d[2];
					unit_valid[uid] = 1u;
				}
				prev_x = x1; prev_y = y1; prev_z = z1;
				uid = u->next_in_axis;
			}
			if (n_pts >= 2) {
				uint32_t aseed = (uint32_t)(ax->topo_hash ^ (ax->topo_hash >> 32));
				nd_m3d_add_axis_spline_tube_ex(b, pts, radii, n_pts, (ord == 0u) ? 5 : 4,
				                               (ord >= 1u) ? 1 : 0, is_shrub ? 0.14f : 0.04f,
				                               c_bark_dark, c_bark_mid, c_bark_light,
				                               g->allometry.bark_class, h_total, aseed);
			}
		}
	}

	/* Coupled Foliage & Reproductive Organs */
	uint32_t fol_v_start = b->vert_count;
	float cluster_m = (g->architecture.shoot_cluster_m > 0.05f) ? g->architecture.shoot_cluster_m : 0.28f;
	float cl_r_base = plant_clampf(cluster_m * scale_z, w_total * 0.12f, w_total * 0.28f);

	if (is_shrub) {
		for (uint32_t ui = 0u; ui < pheno->unit_count && ui < PLANT_MAX_UNITS; ui++) {
			if (!unit_valid[ui])
				continue;
			const PlantGrowthUnit *u = &pheno->units[ui];
			if (has_child[ui] && u->branch_order == 0u)
				continue;
			uint32_t useed = (uint32_t)(u->topo_hash ^ (u->topo_hash >> 32));
			nd_m3d_add_shoot_cluster_3d(b,
			                            unit_tip_pos[ui][0], unit_tip_pos[ui][1], unit_tip_pos[ui][2],
			                            unit_dir[ui][0], unit_dir[ui][1], fmaxf(0.10f, unit_dir[ui][2]),
			                            cl_r_base * (has_child[ui] ? 0.78f : 1.0f), 0.95f,
			                            0.0f, 0.0f, h_total * 0.45f,
			                            (detail_level == 0u && !has_child[ui]) ? 3 : 2,
			                            fol_atlas_base,
			                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high,
			                            h_total, useed);
		}
	} else {
		/* Cauline herbaceous leaves along stems */
		uint32_t leaf_cnt = 0u;
		for (uint32_t o_idx = 0u; o_idx < pheno->organ_count && leaf_cnt < 24u; o_idx++) {
			const PlantOrgan *org = &pheno->organs[o_idx];
			if (org->type != PLANT_ORGAN_LEAF || org->sub_index > 1u)
				continue;
			if (org->parent_unit == PLANT_INVALID_ID || org->parent_unit >= PLANT_MAX_UNITS || !unit_valid[org->parent_unit])
				continue;
			float ox = unit_tip_pos[org->parent_unit][0];
			float oy = unit_tip_pos[org->parent_unit][1];
			float oz = unit_tip_pos[org->parent_unit][2];
			float dx = org->direction.x, dy = org->direction.y;
			float dl = hypotf(dx, dy);
			if (dl > 1e-4f) { dx /= dl; dy /= dl; } else { dx = 1.0f; dy = 0.0f; }
			float llen = plant_clampf(org->length_m * scale_z, w_total * 0.14f, w_total * 0.34f);
			float lhw  = plant_clampf(org->width_m * 0.5f * scale_z, llen * 0.24f, llen * 0.56f);
			nd_m3d_add_leaf_frond_spray(b, ox, oy, oz, dx, dy,
			                            llen, llen * 0.24f, llen * 0.18f, lhw, llen * 0.10f,
			                            c_leaf_deep, c_leaf_mid, c_leaf_lit, c_leaf_high, h_total);
			leaf_cnt++;
		}
	}

	/* Flowers & Fruits on Shrubs and Herbs */
	if (ont.repro_enable >= 0.25f) {
		uint32_t fl_cnt = 0u, fr_cnt = 0u;
		for (uint32_t o_idx = 0u; o_idx < pheno->organ_count; o_idx++) {
			const PlantOrgan *org = &pheno->organs[o_idx];
			if (org->parent_unit == PLANT_INVALID_ID || org->parent_unit >= PLANT_MAX_UNITS || !unit_valid[org->parent_unit])
				continue;
			float ox = unit_tip_pos[org->parent_unit][0];
			float oy = unit_tip_pos[org->parent_unit][1];
			float oz = unit_tip_pos[org->parent_unit][2];
			uint32_t oseed = (uint32_t)(org->topo_hash ^ (org->topo_hash >> 32));

			if (org->type == PLANT_ORGAN_FLOWER && fl_cnt < 18u && org->sub_index == 0u) {
				const PlantGrowthUnit *pu = &pheno->units[org->parent_unit];
				float frad = plant_clampf(org->length_m * 0.50f * scale_z, 1.4f,
				                          is_shrub ? (w_total * 0.068f) : (w_total * 0.16f));
				float fh = plant_clampf(frad * 0.42f, 0.6f, frad * 0.48f);
				if (g->flower.inflorescence == PLANT_INFLORESCENCE_UMBEL) {
					float u_rad = fminf(w_total * 0.068f, frad * 0.65f);
					nd_m3d_add_blossom_star(b, ox, oy, oz + fh * 0.3f, u_rad, fh * 0.5f,
					                        c_fl_prim, c_fl_sec, c_fl_sec, h_total);
					for (int uf = 0; uf < 3; uf++) {
						float uang = (float)uf * 2.0943951f + (float)(oseed & 7u) * 0.3f;
						nd_m3d_add_blossom_star(b, ox + cosf(uang) * u_rad * 1.15f,
						                        oy + sinf(uang) * u_rad * 1.15f, oz,
						                        u_rad * 0.78f, fh * 0.45f, c_fl_prim, c_fl_sec, c_fl_prim, h_total);
					}
					fl_cnt++;
				} else if (g->flower.inflorescence == PLANT_INFLORESCENCE_CAPITULUM) {
					if (pu->next_in_axis != PLANT_INVALID_ID)
						continue;
					bool tall_cap = (h_total > 40.0f);
					int n_pet = (int)g->flower.petal_count;
					if (n_pet < 8) n_pet = 12;
					if (n_pet > 16) n_pet = 16;
					frad = tall_cap
						? ((org->branch_order == 0u) ? fmaxf(frad, w_total * 0.34f) : fmaxf(frad, w_total * 0.21f))
						: fmaxf(frad, w_total * 0.16f);
					fh = frad * (tall_cap ? 0.22f : 0.32f);
					nd_m3d_add_blossom_star_ex(b, ox, oy, oz + fh * 0.20f, frad, fh,
					                           c_fl_prim, nd_m3d_lerp_col(c_fl_prim, c_fl_sec, 0.28f), c_fl_sec,
					                           h_total, n_pet, tall_cap ? 0.52f : 0.38f, tall_cap ? 0.92f : 0.26f);
					fl_cnt++;
				} else {
					nd_m3d_add_blossom_star(b, ox, oy, oz + fh * 0.30f, frad, fh,
					                        c_fl_prim, nd_m3d_lerp_col(c_fl_prim, c_fl_sec, 0.35f), c_fl_sec, h_total);
					fl_cnt++;
				}
			} else if (org->type == PLANT_ORGAN_FRUIT && fr_cnt < 12u && org->sub_index == 0u) {
				float brad = plant_clampf(org->width_m * 0.45f * scale_z, 0.9f,
				                          is_shrub ? (w_total * 0.025f) : (w_total * 0.052f));
				nd_m3d_add_fruit_berry(b, ox, oy, fmaxf(brad * 1.4f, oz), brad,
				                       ((oseed & 3u) == 0u) ? c_fr_imm : c_fr_mat, c_fr_imm, h_total);
				fr_cnt++;
			}
		}
	}

	if (is_shrub) {
		nd_m3d_apply_crown_ao(b, wood_v_start, fol_v_start);
	}
	nd_m3d_finalize_slice(b, v_start, i_start, w_total, h_total, out->out_slice);
}

/* =========================================================================
 * Living Meadow, Forest-Floor Understory & Mid-Story Shrub Prop Builders
 * ========================================================================= */

static inline void
nd_m3d_add_grass_blade(nd_mesh3d_builder_t *b,
                       float x0, float y0,
                       float dir_x, float dir_y,
                       float length, float height, float arch_bend,
                       float base_hw,
                       uint32_t col_root, uint32_t col_mid, uint32_t col_tip,
                       float total_h)
{
	float dl = sqrtf(dir_x * dir_x + dir_y * dir_y);
	if (dl > 1e-5f) { dir_x /= dl; dir_y /= dl; }
	else { dir_x = 1.0f; dir_y = 0.0f; }
	float px = -dir_y;
	float py =  dir_x;

	uint32_t v_l[4], v_r[4];
	for (int s = 0; s <= 3; s++) {
		float t = (float)s / 3.0f;
		float r = length * powf(t, 1.15f);
		float z = (s == 0) ? -0.25f : fmaxf(0.15f, height * (t * (1.35f - 0.35f * t)) - arch_bend * t * t * t);
		float hw = base_hw * (1.0f - 0.88f * t * t);
		float cx = x0 + dir_x * r;
		float cy = y0 + dir_y * r;

		float nz = 0.92f - 0.42f * t;
		float nx = dir_x * (0.35f + 0.30f * t);
		float ny = dir_y * (0.35f + 0.30f * t);
		uint32_t col = (s == 0) ? col_root : ((s == 1) ? col_mid : col_tip);
		float ao = 0.44f + 0.56f * t;
		float ww = (s == 0) ? 0.0f : fminf(0.98f, (height / fmaxf(1.0f, total_h)) * t * t);

		v_l[s] = nd_m3d_push_vert(b, cx - px * hw, cy - py * hw, z, ww,
		                          nx - px * 0.25f, ny - py * 0.25f, nz, ao, col, ND_MAT3D_FOLIAGE_CORE);
		v_r[s] = nd_m3d_push_vert(b, cx + px * hw, cy + py * hw, z, ww,
		                          nx + px * 0.25f, ny + py * 0.25f, nz, ao, col, ND_MAT3D_FOLIAGE_CORE);
	}
	for (int s = 0; s < 3; s++) {
		nd_m3d_push_tri(b, v_l[s], v_r[s], v_r[s + 1]);
		nd_m3d_push_tri(b, v_l[s], v_r[s + 1], v_l[s + 1]);
	}
}

static inline void
nd_m3d_add_grass_tuft_cards(nd_mesh3d_builder_t *b,
                            float cx, float cy, float yaw,
                            float card_w, float card_h, float splay_lean,
                            float grass_mat_base,
                            uint32_t col_root, uint32_t col_mid, uint32_t col_tip,
                            float total_h)
{
	float mat_col[3] = {
		nd_m3d_pack_card_mat_v(grass_mat_base, 0.02f),
		nd_m3d_pack_card_mat_v(grass_mat_base, 0.50f),
		nd_m3d_pack_card_mat_v(grass_mat_base, 0.98f)
	};
	for (int p = 0; p < 2; p++) {
		float ang = yaw + ((p == 0) ? 0.0f : 1.15f);
		float tx = cosf(ang), ty = sinf(ang);
		float nx = -ty, ny = tx;
		float side_sign = (p == 0) ? 1.0f : -1.0f;

		uint32_t grid[3][3];
		for (int r = 0; r < 3; r++) {
			float u = (float)r * 0.5f;
			float width_prof = (r == 0) ? 0.42f : ((r == 1) ? 0.54f : 0.62f);
			float hw = card_w * width_prof;
			float z_base = (r == 0) ? -0.22f : (card_h * ((r == 1) ? 0.50f : (0.96f - 0.08f * fabsf(splay_lean))));
			float bow = ((r == 1) ? 0.10f : (r == 2 ? 0.24f : 0.0f)) * card_w * splay_lean * side_sign;
			float raw_w = (r == 0) ? 0.02f : fminf(0.98f, (card_h / fmaxf(1.0f, total_h)) * (0.36f + 0.60f * u * u));
			float pw = nd_m3d_pack_card_u_wind(u, raw_w);
			uint32_t c_row = (r == 0) ? col_root : ((r == 1) ? col_mid : col_tip);
			float ao = 0.88f + 0.12f * u;

			for (int k = 0; k < 3; k++) {
				float lat = (float)(k - 1);
				float z = (r == 0) ? (z_base - 0.06f * fabsf(lat)) : z_base;
				float cup = (1.0f - fabsf(lat)) * card_w * 0.08f * side_sign * u;
				float vx = cx + tx * (hw * lat) + nx * (bow + cup);
				float vy = cy + ty * (hw * lat) + ny * (bow + cup);
				float nmx = nx * (0.34f * side_sign) + tx * (0.20f * lat);
				float nmy = ny * (0.34f * side_sign) + ty * (0.20f * lat);
				float nmz = 0.88f;
				float nl = sqrtf(nmx * nmx + nmy * nmy + nmz * nmz);
				if (nl > 1e-4f) { nmx /= nl; nmy /= nl; nmz /= nl; }
				grid[r][k] = nd_m3d_push_vert(b, vx, vy, z, pw, nmx, nmy, nmz, ao, c_row, mat_col[k]);
			}
		}
		for (int r = 0; r < 2; r++) {
			for (int k = 0; k < 2; k++) {
				nd_m3d_push_tri(b, grid[r][k], grid[r][k + 1], grid[r + 1][k + 1]);
				nd_m3d_push_tri(b, grid[r][k], grid[r + 1][k + 1], grid[r + 1][k]);
			}
		}
	}
}

static inline void
nd_m3d_build_meadow_clump(nd_mesh3d_builder_t *b, uint32_t variant, nd_mesh3d_slice_t *out_slice)
{
	uint32_t first_vert = b->vert_count;
	uint32_t first_idx  = b->idx_count;
	uint32_t arch = (variant >> 1u) % 6u;
	uint32_t sub  = variant & 1u;

	uint32_t col_root = nd_m3d_rgb24(0xBFD69Eu);
	uint32_t col_mid  = nd_m3d_rgb24(0xDCECC2u);
	uint32_t col_tip  = nd_m3d_rgb24(0xF0F7D6u);

	float mesh_w = 26.0f;
	float mesh_h = 9.5f;

	float sub_ang = (float)sub * 1.15f + (float)arch * 0.65f;
	float sat_x[4] = { 0.0f, cosf(sub_ang) * 7.6f, cosf(sub_ang + 2.25f) * 8.2f, cosf(sub_ang + 4.35f) * 7.9f };
	float sat_y[4] = { 0.0f, sinf(sub_ang) * 7.6f, sinf(sub_ang + 2.25f) * 8.2f, sinf(sub_ang + 4.35f) * 7.9f };
	float sat_sc[4] = { 1.0f, 0.90f, 0.85f, 0.92f };

	if (arch == 0u) {
		mesh_w = 26.0f; mesh_h = 9.4f;
		for (int c = 0; c < 4; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 0.92f,
			                            14.6f * sat_sc[c], (8.8f + (float)sub * 0.6f) * sat_sc[c],
			                            0.18f + 0.05f * (float)c,
			                            ND_MAT3D_FOL_GRASS, col_root, col_mid, col_tip, mesh_h);
		}
	} else if (arch == 1u) {
		mesh_w = 27.5f; mesh_h = 12.2f;
		for (int c = 0; c < 4; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 1.05f,
			                            14.8f * sat_sc[c], (11.4f + (float)sub * 0.7f) * sat_sc[c],
			                            0.22f + 0.04f * (float)c,
			                            ND_MAT3D_FOL_GRASS_TALL, col_root, col_mid, col_tip, mesh_h);
		}
	} else if (arch == 2u) {
		mesh_w = 26.0f; mesh_h = 10.5f;
		for (int c = 0; c < 4; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 0.85f,
			                            13.8f * sat_sc[c], 7.8f * sat_sc[c], 0.16f,
			                            ND_MAT3D_FOL_GRASS, col_root, col_mid, col_tip, mesh_h);
		}
		const uint32_t s_petal_lit[2]   = { nd_m3d_rgb24(0xFFF7D6u), nd_m3d_rgb24(0xF2CCFFu) };
		const uint32_t s_petal_shade[2] = { nd_m3d_rgb24(0xE6D49Cu), nd_m3d_rgb24(0xC896E6u) };
		const uint32_t s_petal_ctr[2]   = { nd_m3d_rgb24(0xF5B82Eu), nd_m3d_rgb24(0xFFE45Eu) };
		for (int f = 0; f < 3; f++) {
			int fc = (f < 2) ? 0 : 1;
			float fa = (f == 0) ? 0.65f : ((f == 1) ? 3.80f : 2.15f);
			float fx = sat_x[fc] + cosf(fa) * 1.5f;
			float fy = sat_y[fc] + sinf(fa) * 1.5f;
			float fz = (f == 0) ? 8.8f : ((f == 1) ? 7.1f : 7.8f);
			nd_m3d_add_grass_blade(b, sat_x[fc] + cosf(fa) * 0.35f, sat_y[fc] + sinf(fa) * 0.35f, cosf(fa), sinf(fa),
			                       1.2f, fz, 0.20f, 0.16f, col_root, col_mid, col_mid, mesh_h);
			nd_m3d_add_blossom_star(b, fx, fy, fz, (f == 0) ? 1.85f : 1.45f, 0.95f,
			                        s_petal_lit[sub], s_petal_shade[sub], s_petal_ctr[sub], mesh_h);
		}
	} else if (arch == 3u) {
		mesh_w = 24.0f; mesh_h = 13.8f;
		for (int c = 0; c < 4; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 0.78f,
			                            12.0f * sat_sc[c], 12.6f * sat_sc[c], 0.14f,
			                            ND_MAT3D_FOL_GRASS_TALL, nd_m3d_rgb24(0xACC89Au), nd_m3d_rgb24(0xD2E8BEu), nd_m3d_rgb24(0xECF6D8u), mesh_h);
		}
		nd_m3d_add_fruit_berry(b, (sub ? 0.9f : -0.9f), 0.5f, 11.4f, 0.68f, nd_m3d_rgb24(0x5E3C22u), nd_m3d_rgb24(0x3D2514u), mesh_h);
		nd_m3d_add_fruit_berry(b, sat_x[1] + (sub ? -0.6f : 0.6f), sat_y[1] - 0.5f, 8.6f, 0.56f, nd_m3d_rgb24(0x6A4528u), nd_m3d_rgb24(0x422816u), mesh_h);
	} else if (arch == 4u) {
		mesh_w = 28.0f; mesh_h = 8.6f;
		uint32_t f_c0 = nd_m3d_rgb24(0x7A9C68u), f_c1 = nd_m3d_rgb24(0xA8CE8Cu);
		uint32_t f_c2 = nd_m3d_rgb24(0xCCE6A8u), f_c3 = nd_m3d_rgb24(0xE6F6CAu);
		for (int f = 0; f < 5; f++) {
			float fang = ((float)f / 5.0f) * 6.2831853f + (float)sub * 0.42f;
			float fx = cosf(fang), fy = sinf(fang);
			nd_m3d_add_branchlet_card(b, fx * 0.8f, fy * 0.8f, 1.1f,
			                          fx, fy, 0.48f + ((f & 1) ? 0.12f : 0.0f),
			                          9.4f, 1.9f, 1.4f, 4.1f, 0.65f, (f & 1) ? 0.18f : -0.18f,
			                          0.0f, 0.0f, 4.2f, ND_MAT3D_FOL_BLADE, f_c0, f_c1, f_c2, f_c3, mesh_h);
		}
		nd_m3d_add_branchlet_card(b, sat_x[1], sat_y[1], 0.9f,
		                          cosf(sub_ang + 0.5f), sinf(sub_ang + 0.5f), 0.44f,
		                          7.4f, 1.4f, 1.0f, 3.3f, 0.50f, 0.14f,
		                          sat_x[1], sat_y[1], 3.4f, ND_MAT3D_FOL_BLADE, f_c0, f_c1, f_c2, f_c3, mesh_h);
		nd_m3d_add_branchlet_card(b, sat_x[2], sat_y[2], 0.9f,
		                          cosf(sub_ang + 3.4f), sinf(sub_ang + 3.4f), 0.44f,
		                          7.6f, 1.4f, 1.0f, 3.4f, 0.50f, -0.14f,
		                          sat_x[2], sat_y[2], 3.4f, ND_MAT3D_FOL_BLADE, f_c0, f_c1, f_c2, f_c3, mesh_h);
		for (int c = 0; c < 3; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 1.12f,
			                            10.5f * sat_sc[c], 4.2f * sat_sc[c], 0.24f,
			                            ND_MAT3D_FOL_GRASS, nd_m3d_rgb24(0xACC89Au), nd_m3d_rgb24(0xD2E8BEu), nd_m3d_rgb24(0xECF6D8u), mesh_h);
		}
	} else {
		mesh_w = 22.0f; mesh_h = 7.6f;
		for (int c = 0; c < 4; c++) {
			nd_m3d_add_grass_tuft_cards(b, sat_x[c], sat_y[c], sub_ang + (float)c * 0.98f,
			                            11.4f * sat_sc[c], 6.8f * sat_sc[c], 0.20f,
			                            ND_MAT3D_FOL_GRASS, col_root, col_mid, col_tip, mesh_h);
		}
	}

	if (out_slice) {
		out_slice->first_vert = first_vert;
		out_slice->vert_count = b->vert_count - first_vert;
		out_slice->first_idx  = first_idx;
		out_slice->idx_count  = b->idx_count - first_idx;
		out_slice->mesh_w_wu  = mesh_w;
		out_slice->mesh_h_wu  = mesh_h;
		out_slice->sprite_w   = (uint16_t)(mesh_w + 0.5f);
		out_slice->sprite_h   = (uint16_t)(mesh_h + 0.5f);
		out_slice->anchor_y   = 2u;
	}
}

static inline void
nd_m3d_add_disc_cap(nd_mesh3d_builder_t *b,
                    float cx, float cy, float cz,
                    float nx, float ny, float nz,
                    float radius, int sides,
                    uint32_t col_center, uint32_t col_edge,
                    uint8_t bark_type)
{
	if (sides < 5) sides = 5;
	if (sides > 10) sides = 10;
	float axis[3] = { nx, ny, nz };
	nd_m3d_norm3(axis);
	float up_ref[3] = { 0.0f, 0.0f, 1.0f };
	if (fabsf(axis[2]) > 0.85f) { up_ref[0] = 1.0f; up_ref[2] = 0.0f; }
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

	float bark_mat = ND_MAT3D_BARK + (float)(bark_type & 7u) * 0.005f;
	float cap_ao = fmaxf(0.55f, 0.78f + 0.18f * axis[2]);
	uint32_t v_ctr = nd_m3d_push_vert(b, cx, cy, fmaxf(-1.2f, cz), 0.0f,
	                                  axis[0], axis[1], axis[2], cap_ao * 0.92f, col_center, bark_mat);
	uint32_t ring[10];
	for (int is = 0; is < sides; is++) {
		float ang = ((float)is / (float)sides) * 6.2831853f;
		float ca = cosf(ang), sa = sinf(ang);
		float vx = cx + (u_vec[0] * ca + v_vec[0] * sa) * radius;
		float vy = cy + (u_vec[1] * ca + v_vec[1] * sa) * radius;
		float vz = fmaxf(-1.2f, cz + (u_vec[2] * ca + v_vec[2] * sa) * radius);
		ring[is] = nd_m3d_push_vert(b, vx, vy, vz, 0.0f,
		                            axis[0], axis[1], axis[2], cap_ao, col_edge, bark_mat);
	}
	for (int is = 0; is < sides; is++) {
		int next_s = (is + 1) % sides;
		nd_m3d_push_tri(b, v_ctr, ring[is], ring[next_s]);
	}
}

static inline void
nd_m3d_build_understory_prop(nd_mesh3d_builder_t *b, uint32_t variant, nd_mesh3d_slice_t *out_slice)
{
	uint32_t first_vert = b->vert_count;
	uint32_t first_idx  = b->idx_count;
	uint32_t vtype = variant & 3u;
	uint32_t seed  = 0x554E4400u ^ (variant * 0x9E3779B1u);

	float mesh_w = 50.0f;
	float mesh_h = 16.0f;

	if (vtype == 0u) {
		mesh_w = 56.0f; mesh_h = 16.0f;
		static const float pts[4][3] = {
			{ -26.0f, -4.0f, 3.0f }, { -8.0f, -1.0f, 3.3f },
			{   9.0f,  2.0f, 3.1f }, { 26.0f,  5.0f, 2.8f }
		};
		static const float rad[4] = { 4.2f, 4.0f, 3.6f, 3.2f };
		uint32_t b0 = nd_m3d_rgb24(0x3A2A1Cu), b1 = nd_m3d_rgb24(0x523C28u), b2 = nd_m3d_rgb24(0x6D533Au);
		uint32_t c0 = nd_m3d_rgb24(0xC6A97Bu), c1 = nd_m3d_rgb24(0x8A6D48u);
		nd_m3d_add_axis_spline_tube(b, pts, rad, 4, 8, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 18.0f, seed);
		nd_m3d_add_disc_cap(b, -26.0f, -4.0f, 3.0f, -0.985f, -0.17f, 0.0f, 4.0f, 8, c0, c1, ND_PLANT_BARK_FISSURED);
		nd_m3d_add_disc_cap(b,  26.0f,  5.0f, 2.8f,  0.985f,  0.17f, 0.0f, 3.0f, 8, c0, c1, ND_PLANT_BARK_FISSURED);
		static const float stub1[2][3] = { { -7.0f, -0.5f, 5.2f }, { -11.0f, 4.5f, 10.2f } };
		static const float sr1[2]      = { 2.0f, 1.1f };
		nd_m3d_add_axis_spline_tube(b, stub1, sr1, 2, 6, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 18.0f, seed + 17u);
		static const float stub2[2][3] = { { 8.0f, 1.8f, 4.8f }, { 14.0f, -3.2f, 8.8f } };
		static const float sr2[2]      = { 1.8f, 0.9f };
		nd_m3d_add_axis_spline_tube(b, stub2, sr2, 2, 6, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 18.0f, seed + 37u);
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		uint32_t g0 = nd_m3d_rgb24(0x4E6B3Eu), g1 = nd_m3d_rgb24(0x7BA25Eu), g2 = nd_m3d_rgb24(0xA8CE82u);
		for (int fi = 0; fi < 4; fi++) {
			float fx = -14.0f + (float)fi * 9.0f;
			float fy = -2.0f + (float)fi * 1.6f;
			float ang = ((fi & 1) ? 1.25f : -1.35f) + (float)fi * 0.25f;
			nd_m3d_add_grass_blade(b, fx, fy, cosf(ang), sinf(ang), 5.4f, 9.2f, 2.2f, 1.05f, g0, g1, g2, mesh_h);
		}
	} else if (vtype == 1u) {
		mesh_w = 50.0f; mesh_h = 14.0f;
		static const float pts[4][3] = {
			{ -23.0f, 3.0f, 2.8f }, { -6.0f, 1.0f, 3.0f },
			{  10.0f, -2.0f, 3.4f }, { 22.0f, -4.0f, 4.2f }
		};
		static const float rad[4] = { 3.8f, 3.5f, 3.1f, 2.5f };
		uint32_t b0 = nd_m3d_rgb24(0x463D36u), b1 = nd_m3d_rgb24(0x62574Du), b2 = nd_m3d_rgb24(0x807266u);
		uint32_t c0 = nd_m3d_rgb24(0xBDA484u), c1 = nd_m3d_rgb24(0x8B755Au);
		nd_m3d_add_axis_spline_tube(b, pts, rad, 4, 8, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 16.0f, seed);
		nd_m3d_add_disc_cap(b, -23.0f,  3.0f, 2.8f, -0.988f,  0.15f, -0.05f, 3.6f, 8, c0, c1, ND_PLANT_BARK_FISSURED);
		nd_m3d_add_disc_cap(b,  22.0f, -4.0f, 4.2f,  0.985f, -0.15f,  0.08f, 2.4f, 8, c0, c1, ND_PLANT_BARK_FISSURED);
		static const float fork_pts[3][3] = { { 7.0f, -1.5f, 4.0f }, { 14.5f, 4.0f, 8.8f }, { 20.0f, 7.0f, 12.2f } };
		static const float fork_rad[3] = { 2.4f, 1.7f, 0.9f };
		nd_m3d_add_axis_spline_tube(b, fork_pts, fork_rad, 3, 6, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 16.0f, seed + 59u);
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		uint32_t g0 = nd_m3d_rgb24(0x566D42u), g1 = nd_m3d_rgb24(0x849E62u), g2 = nd_m3d_rgb24(0xAEC686u);
		for (int fi = 0; fi < 2; fi++) {
			float fx = (fi == 0) ? -11.0f : 6.0f;
			float fy = (fi == 0) ? 5.0f : -4.8f;
			float ang = (fi == 0) ? 1.8f : -1.2f;
			nd_m3d_add_grass_blade(b, fx, fy, cosf(ang), sinf(ang), 4.5f, 7.6f, 1.7f, 0.85f, g0, g1, g2, mesh_h);
		}
	} else if (vtype == 2u) {
		mesh_w = 34.0f; mesh_h = 20.0f;
		static const float pts[4][3] = {
			{ 0.0f, 0.0f, -1.2f }, { 0.3f, -0.2f, 4.5f },
			{ -0.2f, 0.4f, 10.5f }, { 0.4f, 0.0f, 15.5f }
		};
		static const float rad[4] = { 7.4f, 5.8f, 5.1f, 4.8f };
		uint32_t b0 = nd_m3d_rgb24(0x332418u), b1 = nd_m3d_rgb24(0x4E3A26u), b2 = nd_m3d_rgb24(0x6C5239u);
		nd_m3d_add_axis_spline_tube(b, pts, rad, 4, 8, 0, b0, b1, b2, ND_PLANT_BARK_FISSURED, 15.5f, seed);
		nd_m3d_add_disc_cap(b, 0.4f, 0.0f, 15.5f, 0.05f, -0.02f, 0.998f, 4.7f, 8,
		                    nd_m3d_rgb24(0xD4B582u), nd_m3d_rgb24(0x9B7B4Fu), ND_PLANT_BARK_FISSURED);
		for (int rs = 0; rs < 4; rs++) {
			float ang = ((float)rs / 4.0f) * 6.2831853f + 0.42f;
			float ca = cosf(ang), sa = sinf(ang);
			float rpts[3][3] = { { ca * 4.6f, sa * 4.6f, 3.2f }, { ca * 9.0f, sa * 9.0f, 0.9f }, { ca * 13.2f, sa * 13.2f, -0.8f } };
			static const float rrad[3] = { 2.9f, 1.8f, 0.7f };
			nd_m3d_add_axis_spline_tube(b, rpts, rrad, 3, 6, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, 15.5f, seed + (uint32_t)(rs * 31 + 9));
		}
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		uint32_t g0 = nd_m3d_rgb24(0x4B6B3Cu), g1 = nd_m3d_rgb24(0x7BA35Cu), g2 = nd_m3d_rgb24(0xA6CD80u);
		for (int fi = 0; fi < 3; fi++) {
			float ang = ((float)fi / 3.0f) * 6.2831853f + 0.95f;
			float ca = cosf(ang), sa = sinf(ang);
			nd_m3d_add_grass_blade(b, ca * 6.5f, sa * 6.5f, ca, sa, 5.0f, 7.8f, 1.9f, 0.95f, g0, g1, g2, mesh_h);
		}
	} else {
		mesh_w = 46.0f; mesh_h = 14.0f;
		static const float pts[4][3] = {
			{ -21.0f, -2.0f, 2.5f }, { -5.0f, 0.0f, 2.7f },
			{  11.0f,  2.0f, 2.6f }, { 21.0f, 3.0f, 2.4f }
		};
		static const float rad[4] = { 3.3f, 3.0f, 2.6f, 2.0f };
		uint32_t b0 = nd_m3d_rgb24(0x2D2824u), b1 = nd_m3d_rgb24(0xC8C2B6u), b2 = nd_m3d_rgb24(0xE6E0D6u);
		uint32_t c0 = nd_m3d_rgb24(0xCFAF84u), c1 = nd_m3d_rgb24(0x9B7D56u);
		nd_m3d_add_axis_spline_tube(b, pts, rad, 4, 8, 1, b0, b1, b2, ND_PLANT_BARK_BIRCH, 14.0f, seed);
		nd_m3d_add_disc_cap(b, -21.0f, -2.0f, 2.5f, -0.992f, -0.12f, 0.0f, 3.1f, 8, c0, c1, ND_PLANT_BARK_BIRCH);
		nd_m3d_add_disc_cap(b,  21.0f,  3.0f, 2.4f,  0.992f,  0.12f, 0.0f, 1.9f, 8, c0, c1, ND_PLANT_BARK_BIRCH);
		static const float cross_pts[3][3] = { { -10.0f, 6.0f, 2.1f }, { 0.0f, 2.0f, 4.2f }, { 11.0f, -3.0f, 5.8f } };
		static const float cross_rad[3] = { 2.2f, 1.8f, 1.2f };
		nd_m3d_add_axis_spline_tube(b, cross_pts, cross_rad, 3, 6, 1, b0, b1, b2, ND_PLANT_BARK_BIRCH, 14.0f, seed + 73u);
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		uint32_t g0 = nd_m3d_rgb24(0x4E6B3Eu), g1 = nd_m3d_rgb24(0x7BA25Eu), g2 = nd_m3d_rgb24(0xA8CE82u);
		for (int fi = 0; fi < 2; fi++) {
			float fx = (fi == 0) ? -4.0f : 7.0f;
			float fy = (fi == 0) ? -3.4f : 4.2f;
			float ang = (fi == 0) ? -1.45f : 1.15f;
			nd_m3d_add_grass_blade(b, fx, fy, cosf(ang), sinf(ang), 4.6f, 7.2f, 1.8f, 0.90f, g0, g1, g2, mesh_h);
		}
	}

	if (out_slice) {
		out_slice->first_vert = first_vert;
		out_slice->vert_count = b->vert_count - first_vert;
		out_slice->first_idx  = first_idx;
		out_slice->idx_count  = b->idx_count - first_idx;
		out_slice->mesh_w_wu  = mesh_w;
		out_slice->mesh_h_wu  = mesh_h;
		out_slice->sprite_w   = (uint16_t)(mesh_w + 0.5f);
		out_slice->sprite_h   = (uint16_t)(mesh_h + 0.5f);
		out_slice->anchor_y   = 2u;
	}
}

static inline void
nd_m3d_add_shrub_accent(nd_mesh3d_builder_t *b,
                        float cx, float cy, float cz,
                        float rad, float wgt,
                        uint32_t col_dark, uint32_t col_bright)
{
	float r = rad;
	float h = rad * 1.15f;
	uint32_t vx0 = nd_m3d_push_vert(b, cx - r, cy, cz, wgt, -0.7f, 0.0f, 0.7f, 0.85f, col_dark, ND_MAT3D_BLOSSOM);
	uint32_t vx1 = nd_m3d_push_vert(b, cx + r, cy, cz, wgt,  0.7f, 0.0f, 0.7f, 0.90f, col_dark, ND_MAT3D_BLOSSOM);
	uint32_t vz0 = nd_m3d_push_vert(b, cx, cy, cz - h * 0.5f, wgt, 0.0f, 0.0f, 0.4f, 0.75f, col_dark, ND_MAT3D_BLOSSOM);
	uint32_t vz1 = nd_m3d_push_vert(b, cx, cy, cz + h, wgt, 0.0f, 0.0f, 1.0f, 1.00f, col_bright, ND_MAT3D_BLOSSOM);
	uint32_t vy0 = nd_m3d_push_vert(b, cx, cy - r, cz, wgt, 0.0f, -0.7f, 0.7f, 0.88f, col_dark, ND_MAT3D_BLOSSOM);
	uint32_t vy1 = nd_m3d_push_vert(b, cx, cy + r, cz, wgt, 0.0f,  0.7f, 0.7f, 0.88f, col_dark, ND_MAT3D_BLOSSOM);
	nd_m3d_push_tri(b, vx0, vx1, vz1);
	nd_m3d_push_tri(b, vx1, vx0, vz0);
	nd_m3d_push_tri(b, vy0, vy1, vz1);
	nd_m3d_push_tri(b, vy1, vy0, vz0);
}

static inline void
nd_m3d_build_shrub_prop(nd_mesh3d_builder_t *b, uint32_t variant, nd_mesh3d_slice_t *out_slice)
{
	uint32_t first_vert = b->vert_count;
	uint32_t first_idx  = b->idx_count;
	uint32_t vtype = variant % ND_MESH3D_SHRUB_COUNT;
	uint32_t arch  = vtype >> 1u;
	uint32_t sub   = vtype & 1u;
	uint32_t seed  = 0x53485242u ^ (vtype * 0x9E3779B1u);
	uint32_t h     = seed;

	float mesh_w = 34.0f;
	float mesh_h = 26.0f;
	uint16_t anchor_y = 2u;

	if (arch == 0u) {
		mesh_w = sub ? 38.0f : 34.0f; mesh_h = sub ? 26.0f : 22.0f;
		int n_stems = 5;
		float shoot_x[5], shoot_y[5], shoot_z[5], shoot_dx[5], shoot_dy[5];
		uint32_t b0 = nd_m3d_rgb24(0x48382Bu), b1 = nd_m3d_rgb24(0x68533Fu), b2 = nd_m3d_rgb24(0x887058u);
		uint32_t f0 = nd_m3d_rgb24(0x30503Cu), f1 = nd_m3d_rgb24(0x457054u), f2 = nd_m3d_rgb24(0x62926Cu), f3 = nd_m3d_rgb24(0x82B286u);
		for (int s = 0; s < n_stems; s++) {
			h = nd_m3d_hash(h + (uint32_t)(s * 41 + 7));
			float ang = ((float)s / (float)n_stems) * 6.2831853f + (float)sub * 0.42f + (((float)(h & 63u) / 63.0f) - 0.5f) * 0.35f;
			float ca = cosf(ang), sa = sinf(ang);
			float reach = (11.5f + (float)(sub * 2u) + ((float)((h >> 6) & 15u) / 15.0f) * 4.5f);
			float tip_z = 6.5f + ((float)((h >> 10) & 15u) / 15.0f) * 5.0f;
			float pts[3][3] = { { ca * 0.6f, sa * 0.6f, -0.3f }, { ca * reach * 0.52f, sa * reach * 0.52f, tip_z * 0.45f }, { ca * reach, sa * reach, tip_z } };
			float rad[3] = { 1.45f, 0.95f, 0.42f };
			nd_m3d_add_axis_spline_tube(b, pts, rad, 3, 5, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed + (uint32_t)s * 19u);
			shoot_x[s] = pts[2][0]; shoot_y[s] = pts[2][1]; shoot_z[s] = pts[2][2]; shoot_dx[s] = ca; shoot_dy[s] = sa;
		}
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		for (int s = 0; s < n_stems; s++) {
			float sx = shoot_x[s], sy = shoot_y[s], sz = shoot_z[s], dx = shoot_dx[s], dy = shoot_dy[s];
			for (int k = 0; k < 2; k++) {
				float side_ang = (k == 0) ? -0.38f : 0.42f;
				float cs = cosf(side_ang), ss = sinf(side_ang);
				nd_m3d_add_branchlet_card(b, sx * (0.58f + 0.36f * (float)k), sy * (0.58f + 0.36f * (float)k), sz * (0.58f + 0.36f * (float)k),
				                          dx * cs - dy * ss, dx * ss + dy * cs, 0.22f + 0.14f * (float)k,
				                          8.5f + (float)sub * 1.4f, 1.8f, 1.2f, 5.2f, 0.9f, (k == 0) ? -0.28f : 0.28f,
				                          0.0f, 0.0f, 5.5f, ND_MAT3D_FOL_CONIFER, f0, f1, f2, f3, mesh_h);
			}
		}
		nd_m3d_add_branchlet_card(b, -1.2f, 0.0f, 7.2f, 1.0f, 0.15f, 0.35f, 9.2f, 2.2f, 1.0f, 5.6f, 1.0f, 0.20f,
		                          0.0f, 0.0f, 5.5f, ND_MAT3D_FOL_CONIFER, f0, f1, f2, f3, mesh_h);
	} else if (arch == 1u) {
		mesh_w = sub ? 41.0f : 36.0f; mesh_h = sub ? 52.0f : 44.0f;
		int n_stems = 5 + (int)sub;
		float tips[6][5];
		uint32_t b0 = nd_m3d_rgb24(0x48382Au), b1 = nd_m3d_rgb24(0x68523Du), b2 = nd_m3d_rgb24(0x8A7057u);
		uint32_t f0 = nd_m3d_rgb24(0x40622Eu), f1 = nd_m3d_rgb24(0x5B8540u), f2 = nd_m3d_rgb24(0x7BA856u), f3 = nd_m3d_rgb24(0x9BC672u);
		for (int s = 0; s < n_stems; s++) {
			h = nd_m3d_hash(h + (uint32_t)(s * 53 + 11));
			float ang = ((float)s / (float)n_stems) * 6.2831853f + (float)sub * 0.35f + (((float)(h & 63u) / 63.0f) - 0.5f) * 0.32f;
			float ca = cosf(ang), sa = sinf(ang);
			float r_tip = 9.5f + ((float)((h >> 6) & 15u) / 15.0f) * 6.5f;
			float h_tip = 24.0f + (float)(sub * 5u) + ((float)((h >> 10) & 15u) / 15.0f) * 14.0f;
			float pts[3][3] = { { ca * 0.5f, sa * 0.5f, -0.3f }, { ca * r_tip * 0.45f, sa * r_tip * 0.45f, h_tip * 0.52f }, { ca * r_tip, sa * r_tip, h_tip } };
			float rad[3] = { 1.55f, 0.95f, 0.40f };
			nd_m3d_add_axis_spline_tube(b, pts, rad, 3, 5, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed + (uint32_t)s * 23u);
			tips[s][0] = pts[2][0]; tips[s][1] = pts[2][1]; tips[s][2] = pts[2][2]; tips[s][3] = ca; tips[s][4] = sa;
		}
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		for (int s = 0; s < n_stems; s++) {
			float tx = tips[s][0], ty = tips[s][1], tz = tips[s][2], dx = tips[s][3], dy = tips[s][4];
			float fol = (s & 1) ? ND_MAT3D_FOL_OVATE : ND_MAT3D_FOL_LOBED;
			nd_m3d_add_branchlet_card(b, tx * 0.65f, ty * 0.65f, tz * 0.68f, dx, dy, 0.25f,
			                          10.5f, 2.5f, 1.8f, 6.2f, 1.1f, (s & 1) ? 0.30f : -0.30f,
			                          0.0f, 0.0f, mesh_h * 0.45f, fol, f0, f1, f2, f3, mesh_h);
			nd_m3d_add_branchlet_card(b, tx, ty, tz, dx, dy, 0.18f,
			                          11.2f, 2.2f, 2.1f, 6.6f, 1.2f, (s & 1) ? -0.24f : 0.24f,
			                          0.0f, 0.0f, mesh_h * 0.45f, fol, f0, f1, f2, f3, mesh_h);
			if (sub == 1u && (s & 1) == 0) {
				nd_m3d_add_shrub_accent(b, tx + dx * 3.8f, ty + dy * 3.8f, tz + 1.4f, 1.25f, 0.45f,
				                        nd_m3d_rgb24(0x9C2830u), nd_m3d_rgb24(0xE64A4Cu));
			}
		}
	} else if (arch == 2u) {
		mesh_w = sub ? 30.0f : 26.0f; mesh_h = sub ? 25.0f : 20.0f;
		uint32_t b0 = nd_m3d_rgb24(0x52483Au), b1 = nd_m3d_rgb24(0x726452u), b2 = nd_m3d_rgb24(0x92846Fu);
		uint32_t f0 = nd_m3d_rgb24(0x4D5B42u), f1 = nd_m3d_rgb24(0x6A7A5Bu), f2 = nd_m3d_rgb24(0x8A9C77u), f3 = nd_m3d_rgb24(0xA8BA92u);
		for (int s = 0; s < 4; s++) {
			float ang = ((float)s / 4.0f) * 6.2831853f + 0.35f + (float)sub * 0.4f;
			float ca = cosf(ang), sa = sinf(ang);
			float pts[3][3] = { { ca * 0.4f, sa * 0.4f, -0.2f }, { ca * 3.8f, sa * 3.8f, 4.2f }, { ca * 7.2f, sa * 7.2f, 9.2f + (float)sub * 2.0f } };
			static const float rad[3] = { 1.15f, 0.72f, 0.32f };
			nd_m3d_add_axis_spline_tube(b, pts, rad, 3, 5, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed + (uint32_t)s * 29u);
		}
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		for (int c = 0; c < 6; c++) {
			float ang = ((float)c / 6.0f) * 6.2831853f + (float)sub * 0.28f;
			float ca = cosf(ang), sa = sinf(ang);
			float bx = ca * 4.2f, by = sa * 4.2f, bz = 5.5f + ((c & 1) ? 3.8f : 1.5f);
			nd_m3d_add_branchlet_card(b, bx, by, bz, ca, sa, 0.36f, 8.2f, 2.2f, 1.4f, 4.8f, 0.85f,
			                          ((c & 1) ? 0.32f : -0.32f), 0.0f, 0.0f, 6.0f, ND_MAT3D_FOL_OVATE, f0, f1, f2, f3, mesh_h);
			if (sub == 1u && (c & 1) == 1) {
				nd_m3d_add_shrub_accent(b, bx + ca * 4.5f, by + sa * 4.5f, bz + 3.2f, 1.15f, 0.50f,
				                        nd_m3d_rgb24(0x8A5BA0u), nd_m3d_rgb24(0xD2A0E8u));
			}
		}
	} else if (arch == 3u) {
		mesh_w = sub ? 44.0f : 38.0f; mesh_h = sub ? 35.0f : 30.0f;
		static const float rpts[3][3] = { { 0.0f, 0.0f, -0.4f }, { 0.2f, -0.1f, 1.5f }, { 0.0f, 0.1f, 3.2f } };
		static const float rrad[3] = { 2.5f, 1.9f, 1.1f };
		nd_m3d_add_axis_spline_tube(b, rpts, rrad, 3, 6, 0,
		                            nd_m3d_rgb24(0x3F3022u), nd_m3d_rgb24(0x584432u), nd_m3d_rgb24(0x705842u),
		                            ND_PLANT_BARK_FISSURED, mesh_h, seed);
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
		uint32_t f0 = nd_m3d_rgb24(0x2F521Eu), f1 = nd_m3d_rgb24(0x507E34u), f2 = nd_m3d_rgb24(0x78AA4Eu), f3 = nd_m3d_rgb24(0x9EC870u);
		int n_cards = 12 + (int)(sub * 2u);
		uint32_t fern_v0 = b->vert_count;
		for (int i = 0; i < n_cards; i++) {
			h = nd_m3d_hash(h + (uint32_t)(i * 37 + 13));
			int inner = (i >= (n_cards / 2));
			float ang = ((float)(i % (n_cards / 2)) / (float)(n_cards / 2)) * 6.2831853f +
			            (inner ? 0.52f : 0.0f) + (float)sub * 0.24f + (((float)(h & 31u) / 31.0f) - 0.5f) * 0.24f;
			float ca = cosf(ang), sa = sinf(ang);
			nd_m3d_add_branchlet_card(b, ca * 1.2f, sa * 1.2f, 1.8f, ca, sa, inner ? 1.12f : 0.56f,
			                          inner ? (14.5f + (float)sub * 2.2f) : (21.0f + (float)sub * 3.0f),
			                          inner ? 3.0f : 3.8f, inner ? 2.0f : 3.8f, inner ? 5.2f : 6.6f, 1.0f,
			                          (i & 1) ? 0.18f : -0.18f, 0.0f, 0.0f, mesh_h * 0.45f,
			                          ND_MAT3D_FOL_BLADE, f0, f1, f2, f3, mesh_h);
		}
		for (uint32_t vi = fern_v0; vi < b->vert_count; vi++) {
			float rr = hypotf(b->verts[vi].pos[0], b->verts[vi].pos[1]);
			float t_r = plant_clampf(rr / 14.0f, 0.0f, 1.0f);
			b->verts[vi].norm[3] = plant_clampf(0.24f + 0.76f * t_r, 0.20f, 1.0f);
		}
		uint32_t g2 = nd_m3d_rgb24(0x8ABA5Fu);
		for (int i = 0; i < 6; i++) {
			float ang = ((float)i / 6.0f) * 6.2831853f + 0.26f + (float)sub * 0.24f;
			float ca = cosf(ang), sa = sinf(ang);
			nd_m3d_add_grass_blade(b, ca * 1.2f, sa * 1.2f, ca, sa,
			                       11.5f + (float)sub * 1.4f, 16.5f + (float)sub * 2.2f, 2.0f, 0.95f,
			                       f0, f1, g2, mesh_h);
		}
	} else {
		mesh_w = sub ? 30.0f : 26.0f; mesh_h = sub ? 90.0f : 76.0f; anchor_y = 4u;
		float top_z = mesh_h - 4.0f;
		float lean_x = sub ? -2.8f : 2.4f, lean_y = sub ? 1.8f : -1.4f;
		float pts[4][3] = {
			{ 0.0f, 0.0f, -1.2f }, { lean_x * 0.25f, lean_y * 0.25f, top_z * 0.34f },
			{ lean_x * 0.72f, lean_y * 0.72f, top_z * 0.68f }, { lean_x, lean_y, top_z }
		};
		float rad[4] = { 4.8f, 3.6f, 2.7f, 1.85f };
		uint32_t b0 = nd_m3d_rgb24(0x4B443Du), b1 = nd_m3d_rgb24(0x787067u), b2 = nd_m3d_rgb24(0xA69E92u);
		uint32_t c0 = nd_m3d_rgb24(0xC4B49Au), c1 = nd_m3d_rgb24(0x8A7C68u);
		nd_m3d_add_axis_spline_tube(b, pts, rad, 4, 7, 0, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed);
		nd_m3d_add_disc_cap(b, pts[3][0], pts[3][1], pts[3][2], 0.12f, -0.06f, 0.99f, 1.8f, 7, c0, c1, ND_PLANT_BARK_FISSURED);
		for (int rs = 0; rs < 3; rs++) {
			float ang = ((float)rs / 3.0f) * 6.2831853f + (float)sub * 0.55f + 0.3f;
			float ca = cosf(ang), sa = sinf(ang);
			float rpts[3][3] = { { ca * 2.8f, sa * 2.8f, 4.5f }, { ca * 6.4f, sa * 6.4f, 1.2f }, { ca * 9.8f, sa * 9.8f, -1.0f } };
			static const float rrad[3] = { 2.2f, 1.3f, 0.55f };
			nd_m3d_add_axis_spline_tube(b, rpts, rrad, 3, 5, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed + (uint32_t)(rs * 31 + 5));
		}
		for (int lb = 0; lb < 3; lb++) {
			float ang = ((float)lb / 3.0f) * 6.2831853f + 0.9f + (float)sub * 0.45f;
			float ca = cosf(ang), sa = sinf(ang);
			float fz = top_z * (0.42f + 0.20f * (float)lb);
			float fx = lean_x * (fz / top_z), fy = lean_y * (fz / top_z);
			float lpts[3][3] = { { fx + ca * 1.4f, fy + sa * 1.4f, fz }, { fx + ca * 6.5f, fy + sa * 6.5f, fz + 3.2f }, { fx + ca * 10.8f, fy + sa * 10.8f, fz + 5.8f - (float)(lb & 1) * 1.6f } };
			static const float lrad[3] = { 1.45f, 0.95f, 0.48f };
			nd_m3d_add_axis_spline_tube(b, lpts, lrad, 3, 5, 1, b0, b1, b2, ND_PLANT_BARK_FISSURED, mesh_h, seed + (uint32_t)(lb * 47 + 19));
			nd_m3d_add_disc_cap(b, lpts[2][0], lpts[2][1], lpts[2][2], ca * 0.85f, sa * 0.85f, 0.45f, 0.46f, 5, c0, c1, ND_PLANT_BARK_FISSURED);
		}
		for (uint32_t vi = first_vert; vi < b->vert_count; vi++) b->verts[vi].pos[3] = 0.0f;
	}

	if (out_slice) {
		out_slice->first_vert = first_vert;
		out_slice->vert_count = b->vert_count - first_vert;
		out_slice->first_idx  = first_idx;
		out_slice->idx_count  = b->idx_count - first_idx;
		out_slice->mesh_w_wu  = mesh_w;
		out_slice->mesh_h_wu  = mesh_h;
		out_slice->sprite_w   = (uint16_t)(mesh_w + 0.5f);
		out_slice->sprite_h   = (uint16_t)(mesh_h + 0.5f);
		out_slice->anchor_y   = (uint8_t)anchor_y;
	}
}

#ifdef __cplusplus
}
#endif

#endif /* !ND_PLANT_BUILD_FLORA_H */
