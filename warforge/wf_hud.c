/* wf_hud.c -- tickets and flags, what you hold, how you are, who killed whom, the maps, the scores. 1280 x 720, y up. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "wf_view.h"
#include "rules/rules.h"

static const char *const KIT[4] = { "RIFLEMAN", "ROCKETEER", "ENGINEER", "SCOUT" };
static const char *const RIDE[4] = { "JEEP", "TANK", "PLANE", "HELICOPTER" };
static const SpColor WHITE = { 0.95f, 0.95f, 0.95f, 1 }, DIM = { 0.72f, 0.76f, 0.8f, 1 }, GOLD = { 1.0f, 0.85f, 0.3f, 1 };
static SpColor fade(SpColor c, float a) { c.a = a; return c; }

static void frame(float x, float y, float w, float h, float t, SpColor c) { sp_rect(x, y, w, t, c); sp_rect(x, y + h - t, w, t, c); sp_rect(x, y, t, h, c); sp_rect(x + w - t, y, t, h, c); }
static void arrow(float x, float y, float yaw, float size, SpColor c) {          /* on a map whose top is -Z */
    float a = yaw * 0.01745329f, fx = -sinf(a), fy = cosf(a);
    const float t[6] = { x + fx * size, y + fy * size, x - fx * size * 0.7f - fy * size * 0.6f, y - fy * size * 0.7f + fx * size * 0.6f, x - fx * size * 0.7f + fy * size * 0.6f, y - fy * size * 0.7f - fx * size * 0.6f };
    sp_tri(t, c);
}
static void map(const WfView *v, int big, uint32_t now) {
    const WfNews *n = &v->see.now;
    float size = big ? 560.0f : 196.0f, x0 = big ? 360.0f : 20.0f, y0 = big ? 96.0f : 20.0f, k = size / 2400.0f;
#define MX(x) (x0 + ((x) + 1200.0f) * k)
#define MY(z) (y0 + size - ((z) + 1200.0f) * k)
    sp_rect(x0 - 3, y0 - 3, size + 6, size + 6, sp_rgba(0, 0, 0, 0.6f));
    wf_paint_map(big);
    for (int f = 0; f < WF_FLAGS; f++) {
        float x = MX((float)wf_flag_x(f)), y = MY((float)wf_flag_z(f)), r = big ? 13.0f : 7.0f;
        int o = n->flag[f].owner;
        char s[2] = { (char)('A' + f), 0 };
        sp_rect(x - r - 1, y - r - 1, r * 2 + 2, r * 2 + 2, sp_rgb(0, 0, 0));
        sp_rect(x - r, y - r, r * 2, r * 2, wf_team_color[o >= 0 ? o : 2]);
        sp_text(s, x - (big ? 6.0f : 3.2f), y + (big ? 6.0f : 3.2f), big ? 2.4f : 1.3f, sp_rgb(0, 0, 0));
    }
    const SpColor us = wf_team_color[n->me.team];
    for (int i = 1; i <= WF_PLAYERS; i++) {
        const WfSeenMan *m = &v->see.man[i];
        if (!m->at.live || i == v->see.me || n->team[i] != n->me.team) continue;
        float r = big ? 2.5f : 1.5f;
        sp_rect(MX(m->at.snap.pos[0]) - r, MY(m->at.snap.pos[2]) - r, r * 2, r * 2, sp_shade(us, 1.25f));
    }
    for (int i = 0; i < WF_PADS; i++) {
        const WfSeenCar *c = &v->see.car[i];
        int manned = c->last.crew[0] || c->last.crew[1];
        if (!c->at.live || (c->last.team != n->me.team && c->last.team >= 0)) continue;
        const SpPose p = wf_car_pose(v, i, now);
        arrow(MX(p.pos[0]), MY(p.pos[2]), p.ang[0], (big ? 8.0f : 5.0f) * (c->last.kind >= WF_PLANE ? 1.25f : 1.0f), manned ? sp_shade(us, 1.3f) : sp_rgb(0.9f, 0.9f, 0.9f));
    }
    if (n->me.alive) { arrow(MX(v->at[0]), MY(v->at[2]), v->yaw, big ? 13.0f : 9.0f, sp_rgb(0, 0, 0)); arrow(MX(v->at[0]), MY(v->at[2]), v->yaw, big ? 10.0f : 7.0f, GOLD); }
#undef MX
#undef MY
}
static void round_bar(const WfView *v) {
    const WfNews *n = &v->see.now;
    char b[32];
    sp_rect(440, 668, 400, 44, sp_rgba(0, 0, 0, 0.5f));
    for (int t = 0; t < 2; t++) {
        float w = 180.0f * (float)n->tickets[t] / (float)wf_start_tickets();
        if (w > 180.0f) w = 180.0f;
        sp_rect(t ? 655.0f : 625.0f - w, 672, w, 8, wf_team_color[t]);
        snprintf(b, sizeof b, "%d", n->tickets[t]);
        sp_label(b, t ? 838.0f - sp_text_w(b, 3.0f) : 448.0f, 704, 3.0f, wf_team_color[t]);
    }
    if (n->me.alive) sp_label_c(n->me.team ? "YOU: EAST" : "YOU: WEST", 640, 660, 1.4f, wf_team_color[n->me.team]);
    for (int f = 0; f < WF_FLAGS; f++) {
        float x = 540.0f + (float)f * 42.0f, way = (float)n->flag[f].way * 0.01f;
        int o = n->flag[f].owner;
        char s[2] = { (char)('A' + f), 0 };
        sp_rect(x, 684, 32, 24, o >= 0 ? sp_shade(wf_team_color[o], 0.9f) : sp_rgb(0.35f, 0.35f, 0.37f));
        if (o < 0 || fabsf(way) < 0.97f) sp_rect(x, 684, 32.0f * fabsf(way), 4, wf_team_color[way > 0.0f]);
        sp_label_c(s, x + 17, 703, 2.2f, WHITE);
    }
}
static void markers(const WfView *v, uint32_t now) {
    const WfNews *n = &v->see.now;
    float x, y;
    char b[24];
    for (int f = 0; f < WF_FLAGS; f++) {
        float fx = (float)wf_flag_x(f), fz = (float)wf_flag_z(f), d = sqrtf((fx - v->at[0]) * (fx - v->at[0]) + (fz - v->at[2]) * (fz - v->at[2]));
        if (!sp_project(fx, wf_ground(fx, fz) + 15.0f, fz, &x, &y) || x < 20 || x > 1260 || y < 240 || y > 650 || d < 30.0f) continue;
        SpColor c = wf_team_color[n->flag[f].owner >= 0 ? n->flag[f].owner : 2];
        sp_rect(x - 10, y - 10, 20, 20, fade(sp_rgb(0, 0, 0), 0.45f));
        snprintf(b, sizeof b, "%c", 'A' + f);
        sp_label_c(b, x + 1, y + 7, 2.2f, c);
        snprintf(b, sizeof b, "%.0f", d);
        sp_label_c(b, x, y - 14, 1.2f, fade(WHITE, 0.8f));
    }
    for (int i = 1; i <= WF_PLAYERS; i++) {      /* our own, near enough to matter */
        const WfSeenMan *m = &v->see.man[i];
        if (!m->at.live || n->team[i] != n->me.team || i == v->see.me) continue;
        const SpPose p = sp_track_at(&m->at, now);
        float d = sqrtf((p.pos[0] - v->at[0]) * (p.pos[0] - v->at[0]) + (p.pos[2] - v->at[2]) * (p.pos[2] - v->at[2]));
        if (d > 160.0f || !sp_project(p.pos[0], p.pos[1] + 2.2f, p.pos[2], &x, &y)) continue;
        const float t[6] = { x, y - 4, x - 5, y + 4, x + 5, y + 4 };
        sp_tri(t, fade(wf_team_color[n->me.team], 0.85f));
        if (d < 24.0f && fabsf(x - 640.0f) < 90.0f) sp_label_c(wf_name(i), x, y + 16, 1.3f, fade(WHITE, 0.9f));
    }
}
static void cross(float x, float y, float gap, SpColor c) { sp_rect(x - gap - 9, y - 1, 9, 2, c); sp_rect(x + gap, y - 1, 9, 2, c); sp_rect(x - 1, y - gap - 9, 2, 9, c); sp_rect(x - 1, y + gap, 2, 9, c); }
static void ring(float x, float y, float r, SpColor c) { float p[32]; for (int i = 0; i < 16; i++) { p[i * 2] = x + cosf((float)i * 0.3927f) * r; p[i * 2 + 1] = y + sinf((float)i * 0.3927f) * r; } sp_loop(p, 16, 2.0f, c); }

static void sights(const WfView *v, uint32_t now) {
    const WfMe *me = &v->see.now.me;
    const SpColor c = fade(WHITE, 0.9f);
    float x, y;
    if (me->ride < 0) {
        int w = wf_kit_weapon(me->kit, me->slot);
        if (w == WF_SNIPER && v->zoom > 0.85f) {
            sp_rect(-400, 0, 680, 720, sp_rgb(0, 0, 0)); sp_rect(1000, 0, 680, 720, sp_rgb(0, 0, 0));
            ring(640, 360, 352, sp_rgb(0, 0, 0));
            sp_rect(280, 359, 720, 1.5f, sp_rgb(0, 0, 0)); sp_rect(639, 0, 1.5f, 720, sp_rgb(0, 0, 0));
        } else if (w == WF_WRENCH) ring(640, 360, 8, c);
        else {
            float moving = fabsf(me->vel[0]) + fabsf(me->vel[2]) > 1.0f, deg = (float)wf_weapon_spread_mrad(w) * (float)wf_spread_permille(w, v->zoom > 0.5f, moving > 0.5f) * 0.0000573f;
            cross(640, 360, 3.0f + deg * 360.0f / (v->cam.fov_deg * 0.5f) + v->kick * 4.0f, c);
        }
    } else if (me->seat) cross(640, 360, 6.0f + v->kick * 3.0f, c);
    else {
        const WfCarNews *car = &v->see.car[me->ride].last;
        const SpPose p = wf_car_pose(v, me->ride, now), a = sp_track_at(&v->see.car[me->ride].aim, now);
        float d[3], m[3] = { p.pos[0], p.pos[1], p.pos[2] };
        if (car->kind == WF_TANK) {              /* the dot is where you look, the ring is where the gun has got to */
            m[1] += 0.95f;
            wf_dir(a.ang[0], a.ang[1], d);
            float far = wf_ray(m, d, 400.0f);
            sp_rect(638, 358, 4, 4, c);
            if (sp_project(m[0] + d[0] * far, m[1] + d[1] * far, m[2] + d[2] * far, &x, &y)) ring(x, y, 11, me->reload_ms ? sp_rgb(1, 0.4f, 0.3f) : GOLD);
        } else if (car->kind == WF_PLANE) {      /* fly the ring to the dot; the square is where a bomb would land */
            wf_dir(p.ang[0], p.ang[1], d);
            sp_rect(638, 358, 4, 4, c);
            if (sp_project(m[0] + d[0] * 400, m[1] + d[1] * 400, m[2] + d[2] * 400, &x, &y)) { ring(x, y, 15, GOLD); sp_rect(x - 1, y - 1, 3, 3, GOLD); }
            if (me->alt_mag > 0 && !car->landed) {
                float q[3] = { m[0], m[1] - 1.6f, m[2] }, vy = me->vel[1];
                for (int i = 0; i < 240 && q[1] > wf_ground(q[0], q[2]); i++) { vy -= 9.8f * 0.05f; q[0] += me->vel[0] * 0.05f; q[1] += vy * 0.05f; q[2] += me->vel[2] * 0.05f; }
                if (sp_project(q[0], q[1], q[2], &x, &y)) frame(x - 9, y - 9, 18, 18, 2, sp_rgb(1.0f, 0.5f, 0.2f));
            }
        } else if (car->kind == WF_HELI) {
            wf_dir(p.ang[0], fmaxf(-40.0f, fminf(18.0f, v->pitch)), d);
            m[1] -= 0.6f;
            float far = wf_ray(m, d, 350.0f);
            if (sp_project(m[0] + d[0] * far, m[1] + d[1] * far, m[2] + d[2] * far, &x, &y)) { ring(x, y, 13, GOLD); sp_rect(x - 1, y - 1, 3, 3, GOLD); }
        }
    }
    if (v->hit_ms && sp_since(now, v->hit_ms) < 180) {
        SpColor h = v->hit_kill ? sp_rgb(1.0f, 0.25f, 0.2f) : WHITE;
        for (int i = 0; i < 4; i++) { float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f; const float t[6] = { 640 + sx * 9, 360 + sy * 9, 640 + sx * 20, 360 + sy * 17, 640 + sx * 17, 360 + sy * 20 }; sp_tri(t, h); }
    }
    uint32_t hurt = sp_since(now, v->hurt_ms);
    if (v->hurt_ms && hurt < 900) {
        float a = wf_wrap(v->hurt_from - v->yaw) * 0.01745329f, k = 1.0f - (float)hurt / 900.0f, hx = 640 - sinf(a) * 150.0f, hy = 360 + cosf(a) * 150.0f;
        arrow(hx, hy, a * 57.29578f, 26, sp_rgba(1.0f, 0.15f, 0.1f, 0.8f * k));
        if (hurt < 260) { sp_rect(-400, 0, 2080, 26, sp_rgba(0.8f, 0, 0, 0.3f * k)); sp_rect(-400, 694, 2080, 26, sp_rgba(0.8f, 0, 0, 0.3f * k)); }
    }
}
static void status(const WfView *v) {
    const WfMe *me = &v->see.now.me;
    char b[64];
    sp_rect(960, 16, 304, 92, sp_rgba(0, 0, 0, 0.5f));
    SpColor hc = me->hp > 50 ? sp_rgb(0.5f, 0.9f, 0.5f) : (me->hp > 25 ? GOLD : sp_rgb(1, 0.3f, 0.2f));
    sp_rect(972, 24, 280, 8, sp_rgba(1, 1, 1, 0.15f)); sp_rect(972, 24, 2.8f * (float)me->hp, 8, hc);
    snprintf(b, sizeof b, "%d", me->hp);
    sp_label(b, 972, 54, 2.2f, hc);
    int w = me->ride < 0 ? wf_kit_weapon(me->kit, me->slot) : wf_vehicle_weapon(v->see.car[me->ride].last.kind, me->seat, 0), w2 = me->ride < 0 ? wf_kit_weapon(me->kit, 1 - me->slot) : wf_vehicle_weapon(v->see.car[me->ride].last.kind, me->seat, 1);
    if (w >= 0) {
        sp_label(wf_weapon_name(w), 972, 98, 2.0f, WHITE);
        if (w == WF_WRENCH) b[0] = 0;
        else if (me->reload_ms) snprintf(b, sizeof b, "RELOAD");
        else if (me->ride < 0) snprintf(b, sizeof b, "%d/%d", me->mag, me->mags);
        else snprintf(b, sizeof b, "%d", me->mag);
        sp_label(b, 1250 - sp_text_w(b, 3.0f), 102, 3.0f, me->reload_ms ? GOLD : WHITE);
    }
    if (w2 >= 0) { if (w2 == WF_WRENCH) snprintf(b, sizeof b, "2 %s", wf_weapon_name(w2)); else if (me->alt_reload_ms) snprintf(b, sizeof b, "%s ...", wf_weapon_name(w2)); else snprintf(b, sizeof b, "%s %d", wf_weapon_name(w2), me->alt_mag + (me->ride < 0 ? me->alt_mags : 0)); sp_label(b, 1250 - sp_text_w(b, 1.5f), 58, 1.5f, DIM); }
    if (me->ride < 0) return;
    const WfCarNews *c = &v->see.car[me->ride].last;
    float speed = sqrtf(me->vel[0] * me->vel[0] + me->vel[1] * me->vel[1] + me->vel[2] * me->vel[2]) * 3.6f, hull = (float)c->hp / 255.0f;
    sp_rect(960, 114, 304, 70, sp_rgba(0, 0, 0, 0.5f));
    snprintf(b, sizeof b, "%s%s", RIDE[c->kind], me->seat ? " GUNNER" : "");
    sp_label(b, 972, 174, 2.0f, GOLD);
    sp_rect(972, 122, 280, 8, sp_rgba(1, 1, 1, 0.15f)); sp_rect(972, 122, 280 * hull, 8, hull > 0.4f ? sp_rgb(0.55f, 0.75f, 0.95f) : sp_rgb(1, 0.4f, 0.2f));
    if (c->kind >= WF_PLANE) snprintf(b, sizeof b, "%.0f KM/H  ALT %.0f  POWER %.0f", speed, v->at[1] - wf_ground(v->at[0], v->at[2]), c->throttle * 100.0f);
    else snprintf(b, sizeof b, "%.0f KM/H", speed);
    sp_label(b, 972, 148, 1.7f, WHITE);
}
static void hints(const WfView *v, uint32_t now) {
    const WfNews *n = &v->see.now;
    const WfMe *me = &n->me;
    char b[96];
    if (me->outside_ms) { snprintf(b, sizeof b, "TURN BACK - YOU ARE LEAVING THE FIELD  %d", me->outside_ms / 1000 + 1); sp_label_c(b, 640, 520, 3.0f, sp_rgb(1, 0.3f, 0.2f)); }
    for (int f = 0; f < WF_FLAGS && (me->ride < 0 || v->see.car[me->ride].last.kind <= WF_TANK); f++) {
        float x = v->at[0] - (float)wf_flag_x(f), z = v->at[2] - (float)wf_flag_z(f), way = (float)n->flag[f].way * 0.01f;
        if (x * x + z * z > (float)(wf_flag_radius() * wf_flag_radius())) continue;
        int mine = n->flag[f].owner == me->team && fabsf(way) > 0.97f;
        snprintf(b, sizeof b, mine ? "FLAG %c IS OURS" : "TAKING FLAG %c", 'A' + f);
        sp_label_c(b, 640, 250, 2.0f, mine ? wf_team_color[me->team] : WHITE);
        sp_rect(540, 218, 200, 10, sp_rgba(0, 0, 0, 0.6f));
        sp_rect(way < 0.0f ? 640.0f + way * 100.0f : 640.0f, 218, fabsf(way) * 100.0f, 10, wf_team_color[way > 0.0f]);
        sp_rect(639, 215, 2, 16, WHITE);
    }
    if (me->ride < 0) {
        for (int i = 0; i < WF_PADS; i++) {
            const WfSeenCar *c = &v->see.car[i];
            if (!c->at.live || (c->last.crew[0] && (c->last.crew[1] || wf_vehicle_seats(c->last.kind) < 2)) || ((c->last.crew[0] || c->last.crew[1]) && c->last.team != me->team)) continue;
            const SpPose p = wf_car_pose(v, i, now);
            float x = p.pos[0] - v->at[0], y = p.pos[1] - v->at[1], z = p.pos[2] - v->at[2];
            if (sqrtf(x * x + y * y + z * z) - wf_vehicle_half(c->last.kind)[2] > 3.0f) continue;
            snprintf(b, sizeof b, "E - %s %s", c->last.crew[0] ? "GUN OF THE" : "TAKE THE", RIDE[c->last.kind]);
            sp_label_c(b, 640, 300, 2.2f, GOLD);
            break;
        }
    } else if (sp_since(now, v->alive_ms) < 600000 && v->cam_dist < 60.0f) {
        static const char *const how[4] = { "W S DRIVE  A D STEER  F CHANGE SEAT  E GET OUT", "W S DRIVE  A D TURN  LEFT FIRE  RIGHT ZOOM  F SEAT  E OUT",
            "W S THROTTLE  MOUSE FLY  LEFT GUNS  RIGHT BOMBS  E BAIL OUT", "SPACE UP  C DOWN  W A S D FLY  MOUSE TURN  LEFT ROCKETS  F SEAT  E GET OUT" };
        sp_label_c(me->seat ? "MOUSE AIM  LEFT FIRE  RIGHT ZOOM  F CHANGE SEAT  E GET OUT" : how[v->see.car[me->ride].last.kind], 640, 30, 1.5f, fade(DIM, 0.85f));
        if (v->see.car[me->ride].last.kind == WF_PLANE && v->see.car[me->ride].last.landed) sp_label_c(sqrtf(me->vel[0] * me->vel[0] + me->vel[2] * me->vel[2]) * 100.0f > (float)wf_plane_lift_cms() ? "LOOK UP TO LIFT OFF" : "HOLD W AND RUN DOWN THE STRIP", 640, 300, 2.2f, GOLD);
    }
    if (v->flag_ms && sp_since(now, v->flag_ms) < 3500 && v->flag_owner >= 0) { snprintf(b, sizeof b, "THE %s TAKES FLAG %c", v->flag_owner ? "EAST" : "WEST", 'A' + v->flag_id); sp_label_c(b, 640, 622, 2.4f, wf_team_color[v->flag_owner]); }
    if (v->kill_ms && sp_since(now, v->kill_ms) < 1500) { snprintf(b, sizeof b, "%s  +%d", v->feed[0].a == v->see.me ? wf_name(v->feed[0].b) : "KILL", wf_score_kill()); sp_label_c(b, 640, 196, 2.0f, GOLD); }
}
static void feed(const WfView *v, uint32_t now) {
    const WfNews *n = &v->see.now;
    float y = 700;
    for (int i = 0; i < WF_FEED; i++) {
        const WfFeed *f = &v->feed[i];
        if (!f->ms || sp_since(now, f->ms) > 6000) continue;
        char mid[40];
        snprintf(mid, sizeof mid, " %s ", f->a ? wf_weapon_name(f->w) : "LOST");
        const char *a = f->a ? (f->a == v->see.me ? "YOU" : wf_name(f->a)) : "", *b = f->b == v->see.me ? "YOU" : wf_name(f->b);
        float s = 1.5f, x = 1264.0f - sp_text_w(a, s) - sp_text_w(mid, s) - sp_text_w(b, s);
        if (f->a == v->see.me || f->b == v->see.me) sp_rect(x - 6, y - 13, 1272 - x, 20, sp_rgba(1, 1, 1, 0.14f));
        sp_label(a, x, y, s, wf_team_color[n->team[f->a]]);
        sp_label(mid, x + sp_text_w(a, s), y, s, DIM);
        sp_label(b, x + sp_text_w(a, s) + sp_text_w(mid, s), y, s, wf_team_color[n->team[f->b]]);
        y -= 21;
    }
}
static void scores(const WfView *v) {
    const WfNews *n = &v->see.now;
    sp_rect(150, 60, 980, 590, sp_rgba(0.02f, 0.03f, 0.05f, 0.86f));
    for (int t = 0; t < 2; t++) {
        int id[WF_PLAYERS], c = 0, mine = 25;
        float x = t ? 655.0f : 170.0f;
        char b[64];
        for (int i = 1; i <= WF_PLAYERS; i++) if (n->present[i] && n->team[i] == t) { int at = c++; while (at > 0 && v->see.row[id[at - 1]].score < v->see.row[i].score) { id[at] = id[at - 1]; at--; } id[at] = i; }
        for (int k = 26; k < c; k++) if (id[k] == v->see.me) { mine = k; id[25] = id[k]; }      /* your own row is always there */
        snprintf(b, sizeof b, "%s  %d", t ? "EAST" : "WEST", n->tickets[t]);
        sp_label(b, x, 632, 3.0f, wf_team_color[t]);
        sp_label("SCORE  K  D", x + 290, 626, 1.5f, DIM);
        for (int k = 0; k < c && k < 26; k++) {
            const WfRow *r = &v->see.row[id[k]];
            float y = 598.0f - (float)k * 20.0f;
            SpColor col = id[k] == v->see.me ? GOLD : (n->alive[id[k]] ? WHITE : sp_rgb(0.5f, 0.5f, 0.52f));
            snprintf(b, sizeof b, "%2d %s", (k == 25 ? mine : k) + 1, id[k] == v->see.me ? "YOU" : wf_name(id[k]));
            sp_text(b, x, y, 1.6f, col);
            snprintf(b, sizeof b, "%5d%4d%3d", r->score, r->kills, r->deaths);
            sp_text(b, x + 286, y, 1.6f, col);
        }
        if (c > 26) { snprintf(b, sizeof b, "AND %d MORE", c - 26); sp_text(b, x, 598.0f - 26 * 20.0f, 1.4f, DIM); }
    }
}
static void deploy(const WfView *v, uint32_t now) {
    const WfNews *n = &v->see.now;
    const WfMe *me = &n->me;
    char b[64];
    map(v, 1, now);
    for (int f = 0; f <= WF_FLAGS; f++) {        /* where you may come back */
        int home = f == WF_FLAGS, on = home ? v->spawn == WF_HOME : v->spawn == f;
        if (!home && n->flag[f].owner != me->team) continue;
        float x = 360.0f + ((float)(home ? wf_base_x(me->team) : wf_flag_x(f)) + 1200.0f) * 560.0f / 2400.0f, y = 656.0f - ((float)(home ? wf_base_z(me->team) : wf_flag_z(f)) + 1200.0f) * 560.0f / 2400.0f;
        if (home) { sp_rect(x - 13, y - 13, 26, 26, wf_team_color[me->team]); sp_text("H", x - 6, y + 6, 2.4f, sp_rgb(0, 0, 0)); }
        if (on) { float r = 20.0f + 3.0f * sinf((float)now * 0.008f); frame(x - r, y - r, r * 2, r * 2, 3, GOLD); }
    }
    sp_rect(40, 300, 290, 330, sp_rgba(0.02f, 0.03f, 0.05f, 0.82f));
    sp_label("KIT", 56, 612, 2.4f, DIM);
    for (int k = 0; k < 4; k++) {
        float y = 568.0f - (float)k * 64.0f;
        if (k == v->kit) sp_rect(48, y - 32, 274, 56, sp_rgba(0.9f, 0.75f, 0.2f, 0.22f));
        snprintf(b, sizeof b, "%d %s", k + 1, KIT[k]);
        sp_label(b, 56, y + 10, 2.2f, k == v->kit ? GOLD : WHITE);
        snprintf(b, sizeof b, "%s, %s", wf_weapon_name(wf_kit_weapon(k, 0)), wf_weapon_name(wf_kit_weapon(k, 1)));
        sp_label(b, 56, y - 14, 1.5f, DIM);
    }
    if (me->respawn_ms > 0) snprintf(b, sizeof b, "BACK IN %d", me->respawn_ms / 1000 + 1);
    else snprintf(b, sizeof b, v->deploy ? "GOING IN..." : "CLICK OR SPACE TO DEPLOY");
    sp_label_c(b, 640, 76, 2.8f, me->respawn_ms > 0 ? DIM : GOLD);
    sp_label_c("A D WHERE   W S OR 1-4 KIT", 640, 46, 1.6f, DIM);
    if (v->feed[0].ms && !v->was_alive) for (int i = 0; i < WF_FEED; i++) if (v->feed[i].ms && v->feed[i].b == v->see.me) { snprintf(b, sizeof b, v->feed[i].a ? "%s GOT YOU: %s" : "%sYOU WERE LOST: %s", v->feed[i].a ? wf_name(v->feed[i].a) : "", wf_weapon_name(v->feed[i].w)); sp_label(b, 50, 280, 1.5f, sp_rgb(1, 0.5f, 0.4f)); break; }
}
void wf_hud(const WfView *v, uint32_t now) {
    const WfNews *n = &v->see.now;
    char b[64];
    if (!v->see.have) return;
    if (n->phase == WF_PHASE_RESULTS) {
        scores(v);
        snprintf(b, sizeof b, "THE %s WINS", n->winner ? "EAST" : "WEST");
        sp_label_c(b, 640, 700, 4.5f, wf_team_color[n->winner]);
        snprintf(b, sizeof b, "NEXT BATTLE IN %d", n->results_ms / 1000 + 1);
        sp_label_c(b, 640, 48, 2.2f, GOLD);
        return;
    }
    if (n->me.alive) { markers(v, now); sights(v, now); hints(v, now); status(v); }
    round_bar(v);
    feed(v, now);
    if (!n->me.alive) deploy(v, now);
    else map(v, v->big_map, now);
    if (v->scores) scores(v);
}
