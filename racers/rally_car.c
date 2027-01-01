/* rally_car.c -- see rally_car.h. From SHANKPIT packages/common/rally_car.h, arithmetic unchanged. */
#include "rally_car.h"
#include <string.h>
#include "rules/rules.h"

#define RALLY_WHEELBASE_M 2.5f
#define RALLY_G 9.81f
#define RALLY_AIR_DENSITY 1.2f
#define RALLY_PI 3.14159265358979323846f

const SpChassis RALLY_CHASSIS = { 4.8f, 3.8f, 1.05f, 0.95f, 2.0f, 0.6f, 3.0f, 0.15f };

static float wrap360(float yaw) {
    yaw = fmodf(yaw, 360.0f);
    return yaw < 0.0f ? yaw + 360.0f : yaw;
}

void rally_car_place(RallyCar *b, const SpWorld *w, float x, float z, float yaw) {
    const int manual = b->manual, clutch_manual = b->clutch_manual;
    memset(b, 0, sizeof *b);
    b->manual = manual;
    b->clutch_manual = clutch_manual;
    b->body.x = x; b->body.z = z; b->body.yaw = yaw;
    b->body.y = sp_world_ground(w, x, z) + sp_chassis_ride(&RALLY_CHASSIS);
    b->body.grounded = 1;
    b->rpm = (float)rally_idle_rpm();
    b->gear = clutch_manual ? RALLY_GEAR_N : 1;
}

/* metres per second along the car's nose (negative = rolling backwards) */
static float forward_ms(const RallyCar *b) {
    float r = -b->body.yaw * (RALLY_PI / 180.0f);
    return (b->body.vx * sinf(r) + b->body.vz * -cosf(r)) * RALLY_M_PER_UNIT / RALLY_DT;
}
float rally_car_kmh(const RallyCar *b) { return fabsf(forward_ms(b)) * 3.6f; }

/* the engine speed a gear would turn at this road speed (the wheels driving the engine) */
static float rally_rpm_for_gear(int gear, float v_ms) {
    float ratio = (float)rally_gear_ratio_milli(gear) * 0.001f * (float)rally_final_drive_milli() * 0.001f;
    float r = (float)rally_wheel_radius_mm() * 0.001f;
    return fabsf(v_ms) / (2.0f * RALLY_PI * r) * 60.0f * ratio;
}

/* THE CLUTCH. The engine (b->rpm, its own inertia) and the gearbox's input shaft (the wheels through the gear) meet at
   the clutch. While they slip the clutch passes at most what the pedal lets it -- and never more than the tyres can push
   back, past which the wheels spin -- each way: the engine pulls the car (drive) or the car pulls the engine (engine
   braking, or a stall). When their speeds meet and the clutch can carry the engine's torque, they lock and turn together.
   Returns the drive force along the nose (N) and says whether the wheels spin; the caller finishes the engine with
   rally_clutch_settle once the car's new speed is known. */
static float rally_clutch_drive(RallyCar *b, float v, float throttle, int shifting,
                                       float grip_n, float dt) {
    const float wr = (float)rally_wheel_radius_mm() * 0.001f;
    const float eff = (float)rally_drivetrain_eff_permille() * 0.001f;
    const float inertia = (float)rally_engine_inertia_gm2() * 0.001f;
    const int in_gear = b->gear != RALLY_GEAR_N;
    const float ratio = in_gear ? (float)rally_gear_ratio_milli(b->gear) * 0.001f * (float)rally_final_drive_milli() * 0.001f : 0.0f;
    const float dir = b->gear == 0 ? -1.0f : 1.0f;
    const float to_rpm = 60.0f / (2.0f * RALLY_PI);
    /* the speed the wheels would turn the engine at through this gear (negative = rolling against it) */
    float shaft_rpm = in_gear ? dir * v / wr * ratio * to_rpm : 0.0f;
    int rpm_i = (int)b->rpm;
    /* a dog-box shift cuts the ignition and opens the drive */
    float th = (!b->stalled && !shifting) ? throttle : 0.0f;
    float te = b->stalled ? -(float)rally_engine_drag_nm(rpm_i)
                          : th * (float)rally_torque_nm(rpm_i) - (1.0f - th) * (float)rally_engine_drag_nm(rpm_i)
                            + (float)rally_idle_assist_nm(rpm_i);
    if (b->rpm <= 0.0f && te < 0.0f) te = 0.0f;                        /* a stopped engine does not turn backwards */
    int pedal_pm = (int)(b->clutch_pedal * 1000.0f + 0.5f);
    float cap = (in_gear && !shifting) ? (float)rally_clutch_capacity_nm() * (float)rally_clutch_engage_permille(pedal_pm) * 0.001f : 0.0f;
    float tyre_cap = (ratio > 0.0f) ? grip_n * wr / (ratio * eff) : 0.0f;     /* crank torque the tyres can push back */
    float link = cap < tyre_cap ? cap : tyre_cap;
    float tc;                                                          /* crank torque through the clutch, + drives the car */
    if (b->clutch_locked && cap > 0.0f && fabsf(te) <= link) {
        tc = te;
    } else {
        b->clutch_locked = 0;
        float slip = b->rpm - shaft_rpm;
        tc = slip > 0.0f ? link : (slip < 0.0f ? -link : 0.0f);
        float d_rpm = (te - tc) / inertia * dt * to_rpm;
        /* the plates meet this tick: lock, if the clutch can carry what the engine makes */
        if (cap > 0.0f && fabsf(te) <= link && ((slip > 0.0f && b->rpm + d_rpm <= shaft_rpm) || (slip < 0.0f && b->rpm + d_rpm >= shaft_rpm)
                                                 || fabsf(slip) < 15.0f)) {
            b->clutch_locked = 1;
            tc = te;
        } else {
            b->rpm += d_rpm;
        }
    }
    b->wheelspin = (!b->clutch_locked && cap > tyre_cap && fabsf(tc) >= tyre_cap * 0.999f && th > 0.05f && tc > 0.0f) ? 1 : 0;
    float drive = dir * tc * ratio * eff / wr;
    if (drive > grip_n) drive = grip_n;
    if (drive < -grip_n) drive = -grip_n;
    return drive;
}

/* After the car has moved: a locked engine turns with the wheels; then stalling, the starter and bump starts. */
static void rally_clutch_settle(RallyCar *b, float v_new) {
    if (b->clutch_locked && b->gear != RALLY_GEAR_N) {
        float ratio = (float)rally_gear_ratio_milli(b->gear) * 0.001f * (float)rally_final_drive_milli() * 0.001f;
        float dir = b->gear == 0 ? -1.0f : 1.0f;
        b->rpm = dir * v_new / ((float)rally_wheel_radius_mm() * 0.001f) * ratio * (60.0f / (2.0f * RALLY_PI));
    }
    if (b->rpm < 0.0f) b->rpm = 0.0f;
    if (b->rpm > (float)rally_overrev_rpm()) b->rpm = (float)rally_overrev_rpm();
    int pedal_pm = (int)(b->clutch_pedal * 1000.0f + 0.5f);
    if (!b->stalled) {
        if (b->rpm < (float)rally_stall_rpm()) { b->stalled = 1; b->crank_ticks = 0; }    /* it dies */
        return;
    }
    /* dead: the car rolling in gear, clutch out, spins it fast enough to fire */
    if (b->gear != RALLY_GEAR_N && rally_clutch_engage_permille(pedal_pm) > 500 && b->rpm >= (float)rally_bump_start_rpm()) {
        b->stalled = 0; b->crank_ticks = 0;
        return;
    }
    /* the starter: clutch in (or in neutral) and hold it */
    if (pedal_pm >= rally_crank_pedal_permille() || b->gear == RALLY_GEAR_N) {
        b->crank_ticks++;
        if (b->rpm < 260.0f) b->rpm = 260.0f;                           /* the starter turning it over */
        if (b->crank_ticks >= rally_crank_ticks()) { b->stalled = 0; b->crank_ticks = 0; b->rpm = (float)rally_idle_rpm(); }
    } else {
        b->crank_ticks = 0;
    }
}

void rally_car_tick(RallyCar *b, const RallyInput *in, int surface, const SpWorld *w) {
    const float dt = RALLY_DT;
    const float to_ms = RALLY_M_PER_UNIT / dt;          /* units/tick -> m/s */
    const float m = (float)rally_mass_kg();
    const float wr = (float)rally_wheel_radius_mm() * 0.001f;
    const float fd = (float)rally_final_drive_milli() * 0.001f;
    const float idle = (float)rally_idle_rpm();
    const float limiter = (float)rally_limiter_rpm();
    const int ngear = rally_gear_count();

    float yr = -b->body.yaw * (RALLY_PI / 180.0f);
    float fx = sinf(yr), fz = -cosf(yr), rx = cosf(yr), rz = sinf(yr);
    float v = (b->body.vx * fx + b->body.vz * fz) * to_ms;          /* forward, m/s */
    float vlat = (b->body.vx * rx + b->body.vz * rz) * to_ms;       /* sideways, m/s (positive = sliding right) */

    b->surface = surface;
    float mu = (float)rally_surface_grip_permille(b->surface) * 0.001f;
    float roll = (float)rally_surface_roll_permille(b->surface) * 0.001f;
    float grip_n = b->body.grounded ? mu * m * RALLY_G : 0.0f;   /* the whole tyre budget, newtons */

    /* ---- the clutch pedal: the foot moves it at its own speed ---- */
    const int clutch_mode = b->clutch_manual;
    if (clutch_mode) {
        float want_p = in->clutch < 0.0f ? 0.0f : (in->clutch > 1.0f ? 1.0f : in->clutch);
        float rate = (float)(want_p > b->clutch_pedal ? rally_clutch_press_milli() : rally_clutch_release_milli()) * 0.001f * dt;
        float dp = want_p - b->clutch_pedal;
        b->clutch_pedal += dp > rate ? rate : (dp < -rate ? -rate : dp);
    } else {
        b->clutch_pedal = 0.0f;
    }
    const int clutch_in = clutch_mode && (int)(b->clutch_pedal * 1000.0f + 0.5f) >= rally_clutch_shift_pedal_permille();

    /* ---- the gearbox: the driver's shifts (edge), reverse, the automatic ---- */
    int up = in->shift_up && !(b->shift_prev & 1);
    int down = in->shift_down && !(b->shift_prev & 2);
    b->shift_prev = (in->shift_up ? 1 : 0) | (in->shift_down ? 2 : 0);
    /* in a forward gear the throttle pedal drives; in reverse the pedals swap (the "back" stick drives) */
    float fwd_throttle = b->gear == 0 ? in->brake : in->throttle;
    int target = b->gear;
    if (b->shift_ticks <= 0) {
        if (clutch_mode) {
            /* R - N - 1 - 2 - 3 - 4 - 5 */
            if (up && b->gear < ngear) target = b->gear == 0 ? RALLY_GEAR_N : (b->gear == RALLY_GEAR_N ? 1 : b->gear + 1);
            if (down) target = b->gear == RALLY_GEAR_N ? 0 : (b->gear == 1 ? RALLY_GEAR_N : (b->gear > 1 ? b->gear - 1 : b->gear));
            if (target == 0 && b->gear != 0 && fabsf(v) > 1.5f) target = b->gear;   /* no reverse on the move */
        } else if (b->manual) {
            if (up && b->gear < ngear) target = b->gear + 1;
            if (down && b->gear > 0) target = b->gear - 1;
            if (target == 0 && fabsf(v) > 1.5f) target = b->gear;          /* no reverse on the move */
        } else {
            float rpm_below = b->gear > 1 ? rally_rpm_for_gear(b->gear - 1, v) : 0.0f;
            target = rally_auto_gear(b->gear, (int)b->rpm, (int)rpm_below, (int)(fwd_throttle * 1000.0f));
        }
    }
    /* reverse from a standstill on the brake, and back to first on the throttle -- both boxes (a clutch driver selects
       reverse himself) */
    if (clutch_mode) {
        b->reverse_hold = 0;
    } else if (b->gear >= 1 && in->brake > 0.5f && in->throttle < 0.05f && fabsf(v) < 0.6f) {
        if (++b->reverse_hold > 20) { target = 0; b->reverse_hold = 0; }
    } else if (b->gear == 0 && in->throttle > 0.5f && fabsf(v) < 0.6f) {
        target = 1;
        b->reverse_hold = 0;
    } else {
        b->reverse_hold = 0;
    }
    if (target != b->gear) {
        /* into or out of reverse is a clutch-in move, not a sequential shift: no delay */
        b->shift_ticks = (target <= 0 || b->gear <= 0 || clutch_in) ? 0 : rally_shift_ticks();
        if (clutch_mode) b->clutch_locked = 0;
        b->gear = target;
    }
    float throttle = b->gear == 0 ? in->brake : in->throttle;
    float brake = b->gear == 0 ? in->throttle : in->brake;
    int shifting = b->shift_ticks > 0;
    if (shifting) b->shift_ticks--;

    float dir = b->gear == 0 ? -1.0f : 1.0f;
    float ratio = b->gear == RALLY_GEAR_N ? 0.0f : (float)rally_gear_ratio_milli(b->gear) * 0.001f * fd;
    float drive = 0.0f;
    if (clutch_mode) {
        drive = rally_clutch_drive(b, v, throttle, shifting, grip_n, dt);
        if (drive > grip_n) drive = grip_n;
        if (drive < -grip_n) drive = -grip_n;
    } else {
    /* ---- the engine ---- */
    float wheel_rpm_engine = rally_rpm_for_gear(b->gear, v);
    float launch = (float)rally_launch_rpm();
    float target_rpm;
    if (shifting) {
        target_rpm = wheel_rpm_engine > idle ? wheel_rpm_engine : idle;     /* revs drop onto the new gear */
    } else if (wheel_rpm_engine < launch && throttle > 0.05f) {
        /* the clutch slips off the line: the revs sit at the launch point, the full torque arrives */
        float slip_rpm = idle + throttle * (launch - idle);
        target_rpm = wheel_rpm_engine > slip_rpm ? wheel_rpm_engine : slip_rpm;
    } else {
        target_rpm = wheel_rpm_engine > idle ? wheel_rpm_engine : idle;
    }
    if (b->wheelspin && throttle > 0.05f) target_rpm += 900.0f * throttle;  /* spinning wheels let the revs flare */
    if (target_rpm > limiter + 60.0f) target_rpm = limiter + 60.0f;
    b->rpm += (target_rpm - b->rpm) * (shifting ? 0.35f : 0.5f);
    if (b->rpm < idle * 0.9f) b->rpm = idle * 0.9f;

    /* ---- longitudinal forces (newtons along the nose) ---- */
    float eff = (float)rally_drivetrain_eff_permille() * 0.001f;
    if (!shifting && throttle > 0.0f && b->rpm < limiter) {
        drive = dir * throttle * (float)rally_torque_nm((int)b->rpm) * ratio * eff / wr;
    } else if (!shifting && throttle <= 0.0f && fabsf(v) > 0.5f) {
        /* engine braking: the engine's drag at these revs, back through the gear */
        drive = -(v > 0.0f ? 1.0f : -1.0f) * (float)rally_engine_drag_nm((int)b->rpm) * ratio / wr;
    }
    b->wheelspin = 0;
    float long_budget = grip_n;
    if (fabsf(drive) > long_budget) {
        b->wheelspin = throttle > 0.0f;
        drive = drive > 0.0f ? long_budget : -long_budget;
    }
    }
    float brake_f = 0.0f;
    b->braking = (brake > 0.05f || in->handbrake) ? 1 : 0;
    if (brake > 0.0f || in->handbrake) {
        float ask = (float)rally_brake_g_permille() * 0.001f * m * RALLY_G * brake;
        if (in->handbrake) ask += 0.45f * m * RALLY_G;           /* the locked rears */
        if (ask > grip_n) ask = grip_n;
        brake_f = ask;
    }
    float cda = (float)rally_cda_milli() * 0.001f;
    float resist = 0.5f * RALLY_AIR_DENSITY * cda * v * v + (fabsf(v) > 0.05f ? roll * m * RALLY_G : 0.0f);
    float stop = brake_f + resist;                                  /* both only ever oppose motion */
    /* the rotating parts make the car heavier to accelerate only while the tyres hold: spinning wheels are decoupled from
       the body, and every newton of tyre force they make goes into the car (founder 2026-12-19: "on the dirt stadium course
       i have like no torque" -- spinning in first, the car got 65% of what the dirt can give) */
    int coupled = clutch_mode ? (b->clutch_locked && !b->wheelspin) : !b->wheelspin;
    float m_eff = coupled ? m * (float)rally_inertia_permille((int)(ratio * 1000.0f)) * 0.001f : m;
    float v_new = v + drive / m_eff * dt;
    if (v_new > 0.0f) { v_new -= stop / m * dt; if (v_new < 0.0f) v_new = 0.0f; }
    else if (v_new < 0.0f) { v_new += stop / m * dt; if (v_new > 0.0f) v_new = 0.0f; }
    if (!b->body.grounded) v_new = v;                                    /* no traction in the air */
    if (clutch_mode) rally_clutch_settle(b, v_new);

    /* ---- steering: wind the wheel on, the lock shrinks with speed ---- */
    float want = in->steer;
    float rate = (fabsf(want) > fabsf(b->steer_wheel) && want * b->steer_wheel >= 0.0f)   /* returns faster */
               ? (float)rally_steer_on_milli() * 0.001f : (float)rally_steer_off_milli() * 0.001f;
    float d = want - b->steer_wheel, step = rate * dt;
    b->steer_wheel += d > step ? step : (d < -step ? -step : d);
    float lock = (float)rally_steer_lock_mdeg((int)(fabsf(v_new) * 3.6f)) * 0.001f * (RALLY_PI / 180.0f);
    float delta = b->steer_wheel * lock;
    /* the yaw the front wheels ask for, capped by what the tyres can corner at (with headroom: a rally car can be
       thrown past its grip, and the slide below is what happens then) */
    float omega = v_new * tanf(delta) / RALLY_WHEELBASE_M;          /* rad/s, positive = turning right */
    /* slow corners get extra sideways grip (only sideways: the drive and the brakes keep mu), so a slow hairpin is not
       a boat; it fades out by 70 km/h (rally-low-speed-grip-permille) */
    const int kmh_i = (int)(fabsf(v_new) * 3.6f);
    float mu_side = mu * (float)rally_low_speed_grip_permille(kmh_i, b->surface) * 0.001f;
    float headroom = (float)rally_yaw_headroom_permille(kmh_i) * 0.001f;
    float omega_cap = headroom * (mu_side * RALLY_G) / (fabsf(v_new) > 3.0f ? fabsf(v_new) : 3.0f);
    if (omega > omega_cap) omega = omega_cap;
    if (omega < -omega_cap) omega = -omega_cap;
    /* the handbrake swings the tail: extra rotation into the turn while the rears are locked and the car is moving */
    if (in->handbrake && fabsf(v_new) > 4.0f) omega += b->steer_wheel * 1.1f * (v_new > 0.0f ? 1.0f : -1.0f);
    if (!b->body.grounded) omega *= 0.15f;
    float dyaw = -omega * dt * (180.0f / RALLY_PI);                 /* right turn = yaw shrinks */
    b->body.yaw = wrap360(b->body.yaw + dyaw);

    /* ---- the slide: the velocity keeps its direction while the body turns, then the tyres pull it round ---- */
    /* re-express the (unchanged) world velocity in the new heading: with r = -yaw, turning by a = dyaw moves the
       basis by -a, so f1 = f0 cos a - r0 sin a ... checked by tests/rally_car_test.c */
    float a = dyaw * (RALLY_PI / 180.0f);
    float v2 = v_new * cosf(a) - vlat * sinf(a);
    float vlat2 = v_new * sinf(a) + vlat * cosf(a);
    /* traction circle: what the drive and brakes spend is not there for the sides */
    float used = grip_n > 1.0f ? (fabsf(drive) + brake_f) / grip_n : 1.0f;
    if (used > 1.0f) used = 1.0f;
    float side_frac = sqrtf(1.0f - (float)rally_power_side_cost_permille() * 0.001f * used * used);
    float rear = in->handbrake ? (float)rally_handbrake_rear_grip_permille() * 0.001f : 1.0f;
    float side_grip = mu_side * RALLY_G * side_frac * (0.5f + 0.5f * rear);   /* m/s^2 the tyres can take out sideways */
    float kill = side_grip * dt * (1.0f + (float)rally_slide_recovery_permille() * 0.001f);
    if (!b->body.grounded) kill = 0.0f;
    float vlat_before = vlat2;
    if (vlat2 > 0.0f) { vlat2 -= kill; if (vlat2 < 0.0f) vlat2 = 0.0f; }
    else { vlat2 += kill; if (vlat2 > 0.0f) vlat2 = 0.0f; }
    /* the grip that straightened the slide out pushed the car along its nose a little (energy into forward motion,
       the "drive out of the drift"), never more than it took away */
    if (vlat_before != vlat2 && v2 > 0.0f) v2 += 0.15f * fabsf(vlat_before - vlat2);

    float slide = fabsf(vlat2) / 6.0f;                              /* 6 m/s of sideways is a full slide */
    float spin = b->wheelspin ? 0.6f : 0.0f;
    float s = slide > spin ? slide : spin;
    if (in->handbrake && fabsf(v2) > 3.0f && s < 0.5f) s = 0.5f;
    b->slip = s > 1.0f ? 1.0f : s;

    /* ---- back to world units/tick, then the shared ground support ---- */
    yr = -b->body.yaw * (RALLY_PI / 180.0f);
    fx = sinf(yr); fz = -cosf(yr); rx = cosf(yr); rz = sinf(yr);
    b->body.vx = (fx * v2 + rx * vlat2) / to_ms;
    b->body.vz = (fz * v2 + rz * vlat2) / to_ms;
    b->steer = -b->steer_wheel;   /* RallyCar.steer is in yaw terms (+ = left), as the renderer reads it */
    b->throttle = throttle;
    sp_chassis_settle(&RALLY_CHASSIS, w, &b->body);
}
