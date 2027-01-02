/* race_lands.c -- Eagle Pass, Dust Bowl and Night Docks. The road comes first: brr_tracks.prn says where it goes and how high,
 * and the ground is laid to meet it, then rises or falls away. What a car can reach is solid; what it cannot is only drawn. */
#include "race_lands.h"
#include <math.h>
#include "race_track.h"

#define NEAR_MAX 1600
#define FAR_MAX 3200
typedef struct { SpBox near[NEAR_MAX], far[FAR_MAX]; int nears, fars, built; } Props;
static Props g_props[3];

static float cell(int x, int z) {
    unsigned h = (unsigned)x * 374761393u ^ (unsigned)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 4095u) / 4095.0f;
}
static float step01(float a, float b, float v) {
    float k = (v - a) / (b - a);
    k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
    return k * k * (3.0f - 2.0f * k);
}
float race_land_noise(float x, float z) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float u = step01(0, 1, x - (float)ix), v = step01(0, 1, z - (float)iz);
    float a = cell(ix, iz) + (cell(ix + 1, iz) - cell(ix, iz)) * u, b = cell(ix, iz + 1) + (cell(ix + 1, iz + 1) - cell(ix, iz + 1)) * u;
    return a + (b - a) * v;
}
static int track_of(int scene) {
    for (int i = 0; i < brr_track_count(); i++) if (brr_track_shared(i) < 0 && brr_track_scene(i) == scene) return i;
    return -1;
}

/* ---- the ground ---- */
static float wild(int scene, float x, float z) {            /* what the land does where no road told it otherwise */
    float r = sqrtf(x * x + z * z);
    if (scene == RACE_SCENE_PASS) {
        float h = race_land_noise(x / 210.0f, z / 210.0f) * 78.0f + race_land_noise(x / 74.0f + 9.0f, z / 74.0f) * 30.0f - 34.0f;
        return h + step01(980.0f, 1330.0f, r) * (90.0f + 190.0f * race_land_noise(x / 260.0f + 40.0f, z / 260.0f));      /* the range round it */
    }
    float dune = 1.0f - fabsf(sinf(x * 0.011f + z * 0.006f + 2.6f * race_land_noise(x / 330.0f, z / 330.0f)));             /* sharp crests, one way */
    return dune * 26.0f - 9.0f + race_land_noise(x / 120.0f, z / 120.0f) * 10.0f + step01(1080.0f, 1300.0f, r) * 46.0f;
}
static int lay_land(SpTerrain *t, const RaceTrack *road, int scene) {
    const float half = 1400.0f, size = 14.0f;
    const int n = (int)(half * 2.0f / size) + 1;
    static float px[512], pz[512], py[512];                  /* the road, every so often */
    int k = 0;
    if (!sp_terrain_init(t, n, n, size, -half, -half)) return 0;
    for (float s = 0.0f; s < road->total && k < 512; s += road->total / 400.0f, k++) {
        race_track_point_at(road, s, &px[k], &pz[k], NULL);
        py[k] = race_track_road_y(road, s);
    }
    for (int gz = 0; gz < n; gz++) for (int gx = 0; gx < n; gx++) {
        const float x = -half + (float)gx * size, z = -half + (float)gz * size;
        int seg; float frac, sum = 0.0f, all = 0.0f;
        const float d = race_track_locate(road, x, z, -1, 0, &seg, &frac);
        for (int i = 0; i < k; i++) {                        /* between two legs of the road, the slope from one to the other */
            float q = (px[i] - x) * (px[i] - x) + (pz[i] - z) * (pz[i] - z) + 30.0f, w = 1.0f / (q * q);
            sum += w * py[i]; all += w;
        }
        float h = sum / all + step01(road->half_w + 16.0f, road->half_w + 230.0f, d) * wild(scene, x, z);
        const float on = 1.0f - step01(road->half_w + 12.0f, road->half_w + 64.0f, d);
        if (on > 0.0f) h += (race_track_road_y(road, race_track_s(road, seg, frac)) - h) * on;
        sp_terrain_set(t, gx, gz, h);
    }
    return 1;
}

/* ---- what stands on it ---- */
static void put(Props *p, int near, SpBox b) {
    if (near && p->nears < NEAR_MAX) p->near[p->nears++] = b;
    else if (!near && p->fars < FAR_MAX) p->far[p->fars++] = b;
}
static void scatter(Props *p, const SpTerrain *t, const RaceTrack *road, int scene) {
    const float pitch = scene == RACE_SCENE_PASS ? 36.0f : 58.0f, reach = road->offtrack + 40.0f;
    const int n = (int)(1340.0f / pitch);
    for (int gz = -n; gz <= n; gz++) for (int gx = -n; gx <= n; gx++) {
        const float a = cell(gx + 900, gz), b = cell(gx, gz + 900), c = cell(gx - 700, gz + 300);
        const float x = ((float)gx + a * 0.8f) * pitch, z = ((float)gz + b * 0.8f) * pitch, d = race_track_locate(road, x, z, -1, 0, NULL, NULL);
        if (d < road->half_w + 20.0f) continue;
        const float y = sp_terrain_sample(t, x, z), wood = race_land_noise(x / 170.0f + 20.0f, z / 170.0f);
        if (scene == RACE_SCENE_PASS) {
            const float tall = 15.0f + a * 13.0f;
            if (c < (wood - 0.18f) * 1.25f && y < 178.0f + b * 26.0f) put(p, d < reach, (SpBox){ x, y + tall * 0.5f - 1.0f, z, 1.8f, tall, 1.8f });
            else if (c > 0.93f) put(p, d < reach, (SpBox){ x, y + 1.0f, z, 6.0f + a * 9.0f, 6.0f + b * 6.0f, 6.0f + b * 9.0f });
        } else {
            if (c < 0.20f) put(p, d < reach, (SpBox){ x, y + 5.0f + a * 3.0f, z, 2.0f, 11.0f + a * 6.0f, 2.0f });             /* a cactus */
            else if (c > 0.93f) put(p, d < reach, (SpBox){ x, y + 1.0f, z, 7.0f + a * 12.0f, 7.0f + b * 9.0f, 7.0f + b * 12.0f });
        }
    }
    if (scene != RACE_SCENE_DUST) return;
    for (int i = 0; i < 26; i++) {                           /* mesas on the skyline */
        const float at = (float)i * 0.2417f + cell(i, 5) * 0.16f, r = 1230.0f + cell(i, 6) * 130.0f, w = 90.0f + cell(i, 7) * 150.0f, h = 110.0f + cell(i, 8) * 170.0f;
        const float x = cosf(at) * r, z = sinf(at) * r;
        for (int k = 0; k < 3; k++) put(p, 0, (SpBox){ x, (h * (0.45f + 0.28f * (float)k)) * 0.5f, z, w * (1.35f - 0.2f * (float)k), h * (0.45f + 0.28f * (float)k), w * (1.1f - 0.16f * (float)k) });
    }
}
/* A yard of containers, 24 long and two abreast, in stacks. The road is whatever was left empty. */
static void stack_docks(Props *p, const RaceTrack *road) {
    put(p, 1, (SpBox){ 0.0f, 1.5f, -541.0f, 1300.0f, 3.0f, 3.0f });                     /* the edge of the quay */
    for (int i = 0; i < 5; i++) {                            /* cranes, a leg either side of the long straight */
        const float x = -380.0f + 190.0f * (float)i;
        for (int k = 0; k < 2; k++) {
            put(p, 1, (SpBox){ x - 14.0f, 36.0f, k ? -537.0f : -462.0f, 4.0f, 72.0f, 4.0f });
            put(p, 1, (SpBox){ x + 14.0f, 36.0f, k ? -537.0f : -462.0f, 4.0f, 72.0f, 4.0f });
        }
        put(p, 0, (SpBox){ x, 74.0f, -560.0f, 10.0f, 5.0f, 300.0f });                     /* the boom, out over the ship */
        put(p, 0, (SpBox){ x, 69.0f, -500.0f, 32.0f, 5.0f, 84.0f });
        put(p, 0, (SpBox){ x, 64.0f, -600.0f - 40.0f * cell(i, 3), 12.0f, 7.0f, 10.0f });
    }
    for (int iz = -52; iz <= 52; iz++) for (int ix = -25; ix <= 25; ix++) {
        const float x = (float)ix * 26.0f, z = (float)iz * 12.0f;
        if (z < -448.0f) continue;
        float d = 1e9f;                                      /* from the road to the nearest part of the stack */
        for (int k = 0; k <= 8; k++) for (int e = -1; e <= 1; e++) d = fminf(d, race_track_locate(road, x - 12.0f + 3.0f * (float)k, z + 5.0f * (float)e, -1, 0, NULL, NULL));
        if (d < road->half_w + 10.0f) continue;
        const float high = cell(ix / 2 + 40, iz / 3), r = cell(ix, iz);
        if (d > road->half_w + 46.0f && (high < 0.42f || r < 0.10f)) continue;            /* lanes, out of reach behind the first rows */
        const int tiers = 1 + (int)(high * 3.0f + r * 1.4f);
        put(p, d < road->half_w + 46.0f, (SpBox){ x, 2.6f * (float)tiers, z, 24.4f, 5.2f * (float)tiers, 10.4f });
    }
}

int race_land_load(SpWorld *w, int scene) {
    const int id = track_of(scene);
    RaceTrack road;
    if (scene < RACE_SCENE_PASS || scene > RACE_SCENE_DOCKS || id < 0 || !race_track_load(&road, id)) return 0;
    Props *p = &g_props[scene - RACE_SCENE_PASS];
    if (scene != RACE_SCENE_DOCKS && !lay_land(&w->terrain, &road, scene)) return 0;
    if (!p->built) {
        if (scene == RACE_SCENE_DOCKS) stack_docks(p, &road);
        else scatter(p, &w->terrain, &road, scene);
        p->built = 1;
    }
    if (w->terrain.heights) w->floor_y = -400.0f;
    w->boxes = p->near;
    w->box_count = p->nears;
    w->launch = (float)brr_track_launch_permille(id) * 0.001f;
    return 1;
}
const SpBox *race_land_far(int scene, int *count) {
    *count = 0;
    if (scene < RACE_SCENE_PASS || scene > RACE_SCENE_DOCKS) return NULL;
    *count = g_props[scene - RACE_SCENE_PASS].fars;
    return g_props[scene - RACE_SCENE_PASS].far;
}
