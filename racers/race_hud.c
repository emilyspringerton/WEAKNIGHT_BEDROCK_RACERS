/* race_hud.c -- position, laps, times, dash, standings, course map, lights, results. From SHANKPIT race_client.c. */
#include <math.h>
#include <stdio.h>
#include "race_director.h"
#include "race_view.h"
#include "rules/rules.h"

const char *race_mode_blurb(int mode) {
    static const char *const s[4] = { "FIRST TO THE FLAG AFTER THE LAPS", "LAST PLACE IS OUT EVERY LAP",
                                      "THREE MINUTES - BEST LAP WINS", "OPEN TRACK - NO CLOCK - LEARN THE LINE" };
    return mode >= 0 && mode < 4 ? s[mode] : "";
}
static void fmt_time(char *out, size_t n, uint32_t ms) {
    if (!ms) snprintf(out, n, "--:--.---");
    else snprintf(out, n, "%u:%02u.%03u", (unsigned)(ms / 60000u), (unsigned)((ms / 1000u) % 60u), (unsigned)(ms % 1000u));
}
static const char *ordinal(int p) {
    static char b[8];
    const char *suf = (p % 10 == 1 && p != 11) ? "ST" : (p % 10 == 2 && p != 12) ? "ND" : (p % 10 == 3 && p != 13) ? "RD" : "TH";
    snprintf(b, sizeof b, "%d%s", p % 100, suf);
    return b;
}

/* the whole course, turned so the start's direction of travel points up; you are the arrow */
static void draw_minimap(const RaceView *v, float x, float y, float size) {
    if (v->trk.n < 3) return;
    float sx0, sz0, syaw;
    race_track_point_at(&v->trk, 0.0f, &sx0, &sz0, &syaw);
    float rr = -syaw * (3.14159265f / 180.0f);
    float fx = sinf(rr), fz = -cosf(rr), rx = cosf(rr), rz = sinf(rr);   /* travel direction and its right, at the line */
    /* map coordinates: pu = along the right of the start, pv = along the travel direction (up) */
    float pu[RACE_TRACK_MAX_PTS], pv[RACE_TRACK_MAX_PTS];
    const int n = v->trk.n;
    float minu = 1e9f, maxu = -1e9f, minv = 1e9f, maxv = -1e9f;
    for (int i = 0; i < n; i++) {
        pu[i] = v->trk.x[i] * rx + v->trk.z[i] * rz;
        pv[i] = v->trk.x[i] * fx + v->trk.z[i] * fz;
        minu = fminf(minu, pu[i]); maxu = fmaxf(maxu, pu[i]); minv = fminf(minv, pv[i]); maxv = fmaxf(maxv, pv[i]);
    }
    float span = fmaxf(maxu - minu, maxv - minv) + v->trk.half_w * 2.0f, k = (size - 28.0f) / (span > 1.0f ? span : 1.0f);
    float cu = (minu + maxu) * 0.5f, cv = (minv + maxv) * 0.5f;
#define MU(wx, wz) (x + size * 0.5f + (((wx) * rx + (wz) * rz) - cu) * k)
#define MV(wx, wz) (y + size * 0.5f + (((wx) * fx + (wz) * fz) - cv) * k)
    sp_rect(x, y, size, size, sp_rgba(0.02f, 0.03f, 0.06f, 0.78f));
    /* the road: a wide band with a pale centre line */
    float road[RACE_TRACK_MAX_PTS * 2];
    for (int i = 0; i < n; i++) { road[i * 2] = MU(v->trk.x[i], v->trk.z[i]); road[i * 2 + 1] = MV(v->trk.x[i], v->trk.z[i]); }
    sp_loop(road, n, 11.0f, sp_rgb(0.48f, 0.44f, 0.40f));
    sp_loop(road, n, 2.0f, sp_rgb(0.92f, 0.86f, 0.72f));
    /* the start/finish: a chequer bar across the road */
    {
        float mx = MU(sx0, sz0), my = MV(sx0, sz0);
        for (int c = 0; c < 4; c++) sp_rect(mx - 8 + c * 4, my - 2, 4, 4, sp_rgb((c & 1) ? 0.05f : 1.0f, (c & 1) ? 0.05f : 1.0f, (c & 1) ? 0.05f : 1.0f));
    }
    /* rivals, then you on top */
    for (int pass = 0; pass < 2; pass++)
        for (int kk = 0; kk < v->rs.car_count; kk++) {
            const RaceCarState *c = &v->rs.cars[kk];
            if (!c->seated) continue;
            int me = c->player == v->me;
            if (me != pass) continue;
            SpColor paint = k_livery[c->player & 7][0];
            float px = fminf(fmaxf(MU(c->x, c->z), x + 10.0f), x + size - 10.0f), py = fminf(fmaxf(MV(c->x, c->z), y + 10.0f), y + size - 10.0f);
            if (!me) { sp_rect(px - 5.0f, py - 5.0f, 10, 10, sp_rgb(0.0f, 0.0f, 0.0f)); sp_rect(px - 4.0f, py - 4.0f, 8, 8, paint); continue; }
            /* your car: an arrow along its heading, in map space */
            float cr = -c->yaw * (3.14159265f / 180.0f);
            float hx = sinf(cr), hz = -cosf(cr);                       /* world heading */
            float au = hx * rx + hz * rz, av = hx * fx + hz * fz;      /* in map axes */
            for (int edge = 1; edge >= 0; edge--) {                     /* white behind, then your paint */
                float nose = 15.0f + 2.0f * edge, tail = 9.0f + 2.0f * edge, wide = 9.0f + 2.0f * edge;
                const float tri[6] = { px + au * nose, py + av * nose, px - au * tail - av * wide, py - av * tail + au * wide,
                                       px - au * tail + av * wide, py - av * tail - au * wide };
                sp_tri(tri, edge ? sp_rgb(1, 1, 1) : paint);
            }
        }
#undef MU
#undef MV
}

static int sorted_rows(const RaceView *v, const RaceCarState **out) {
    int n = 0;
    for (int k = 0; k < v->rs.car_count; k++) if (v->rs.cars[k].status != RACE_CAR_WAITING) out[n++] = &v->rs.cars[k];
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) {
        int pa = out[a]->position ? out[a]->position : 99, pb = out[b]->position ? out[b]->position : 99;
        if (pb < pa) { const RaceCarState *t = out[a]; out[a] = out[b]; out[b] = t; }
    }
    return n;
}

static const char *car_name(const RaceView *v, const RaceCarState *c, char *buf, size_t n) {
    if (c->player == v->me) snprintf(buf, n, "YOU");
    else snprintf(buf, n, "CAR %d", c->player);
    return buf;
}

static void draw_standings(const RaceView *v, float x, float y) {
    const RaceCarState *rows[RACE_MAX_CARS];
    int n = sorted_rows(v, rows);
    const RaceCarState *lead = n ? rows[0] : NULL;
    sp_rect(x - 10, y - n * 30.0f - 12, 330, n * 30.0f + 46, sp_rgba(0.0f, 0.0f, 0.0f, 0.42f));
    sp_label(v->rs.mode == RACE_MODE_TIME_TRIAL || v->rs.mode == RACE_MODE_PRACTICE ? "BEST LAPS" : "STANDINGS", x, y + 8, 2.2f, sp_rgb(1.0f, 0.75f, 0.2f));
    for (int i = 0; i < n; i++) {
        const RaceCarState *c = rows[i];
        char nm[16], line[64], t[24];
        float yy = y - 28.0f * (i + 1);
        SpColor paint = k_livery[c->player & 7][0];
        sp_rect(x, yy - 14, 10, 17, paint);
        if (v->rs.mode == RACE_MODE_TIME_TRIAL || v->rs.mode == RACE_MODE_PRACTICE) fmt_time(t, sizeof t, c->best_lap_ms);
        else if (c->status == RACE_CAR_FINISHED) fmt_time(t, sizeof t, c->finish_ms);
        else if (c->status == RACE_CAR_OUT) snprintf(t, sizeof t, "OUT");
        else if (c->status == RACE_CAR_DNF) snprintf(t, sizeof t, "DNF");
        else if (lead && c != lead) {
            float gap = lead->dist - c->dist;
            if (v->trk.total > 0 && gap >= v->trk.total) snprintf(t, sizeof t, "+%d LAP", (int)(gap / v->trk.total));
            else snprintf(t, sizeof t, "+%.0fM", gap * 0.5f);
        } else snprintf(t, sizeof t, "LAP %d", c->lap + 1 > (v->rs.laps ? v->rs.laps : 99) ? v->rs.laps : c->lap + 1);
        snprintf(line, sizeof line, "%d %-6s", i + 1, car_name(v, c, nm, sizeof nm));
        int me = c->player == v->me;
        sp_label(line, x + 18, yy, 2.4f, sp_rgb(me ? 1.0f : 0.92f, me ? 0.9f : 0.92f, me ? 0.2f : 0.92f));
        sp_label(t, x + 200, yy, 2.0f, sp_rgb(0.8f, 0.85f, 0.9f));
    }
}

/* red fills up 3-2-1 */
static void draw_lights(int light) {
    float cx = 640.0f, y = 520.0f;
    sp_rect(cx - 200, y - 50, 400, 100, sp_rgba(0.03f, 0.03f, 0.04f, 0.85f));
    int lit = light >= 1 && light <= 3 ? 4 - light : 0;   /* 3 -> 1 lamp, 2 -> 2, 1 -> 3 */
    for (int i = 0; i < 3; i++) {
        float lx = cx - 120 + i * 120;
        float on = i < lit ? 1.0f : 0.12f;
        sp_rect(lx - 34, y - 34, 68, 68, sp_rgb(0.15f, 0.15f, 0.16f));
        sp_rect(lx - 28, y - 28, 56, 56, sp_rgb(0.95f * on, 0.06f * on, 0.04f * on));
    }
}

void race_hud(const RaceView *v, uint32_t now) {
    const RaceCarState *me = race_view_mine(v);
    char b[128], t[32];
    if (!v->have) return;
    int mode = v->rs.mode, racers = 0;
    for (int k = 0; k < v->rs.car_count; k++) if (v->rs.cars[k].status != RACE_CAR_WAITING) racers++;

    /* the title strip */
    snprintf(b, sizeof b, "BEDROCK RACERS  %s  %s", race_mode_name(mode), race_track_name(v->rs.track));
    sp_label(b, 24, 690, 2.4f, sp_rgb(1.0f, 0.62f, 0.12f));

    if (v->rs.phase == RACE_PHASE_LOBBY || v->rs.phase == RACE_PHASE_GRID || v->rs.phase == RACE_PHASE_COUNTDOWN) {
        if (v->rs.phase == RACE_PHASE_LOBBY) {
            sp_rect(340, 330, 600, 190, sp_rgba(0.0f, 0.0f, 0.0f, 0.55f));
            sp_label_c("BEDROCK RACERS", 640, 480, 5.0f, sp_rgb(1.0f, 0.62f, 0.12f));
            snprintf(b, sizeof b, "%s - %s", race_mode_name(mode), race_track_name(v->rs.track));
            sp_label_c(b, 640, 440, 3.0f, sp_rgb(0.95f, 0.95f, 0.95f));
            sp_label_c(race_mode_blurb(mode), 640, 410, 2.0f, sp_rgb(0.8f, 0.85f, 0.9f));
            if (v->rs.phase_left_ms) snprintf(b, sizeof b, "%d ON THE GRID - STARTING IN %u", racers, (v->rs.phase_left_ms + 999) / 1000);
            else snprintf(b, sizeof b, "WAITING FOR RACERS (%d)", racers);
            sp_label_c(b, 640, 370, 2.6f, sp_rgb(0.4f, 1.0f, 0.5f));
            sp_label_c("W/S GAS BRAKE  A/D STEER  SPACE HANDBRAKE  E/Q GEARS  C CLUTCH  R RESET", 640, 342, 1.5f, sp_rgb(0.75f, 0.75f, 0.8f));
        } else if (v->rs.phase == RACE_PHASE_GRID) {
            sp_label_c("GET READY", 640, 600, 5.0f, sp_rgb(1.0f, 0.9f, 0.3f));
            if (v->rs.laps) { snprintf(b, sizeof b, "%d LAPS", v->rs.laps); sp_label_c(b, 640, 560, 3.0f, sp_rgb(0.95f, 0.95f, 0.95f)); }
            draw_lights(4);
        } else {
            draw_lights(v->rs.light);
            snprintf(b, sizeof b, "%d", v->rs.light);
            if (v->rs.light >= 1 && v->rs.light <= 3) sp_label_c(b, 640, 600, 7.0f, sp_rgb(1.0f, 0.25f, 0.2f));
        }
    }
    if (v->rs.phase == RACE_PHASE_RACING && v->go_ms && sp_since(now, v->go_ms) < 1300) {
        sp_label_c("GO!", 640, 540, 10.0f, sp_rgb(0.3f, 1.0f, 0.35f));
    }

    /* racing (and on the grid): your own numbers */
    if (me && me->seated && v->rs.phase != RACE_PHASE_RESULTS) {
        if (mode == RACE_MODE_CIRCUIT || mode == RACE_MODE_ELIMINATION) {
            snprintf(b, sizeof b, "%s", me->position ? ordinal(me->position) : "-");
            sp_label(b, 24, 618, 7.0f, sp_rgb(1.0f, 1.0f, 1.0f));
            snprintf(b, sizeof b, "/%d", racers);
            sp_label(b, 24 + sp_text_w(me->position ? ordinal(me->position) : "-", 7.0f) + 6, 618, 3.5f, sp_rgb(0.85f, 0.85f, 0.9f));
        }
        int lap_show = me->lap + 1;
        if (v->rs.laps && lap_show > v->rs.laps) lap_show = v->rs.laps;
        if (v->rs.laps) snprintf(b, sizeof b, "LAP %d/%d", lap_show, v->rs.laps);
        else snprintf(b, sizeof b, "LAP %d", lap_show);
        sp_label(b, 24, 560, 3.2f, sp_rgb(0.95f, 0.95f, 0.95f));
        fmt_time(t, sizeof t, v->rs.race_ms);
        snprintf(b, sizeof b, "TIME %s", t);
        sp_label(b, 24, 528, 2.4f, sp_rgb(0.9f, 0.9f, 0.9f));
        fmt_time(t, sizeof t, me->last_lap_ms);
        snprintf(b, sizeof b, "LAST %s", t);
        sp_label(b, 24, 502, 2.2f, sp_rgb(0.8f, 0.85f, 0.9f));
        fmt_time(t, sizeof t, me->best_lap_ms);
        snprintf(b, sizeof b, "BEST %s", t);
        sp_label(b, 24, 478, 2.2f, sp_rgb(0.4f, 1.0f, 0.5f));
        if (mode == RACE_MODE_TIME_TRIAL && v->rs.phase == RACE_PHASE_RACING) {
            fmt_time(t, sizeof t, v->rs.phase_left_ms);
            snprintf(b, sizeof b, "SESSION %s", t);
            sp_label(b, 24, 452, 2.2f, sp_rgb(1.0f, 0.8f, 0.3f));
        }
        if (mode == RACE_MODE_ELIMINATION && v->rs.phase == RACE_PHASE_RACING && me->status == RACE_CAR_RACING &&
            racers > 1 && ((now / 300) & 1)) {
            int running = 0;
            for (int k = 0; k < v->rs.car_count; k++) if (v->rs.cars[k].status == RACE_CAR_RACING) running++;
            if (me->position >= running) sp_label_c("LAST PLACE - DANGER", 640, 620, 3.5f, sp_rgb(1.0f, 0.2f, 0.15f));
        }
        if (me->status == RACE_CAR_OUT) sp_label_c("ELIMINATED", 640, 600, 6.0f, sp_rgb(1.0f, 0.25f, 0.2f));
        if (me->status == RACE_CAR_FINISHED && v->rs.phase == RACE_PHASE_RACING) {
            snprintf(b, sizeof b, "FINISHED %s", ordinal(me->position));
            sp_label_c(b, 640, 600, 6.0f, sp_rgb(1.0f, 0.9f, 0.3f));
            if (v->rs.phase_left_ms) {
                snprintf(b, sizeof b, "WAITING FOR THE FIELD  %u", (v->rs.phase_left_ms + 999) / 1000);
                sp_label_c(b, 640, 560, 2.4f, sp_rgb(0.9f, 0.9f, 0.9f));
            }
        }
        if (me->flags & RACE_CARF_RECOVER) sp_label_c("BACK ON TRACK", 640, 470, 3.0f, sp_rgb(1.0f, 0.8f, 0.3f));

        /* the dash: speed, gear, the rev bar */
        float dx = 880, dy = 30;
        sp_rect(dx - 16, dy - 10, 400, 150, sp_rgba(0.0f, 0.0f, 0.0f, 0.55f));
        snprintf(b, sizeof b, "%3d", me->kmh_x10 / 10);
        sp_label(b, dx, dy + 118, 7.0f, sp_rgb(1.0f, 1.0f, 1.0f));
        sp_label("KM/H", dx + 132, dy + 118, 2.2f, sp_rgb(0.8f, 0.8f, 0.85f));
        if (me->gear == 0) snprintf(b, sizeof b, "R");
        else if (me->gear == RACE_NEUTRAL) snprintf(b, sizeof b, "N");
        else snprintf(b, sizeof b, "%d", me->gear);
        sp_label(b, dx + 300, dy + 118, 7.0f, sp_rgb(1.0f, 0.85f, 0.25f));
        sp_label((me->flags & RACE_CARF_CLUTCH) ? "CLUTCH" : (me->flags & RACE_CARF_MANUAL) ? "MANUAL" : "AUTO", dx + 280, dy + 56, 1.8f, sp_rgb(0.75f, 0.8f, 0.9f));
        if (me->flags & RACE_CARF_CLUTCH) {
            /* the clutch pedal: a bar at the dash's left edge, amber across the bite */
            sp_rect(dx - 40, dy, 14, 110, sp_rgba(0.1f, 0.1f, 0.1f, 0.7f));
            float c = v->clutch, bite = c > 0.18f && c < 0.72f;
            sp_rect(dx - 40, dy, 14, 110.0f * c, sp_rgba(bite ? 1.0f : 0.5f, bite ? 0.75f : 0.8f, bite ? 0.2f : 1.0f, 0.95f));
        }
        if (me->flags & RACE_CARF_STALLED) {
            if ((me->flags & RACE_CARF_CRANKING) && ((now / 120) & 1)) sp_label_c("CRANKING", 640, 430, 3.2f, sp_rgb(1.0f, 0.85f, 0.3f));
            else if (!(me->flags & RACE_CARF_CRANKING)) sp_label_c("STALLED - CLUTCH IN (C) TO START", 640, 430, 3.2f, sp_rgb(1.0f, 0.35f, 0.25f));
        }
        float rpm = (float)me->rpm, maxr = 8000.0f, red = (float)rally_redline_rpm();
        int segs = 28;
        int limiting = me->rpm >= (unsigned short)(rally_limiter_rpm() - 80);
        for (int i = 0; i < segs; i++) {
            float at = maxr * (float)(i + 1) / segs;
            int on = rpm >= at - maxr / segs * 0.5f;
            float r = 0.2f, g = 0.9f, bl = 0.3f;
            if (at > red - 1400.0f) { r = 1.0f; g = 0.85f; bl = 0.1f; }
            if (at > red) { r = 1.0f; g = 0.15f; bl = 0.1f; }
            if (limiting && ((now / 60) & 1)) { r = 0.3f; g = 0.5f; bl = 1.0f; }
            float a = on ? 1.0f : 0.15f;
            sp_rect(dx + i * 8.8f, dy + 30, 6.5f, 10.0f + i * 0.55f, sp_rgb(r * a, g * a, bl * a));
        }
        snprintf(b, sizeof b, "%d RPM", me->rpm);
        sp_label(b, dx, dy + 18, 1.8f, sp_rgb(0.7f, 0.7f, 0.75f));
        if (me->slip > 150 && me->kmh_x10 > 250 && !(me->flags & RACE_CARF_WHEELSPIN))
            sp_label("SLIDE", dx + 150, dy + 18, 1.8f, sp_rgb(1.0f, 0.6f, 0.2f));
        else if (me->flags & RACE_CARF_WHEELSPIN)
            sp_label("WHEELSPIN", dx + 150, dy + 18, 1.8f, sp_rgb(1.0f, 0.4f, 0.2f));
    } else if (me && me->status == RACE_CAR_WAITING) {
        sp_label_c("RACE IN PROGRESS - YOU ARE IN THE NEXT ONE", 640, 620, 2.8f, sp_rgb(1.0f, 0.85f, 0.3f));
    }

    if (v->rs.phase == RACE_PHASE_RACING || v->rs.phase == RACE_PHASE_COUNTDOWN || v->rs.phase == RACE_PHASE_GRID) {
        draw_standings(v, 940, 640);
        draw_minimap(v, 24, 218, 210);
    }

    /* results */
    if (v->rs.phase == RACE_PHASE_RESULTS) {
        const RaceCarState *rows[RACE_MAX_CARS];
        int n = sorted_rows(v, rows);
        sp_rect(260, 140, 760, 470, sp_rgba(0.0f, 0.0f, 0.0f, 0.72f));
        sp_label_c("RESULTS", 640, 584, 5.5f, sp_rgb(1.0f, 0.62f, 0.12f));
        snprintf(b, sizeof b, "%s - %s", race_mode_name(mode), race_track_name(v->rs.track));
        sp_label_c(b, 640, 535, 2.4f, sp_rgb(0.9f, 0.9f, 0.95f));
        sp_label("POS  DRIVER      TIME        BEST LAP    PTS", 300, 500, 2.2f, sp_rgb(0.7f, 0.75f, 0.8f));
        for (int i = 0; i < n; i++) {
            const RaceCarState *c = rows[i];
            char nm[16], tm[24], bl[24];
            if (c->status == RACE_CAR_FINISHED) fmt_time(tm, sizeof tm, c->finish_ms);
            else snprintf(tm, sizeof tm, "%s", c->status == RACE_CAR_OUT ? "OUT" : "DNF");
            fmt_time(bl, sizeof bl, c->best_lap_ms);
            snprintf(b, sizeof b, "%-4s %-10s  %-10s  %-10s  %d", ordinal(i + 1), car_name(v, c, nm, sizeof nm), tm, bl, c->points);
            int me2 = c->player == v->me;
            SpColor paint = k_livery[c->player & 7][0];
            sp_rect(282, 466 - i * 34.0f - 14, 10, 17, paint);
            sp_label(b, 300, 466 - i * 34.0f, 2.3f, sp_rgb(me2 ? 1.0f : 0.92f, me2 ? 0.9f : 0.92f, me2 ? 0.2f : 0.92f));
        }
        snprintf(b, sizeof b, "NEXT: %s IN %u", race_track_name(v->rs.next_track), (v->rs.phase_left_ms + 999) / 1000);
        sp_label_c(b, 640, 165, 2.6f, sp_rgb(0.4f, 1.0f, 0.5f));
    }
}
