/* pinned_math.h -- compiled in front of race_test (Makefile, -include) so its lap times do not depend on the C library.
 *
 * glibc changed how sinf and friends round their last bit between Ubuntu 24.04 and 26.04. On an open track nothing notices;
 * where cars bump, that bit decides who hits whom, and the ring's race moved by six seconds. Here each function is computed in
 * double and rounded once, which comes out the same everywhere. SHANKPIT's reference numbers were taken with this same header.
 * The game itself uses the plain functions: only the server's answer counts, so clients need not agree to the bit. */
#ifndef PINNED_MATH_H
#define PINNED_MATH_H
#include <math.h>
static inline float pin_sinf(float x) { return (float)sin((double)x); }
static inline float pin_cosf(float x) { return (float)cos((double)x); }
static inline float pin_tanf(float x) { return (float)tan((double)x); }
static inline float pin_atanf(float x) { return (float)atan((double)x); }
static inline float pin_atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
static inline float pin_expf(float x) { return (float)exp((double)x); }
#define sinf pin_sinf
#define cosf pin_cosf
#define tanf pin_tanf
#define atanf pin_atanf
#define atan2f pin_atan2f
#define expf pin_expf
#endif
