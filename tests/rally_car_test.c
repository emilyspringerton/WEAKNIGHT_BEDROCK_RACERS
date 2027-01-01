/* rally_car_test.c -- the car on a flat, endless road. The figures are the ones SHANKPIT's rally_car_test prints. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../racers/rally_car.h"
#include "../racers/rules/rules.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static SpWorld W;
static RallyCar C;
static RallyInput I;
static void fresh(int clutch) { memset(&C, 0, sizeof C); memset(&I, 0, sizeof I); C.clutch_manual = C.manual = clutch; rally_car_place(&C, &W, 0, 0, 0); }
static void go(int ticks, int surface) { for (int i = 0; i < ticks; i++) rally_car_tick(&C, &I, surface, &W); }
static float to_100(int surface) { int t = 0; while (rally_car_kmh(&C) < 100.0f && t < 2000) { go(1, surface); t++; } return (float)t * RALLY_DT; }
static int near(float v, float want, float tol) { return fabsf(v - want) <= tol; }

int main(void) {
    fresh(0); I.throttle = 1;
    float tarmac = to_100(0);
    fresh(0); I.throttle = 1;
    float gravel = to_100(2);
    fresh(0); I.throttle = 1;
    go(60 * 63, 0);
    float top = rally_car_kmh(&C);
    I.throttle = 0; I.brake = 1;                                 /* from flat out in fifth, the last 100 of it measured */
    while (rally_car_kmh(&C) > 100.0f) go(1, 0);
    float z0 = C.body.z;
    while (rally_car_kmh(&C) > 0.036f && C.body.vz < 0.0f) go(1, 0);
    float stop = fabsf(C.body.z - z0) * RALLY_M_PER_UNIT;
    printf("0-100: tarmac %.2f s, gravel %.2f s; flat out %.1f km/h; 100-0 in %.1f m\n", tarmac, gravel, top, stop);
    CHECK(near(tarmac, 4.50f, 0.02f) && near(gravel, 5.33f, 0.02f) && near(top, 211.0f, 0.1f) && near(stop, 35.0f, 0.06f));

    fresh(0); I.throttle = 1; go(120, 1);                       /* right is right, and yaw grows to the left */
    I.steer = 1; go(30, 1);
    CHECK(C.body.yaw > 270.0f && C.body.x > 0.0f);

    fresh(1); CHECK(C.gear == RALLY_GEAR_N);                      /* a clutch driver: dump it at idle and it dies */
    I.clutch = 1; go(40, 0);
    I.shift_up = 1; go(1, 0); I.shift_up = 0;
    CHECK(C.gear == 1 && !C.stalled);
    I.clutch = 0; go(40, 0);
    CHECK(C.stalled);
    I.clutch = 1; go(120, 0);                                    /* clutch in cranks it back to life */
    CHECK(!C.stalled && C.rpm > 800.0f);

    static const SpBox wall = { 0, 4, -200, 400, 12, 4 };         /* and a wall is a wall */
    W.boxes = &wall; W.box_count = 1;
    fresh(0); I.throttle = 1; go(1500, 0);
    printf("wall: stopped at z %.1f\n", C.body.z);
    CHECK(C.body.z > -198.0f);
    printf(fails ? "rally_car_test: %d FAILED\n" : "rally_car_test OK\n", fails);
    return fails != 0;
}
