/* race_state.h -- what the server tells every client and bot, twenty to thirty times a second: the whole race, complete in
 * one packet and idempotent, so a lost one costs nothing. Packed, little-endian. Bump RACE_VERSION when it changes. */
#ifndef RACERS_RACE_STATE_H
#define RACERS_RACE_STATE_H
#include <stdint.h>

#define RACE_VERSION 1
#define RACE_MAX_CARS 8

enum { RACE_PHASE_LOBBY, RACE_PHASE_GRID, RACE_PHASE_COUNTDOWN, RACE_PHASE_RACING, RACE_PHASE_RESULTS };
enum { RACE_MODE_CIRCUIT, RACE_MODE_ELIMINATION, RACE_MODE_TIME_TRIAL, RACE_MODE_PRACTICE };
enum { RACE_CAR_RACING, RACE_CAR_FINISHED, RACE_CAR_OUT, RACE_CAR_DNF, RACE_CAR_WAITING };   /* WAITING: in the next race */
enum {
    RACE_CARF_BRAKING = 1, RACE_CARF_WHEELSPIN = 2, RACE_CARF_MANUAL = 4, RACE_CARF_RECOVER = 8,
    RACE_CARF_HELD = 16, RACE_CARF_CLUTCH = 32, RACE_CARF_STALLED = 64, RACE_CARF_CRANKING = 128
};
enum { RACE_BTN_HANDBRAKE = 1, RACE_BTN_GEAR_UP = 2, RACE_BTN_GEAR_DOWN = 4, RACE_BTN_RESET = 8 };
#define RACE_BTN_CLUTCH_SHIFT 4          /* the pedal, 0..15, in bits 4-7 */
#define RACE_BTN_CLUTCH_MASK (15u << RACE_BTN_CLUTCH_SHIFT)
#define RACE_NEUTRAL 255                 /* gear on the wire */

#pragma pack(push, 1)
typedef struct {
    uint8_t player, seated, position, status, lap, gear, slip, flags;
    uint8_t surface, throttle;           /* throttle 0..255: what the engine is being asked for */
    int8_t steer;                        /* -127..127, + = left */
    uint16_t rpm, kmh_x10, points;
    float dist;                          /* race distance in units: orders the field */
    float x, y, z, yaw, pitch, roll, vx, vz;             /* velocity in units per tick */
    uint32_t last_lap_ms, best_lap_ms, finish_ms;
} RaceCarState;
typedef struct {
    uint8_t phase, mode, track, laps;    /* laps 0 = a timed session */
    uint8_t light, car_count, next_track, reserved;      /* light 3, 2, 1, 0 = green */
    uint32_t phase_left_ms;              /* 0 = it waits on something */
    uint32_t race_ms;
    RaceCarState cars[RACE_MAX_CARS];
} RaceState;
#pragma pack(pop)
#endif
