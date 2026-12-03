/*
 * plant_species.h — Canonical Botanical Archetype Taxonomy, Continuous
 * 5-Stage Ontogeny State, and Single-Source Species Descriptor Table.
 *
 * Pure C99/C11 header-only definitions shared across:
 *   - external/nd-plant/include/nd/plant_model.h (genetics + MTG simulator)
 *   - external/nd-plant/include/nd/plant_mesh3d.h (3D mesh builders)
 *   - mods/nd/seven (dynamic GPU plant mesh cache & world renderer)
 */

#ifndef ND_PLANT_SPECIES_H
#define ND_PLANT_SPECIES_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ND_PLANT_SPECIES_COUNT 31u
#define ND_PLANT_AGE_BUCKETS   5u

/* High-level botanical structural class (replaces brittle trait-threshold guessing) */
typedef enum {
	PLANT_ARCH_CLASS_EXCURRENT = 0, /* Monopodial spire conifers (Pseudotsuga, Abies, Taxodium, Sequoiadendron, Cupressus) */
	PLANT_ARCH_CLASS_DECIDUOUS = 1, /* Sympodial/irregular woody trees (Quercus, Acer, Betula, Salix, Olea, Acacia, Ceiba, Adansonia, Prunus, Pinus) */
	PLANT_ARCH_CLASS_ROSETTE   = 2, /* Unbranched caudex/column + arching frond crown (Roystonea, Cyathea) */
	PLANT_ARCH_CLASS_CLUMP     = 3, /* Multi-stem culms, woody canes, shrubs & reeds (Bambusa, Typha, Artemisia, Rubus) */
	PLANT_ARCH_CLASS_SUCCULENT = 4, /* Ribbed columns & articulated cladode paddles (Arthrocereus, Opuntia) */
	PLANT_ARCH_CLASS_HERB      = 5  /* Herbaceous flora, wildflowers, crops, moss/lichen (Linum, Daucus, Solanum, Bellis, Heliconia, Cladonia, Helianthus) */
} PlantArchClass;

/* Species-accurate crown silhouette & branching habit */
typedef enum {
	PLANT_CROWN_CONICAL = 0,        /* Sweeping whorled conifer spire (Douglas fir, Silver fir, Bald cypress, Giant sequoia) */
	PLANT_CROWN_COLUMNAR,           /* Narrow fastigiate flame column (Italian cypress) */
	PLANT_CROWN_DOME,               /* Spreading volumetric dome (Oak, Maple, Olive, Cherry) */
	PLANT_CROWN_VASE_UMBRELLA,      /* High-crowned ascending V-vase + layered flat/domed umbrella (Scots pine, Acacia) */
	PLANT_CROWN_EMERGENT_BROAD,     /* Towering buttressed bole + massive radiating emergent boughs (Kapok / Ceiba) */
	PLANT_CROWN_BOTTLE_CROWN,       /* Swollen smooth pachycaul bottle bole + crooked gnarled upper limbs (Baobab / Adansonia) */
	PLANT_CROWN_WEEPING,            /* Graceful arching limbs + cascading pendulous shoots (Willow, Silver/Downy birch) */
	PLANT_CROWN_ROSETTE,            /* Terminal 3D catenary-arched pinnate frond crown (Royal palm, Tree fern) */
	PLANT_CROWN_CLUMP,              /* Basitonic arching stems/canes/culms */
	PLANT_CROWN_CACTUS_COL,         /* Ribbed columnar succulent stems */
	PLANT_CROWN_CACTUS_PAD,         /* Articulated cladode paddle branches */
	PLANT_CROWN_HERB                /* Herbaceous rosette / erect stalk / tropical bract clump */
} PlantCrownForm;

/* Runtime botanical state (separate from immutable PlantGenome, mirroring nd-mob).
 * Any plant instance in the world can be evaluated at any continuous age [0..1]. */
typedef struct {
	float    age;        /* [0.0..1.0] normalized biological age (0=seedling .. 1=ancient veteran) */
	float    season;     /* [0.0..1.0] annual phenology cycle (0=spring, 0.25=summer, 0.5=autumn, 0.75=winter) */
	float    vigor;      /* [0.2..1.2] local site health / light / moisture vigor */
	uint64_t delta_hash; /* 0 = intact, or hash of active PlantDeltaRecord perturbations */
} plant_state_t;

static inline plant_state_t
plant_state_default(float age)
{
	plant_state_t st;
	st.age        = (age < 0.02f) ? 0.02f : ((age > 1.0f) ? 1.0f : age);
	st.season     = 0.25f; /* Lush summer full-leaf default */
	st.vigor      = 1.0f;
	st.delta_hash = 0ULL;
	return st;
}

/* 5-Stage Ontogeny Bucket Quantization for GPU Mesh Caching:
 *   0 = Seedling (age < 0.12)
 *   1 = Sapling  (0.12 <= age < 0.28)
 *   2 = Pole     (0.28 <= age < 0.50)
 *   3 = Mature   (0.50 <= age < 0.78)
 *   4 = Veteran  (age >= 0.78) */
static inline uint8_t
plant_age_bucket(float age)
{
	if (age < 0.12f) return 0u;
	if (age < 0.28f) return 1u;
	if (age < 0.50f) return 2u;
	if (age < 0.78f) return 3u;
	return 4u;
}

static inline float
plant_age_bucket_center(uint8_t bucket)
{
	static const float s_centers[ND_PLANT_AGE_BUCKETS] = {
		0.08f, /* 0: Seedling */
		0.20f, /* 1: Sapling */
		0.40f, /* 2: Pole */
		0.66f, /* 3: Mature */
		0.92f  /* 4: Veteran */
	};
	return (bucket < ND_PLANT_AGE_BUCKETS) ? s_centers[bucket] : s_centers[3];
}

static inline const char *
plant_age_bucket_name(uint8_t bucket)
{
	static const char *const s_names[ND_PLANT_AGE_BUCKETS] = {
		"seedling", "sapling", "pole", "mature", "veteran"
	};
	return (bucket < ND_PLANT_AGE_BUCKETS) ? s_names[bucket] : "mature";
}

/* Map legacy 1-byte wire stage (is_big 0/1) + deterministic tile hash into a continuous
 * biological age [0.08..0.96], so forests naturally span Seedlings, Saplings, Poles,
 * Mature trees, and Ancient Veterans without changing the wire ABI. */
static inline float
plant_age_from_tile(uint8_t is_big, uint32_t tile_hash)
{
	float u = (float)(tile_hash & 0xFFFFu) * (1.0f / 65535.0f);
	if (!is_big) {
		/* Small stage spans late Seedling / Sapling / Young Pole [0.14..0.46] */
		return 0.14f + 0.32f * u;
	}
	/* Big stage spans Pole / Mature / Ancient Veteran [0.50..0.96] */
	return 0.50f + 0.46f * u;
}

/* Continuous ontogeny developmental modifiers evaluated smoothly from age in [0..1] */
typedef struct {
	float   height_scale;    /* Fraction of mature height [0.10..1.08] */
	float   crown_w_scale;   /* Fraction of mature crown spread [0.12..1.14] */
	float   girth_scale;     /* Fraction of mature DBH trunk girth [0.10..1.24] */
	float   clear_bole_mult; /* Self-pruning clear-bole progression [0.12..1.05] */
	float   flare_mult;      /* Root-buttress & collar development [0.05..1.25] */
	float   gnarl_mult;      /* Trunk/limb crookedness progression [0.25..1.30] */
	float   repro_enable;    /* Reproductive readiness (flowers/cones/fruit) [0..1] */
	uint8_t max_order_cap;   /* Active branching order cap for this developmental stage */
} plant_ontogeny_t;

static inline float
plant_smoothstep(float e0, float e1, float x)
{
	float t = (x - e0) / ((e1 - e0) > 1e-5f ? (e1 - e0) : 1e-5f);
	if (t < 0.0f) t = 0.0f;
	if (t > 1.0f) t = 1.0f;
	return t * t * (3.0f - 2.0f * t);
}

static inline plant_ontogeny_t
plant_eval_ontogeny(float age, PlantArchClass arch_class)
{
	float a = (age < 0.02f) ? 0.02f : ((age > 1.0f) ? 1.0f : age);
	plant_ontogeny_t o;

	if (arch_class == PLANT_ARCH_CLASS_EXCURRENT || arch_class == PLANT_ARCH_CLASS_DECIDUOUS) {
		/* Botanical Chapman-Richards ontogeny curve for woody trees:
		 * - Seedling (0.08): ~14% H, narrow 10% W leafy whip/sapling, 1 order
		 * - Sapling  (0.20): ~34% H, slender ascending 25% W crown, 2 orders
		 * - Pole     (0.40): ~65% H, vigorous tall 56% W crown, emerging clear bole, 3 orders
		 * - Mature   (0.66): ~95% H, full 96% W species crown & girth, 3 orders
		 * - Veteran  (0.92): ~107% H, 116% W spreading crown, 124% thick trunk, bold buttress & gnarl */
		float t_norm = a / 0.72f;
		float s_h  = 1.0f - expf(-2.65f * powf(t_norm, 1.32f));
		float s_h1 = 1.0f - expf(-2.65f);
		o.height_scale = 0.08f + 0.94f * (s_h / s_h1);
		if (o.height_scale > 1.08f) o.height_scale = 1.08f;

		/* Crown widens slower than height in youth (slender seedling/sapling) and spreads in maturity/veteran */
		float w_shape = 0.42f + 0.66f * plant_smoothstep(0.10f, 0.85f, a);
		o.crown_w_scale = o.height_scale * w_shape;

		/* Trunk girth follows diameter^1.5 allometry, thickening dramatically in veteran age */
		o.girth_scale = 0.08f + 0.92f * powf(a / 0.70f, 1.25f);
		if (o.girth_scale > 1.26f) o.girth_scale = 1.26f;

		/* Lower self-pruning clear bole emerges only after pole stage (young trees keep low branches!) */
		o.clear_bole_mult = 0.14f + 0.90f * plant_smoothstep(0.16f, 0.72f, a);

		/* Root flare & plank buttresses develop gradually with structural wind load */
		o.flare_mult = 0.08f + 1.15f * plant_smoothstep(0.22f, 0.90f, a);

		/* Older trees accumulate sinuous bends and gnarled boughs */
		o.gnarl_mult = 0.30f + 0.98f * plant_smoothstep(0.12f, 0.94f, a);

		/* Cones/blossoms/fruit appear from late pole stage onward */
		o.repro_enable = plant_smoothstep(0.32f, 0.58f, a);

		if (a < 0.14f)      o.max_order_cap = 1u;
		else if (a < 0.30f) o.max_order_cap = 2u;
		else                o.max_order_cap = 3u;
	} else {
		/* Non-tree flora (rosettes, clumps, cacti, herbs): smooth proportional scaling */
		float g = powf(a / 0.70f, 0.72f);
		if (g > 1.08f) g = 1.08f;
		o.height_scale    = 0.18f + 0.84f * g;
		o.crown_w_scale   = 0.24f + 0.78f * g;
		o.girth_scale     = 0.26f + 0.78f * g;
		o.clear_bole_mult = (arch_class == PLANT_ARCH_CLASS_ROSETTE)
			? (0.28f + 0.74f * plant_smoothstep(0.12f, 0.70f, a))
			: (0.45f + 0.55f * a);
		o.flare_mult      = 0.25f + 0.75f * a;
		o.gnarl_mult      = 0.45f + 0.65f * a;
		o.repro_enable    = plant_smoothstep(0.25f, 0.55f, a);
		o.max_order_cap   = (a < 0.18f) ? 1u : 2u;
	}
	return o;
}

/* Single-source clear-bole height fraction shared by simulation AND mesh builder
 * so woody branches are NEVER emitted below the live foliage floor. */
static inline float
plant_effective_clear_bole(float base_bole, float age_norm,
                           PlantArchClass aclass, PlantCrownForm cform,
                           float crown_flatness)
{
	float b = (base_bole < 0.06f) ? 0.06f : ((base_bole > 0.62f) ? 0.62f : base_bole);
	plant_ontogeny_t ont = plant_eval_ontogeny(age_norm, aclass);
	float eff = b * ont.clear_bole_mult;
	if (aclass == PLANT_ARCH_CLASS_EXCURRENT) {
		if (cform == PLANT_CROWN_COLUMNAR)
			return 0.18f;
		/* Juvenile conifers keep live lower skirt whorls; mature conifers self-prune higher */
		return (age_norm < 0.55f)
			? ((b * 0.72f > 0.145f) ? (b * 0.72f) : 0.145f)
			: ((b * 1.25f > 0.28f)  ? (b * 1.25f) : 0.28f);
	}
	if (cform == PLANT_CROWN_VASE_UMBRELLA && crown_flatness < 0.45f) {
		/* Savannah umbrella acacia: open ascending V-vase beneath upper canopy */
		return (age_norm < 0.30f) ? 0.30f : 0.56f;
	}
	if (cform == PLANT_CROWN_VASE_UMBRELLA ||
	    cform == PLANT_CROWN_EMERGENT_BROAD ||
	    cform == PLANT_CROWN_BOTTLE_CROWN) {
		return (eff > 0.22f) ? eff : 0.22f;
	}
	float floor_b = (age_norm < 0.15f) ? 0.12f : 0.19f;
	return (eff > floor_b) ? eff : floor_b;
}

/* Single-source canonical botanical parameters for all 31 NeverDark species */
typedef struct {
	uint8_t        species_id;
	PlantArchClass arch_class;
	PlantCrownForm crown_form;
	uint8_t        is_woody_tree;
	float          mature_height_m;    /* Canonical mature height in meters (45 wu/m) */
	float          mature_crown_w_m;   /* Canonical mature crown width in meters */
	float          dbh_ratio;          /* Trunk base radius / mature_height_m (botanical DBH) */
	float          clear_bole_mature;  /* Mature clear bole fraction [0.05..0.72] */
	float          crown_depth_ratio;  /* Target vertical canopy depth / height [0.24..0.85] */
	float          pachycaul_bulge;    /* Smooth bottle-trunk swell [0..0.55] (only Baobab) */
	float          buttress_strength;  /* Grounded basal root buttress prominence [0..1] */
	float          shoot_cluster_m;    /* Real-world 3D foliage cluster diameter in meters */
} PlantSpeciesMeta;

/* Master botanical species descriptor table (indices 0..30 match s_nd_plant_specs[0..30]) */
static const PlantSpeciesMeta s_plant_species_meta[ND_PLANT_SPECIES_COUNT] = {
	/*  0: Pinus sylvestris (Scots pine: bare salmon trunk, picturesque sculpted upper pine crown) */
	{  0u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_VASE_UMBRELLA,  1u, 12.8f,  6.9f, 0.024f, 0.48f, 0.42f, 0.00f, 0.35f, 1.35f },
	/*  1: Pseudotsuga menziesii (Douglas fir: tall sweeping conical conifer spire) */
	{  1u, PLANT_ARCH_CLASS_EXCURRENT, PLANT_CROWN_CONICAL,        1u, 14.4f,  6.9f, 0.025f, 0.16f, 0.80f, 0.00f, 0.35f, 1.30f },
	/*  2: Betula pendula (Silver birch: slender white trunk, graceful airy weeping crown) */
	{  2u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_WEEPING,        1u, 10.8f,  6.0f, 0.019f, 0.28f, 0.66f, 0.00f, 0.20f, 1.10f },
	/*  3: Linum usitatissimum (Common flax) */
	{  3u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  0.76f, 0.53f, 0.014f, 0.15f, 0.70f, 0.00f, 0.00f, 0.16f },
	/*  4: Betula pubescens (Downy birch: multi-stemmed subarctic silver birch) */
	{  4u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_WEEPING,        1u,  9.6f,  5.6f, 0.018f, 0.24f, 0.68f, 0.00f, 0.22f, 1.05f },
	/*  5: Abies alba (European silver fir: dense symmetrical silver-needled pyramidal conifer) */
	{  5u, PLANT_ARCH_CLASS_EXCURRENT, PLANT_CROWN_CONICAL,        1u, 14.0f,  6.8f, 0.026f, 0.14f, 0.84f, 0.00f, 0.32f, 1.25f },
	/*  6: Arthrocereus rondonianus (Columnar cactus) */
	{  6u, PLANT_ARCH_CLASS_SUCCULENT, PLANT_CROWN_CACTUS_COL,     0u,  1.29f, 0.93f, 0.075f, 0.15f, 0.82f, 0.00f, 0.00f, 0.22f },
	/*  7: Acacia senegal (Savannah umbrella acacia: spreading V-vase limbs + layered flat-topped canopy) */
	{  7u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_VASE_UMBRELLA,  1u,  6.0f,  8.8f, 0.032f, 0.42f, 0.36f, 0.00f, 0.30f, 1.25f },
	/*  8: Daucus carota (Wild carrot) */
	{  8u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  0.71f, 0.62f, 0.022f, 0.12f, 0.72f, 0.00f, 0.00f, 0.18f },
	/*  9: Solanum lycopersicum (Tomato vine bush) */
	{  9u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  0.84f, 0.76f, 0.022f, 0.14f, 0.74f, 0.00f, 0.00f, 0.22f },
	/* 10: Quercus robur (English oak: stout buttressed trunk, gnarled spreading limbs, billowing dome) */
	{ 10u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_DOME,           1u,  9.6f, 10.0f, 0.044f, 0.26f, 0.68f, 0.00f, 0.72f, 1.45f },
	/* 11: Salix babylonica (Weeping willow: stout trunk, high arched scaffold + long cascading drapes) */
	{ 11u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_WEEPING,        1u,  8.0f,  8.8f, 0.038f, 0.24f, 0.72f, 0.00f, 0.48f, 1.25f },
	/* 12: Acer pseudoplatanus (Sycamore maple: upright bole, lush ovoid dome) */
	{ 12u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_DOME,           1u,  9.6f,  8.4f, 0.034f, 0.28f, 0.66f, 0.00f, 0.45f, 1.35f },
	/* 13: Olea europaea (European olive: ancient twisted fluted trunk + airy silvery-sage rounded crown) */
	{ 13u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_DOME,           1u,  6.0f,  7.0f, 0.052f, 0.26f, 0.62f, 0.00f, 0.68f, 1.05f },
	/* 14: Bellis perennis (Common English daisy) */
	{ 14u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  0.14f, 0.22f, 0.020f, 0.08f, 0.75f, 0.00f, 0.00f, 0.08f },
	/* 15: Typha latifolia (Broadleaf cattail / bulrush) */
	{ 15u, PLANT_ARCH_CLASS_CLUMP,     PLANT_CROWN_CLUMP,          0u,  1.38f, 0.93f, 0.018f, 0.10f, 0.85f, 0.00f, 0.00f, 0.20f },
	/* 16: Ceiba pentandra (Kapok emergent: tall buttressed grey bole + broad vaulted rainforest crown) */
	{ 16u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_EMERGENT_BROAD, 1u, 17.6f, 15.6f, 0.034f, 0.50f, 0.44f, 0.00f, 0.95f, 1.95f },
	/* 17: Roystonea regia (Royal palm: smooth pale ringed column + crownshaft + 3D arching pinnate fronds) */
	{ 17u, PLANT_ARCH_CLASS_ROSETTE,   PLANT_CROWN_ROSETTE,        0u, 13.2f,  5.6f, 0.022f, 0.74f, 0.28f, 0.00f, 0.12f, 1.20f },
	/* 18: Bambusa vulgaris (Giant monsoon bamboo: graceful arching culm clump + feathery upper foliage) */
	{ 18u, PLANT_ARCH_CLASS_CLUMP,     PLANT_CROWN_CLUMP,          0u,  9.4f,  4.4f, 0.011f, 0.30f, 0.64f, 0.00f, 0.00f, 0.85f },
	/* 19: Cyathea cooperi (Giant tree fern: fibrous dark caudex + arching lacy fern rosette) */
	{ 19u, PLANT_ARCH_CLASS_ROSETTE,   PLANT_CROWN_ROSETTE,        0u,  3.4f,  3.6f, 0.042f, 0.62f, 0.42f, 0.00f, 0.15f, 0.75f },
	/* 20: Heliconia rostrata (Lobster-claw heliconia) */
	{ 20u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  1.45f, 1.35f, 0.022f, 0.14f, 0.80f, 0.00f, 0.00f, 0.32f },
	/* 21: Opuntia ficus-indica (Prickly pear cactus) */
	{ 21u, PLANT_ARCH_CLASS_SUCCULENT, PLANT_CROWN_CACTUS_PAD,     0u,  1.80f, 1.90f, 0.065f, 0.12f, 0.82f, 0.00f, 0.00f, 0.35f },
	/* 22: Artemisia tridentata (Great Basin sagebrush) */
	{ 22u, PLANT_ARCH_CLASS_CLUMP,     PLANT_CROWN_CLUMP,          0u,  1.15f, 1.40f, 0.036f, 0.14f, 0.72f, 0.00f, 0.18f, 0.38f },
	/* 23: Taxodium distichum (Bald cypress: fluted swamp buttress + feathery conical-to-spreading conifer) */
	{ 23u, PLANT_ARCH_CLASS_EXCURRENT, PLANT_CROWN_CONICAL,        1u, 14.4f,  7.6f, 0.036f, 0.24f, 0.74f, 0.00f, 0.85f, 1.50f },
	/* 24: Cladonia rangiferina (Arctic reindeer lichen) */
	{ 24u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  0.27f, 0.56f, 0.025f, 0.05f, 0.85f, 0.00f, 0.00f, 0.12f },
	/* 25: Cupressus sempervirens (Mediterranean Italian cypress: dense narrow flame column) */
	{ 25u, PLANT_ARCH_CLASS_EXCURRENT, PLANT_CROWN_COLUMNAR,       1u, 12.6f,  2.3f, 0.022f, 0.08f, 0.90f, 0.00f, 0.18f, 1.05f },
	/* 26: Adansonia digitata (African baobab: colossal smooth bottle trunk + crooked radiating upper limbs) */
	{ 26u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_BOTTLE_CROWN,   1u, 13.6f, 12.8f, 0.088f, 0.50f, 0.44f, 0.44f, 0.45f, 1.75f },
	/* 27: Sequoiadendron giganteum (Giant sequoia: massive cinnamon-red trunk + monumental dense conifer spire) */
	{ 27u, PLANT_ARCH_CLASS_EXCURRENT, PLANT_CROWN_CONICAL,        1u, 22.0f,  8.6f, 0.046f, 0.30f, 0.70f, 0.00f, 0.72f, 2.05f },
	/* 28: Prunus serrulata (Japanese cherry / Sakura: spreading dark trunk + cloudlike pink blossom dome) */
	{ 28u, PLANT_ARCH_CLASS_DECIDUOUS, PLANT_CROWN_DOME,           1u,  7.4f,  8.2f, 0.034f, 0.28f, 0.64f, 0.00f, 0.32f, 1.20f },
	/* 29: Rubus fruticosus (Wild blackberry bramble) */
	{ 29u, PLANT_ARCH_CLASS_CLUMP,     PLANT_CROWN_CLUMP,          0u,  1.35f, 1.95f, 0.020f, 0.10f, 0.80f, 0.00f, 0.00f, 0.36f },
	/* 30: Helianthus annuus (Giant sunflower) */
	{ 30u, PLANT_ARCH_CLASS_HERB,      PLANT_CROWN_HERB,           0u,  2.15f, 0.95f, 0.022f, 0.18f, 0.78f, 0.00f, 0.00f, 0.34f }
};

static inline const PlantSpeciesMeta *
plant_species_meta_get(uint32_t sp_idx)
{
	return &s_plant_species_meta[(sp_idx < ND_PLANT_SPECIES_COUNT) ? sp_idx : 10u];
}

#ifdef __cplusplus
}
#endif

#endif /* !ND_PLANT_SPECIES_H */
