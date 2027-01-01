/* rally_car.h -- the car: a real drivetrain on the engine's four wheels (sp_chassis.h).
 *
 *   - an ENGINE with revs: the torque curve, idle, redline and the limiter's cut;
 *   - a five-speed SEQUENTIAL BOX + reverse: automatic until the driver shifts, then his for good;
 *   - THE CLUTCH: untouched, the launch slips by itself and nothing stalls. Touch it once and the engine is its own spinning
 *     mass joined to the box by a clutch that bites, slips, locks and can kill it;
 *   - TRACTION: drive, brakes and cornering draw on one grip budget, from the surface under the car.
 * Every number is PARENA (rally_rules.prn). Internally SI, RALLY_M_PER_UNIT metres to a world unit. Plain float arithmetic
 * in a fixed order, no clocks, no randomness, no globals: the same build on the same machine always drives the same race. Another
 * C library may round sinf differently (tests/pinned_math.h). */
#ifndef RACERS_RALLY_CAR_H
#define RACERS_RALLY_CAR_H
#include "../engine/sp_chassis.h"

#define RALLY_TICK_MS 16
#define RALLY_DT 0.016f
#define RALLY_M_PER_UNIT 0.5f
#define RALLY_GEAR_N (-1)        /* neutral: only a clutch driver selects it */

typedef struct {
    SpBody body;
    float rpm;
    int gear;                    /* 0 = reverse, 1..5, RALLY_GEAR_N */
    int shift_ticks;             /* > 0 while a shift is in progress (no drive) */
    int manual;                  /* the driver shifts */
    int shift_prev;              /* last tick's shift buttons, for edges */
    int reverse_hold;            /* ticks the brake has been held at a standstill */
    int surface;                 /* rally_rules surface id under the car */
    float steer_wheel;           /* -1..1 of lock, + = right */
    float steer;                 /* the same in yaw terms, + = left: what a renderer turns the front wheels by */
    float throttle;
    float slip;                  /* 0..1: how hard the tyres are sliding */
    int wheelspin, braking;
    int clutch_manual;           /* the driver has touched the clutch */
    float clutch_pedal;          /* 0 foot off .. 1 floored */
    int clutch_locked, stalled, crank_ticks;
} RallyCar;

typedef struct {
    float throttle, brake;       /* 0..1 */
    float steer;                 /* -1..1, + = right */
    int handbrake, shift_up, shift_down;
    float clutch;                /* the pedal asked for; the car moves it at foot speed */
} RallyInput;

extern const SpChassis RALLY_CHASSIS;

void rally_car_place(RallyCar *b, const SpWorld *w, float x, float z, float yaw);   /* at rest, idling; box and clutch habits stay */
void rally_car_tick(RallyCar *b, const RallyInput *in, int surface, const SpWorld *w);
float rally_car_kmh(const RallyCar *b);
#endif
