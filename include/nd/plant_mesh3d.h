/*
 * plant_mesh3d.h — Pure-C Genome-Driven 3D Botanical Mesh Facade (Stage 4 of nd-plant).
 *
 * Modular architecture:
 *   - plant_mesh_prim.h  : Vertex/index types, Catmull-Rom tubes, grounded root buttresses,
 *                          3D multi-plane shoot clusters, 3D pinnate fronds, crown AO.
 *   - plant_build_woody.h: Unified woody tree builder (EXCURRENT & DECIDUOUS, all 5 ontogeny
 *                          stages, arbitrary crossbred genomes).
 *   - plant_build_flora.h: Rosettes (palms/ferns), succulents, clumps, herbs, meadow, understory, shrubs.
 *
 * Public Entry Points:
 *   - plant_geometry_build(plant, detail_level, out)
 *   - nd_m3d_build_plant_genome(b, genome, state, deltas, delta_count, detail_level, out_slice)
 *   - nd_m3d_build_plant_at_age(b, sp_idx, age_norm, var_idx, seed_salt, detail_level, out_slice)
 *   - nd_m3d_build_plant_from_genes(b, spec, is_big, var_idx, seed_salt, out_slice)
 */

#ifndef ND_PLANT_MESH3D_H
#define ND_PLANT_MESH3D_H

#include <stdlib.h>
#include "plant_mesh_prim.h"
#include "plant_build_woody.h"
#include "plant_build_flora.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline void
plant_geometry_build(const PlantInstance *plant,
                     uint32_t detail_level,
                     void *geometry_output)
{
	if (!plant || !geometry_output)
		return;
	PlantGeometryOutput *out = (PlantGeometryOutput *)geometry_output;
	if (!out->builder)
		return;

	/* 3-tier pipeline: LOD 0 (hero) + LOD 1 (simplified real 3D); far tiers use GPU octahedral impostors */
	if (detail_level > 1u)
		detail_level = 1u;

	PlantArchClass aclass = plant->genome.architecture.arch_class;
	bool is_woody_tree = (aclass == PLANT_ARCH_CLASS_EXCURRENT ||
	                      aclass == PLANT_ARCH_CLASS_DECIDUOUS ||
	                      (plant->genome.architecture.max_branch_order >= 3u &&
	                       plant->genome.physiology.mature_height_m >= 2.0f));
	if (is_woody_tree) {
		nd_m3d_build_woody_tree(plant, detail_level, out);
	} else {
		nd_m3d_build_non_tree_flora(plant, detail_level, out);
	}
}

/* Arbitrary-genome, continuous-age 3D botanical builder (parallel to mob-state evaluation):
 * Simulates any PlantGenome (pure species or crossbred hybrid) at any continuous biological
 * age [0.02..1.0], season, vigor, and optional pruning deltas, then builds its 3D mesh. */
static inline void
nd_m3d_build_plant_genome(nd_mesh3d_builder_t *b,
                          const PlantGenome *genome,
                          const plant_state_t *state,
                          const PlantDeltaRecord *deltas,
                          uint32_t delta_count,
                          uint32_t detail_level,
                          nd_mesh3d_slice_t *out_slice)
{
	if (!b || !genome)
		return;

	PlantPhenotypeStorage *pheno_storage =
		(PlantPhenotypeStorage *)malloc(sizeof(PlantPhenotypeStorage));
	if (!pheno_storage)
		return;
	PlantInstance inst;
	memset(&inst, 0, sizeof(inst));
	plant_state_t st = state ? *state : plant_state_default(0.72f);
	inst.instance_id = genome->genetic_seed ^ ((uint64_t)plant_age_bucket(st.age) << 40);
	inst.genome = *genome;
	plant_phenotype_bind_storage(&inst.phenotype, pheno_storage);

	PlantEnvironment env = plant_environment_default();
	uint32_t lean_idx = (uint32_t)(genome->genetic_seed & 3u);
	static const float s_lean_x[4] = {  0.04f, -0.05f,  0.05f, -0.04f };
	static const float s_lean_y[4] = { -0.03f,  0.04f, -0.04f,  0.03f };
	env.mean_light_dir = plant_v3_norm(plant_v3(s_lean_x[lean_idx], s_lean_y[lean_idx], 0.99f));

	plant_simulate_state(&inst, &env, &st, deltas, delta_count);

	PlantGeometryOutput geom_out;
	geom_out.builder     = b;
	geom_out.out_slice   = out_slice;
	geom_out.target_w_wu = 0.0f; /* Pure botanical metric meters * 45 wu/m! */
	geom_out.target_h_wu = 0.0f;
	plant_geometry_build(&inst, detail_level, &geom_out);
	free(pheno_storage);
}

/* Species + continuous biological age [0.02..1.0] 3D mesh builder */
static inline void
nd_m3d_build_plant_at_age(nd_mesh3d_builder_t *b,
                          unsigned sp_idx,
                          float age_norm,
                          int var_idx,
                          uint32_t seed_salt,
                          uint32_t detail_level,
                          nd_mesh3d_slice_t *out_slice)
{
	if (!b)
		return;
	if (sp_idx >= ND_PLANT_MAX)
		sp_idx = 10u;

	PlantSpeciesDef species_def;
	plant_species_init_preset(&species_def, sp_idx);

	unsigned allele = (unsigned)var_idx & 3u;
	uint64_t genetic_seed = plant_mix64(
		((uint64_t)seed_salt << 16) ^
		((uint64_t)sp_idx * 0x9E3779B97F4A7C15ULL) ^
		((uint64_t)allele * 0xBF58476D1CE4E5B9ULL) ^
		0x5EED1234ULL);
	PlantGenome genome = plant_genome_sample(&species_def, genetic_seed);
	plant_state_t st = plant_state_default(age_norm);
	nd_m3d_build_plant_genome(b, &genome, &st, NULL, 0u, detail_level, out_slice);
}

/* ABI-Preserving Unified 3D Botanical Generator (used by existing 248-slot static callers & unit tests):
 * Evaluates PlantSpeciesDef -> PlantGenome -> PlantPhenotype (at juvenile or mature ontogeny) -> 3D Mesh. */
static inline void
nd_m3d_build_plant_from_genes(nd_mesh3d_builder_t *b,
                              const nd_plant_spec_t *spec,
                              int is_big, int var_idx, uint32_t seed_salt,
                              nd_mesh3d_slice_t *out_slice)
{
	float w_wu = 56.0f, h_wu = 68.0f, ay_wu = 4.0f;
	unsigned sp_idx = (unsigned)(spec - s_nd_plant_specs);
	if (sp_idx < ND_PLANT_MAX) {
		nd_m3d_plant_metric_dims(sp_idx, (unsigned)is_big, &w_wu, &h_wu, &ay_wu);
	} else {
		w_wu = (float)(is_big ? spec->genes.big_w : spec->genes.small_w);
		h_wu = (float)(is_big ? spec->genes.big_h : spec->genes.small_h);
		sp_idx = 10u;
	}

	PlantSpeciesDef species_def;
	plant_species_init_preset(&species_def, sp_idx);

	unsigned allele = (unsigned)var_idx & 3u;
	uint64_t genetic_seed = plant_mix64(
		((uint64_t)seed_salt << 16) ^
		((uint64_t)sp_idx * 0x9E3779B97F4A7C15ULL) ^
		((uint64_t)allele * 0xBF58476D1CE4E5B9ULL) ^
		(uint64_t)(is_big ? 0xF00DULL : 0x100DULL));
	PlantGenome genome = plant_genome_sample(&species_def, genetic_seed);

	PlantPhenotypeStorage *pheno_storage =
		(PlantPhenotypeStorage *)malloc(sizeof(PlantPhenotypeStorage));
	if (!pheno_storage)
		return;
	PlantInstance inst;
	memset(&inst, 0, sizeof(inst));
	inst.instance_id = ((uint64_t)sp_idx << 8) | ((uint64_t)is_big << 4) | (uint64_t)allele;
	inst.genome = genome;
	plant_phenotype_bind_storage(&inst.phenotype, pheno_storage);

	PlantEnvironment env = plant_environment_default();
	static const float s_lean_x[4] = {  0.04f, -0.05f,  0.05f, -0.04f };
	static const float s_lean_y[4] = { -0.03f,  0.04f, -0.04f,  0.03f };
	env.mean_light_dir = plant_v3_norm(plant_v3(s_lean_x[allele], s_lean_y[allele], 0.99f));

	plant_state_t st = plant_state_default(is_big ? 0.72f : 0.36f);
	plant_simulate_state(&inst, &env, &st, NULL, 0u);

	PlantGeometryOutput geom_out;
	geom_out.builder     = b;
	geom_out.out_slice   = out_slice;
	geom_out.target_w_wu = w_wu;
	geom_out.target_h_wu = h_wu;
	uint32_t detail_level = is_big ? 0u : 1u;
	plant_geometry_build(&inst, detail_level, &geom_out);
	free(pheno_storage);
}

#ifdef __cplusplus
}
#endif

#endif /* !ND_PLANT_MESH3D_H */
