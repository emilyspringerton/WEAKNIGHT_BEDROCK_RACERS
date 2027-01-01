/* race_view.c -- the client half of Bedrock Racers: smoothing, controls, the chase camera, the sound, the menu. The camera and
 * the sound are SHANKPIT's race_client.c; every number in them is PARENA (race_rules.prn, rally_audio_rules.prn). */
#include "race_view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/sp_audio.h"
#include "../engine/sp_input.h"
#include "race_director.h"
#include "race_scenes.h"
#include "rules/rules.h"

#define RAD (3.14159265f / 180.0f)

static const RaceCarState *row_of(const RaceView *v, int player) {
    for (int k = 0; v->have && k < v->rs.car_count; k++) if (v->rs.cars[k].player == player) return &v->rs.cars[k];
    return NULL;
}
const RaceCarState *race_view_mine(const RaceView *v) { return row_of(v, v->me); }

/* ---- scenery ---- */
static void show_track(RaceView *v, int track) {
    if (v->trk_loaded == track) return;
    if (!race_track_load(&v->trk, track) || !race_scene_load(&v->world, v->trk.scene)) return;
    sp_mesh_free(v->mesh);
    v->mesh = sp_mesh_begin();
    race_paint_scene(&v->world, &v->trk);
    sp_mesh_end();
    v->trk_loaded = track;
    v->cam_on = 0;
}
static void *view_create(void) {
    RaceView *v = (RaceView *)calloc(1, sizeof *v);
    if (!v) return NULL;
    v->trk_loaded = -1;
    v->bots = race_menu_bots_default();
    for (int i = 0; i < 4; i++) engine_dsp_init(&v->eng[i], 77u + (unsigned)i * 991u);
    tone_dsp_init(&v->tones);
    show_track(v, 0);
    return v;
}
static void view_destroy(void *p) {
    RaceView *v = (RaceView *)p;
    sp_mesh_free(v->mesh);
    race_scene_free(&v->world);
    free(v);
}
static void hush(RaceView *v) {
    sp_audio_lock();
    for (int i = 0; i < 4; i++) engine_dsp_set(&v->eng[i], 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 600.0f, 0);
    sp_audio_unlock();
}
static void view_session(void *p, int on) {
    RaceView *v = (RaceView *)p;
    v->in_session = on;
    v->have = 0;
    v->me = 0;
    v->cam_on = 0;
    v->go_ms = 0;
    v->prev_phase = v->prev_light = v->prev_status = v->prev_lap = -1;
    memset(v->car, 0, sizeof v->car);
    memset(v->prev_gear, 0, sizeof v->prev_gear);
    hush(v);
}

/* ---- snapshots in, smooth cars out: carry each car on at its last speed, and melt the error when the next one lands ---- */
static CarPose pose_at(const CarTrack *c, uint32_t now) {
    CarPose p = c->snap;
    float dt = (float)sp_since(now, c->at_ms), k = expf(-dt / 70.0f);
    if (dt > 250.0f) dt = 250.0f;            /* lost the server: stop guessing */
    p.x += c->vx * dt + c->ex * k;
    p.z += c->vz * dt + c->ez * k;
    p.y += c->ey * k;
    p.yaw += c->yaw_rate * dt + c->eyaw * k;
    return p;
}
static void view_snapshot(void *vp, int player, const uint8_t *buf, int len, uint32_t now) {
    RaceView *v = (RaceView *)vp;
    RaceState s;
    if (len != (int)sizeof s) return;
    memcpy(&s, buf, sizeof s);
    if (s.car_count > RACE_MAX_CARS || s.track >= race_track_count() || s.next_track >= race_track_count() || s.mode >= race_mode_count()) return;
    int seen[RACE_MAX_CARS + 1] = { 0 };
    for (int k = 0; k < s.car_count; k++) {
        const RaceCarState *r = &s.cars[k];
        if (r->player < 1 || r->player > RACE_MAX_CARS) return;
        seen[r->player] = r->seated;
    }
    v->rs = s;
    v->have = 1;
    v->me = player;
    show_track(v, s.track);
    for (int k = 0; k < s.car_count; k++) {
        const RaceCarState *r = &s.cars[k];
        CarTrack *c = &v->car[r->player];
        if (!r->seated) continue;
        CarPose was = c->live ? pose_at(c, now) : c->snap;
        float gap = c->live ? (float)sp_since(now, c->at_ms) : 0.0f, turned = race_wrap_deg(r->yaw - c->snap.yaw);
        int jumped = !c->live || fabsf(was.x - r->x) + fabsf(was.z - r->z) > 14.0f;      /* put back on the track: do not slide there */
        c->yaw_rate = (jumped || gap < 8.0f || gap > 200.0f || fabsf(turned) > 40.0f) ? 0.0f : turned / gap;
        c->snap.x = r->x; c->snap.y = r->y; c->snap.z = r->z;
        c->snap.yaw = r->yaw; c->snap.pitch = r->pitch; c->snap.roll = r->roll;
        c->snap.steer = (float)r->steer / 127.0f;
        c->vx = r->vx / (float)RALLY_TICK_MS;
        c->vz = r->vz / (float)RALLY_TICK_MS;
        if (r->flags & RACE_CARF_HELD) c->vx = c->vz = c->yaw_rate = 0.0f;
        c->ex = jumped ? 0.0f : was.x - r->x;
        c->ey = jumped ? 0.0f : was.y - r->y;
        c->ez = jumped ? 0.0f : was.z - r->z;
        c->eyaw = jumped ? 0.0f : race_wrap_deg(was.yaw - r->yaw);
        c->at_ms = now;
        c->live = 1;
    }
    for (int i = 1; i <= RACE_MAX_CARS; i++) if (!seen[i]) v->car[i].live = 0;
}

/* ---- controls ---- */
static void view_input(void *p, const SpInput *in, SpCmd *cmd) {
    RaceView *v = (RaceView *)p;
    const uint8_t *k = in->down;
    float gas = (k['W'] || k[SP_KEY_UP]) ? 1.0f : 0.0f, brake = (k['S'] || k[SP_KEY_DOWN]) ? 1.0f : 0.0f, steer = 0.0f, clutch = k['C'] ? 1.0f : 0.0f;
    if (k['A'] || k[SP_KEY_LEFT]) steer -= 1.0f;
    if (k['D'] || k[SP_KEY_RIGHT]) steer += 1.0f;
    if (k[SP_KEY_SPACE] || (in->pad_down & SP_PAD_A)) cmd->buttons |= RACE_BTN_HANDBRAKE;
    if (k['R'] || (in->pad_down & SP_PAD_Y)) cmd->buttons |= RACE_BTN_RESET;
    if (k['E'] || k[SP_KEY_LSHIFT] || (in->pad_down & SP_PAD_RB)) cmd->buttons |= RACE_BTN_GEAR_UP;
    if (k['Q'] || k[SP_KEY_LCTRL] || (in->pad_down & SP_PAD_LB)) cmd->buttons |= RACE_BTN_GEAR_DOWN;
    if (in->rt > 0.05f && in->rt > gas) gas = in->rt;
    if (in->lt > 0.05f && in->lt > brake) brake = in->lt;
    if (fabsf(in->lx) > 0.12f) steer += (in->lx > 0 ? 1.0f : -1.0f) * (fabsf(in->lx) - 0.12f) / 0.88f;
    if (in->ry > 0.1f) { float a = (in->ry - 0.1f) / 0.85f; if (a > 1.0f) a = 1.0f; if (a > clutch) clutch = a; }
    if (in->pad_down & SP_PAD_X) clutch = 1.0f;
    v->clutch = clutch;
    cmd->fwd = gas - brake;
    cmd->str = steer > 1.0f ? 1.0f : (steer < -1.0f ? -1.0f : steer);
    cmd->buttons |= (uint32_t)(clutch * 15.0f + 0.5f) << RACE_BTN_CLUTCH_SHIFT;
}

/* ---- camera: behind your car; behind the leader if you have none; over the course if nobody has ---- */
static int who_to_watch(const RaceView *v) {
    const RaceCarState *m = race_view_mine(v), *lead = NULL;
    if (m && m->seated) return m->player;
    for (int k = 0; v->have && k < v->rs.car_count; k++) {
        const RaceCarState *c = &v->rs.cars[k];
        if (c->seated && (!lead || c->position < lead->position)) lead = c;
    }
    return lead ? lead->player : 0;
}
static void sky(SpCamera *c, int scene) {
    c->sky_top = scene == RACE_SCENE_CITY ? sp_rgb(0.24f, 0.28f, 0.48f) : sp_rgb(0.25f, 0.47f, 0.78f);
    c->sky_low = scene == RACE_SCENE_CITY ? sp_rgb(0.88f, 0.62f, 0.46f) : sp_rgb(0.74f, 0.83f, 0.90f);
    c->fog_near = scene == RACE_SCENE_CITY ? 250.0f : 500.0f;
    c->fog_far = scene == RACE_SCENE_CITY ? 2200.0f : 3600.0f;
    c->fov_deg = 62.0f;
}
static void view_camera(void *p, uint32_t now, SpCamera *cam) {
    RaceView *v = (RaceView *)p;
    int who = v->in_session ? who_to_watch(v) : 0;
    sky(cam, v->trk.scene);
    for (int i = 1; i <= RACE_MAX_CARS; i++) if (v->car[i].live) v->car[i].drawn = pose_at(&v->car[i], now);
    if (!who || !v->car[who].live) {
        float s = fmodf((float)(now % 3600000u) * 0.05f, v->trk.total), x, z, yaw;
        v->cam_on = 0;
        race_track_point_at(&v->trk, s, &x, &z, &yaw);
        float ground = sp_world_ground(&v->world, x, z);
        v->cam_yaw += race_wrap_deg(yaw - v->cam_yaw) * 0.01f;
        cam->eye[0] = x; cam->eye[1] = ground + 62.0f; cam->eye[2] = z;
        cam->aim[0] = x - sinf(v->cam_yaw * RAD) * 200.0f; cam->aim[1] = ground + 5.0f; cam->aim[2] = z - cosf(v->cam_yaw * RAD) * 200.0f;
        return;
    }
    const CarPose *c = &v->car[who].drawn;
    const RaceCarState *row = row_of(v, who);
    int kmh = row ? row->kmh_x10 / 10 : 0;
    float dt = (float)sp_since(now, v->cam_ms) * 0.001f, d = race_wrap_deg(c->yaw - v->cam_yaw);
    if (v->cam_on != who || dt > 1.0f || fabsf(d) > 120.0f) v->cam_yaw = c->yaw;            /* a new drive, or a reset: no long swing round */
    else v->cam_yaw += d * (1.0f - expf(-(float)race_cam_follow_milli() * 0.001f * dt));
    v->cam_yaw = race_wrap_deg(v->cam_yaw);
    v->cam_ms = now;
    v->cam_on = who;
    float dist = race_cam_dist_cu(kmh) * 0.01f, ahead = race_cam_aim_ahead_cu() * 0.01f;
    float fx = -sinf(v->cam_yaw * RAD), fz = -cosf(v->cam_yaw * RAD);
    cam->eye[0] = c->x - fx * dist;
    cam->eye[2] = c->z - fz * dist;
    cam->eye[1] = c->y + race_cam_height_cu(kmh) * 0.01f;
    float ground = sp_world_ground(&v->world, cam->eye[0], cam->eye[2]) + 1.5f;              /* never under a crest */
    if (cam->eye[1] < ground) cam->eye[1] = ground;
    cam->aim[0] = c->x + fx * ahead;
    cam->aim[1] = c->y + race_cam_aim_height_cu() * 0.01f;
    cam->aim[2] = c->z + fz * ahead;
}

/* ---- sound: voice 0 is yours, the rest are the nearest rivals ---- */
static void tone(RaceView *v, int hz, int ms, float gain) { tone_dsp_push(&v->tones, (float)hz, ms, gain); }
static void sound(RaceView *v, uint32_t now) {
    const RaceCarState *me = race_view_mine(v), *near_to[RACE_MAX_CARS];
    float dist[RACE_MAX_CARS], lx = 0, lz = 0, lyaw = 0;
    int n = 0;
    if (me && me->seated) { lx = me->x; lz = me->z; lyaw = me->yaw; }
    else race_track_point_at(&v->trk, 0.0f, &lx, &lz, &lyaw);

    sp_audio_lock();
    if (v->rs.phase == RACE_PHASE_COUNTDOWN && v->rs.light != v->prev_light && v->rs.light >= 1 && v->rs.light <= 3)
        tone(v, rally_audio_beep_hz(v->rs.light), rally_audio_beep_ms(v->rs.light), 0.55f);
    if (v->rs.phase == RACE_PHASE_RACING && v->prev_phase == RACE_PHASE_COUNTDOWN) {
        tone(v, rally_audio_beep_hz(0), rally_audio_beep_ms(0), 0.6f);
        v->go_ms = now;
    }
    if (me) {
        if (v->prev_status == RACE_CAR_RACING && me->status == RACE_CAR_FINISHED) {
            for (int i = 0; i < 4; i++) tone(v, rally_audio_finish_hz(i), rally_audio_finish_ms(i), 0.5f);
        } else if (v->prev_status == RACE_CAR_RACING && me->status == RACE_CAR_OUT) { tone(v, 330, 220, 0.5f); tone(v, 220, 500, 0.5f); }
        else if (v->prev_lap >= 0 && me->lap > v->prev_lap && me->status == RACE_CAR_RACING) tone(v, 880, 110, 0.35f);
        v->prev_status = me->status;
        v->prev_lap = me->lap;
    }
    v->prev_phase = v->rs.phase;
    v->prev_light = v->rs.light;

    for (int k = 0; k < v->rs.car_count; k++) {
        const RaceCarState *c = &v->rs.cars[k];
        if (!c->seated || c == me) continue;
        float d = sqrtf((c->x - lx) * (c->x - lx) + (c->z - lz) * (c->z - lz));
        int at = n++;
        while (at > 0 && dist[at - 1] > d) { dist[at] = dist[at - 1]; near_to[at] = near_to[at - 1]; at--; }
        dist[at] = d; near_to[at] = c;
    }
    int own_seat = me && me->seated, voices = rally_audio_voices() > 4 ? 4 : rally_audio_voices();
    for (int i = 0; i < voices; i++) {
        int own = i == 0 && own_seat, idx = i - own_seat;
        const RaceCarState *c = own ? me : (idx < n ? near_to[idx] : NULL);
        EngineDsp *e = &v->eng[i];
        if (!c) { engine_dsp_set(e, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 600.0f, 0); continue; }
        int thr = (int)c->throttle * 1000 / 255, kmh = c->kmh_x10 / 10;
        float gain = (float)rally_audio_engine_gain_pm(own, own ? 0 : (int)dist[idx], thr) * 0.001f, pan = 0.0f;
        if ((c->flags & RACE_CARF_STALLED) && !(c->flags & RACE_CARF_CRANKING)) gain = 0.0f;   /* a dead engine */
        float skid = (float)rally_audio_skid_gain_pm(c->slip, kmh) * 0.001f;
        if (!own) {
            skid *= gain * 1.6f;
            if (dist[idx] > 1.0f) pan = ((c->x - lx) * cosf(-lyaw * RAD) + (c->z - lz) * sinf(-lyaw * RAD)) / dist[idx] * 0.8f;
        }
        engine_dsp_set(e, (float)rally_audio_fire_hz_milli(c->rpm) * 0.001f, gain, (float)rally_audio_bright_pm(thr, c->rpm) * 0.001f, pan, skid,
                       (float)rally_audio_skid_hz(c->surface), rally_audio_limiter(c->rpm));
        int was = v->prev_gear[c->player];
        if (was > 0 && was != RACE_NEUTRAL && c->gear != RACE_NEUTRAL && c->gear > was)
            engine_dsp_pop(e, (float)rally_audio_pop_gain_pm(thr, 1) * 0.001f * (own ? 1.0f : gain * 1.5f));
        v->prev_gear[c->player] = c->gear;
    }
    sp_audio_unlock();
}
static void view_mix(void *p, float *lr, int frames) {
    RaceView *v = (RaceView *)p;
    for (int i = 0; i < frames; i++) {
        float l, r;
        for (int k = 0; k < 4; k++) { engine_dsp_step(&v->eng[k], &l, &r); lr[i * 2] += l; lr[i * 2 + 1] += r; }
        tone_dsp_step(&v->tones, &l, &r);
        lr[i * 2] += l; lr[i * 2 + 1] += r;
    }
}

/* ---- drawing ---- */
static void view_world(void *p, uint32_t now) {
    RaceView *v = (RaceView *)p;
    sp_mesh_draw(v->mesh);
    if (!v->in_session || !v->have) return;
    sound(v, now);
    for (int k = 0; k < v->rs.car_count; k++) {
        const RaceCarState *r = &v->rs.cars[k];
        if (r->seated && v->car[r->player].live)
            race_paint_car(&v->car[r->player].drawn, r, r->player == v->me, v->rs.phase <= RACE_PHASE_COUNTDOWN, now);
    }
}
static void view_hud(void *p, uint32_t now) { race_hud((const RaceView *)p, now); }

/* ---- the menu ---- */
static void view_menu(void *p, const SpInput *in, uint32_t now, SpLaunch *out) {
    RaceView *v = (RaceView *)p;
    int stick = in->ly < -0.6f ? 1 : (in->ly > 0.6f ? 2 : (in->lx < -0.6f ? 3 : (in->lx > 0.6f ? 4 : 0)));
    int tap = stick != v->stick_was ? stick : 0, dir = 0;
    v->stick_was = stick;
    if (in->hit[SP_KEY_ESC] || (in->pad_hit & SP_PAD_B)) out->go = -1;
    if (in->hit[SP_KEY_UP] || in->hit['W'] || (in->pad_hit & SP_PAD_UP) || tap == 1) v->row = (v->row + 3) % 4;
    if (in->hit[SP_KEY_DOWN] || in->hit['S'] || (in->pad_hit & SP_PAD_DOWN) || tap == 2) v->row = (v->row + 1) % 4;
    if (in->hit[SP_KEY_LEFT] || in->hit['A'] || (in->pad_hit & SP_PAD_LEFT) || tap == 3) dir = -1;
    if (in->hit[SP_KEY_RIGHT] || in->hit['D'] || (in->pad_hit & SP_PAD_RIGHT) || tap == 4) dir = 1;
    if (v->row == 0) v->mode = (v->mode + dir + race_mode_count()) % race_mode_count();
    if (v->row == 1) v->track = (v->track + dir + race_track_count()) % race_track_count();
    if (v->row == 2 && v->bots + dir >= 0 && v->bots + dir <= race_menu_bots_max()) v->bots += dir;
    show_track(v, v->track);                       /* the course you picked is the one going by behind the menu */
    if (in->hit[SP_KEY_ENTER] || (in->pad_hit & SP_PAD_A) || (v->row == 3 && in->hit[SP_KEY_SPACE])) {
        out->go = 1;
        out->bots = v->bots;
        sp_arg_set_int(&out->args, "mode", v->mode);
        sp_arg_set_int(&out->args, "track", v->track);
    }

    char b[96];
    static const char *const labels[3] = { "MODE", "TRACK", "BOTS" };
    sp_rect(330, 180, 620, 380, sp_rgba(0.02f, 0.03f, 0.08f, 0.82f));
    sp_rect(330, 510, 620, 50, sp_rgba(0.9f, 0.45f, 0.05f, 0.95f));
    sp_label_c("BEDROCK RACERS", 640, 547, 4.0f, sp_rgb(1, 1, 1));
    for (int r = 0; r < 4; r++) {
        float y = 460.0f - (float)r * 58.0f;
        int sel = r == v->row;
        if (sel) sp_rect(350, y - 24, 580, 46, sp_rgba(1.0f, 0.6f, 0.1f, 0.18f + 0.06f * sinf((float)now * 0.006f)));
        if (r == 0) snprintf(b, sizeof b, "<  %s  >", race_mode_name(v->mode));
        else if (r == 1) snprintf(b, sizeof b, "<  %s  >", race_track_name(v->track));
        else if (r == 2) snprintf(b, sizeof b, "<  %d  >", v->bots);
        else snprintf(b, sizeof b, "START RACE");
        if (r < 3) sp_label(labels[r], 380, y + 6, 2.6f, sp_rgb(0.7f, 0.75f, 0.85f));
        sp_label_c(b, r < 3 ? 720.0f : 640.0f, y + 6, r < 3 ? 2.6f : 3.4f, sel ? sp_rgb(1.0f, 0.85f, 0.3f) : sp_rgb(0.9f, 0.9f, 0.9f));
    }
    sp_label_c(race_mode_blurb(v->mode), 640, 236, 1.9f, sp_rgb(0.75f, 0.8f, 0.9f));
    sp_label_c("ARROWS CHOOSE   ENTER START   ESC QUIT   F11 FULL SCREEN", 640, 204, 1.6f, sp_rgb(0.6f, 0.65f, 0.75f));
}

const SpView RACE_VIEW = { view_create, view_destroy, view_menu, view_session, view_snapshot, view_input, view_camera, view_world, view_hud, view_mix };
