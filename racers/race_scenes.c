/* race_scenes.c -- the three places Bedrock Racers races. Geometry and generators lifted from SHANKPIT physics.h
 * (map_geo_stadium, map_geo_racetrack, init_city_geo, init_stadium_terrain), numbers unchanged: the bots' lap times and the
 * lines people already know depend on every one of them. Box 0 of each list is the ground slab and is not a wall. */
#include "race_scenes.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "race_track.h"

static const SpBox map_geo_stadium[] = {
    /* Inner arena floor and under-slab: keep the center readable for combat + rally crossings. */
    {0.00, -6.00, 0.00, 1880.00, 8.00, 1880.00},
    {0.00, -1.00, 0.00, 900.00, 6.00, 900.00},

    /* Track runoff apron: broad low ring between the dirt loop and the hard stadium structure. */
    {0.00, 2.00, 760.00, 1260.00, 8.00, 120.00},
    {0.00, 2.00, -760.00, 1260.00, 8.00, 120.00},
    {760.00, 2.00, 0.00, 120.00, 8.00, 1260.00},
    {-760.00, 2.00, 0.00, 120.00, 8.00, 1260.00},
    {620.00, 2.00, 620.00, 260.00, 8.00, 260.00},
    {-620.00, 2.00, 620.00, 260.00, 8.00, 260.00},
    {620.00, 2.00, -620.00, 260.00, 8.00, 260.00},
    {-620.00, 2.00, -620.00, 260.00, 8.00, 260.00},

    /* Lower retaining wall: first hard collision ring, set well outside rally loop extremes. */
    {0.00, 20.00, 860.00, 1380.00, 30.00, 40.00},
    {0.00, 20.00, -860.00, 1380.00, 30.00, 40.00},
    {860.00, 20.00, 0.00, 40.00, 30.00, 1320.00},
    {-860.00, 20.00, 0.00, 40.00, 30.00, 1320.00},
    {760.00, 20.00, 760.00, 220.00, 30.00, 220.00},
    {-760.00, 20.00, 760.00, 220.00, 30.00, 220.00},
    {760.00, 20.00, -760.00, 220.00, 30.00, 220.00},
    {-760.00, 20.00, -760.00, 220.00, 30.00, 220.00},

    /* Recessed tunnel facades (dark vomitory look) without opening the collision boundary. */
    {-320.00, 16.00, 842.00, 90.00, 18.00, 8.00},
    {0.00, 16.00, 842.00, 100.00, 18.00, 8.00},
    {320.00, 16.00, 842.00, 90.00, 18.00, 8.00},
    {-280.00, 16.00, -842.00, 86.00, 18.00, 8.00},
    {280.00, 16.00, -842.00, 86.00, 18.00, 8.00},

    /* Mid concourse berm: second tier pushes outward/upward so the bowl reads as architecture. */
    {0.00, 44.00, 900.00, 1500.00, 24.00, 80.00},
    {0.00, 44.00, -900.00, 1500.00, 24.00, 80.00},
    {900.00, 44.00, 0.00, 80.00, 24.00, 1440.00},
    {-900.00, 44.00, 0.00, 80.00, 24.00, 1440.00},
    {820.00, 44.00, 820.00, 260.00, 24.00, 260.00},
    {-820.00, 44.00, 820.00, 260.00, 24.00, 260.00},
    {820.00, 44.00, -820.00, 260.00, 24.00, 260.00},
    {-820.00, 44.00, -820.00, 260.00, 24.00, 260.00},

    /* Upper seating silhouette: chunky stands mass enclosing the arena at gameplay scale. */
    {0.00, 76.00, 940.00, 1620.00, 30.00, 110.00},
    {0.00, 70.00, -940.00, 1540.00, 24.00, 96.00},
    {940.00, 72.00, 0.00, 108.00, 26.00, 1500.00},
    {-940.00, 72.00, 0.00, 108.00, 26.00, 1500.00},
    {860.00, 72.00, 860.00, 300.00, 30.00, 300.00},
    {-860.00, 72.00, 860.00, 300.00, 30.00, 300.00},
    {860.00, 72.00, -860.00, 300.00, 26.00, 300.00},
    {-860.00, 72.00, -860.00, 300.00, 26.00, 300.00},

    /* Main grandstand (north side) to give one side heavier visual weight. */
    {0.00, 106.00, 990.00, 940.00, 34.00, 120.00},
    {-420.00, 120.00, 1010.00, 260.00, 16.00, 80.00},
    {420.00, 120.00, 1010.00, 260.00, 16.00, 80.00},

    /* Corner towers / light support silhouettes for long-range breakup. */
    {980.00, 112.00, 920.00, 56.00, 80.00, 56.00},
    {-980.00, 112.00, 920.00, 56.00, 80.00, 56.00},
    {980.00, 108.00, -920.00, 52.00, 72.00, 52.00},
    {-980.00, 108.00, -920.00, 52.00, 72.00, 52.00}
};

static const SpBox map_geo_racetrack[] = {
    /* Ground */
    {0.00, -2.00, 0.00, 420.00, 4.00, 420.00},

    /* Outer boundary wall */
    {0.00, 4.00, 200.00, 400.00, 12.00, 4.00},
    {0.00, 4.00, -200.00, 400.00, 12.00, 4.00},
    {200.00, 4.00, 0.00, 4.00, 12.00, 400.00},
    {-200.00, 4.00, 0.00, 4.00, 12.00, 400.00},

    /* Inner boundary wall (blocks the infield) */
    {0.00, 4.00, 70.00, 140.00, 12.00, 4.00},
    {0.00, 4.00, -70.00, 140.00, 12.00, 4.00},
    {70.00, 4.00, 0.00, 4.00, 12.00, 140.00},
    {-70.00, 4.00, 0.00, 4.00, 12.00, 140.00},

    /* Curbs near the diagonal checkpoints, for visual/collision flavor */
    {106.00, 0.50, 106.00, 12.00, 1.00, 12.00},
    {-106.00, 0.50, 106.00, 12.00, 1.00, 12.00},
    {-106.00, 0.50, -106.00, 12.00, 1.00, 12.00},
    {106.00, 0.50, -106.00, 12.00, 1.00, 12.00}
};

/* ---- the city: a district grid of towers with alleys, ramps and ruins, a raised ring road, hydrants at the kerbs ---- */
#define CITY_SEED 1337
#define CITYSCAPE_MAX_BOXES 8192
#define CITY_MAX_PROPS 512
#define CITY_GRID_RADIUS 12
#define CITY_BLOCK_SIZE 230.0f
#define CITY_ROAD_SIZE 54.0f
#define CITY_DISTRICTS 5
#define HYDRANT_COUNT_MAX 320
#define HYDRANT_SPACING_MIN 22.0f
#define HYDRANT_CURB_OFFSET 2.0f
#define HYDRANT_HEIGHT 1.0f
#define HYDRANT_RADIUS 0.35f
static SpBox map_geo_city[CITYSCAPE_MAX_BOXES];
static int map_geo_city_count = 0;
static SpBox map_geo_city_props[CITY_MAX_PROPS];
static int map_geo_city_props_count = 0;

static unsigned int city_geo_hash(unsigned int x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static int city_hydrant_blocked(float x, float z) {
    for (int i = 1; i < map_geo_city_count; i++) {
        SpBox b = map_geo_city[i];
        float b_bottom = b.y - b.h * 0.5f;
        if (b_bottom > HYDRANT_HEIGHT + 1.5f) continue;
        if (fabsf(x - b.x) < (b.w * 0.5f + HYDRANT_RADIUS) &&
            fabsf(z - b.z) < (b.d * 0.5f + HYDRANT_RADIUS)) {
            return 1;
        }
    }
    return 0;
}

static void build_city(void) {
    if (map_geo_city_count) return;
    map_geo_city_count = 0;
    map_geo_city_props_count = 0;

    const float block = CITY_BLOCK_SIZE;
    const float road = CITY_ROAD_SIZE;
    const float pitch = block + road;
    const float world_extent = (CITY_GRID_RADIUS + 2) * pitch;
    const float HIGHWAY_Y = 34.0f;
    const float HIGHWAY_W = 18.0f;
    const float HIGHWAY_THICK = 2.5f;
    const float RING_R = 520.0f;
    const float SEG_LEN = 80.0f;

#define PUSH_CITY_BOX(...) do { \
    if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES) { \
        map_geo_city[map_geo_city_count++] = (__VA_ARGS__); \
    } \
} while (0)

    PUSH_CITY_BOX((SpBox){0.0f, -2.0f, 0.0f, world_extent * 2.0f, 4.0f, world_extent * 2.0f});

    for (int gx = -CITY_GRID_RADIUS; gx <= CITY_GRID_RADIUS; gx++) {
        for (int gz = -CITY_GRID_RADIUS; gz <= CITY_GRID_RADIUS; gz++) {
            float cx = gx * pitch;
            float cz = gz * pitch;
            if ((abs(gx) <= 1 && gz == 0) || (abs(gz) <= 1 && gx == 0)) continue;

            int district = abs((gx * 131 + gz * 197 + CITY_SEED * 17) ^ (gx * 53 - gz * 61)) % CITY_DISTRICTS;
            float district_h_min = 20.0f;
            float district_h_var = 50.0f;
            float district_density = 1.0f;
            float alley_bias = 0.0f;
            float landmark_prob = 0.03f;

            if (district == 0) { district_h_min = 42.0f; district_h_var = 95.0f; district_density = 1.2f; landmark_prob = 0.11f; }
            else if (district == 1) { district_h_min = 18.0f; district_h_var = 42.0f; district_density = 1.0f; alley_bias = 0.07f; landmark_prob = 0.04f; }
            else if (district == 2) { district_h_min = 12.0f; district_h_var = 28.0f; district_density = 0.75f; alley_bias = 0.18f; landmark_prob = 0.06f; }
            else if (district == 3) { district_h_min = 14.0f; district_h_var = 36.0f; district_density = 0.65f; alley_bias = 0.26f; landmark_prob = 0.03f; }
            else { district_h_min = 36.0f; district_h_var = 70.0f; district_density = 0.9f; alley_bias = 0.09f; landmark_prob = 0.12f; }

            float n1 = sinf((float)(gx * 17 + gz * 31 + CITY_SEED) * 0.13f);
            float n2 = cosf((float)(gx * 11 - gz * 23 + CITY_SEED) * 0.19f);
            float n3 = sinf((float)(gx * 37 + gz * 13 + CITY_SEED) * 0.29f);
            float h = district_h_min + (n1 + 1.0f) * (district_h_var * 0.6f) + (n2 + 1.0f) * (district_h_var * 0.4f);
            float w = 34.0f + (fabsf(n1) * 54.0f);
            float d = 34.0f + (fabsf(n2) * 54.0f);

            if (n3 > (0.58f - alley_bias)) continue;
            if (district_density < 1.0f && n1 > district_density) continue;

            if (district == 2 && fabsf(n2) > 0.82f) continue; // market plazas

            PUSH_CITY_BOX((SpBox){cx, h * 0.5f, cz, w, h, d});
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && (gx + gz) % 3 == 0) {
                map_geo_city[map_geo_city_count++] = (SpBox){cx + 0.35f * block, (h * 0.35f), cz - 0.3f * block, w * 0.55f, h * 0.7f, d * 0.55f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 0 && n3 < -0.72f) {
                map_geo_city[map_geo_city_count++] = (SpBox){cx - 0.26f * block, h + 26.0f, cz + 0.22f * block, 24.0f, h * 0.9f, 24.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 1 && ((gx + gz) % 4 == 0)) { // ramps
                map_geo_city[map_geo_city_count++] = (SpBox){cx + 0.44f * block, 4.0f, cz, 32.0f, 8.0f, 72.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 3 && ((gx * gz) % 5 == 0)) { // tunnels/ruins
                map_geo_city[map_geo_city_count++] = (SpBox){cx, 5.0f, cz - 0.45f * block, 120.0f, 10.0f, 20.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && fabsf(n2) < landmark_prob) {
                float tower_h = h + 80.0f + fabsf(n1) * 120.0f;
                map_geo_city[map_geo_city_count++] = (SpBox){cx, tower_h * 0.5f, cz, 22.0f, tower_h, 22.0f};
            }
        }
    }

    // Elevated ring-highway loop (rounded-square), supports, ramps, and guardrails.
    const float ring_inner = RING_R - SEG_LEN;
    const float guard_h = 3.0f;
    const float guard_w = 1.5f;
    const float guard_y = HIGHWAY_Y + (HIGHWAY_THICK * 0.5f) + (guard_h * 0.5f);
    const float PILLAR_SPACING = 64.0f;
    const int corner_steps = 4;

    const float straight_len = 2.0f * ring_inner;
    // Ring straights: north/south (east-west lanes), east/west (north-south lanes).
    PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y, -RING_R, straight_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y, RING_R, straight_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((SpBox){RING_R, HIGHWAY_Y, 0.0f, HIGHWAY_W, HIGHWAY_THICK, straight_len});
    PUSH_CITY_BOX((SpBox){-RING_R, HIGHWAY_Y, 0.0f, HIGHWAY_W, HIGHWAY_THICK, straight_len});

    // Guardrails on ring straights.
    PUSH_CITY_BOX((SpBox){0.0f, guard_y, -RING_R - (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((SpBox){0.0f, guard_y, -RING_R + (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((SpBox){0.0f, guard_y, RING_R - (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((SpBox){0.0f, guard_y, RING_R + (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((SpBox){RING_R - (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((SpBox){RING_R + (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((SpBox){-RING_R - (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((SpBox){-RING_R + (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});

    // Corner staircase segments to round the square loop.
    const float corner_span = SEG_LEN * 0.56f;
    for (int i = 0; i < corner_steps; i++) {
        float t = (float)(i + 1) / (float)(corner_steps + 1);
        float a = ring_inner + (RING_R - ring_inner) * t;
        float b = -RING_R + (RING_R - ring_inner) * t;
        PUSH_CITY_BOX((SpBox){a, HIGHWAY_Y, b, corner_span, HIGHWAY_THICK, corner_span});   // NE
        PUSH_CITY_BOX((SpBox){a, HIGHWAY_Y, -b, corner_span, HIGHWAY_THICK, corner_span});  // SE
        PUSH_CITY_BOX((SpBox){-a, HIGHWAY_Y, b, corner_span, HIGHWAY_THICK, corner_span});  // NW
        PUSH_CITY_BOX((SpBox){-a, HIGHWAY_Y, -b, corner_span, HIGHWAY_THICK, corner_span}); // SW
    }

    // Elevated spurs heading toward the city core.
    const float spur_len = 220.0f;
    const float spur_center = (RING_R - spur_len) * 0.5f;
    PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y, -spur_center, HIGHWAY_W, HIGHWAY_THICK, spur_len});
    PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y, spur_center, HIGHWAY_W, HIGHWAY_THICK, spur_len});
    PUSH_CITY_BOX((SpBox){spur_center, HIGHWAY_Y, 0.0f, spur_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((SpBox){-spur_center, HIGHWAY_Y, 0.0f, spur_len, HIGHWAY_THICK, HIGHWAY_W});

    // Pillars along the ring straights and spurs.
    const float pillar_w = 4.0f;
    for (float x = -ring_inner; x <= ring_inner; x += PILLAR_SPACING) {
        PUSH_CITY_BOX((SpBox){x, HIGHWAY_Y * 0.5f, -RING_R, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((SpBox){x, HIGHWAY_Y * 0.5f, RING_R, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float z = -ring_inner; z <= ring_inner; z += PILLAR_SPACING) {
        PUSH_CITY_BOX((SpBox){RING_R, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((SpBox){-RING_R, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float z = -spur_len + 10.0f; z <= -20.0f; z += PILLAR_SPACING) {
        PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((SpBox){0.0f, HIGHWAY_Y * 0.5f, -z, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float x = -spur_len + 10.0f; x <= -20.0f; x += PILLAR_SPACING) {
        PUSH_CITY_BOX((SpBox){x, HIGHWAY_Y * 0.5f, 0.0f, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((SpBox){-x, HIGHWAY_Y * 0.5f, 0.0f, pillar_w, HIGHWAY_Y, pillar_w});
    }

    // Intentional on/off-ramps as vertical stair-steps (collision-friendly).
    const int ramp_steps = 14;
    const float ramp_thick = 1.8f;
    const float ramp_step_len = 22.0f;
    const float ground_y = 2.0f;
    const float lane_sep = 14.0f;

    // North ramps (approach/depart along +Z outside loop).
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float z = (-RING_R - 180.0f) + (180.0f * t);
        PUSH_CITY_BOX((SpBox){lane_sep, y_up, z, 10.0f, ramp_thick, ramp_step_len});
        PUSH_CITY_BOX((SpBox){-lane_sep, y_dn, z, 10.0f, ramp_thick, ramp_step_len});
    }

    // South ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float z = (RING_R + 180.0f) - (180.0f * t);
        PUSH_CITY_BOX((SpBox){-lane_sep, y_up, z, 10.0f, ramp_thick, ramp_step_len});
        PUSH_CITY_BOX((SpBox){lane_sep, y_dn, z, 10.0f, ramp_thick, ramp_step_len});
    }

    // East ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float x = (RING_R + 180.0f) - (180.0f * t);
        PUSH_CITY_BOX((SpBox){x, y_up, -lane_sep, ramp_step_len, ramp_thick, 10.0f});
        PUSH_CITY_BOX((SpBox){x, y_dn, lane_sep, ramp_step_len, ramp_thick, 10.0f});
    }

    // West ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float x = (-RING_R - 180.0f) + (180.0f * t);
        PUSH_CITY_BOX((SpBox){x, y_up, lane_sep, ramp_step_len, ramp_thick, 10.0f});
        PUSH_CITY_BOX((SpBox){x, y_dn, -lane_sep, ramp_step_len, ramp_thick, 10.0f});
    }


    const float curb = road * 0.5f + HYDRANT_CURB_OFFSET;
    const float road_extent = (CITY_GRID_RADIUS + 1) * pitch;
    const float intersection_clear = 16.0f;

    for (int line = -CITY_GRID_RADIUS; line <= CITY_GRID_RADIUS && map_geo_city_props_count < HYDRANT_COUNT_MAX; line++) {
        float road_center = line * pitch;
        int max_step = (int)((road_extent * 2.0f) / HYDRANT_SPACING_MIN);

        for (int step = 0; step <= max_step && map_geo_city_props_count < HYDRANT_COUNT_MAX; step++) {
            float along = -road_extent + step * HYDRANT_SPACING_MIN;
            unsigned int base_h = city_geo_hash((unsigned int)(line * 92821 + step * 68917 + CITY_SEED * 197));
            float jitter = ((float)(base_h & 1023u) / 1023.0f - 0.5f) * 8.0f;
            float z = along + jitter;
            float nearest_cross = roundf(z / pitch) * pitch;
            if (fabsf(z - nearest_cross) < intersection_clear) continue;

            if ((base_h & 7u) >= 2u) continue;
            int side = (base_h & 8u) ? 1 : -1;
            float x = road_center + side * curb;
            if (!city_hydrant_blocked(x, z) && map_geo_city_props_count < CITY_MAX_PROPS) {
                map_geo_city_props[map_geo_city_props_count++] = (SpBox){x, HYDRANT_HEIGHT * 0.5f, z, HYDRANT_RADIUS * 2.0f, HYDRANT_HEIGHT, HYDRANT_RADIUS * 2.0f};
            }

            unsigned int ortho_h = city_geo_hash(base_h ^ 0x9e3779b9u);
            if ((ortho_h & 1u) != 0u) continue;

            float x2 = z;
            float z2 = road_center + (((ortho_h & 2u) != 0u) ? curb : -curb);
            float nearest_cross_x = roundf(x2 / pitch) * pitch;
            if (fabsf(x2 - nearest_cross_x) < intersection_clear) continue;
            if (!city_hydrant_blocked(x2, z2) && map_geo_city_props_count < CITY_MAX_PROPS) {
                map_geo_city_props[map_geo_city_props_count++] = (SpBox){x2, HYDRANT_HEIGHT * 0.5f, z2, HYDRANT_RADIUS * 2.0f, HYDRANT_HEIGHT, HYDRANT_RADIUS * 2.0f};
            }
        }
    }

    if (map_geo_city_props_count > HYDRANT_COUNT_MAX) map_geo_city_props_count = HYDRANT_COUNT_MAX;
    /* props (hydrants) are plain small boxes appended to the one collision/render array */
    for (int pi = 0; pi < map_geo_city_props_count && map_geo_city_count < CITYSCAPE_MAX_BOXES; pi++)
        map_geo_city[map_geo_city_count++] = map_geo_city_props[pi];

#undef PUSH_CITY_BOX
}

/* ---- the stadium's ground ---- */
static float hash_noise(float x, float z) { return sinf(x * 0.00431f + z * 0.00711f) * cosf(z * 0.00377f - x * 0.00623f); }

static float road_weight(float d) {
    const float road = 64.0f, shoulder = 86.0f;
    if (d >= shoulder) return 0.0f;
    float t = d <= road ? 1.0f : 1.0f - (d - road) / (shoulder - road);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}
static float bell(float v, float centre, float width) { return expf(-((v - centre) * (v - centre)) / (2.0f * width * width)); }

static int build_stadium(SpTerrain *t) {
    const int cells = 140;
    const float cell = 14.0f, origin = -(140 * 14.0f * 0.5f);
    RaceTrack loop;
    if (!race_track_load(&loop, 0) || !sp_terrain_init(t, cells, cells, cell, origin, origin)) return 0;
    for (int gz = 0; gz < t->height; gz++) {
        for (int gx = 0; gx < t->width; gx++) {
            float wx = t->origin_x + gx * t->cell_size, wz = t->origin_z + gz * t->cell_size;
            float r = sqrtf(wx * wx + wz * wz);
            float ring = fminf(1.0f, fmaxf(0.0f, (r - 320.0f) / 600.0f));
            float h = 7.5f + ring * 20.0f;
            h += sinf(wx * 0.0052f) * 2.3f;
            h += cosf(wz * 0.0059f) * 2.1f;
            h += sinf((wx - wz) * 0.0083f) * 1.4f;
            h += bell(wx, -140.0f, 360.0f) * bell(wz, 580.0f, 210.0f) * 22.0f;      /* north ridge */
            h -= bell(wx, -650.0f, 260.0f) * bell(wz, -40.0f, 340.0f) * 12.0f;      /* west bowl */
            h += bell(wx, 550.0f, 300.0f) * bell(wz, -520.0f, 250.0f) * 14.0f;      /* south-east berm */
            float core = bell(wx, 0.0f, 300.0f) * bell(wz, 0.0f, 300.0f);
            h = h * (1.0f - core) + 3.0f * core;
            float d = race_track_locate(&loop, wx, wz, -1, 0, NULL, NULL);
            float road = road_weight(d);
            if (road > 0.0f) {
                float profile = 5.5f + 1.4f * sinf(wx * 0.004f + wz * 0.003f);
                h = h * (1.0f - road * 0.88f) + profile * road * 0.88f;
                float shoulder = 1.0f - fminf(1.0f, fabsf(d - 64.0f) / 28.0f);
                if (shoulder > 0.0f) h += shoulder * 3.4f;
            }
            h += hash_noise(wx * 0.7f, wz * 0.7f) * 1.0f;
            sp_terrain_set(t, gx, gz, h);
        }
    }
    sp_terrain_stamp(t, 0.0f, 0.0f, 325.0f, 3.0f, 1.0f);
    sp_terrain_stamp(t, -120.0f, 620.0f, 210.0f, 36.0f, 0.8f);
    sp_terrain_stamp(t, 580.0f, -520.0f, 240.0f, 26.0f, 0.7f);
    sp_terrain_stamp(t, -680.0f, 220.0f, 220.0f, 18.0f, 0.7f);
    sp_terrain_smooth(t, 3, 0.44f);
    return 1;
}

int race_scene_load(SpWorld *w, int scene) {
    race_scene_free(w);
    if (scene == RACE_SCENE_STADIUM) {
        w->boxes = map_geo_stadium + 1;
        w->box_count = (int)(sizeof map_geo_stadium / sizeof map_geo_stadium[0]) - 1;
        return build_stadium(&w->terrain);
    }
    if (scene == RACE_SCENE_RING) {
        w->boxes = map_geo_racetrack + 1;
        w->box_count = (int)(sizeof map_geo_racetrack / sizeof map_geo_racetrack[0]) - 1;
        return 1;
    }
    if (scene == RACE_SCENE_CITY) {
        build_city();
        w->boxes = map_geo_city + 1;
        w->box_count = map_geo_city_count - 1;
        return 1;
    }
    return 0;
}
void race_scene_free(SpWorld *w) { sp_terrain_free(&w->terrain); memset(w, 0, sizeof *w); }
